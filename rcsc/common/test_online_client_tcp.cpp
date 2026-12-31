// -*-c++-*-

/*!
  \file test_online_client_tcp.cpp
  \brief test code of the TCP connection of rcsc::OnlineClient
*/

/*
 *Copyright:

 Copyright (C) Hidehisa AKIYAMA

 This code is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 3 of the License, or (at your option) any later version.

 This library is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Lesser General Public License for more details.

 You should have received a copy of the GNU Lesser General Public
 License along with this library; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

 *EndCopyright:
 */

/////////////////////////////////////////////////////////////////////

// TCPConnectionTest: the rules of rcsc::TCPConnection when a command cannot be
// written or only a part of it is, the limit of the reads, and a command sent
// in the middle of another (T22-T26, T31, T32 and T35 of
// docs/plan/2026-12-31-00_tcp-posix.md 6.1, 6.2).
// These events cannot be made at will with a TCP socket, so the connection is
// made of one end of a socketpair() of AF_UNIX. The other end is the server.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "detail/test_support.h"

#include <rcsc/net/detail/tcp_connection.h>

#include <cppunit/extensions/HelperMacros.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <streambuf>
#include <string>
#include <type_traits>
#include <utility>

#include <fcntl.h>
#include <sys/ioctl.h> // FIONREAD
#include <sys/socket.h>
#include <unistd.h>

using rcsc::TCPConnection;
using rcsc::TCPSocket;
using rcsc::test::StderrCapture;
using rcsc::test::WAIT_LIMIT_MSEC;
using rcsc::test::count_lines_containing;
using rcsc::test::null_terminated;

// a descriptor has only one owner
static_assert( ! std::is_copy_constructible_v< TCPSocket > );
static_assert( ! std::is_copy_assignable_v< TCPSocket > );
static_assert( std::is_nothrow_move_constructible_v< TCPSocket > );
static_assert( ! std::is_move_assignable_v< TCPSocket > );

namespace {

//! set by the handler of SIGPIPE
volatile std::sig_atomic_t g_sigpipe = 0;

void
on_sigpipe( int )
{
    g_sigpipe = 1;
}

/*!
  \class SigpipeHandler
  \brief installs the handler that sets g_sigpipe, and restores the previous
  handler by the destructor
*/
class SigpipeHandler {
private:
    struct sigaction M_old;
    bool M_installed;

    // nocopyable
    SigpipeHandler( const SigpipeHandler & ) = delete;
    SigpipeHandler & operator=( const SigpipeHandler & ) = delete;

public:
    SigpipeHandler()
        : M_installed( false )
      {
          g_sigpipe = 0;
          struct sigaction sa;
          std::memset( &sa, 0, sizeof( sa ) );
          sa.sa_handler = on_sigpipe;
          sigemptyset( &sa.sa_mask );
          sa.sa_flags = 0;
          M_installed = ( ::sigaction( SIGPIPE, &sa, &M_old ) == 0 );
      }

    ~SigpipeHandler()
      {
          if ( M_installed )
          {
              ::sigaction( SIGPIPE, &M_old, nullptr );
          }
      }

    bool installed() const
      {
          return M_installed;
      }
};

/*!
  \class CerrHook
  \brief replaces the buffer of std::cerr while this object is alive, and calls
  a function in the middle of each output operation (T26). The output is kept
  in this object.
*/
class CerrHook
    : public std::streambuf {
private:
    std::streambuf * M_original;
    const std::function< void() > M_func;
    int M_count; //!< the number of the output operations
    std::string M_text;

    // nocopyable
    CerrHook( const CerrHook & ) = delete;
    CerrHook & operator=( const CerrHook & ) = delete;

public:
    explicit
    CerrHook( std::function< void() > func )
        : M_original( nullptr ),
          M_func( std::move( func ) ),
          M_count( 0 )
      {
          M_original = std::cerr.rdbuf( this );
      }

    ~CerrHook()
      {
          std::cerr.rdbuf( M_original );
      }

    int count() const
      {
          return M_count;
      }

    const std::string & text() const
      {
          return M_text;
      }

protected:

    std::streamsize xsputn( const char * s,
                            std::streamsize n ) override
      {
          ++M_count;
          M_text.append( s, static_cast< std::size_t >( n ) );
          M_func();
          return n;
      }

    int_type overflow( int_type c ) override
      {
          if ( ! traits_type::eq_int_type( c, traits_type::eof() ) )
          {
              const char ch = traits_type::to_char_type( c );
              xsputn( &ch, 1 );
          }
          return traits_type::not_eof( c );
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class TCPConnectionTest
  \brief the rules of rcsc::TCPConnection (T22-T26, T31, T32, T35)
*/
class TCPConnectionTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( TCPConnectionTest );
    CPPUNIT_TEST( testNothingWritten );
    CPPUNIT_TEST( testPartialWrite );
    CPPUNIT_TEST( testWriteFailure );
    CPPUNIT_TEST( testReadLimit );
    CPPUNIT_TEST( testSendInSend );
    CPPUNIT_TEST( testDescriptor );
    CPPUNIT_TEST( testMessagesAfterWriteFailure );
    CPPUNIT_TEST( testServerClosesWithoutReading );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the end of the socketpair used as the server
    int M_server_fd;

    //! the number of the descriptor owned by M_connection
    int M_client_fd;

    std::unique_ptr< TCPConnection > M_connection;

    /*!
      \brief send a command with its null character
    */
    int sendCommand( const std::string & command )
      {
          const std::string bytes = null_terminated( command );
          return M_connection->send( bytes.data(), bytes.size() );
      }

    /*!
      \brief wait for a message
    */
    int waitMessage( const int msec )
      {
          return M_connection->wait( std::chrono::steady_clock::now() + std::chrono::milliseconds( msec ) );
      }

    /*!
      \brief write the bytes from the server by one system call
      \return true if all the bytes are written
    */
    bool serverWrite( const std::string & bytes )
      {
          return ::send( M_server_fd, bytes.data(), bytes.size(),
                         MSG_DONTWAIT | rcsc::test::SEND_FLAGS ) == static_cast< ssize_t >( bytes.size() );
      }

    /*!
      \brief read all the bytes that have arrived at the server
    */
    std::string serverRead()
      {
          std::string bytes;
          char buf[8192];
          while ( true )
          {
              const ssize_t n = ::recv( M_server_fd, buf, sizeof( buf ), MSG_DONTWAIT );
              if ( n <= 0 )
              {
                  return bytes;
              }
              bytes.append( buf, static_cast< std::size_t >( n ) );
          }
      }

    /*!
      \brief check if the client has closed its descriptor, and nothing is left
      to read
    */
    bool serverSeesEnd()
      {
          char c;
          return ::recv( M_server_fd, &c, 1, MSG_DONTWAIT ) == 0;
      }

public:

    TCPConnectionTest()
        : M_server_fd( -1 ),
          M_client_fd( -1 )
      { }

    void setUp() override
      {
          int fds[2];
          CPPUNIT_ASSERT_EQUAL( 0, ::socketpair( AF_UNIX, SOCK_STREAM, 0, fds ) );
          M_client_fd = fds[0];
          M_server_fd = fds[1];

          TCPSocket socket( M_client_fd );
          CPPUNIT_ASSERT( socket.isOpen() );
          CPPUNIT_ASSERT_EQUAL( M_client_fd, socket.fd() );
          // checked here: with a blocking socket, the tests would not end
          CPPUNIT_ASSERT( ::fcntl( M_client_fd, F_GETFL ) & O_NONBLOCK );
          CPPUNIT_ASSERT( ::fcntl( M_client_fd, F_GETFD ) & FD_CLOEXEC );

          M_connection = std::make_unique< TCPConnection >( std::move( socket ) );
          CPPUNIT_ASSERT( ! socket.isOpen() );
          CPPUNIT_ASSERT_EQUAL( -1, socket.fd() );
          CPPUNIT_ASSERT( M_connection->isOpen() );
      }

    void tearDown() override
      {
          M_connection.reset();
          if ( M_server_fd != -1 )
          {
              ::close( M_server_fd );
              M_server_fd = -1;
          }
      }

    // T22: nothing is written. The command is dropped, and the connection is kept.
    void testNothingWritten()
      {
          // fill the buffer of the socket with null characters: empty messages
          std::size_t filled = 0;
          const std::string zeros( 4096, '\0' );
          for ( const std::size_t len : { zeros.size(), std::size_t( 1 ) } )
          {
              while ( true )
              {
                  const ssize_t n = ::send( M_client_fd, zeros.data(), len, MSG_DONTWAIT | rcsc::test::SEND_FLAGS );
                  if ( n < 0 )
                  {
                      CPPUNIT_ASSERT( errno == EAGAIN || errno == EWOULDBLOCK );
                      break;
                  }
                  filled += static_cast< std::size_t >( n );
              }
          }

          StderrCapture capture;
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(turn 10)" ) );
          CPPUNIT_ASSERT( std::string( filled, '\0' ) == serverRead() );

          // the later commands are written
          CPPUNIT_ASSERT_EQUAL( 10, sendCommand( "(turn 20)" ) );
          CPPUNIT_ASSERT( null_terminated( "(turn 20)" ) == serverRead() );

          // the receive and the wait do not close the connection
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 0, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( 0, waitMessage( 10 ) );
          CPPUNIT_ASSERT( M_connection->isOpen() );
          CPPUNIT_ASSERT( ! serverSeesEnd() );

          // dropped without a line, as a UDP datagram that cannot be sent
          CPPUNIT_ASSERT_EQUAL( std::string(), capture.stop() );
      }

    // T23: a part is written. No more commands are written, and the next
    // receive closes the connection after the received messages are read.
    void testPartialWrite()
      {
          // The system raises the size to its minimum, which is less than the command.
          const int size = 1;
          CPPUNIT_ASSERT_EQUAL( 0, ::setsockopt( M_client_fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof( size ) ) );

          StderrCapture capture;
          const std::string command( 8191, 'a' );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( command ) );
          const std::string part = serverRead();
          CPPUNIT_ASSERT_MESSAGE( std::to_string( part.size() ),
                                  0 < part.size() && part.size() <= command.size() );
          CPPUNIT_ASSERT( command.compare( 0, part.size(), part ) == 0 );

          // There is room to write, but nothing is written. send() does not
          // close the socket.
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(turn 20)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string(), serverRead() );
          CPPUNIT_ASSERT( M_connection->isOpen() );
          CPPUNIT_ASSERT( ! serverSeesEnd() );

          // the received messages are given, and the connection is closed
          // when all the received bytes are read
          CPPUNIT_ASSERT( serverWrite( null_terminated( "(a)" ) + null_terminated( "(bc)" ) ) );
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 3, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(a)" ), msg );
          CPPUNIT_ASSERT( serverSeesEnd() );
          CPPUNIT_ASSERT( M_connection->isOpen() );
          CPPUNIT_ASSERT_EQUAL( 1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT_EQUAL( 4, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(bc)" ), msg );

          CPPUNIT_ASSERT( ! M_connection->isOpen() );
          CPPUNIT_ASSERT_EQUAL( -1, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( -1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(bye)" ) );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "a part of a command is sent" ) );
      }

    // T24: the write fails. No more commands are written, and the next wait
    // closes the connection. T32 has the messages that arrived before it.
    void testWriteFailure()
      {
          // The writes of the client fail with EPIPE, and its reads do not end.
          CPPUNIT_ASSERT_EQUAL( 0, ::shutdown( M_server_fd, SHUT_RD ) );

          const SigpipeHandler handler;
          CPPUNIT_ASSERT( handler.installed() );
          StderrCapture capture;
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(turn 20)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, static_cast< int >( g_sigpipe ) );
          CPPUNIT_ASSERT( M_connection->isOpen() );

          // without waiting for the time limit
          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( WAIT_LIMIT_MSEC );
          CPPUNIT_ASSERT_EQUAL( -1, M_connection->wait( deadline ) );
          CPPUNIT_ASSERT( std::chrono::steady_clock::now() < deadline );
          CPPUNIT_ASSERT( ! M_connection->isOpen() );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1,
                                        count_lines_containing( text, std::string( "failed to send a command: " )
                                                                + std::strerror( EPIPE ) + "." ) );
      }

    // T25: a receive reads up to a limit. The rest is read by the later
    // calls, in order, and the connection is kept.
    void testReadLimit()
      {
          // The default size may be too small. The system limits the size.
          const int size = 1024 * 1024;
          CPPUNIT_ASSERT_EQUAL( 0, ::setsockopt( M_server_fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof( size ) ) );

          // 160 KiB, more than the limit: 16 reads of 8192 bytes
          const int count = 160;
          const std::string padding( 1000, 'a' );
          std::string bytes;
          for ( int i = 0; i < count; ++i )
          {
              bytes += null_terminated( "(m " + std::to_string( i ) + " " + padding + ")" );
          }
          const int limit = 16 * 8192;
          CPPUNIT_ASSERT( serverWrite( bytes ) );
          int arrived = 0;
          CPPUNIT_ASSERT_EQUAL( 0, ::ioctl( M_client_fd, FIONREAD, &arrived ) );
          CPPUNIT_ASSERT_EQUAL( static_cast< int >( bytes.size() ), arrived );
          CPPUNIT_ASSERT( limit < arrived );

          std::string msg;
          CPPUNIT_ASSERT( 0 < M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( "(m 0 " + padding + ")", msg );
          int rest = 0;
          CPPUNIT_ASSERT_EQUAL( 0, ::ioctl( M_client_fd, FIONREAD, &rest ) );
          CPPUNIT_ASSERT_MESSAGE( std::to_string( rest ), arrived - limit <= rest && rest < arrived );

          for ( int i = 1; i < count; ++i )
          {
              CPPUNIT_ASSERT( 0 < M_connection->receive( msg ) );
              CPPUNIT_ASSERT_EQUAL( "(m " + std::to_string( i ) + " " + padding + ")", msg );
          }
          CPPUNIT_ASSERT_EQUAL( 0, M_connection->receive( msg ) );
          CPPUNIT_ASSERT( M_connection->isOpen() );
          CPPUNIT_ASSERT( ! serverSeesEnd() );
      }

    // T26: a send() in the middle of another send(), as by a signal handler
    // that sends the bye command, writes nothing. The notice of a newline is
    // printed in the middle of the outer send().
    void testSendInSend()
      {
          int inner = 0;
          {
              CerrHook hook( [this, &inner]() -> void
                             {
                                 inner = sendCommand( "(bye)" );
                             } );
              CPPUNIT_ASSERT_EQUAL( 11, sendCommand( "(turn 10)\n" ) );

              // the notice is printed by one output operation
              CPPUNIT_ASSERT_EQUAL_MESSAGE( hook.text(), 1, hook.count() );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( hook.text(), 1,
                                            count_lines_containing( hook.text(), "a command contains a newline" ) );
          }
          CPPUNIT_ASSERT_EQUAL( -1, inner );
          CPPUNIT_ASSERT( null_terminated( "(turn 10)\n" ) == serverRead() );

          // after the send
          CPPUNIT_ASSERT_EQUAL( 6, sendCommand( "(bye)" ) );
          CPPUNIT_ASSERT( null_terminated( "(bye)" ) == serverRead() );
      }

    // T31: the descriptor owned by the connection, and the connection made of a
    // closed socket
    void testDescriptor()
      {
          // closed by the destructor
          CPPUNIT_ASSERT( ! serverSeesEnd() );
          M_connection.reset();
          CPPUNIT_ASSERT( serverSeesEnd() );

          // A descriptor that is not open cannot be set up. M_client_fd has just
          // been closed.
          errno = 0;
          TCPSocket socket( M_client_fd );
          CPPUNIT_ASSERT_EQUAL( EBADF, errno );
          CPPUNIT_ASSERT( ! socket.isOpen() );

          std::size_t n = 1;
          CPPUNIT_ASSERT( TCPSocket::Result::FAILURE == socket.write( "a", 1, &n ) );
          CPPUNIT_ASSERT_EQUAL( EBADF, errno );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), n );
          char c;
          n = 1;
          CPPUNIT_ASSERT( TCPSocket::Result::FAILURE == socket.read( &c, 1, &n ) );
          CPPUNIT_ASSERT_EQUAL( EBADF, errno );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), n );

          StderrCapture capture;
          M_connection = std::make_unique< TCPConnection >( std::move( socket ) );
          CPPUNIT_ASSERT( ! M_connection->isOpen() );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(init)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, waitMessage( WAIT_LIMIT_MSEC ) );
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( -1, M_connection->receive( msg ) );
          CPPUNIT_ASSERT( ! M_connection->isOpen() );
          CPPUNIT_ASSERT_EQUAL( std::string(), capture.stop() );
      }

    // T32: the messages that arrived before the write failed are given whole,
    // also when they need more than one read, and then the connection is closed
    void testMessagesAfterWriteFailure()
      {
          const std::string long_msg( 10000, 'a' );
          CPPUNIT_ASSERT( serverWrite( null_terminated( "(a)" ) + null_terminated( long_msg ) ) );
          CPPUNIT_ASSERT_EQUAL( 0, ::shutdown( M_server_fd, SHUT_RD ) );

          StderrCapture capture;
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( "(turn 10)" ) );

          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT_EQUAL( 3, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(a)" ), msg );
          CPPUNIT_ASSERT_EQUAL( 1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT_EQUAL( 10000, M_connection->receive( msg ) );
          CPPUNIT_ASSERT( long_msg == msg );
          CPPUNIT_ASSERT_EQUAL( -1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT( ! M_connection->isOpen() );
          capture.stop();
      }

    // T35: the server closes the connection before reading all the commands. The
    // system resets the connection (at least on Linux). It is a normal end, and
    // nothing is printed.
    void testServerClosesWithoutReading()
      {
          CPPUNIT_ASSERT_EQUAL( 10, sendCommand( "(turn 10)" ) );
          CPPUNIT_ASSERT( serverWrite( null_terminated( "(a)" ) ) );
          ::close( M_server_fd );
          M_server_fd = -1;

          StderrCapture capture;
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT_EQUAL( 3, M_connection->receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(a)" ), msg );
          CPPUNIT_ASSERT_EQUAL( -1, waitMessage( WAIT_LIMIT_MSEC ) );
          CPPUNIT_ASSERT( ! M_connection->isOpen() );
          CPPUNIT_ASSERT_EQUAL( std::string(), capture.stop() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( TCPConnectionTest );

/*-------------------------------------------------------------------*/

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/extensions/TestFactoryRegistry.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>

int
main( int, char ** )
{
    rcsc::test::start_watchdog();

    // create the event manager and test controller
    CPPUNIT_NS::TestResult controller;

    // add a listner that collects test results
    CPPUNIT_NS::TestResultCollector result;
    controller.addListener( &result );

    // add a listener that prints dots as test run.
    CPPUNIT_NS::BriefTestProgressListener progress;
    controller.addListener( &progress );

    // add the top suite to the test runner.
    CPPUNIT_NS::TestRunner runner;
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry().makeTest() );
    runner.run( controller );

    // output results in a compiler compatible format
    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful() ? 0 : 1;
}
