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

// OnlineClientTCPTest: rcsc::OnlineClient over TCP (T1-T11, T13-T15, T17-T21,
// T27-T30, T33 and T34 of docs/plan/2026-12-31-00_tcp-posix.md 6.1).
// rcssserver ends each message by one null character on TCP, in both directions.
// A fake server (rcsc::test::FakeTCPServer) accepts the connection on
// 127.0.0.1. As in test_online_client.cpp, a ScriptedAgent records the calls of
// its event handlers, and the fake server is driven in the handlers (the client
// and the fake server run in the same thread). The order of the events is
// checked, and the time only by its lower bound.
//
// TCPConnectionTest: the rules of rcsc::TCPConnection when a command cannot be
// written or only a part of it is, the limit of the reads, and a command sent
// in the middle of another (T22-T26, T31, T32 and T35 of
// docs/plan/2026-12-31-00_tcp-posix.md 6.1, 6.2).
// These events cannot be made at will with a TCP socket, so the connection is
// made of one end of a socketpair() of AF_UNIX. The other end is the server.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include "detail/test_support.h"

#include <rcsc/net/detail/tcp_connection.h>

#include <cppunit/extensions/HelperMacros.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <streambuf>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/ioctl.h> // FIONREAD
#include <sys/socket.h>
#include <unistd.h>

using rcsc::OnlineClient;
using rcsc::TCPConnection;
using rcsc::TCPSocket;
using rcsc::test::FakeTCPServer;
using rcsc::test::ScriptedAgent;
using rcsc::test::StderrCapture;
using rcsc::test::TempDir;
using rcsc::test::WAIT_LIMIT_MSEC;
using rcsc::test::count_lines_containing;
using rcsc::test::null_terminated;
using rcsc::test::open_descriptors;

// a descriptor has only one owner
static_assert( ! std::is_copy_constructible_v< TCPSocket > );
static_assert( ! std::is_copy_assignable_v< TCPSocket > );
static_assert( std::is_nothrow_move_constructible_v< TCPSocket > );
static_assert( ! std::is_move_assignable_v< TCPSocket > );

namespace {

//! the line printed by OnlineClient when the connection has ended
const char * const CONNECTION_ENDED = "(OnlineClient) the connection to the server has ended.";

/*!
  \class BoundTCPSocket
  \brief a TCP socket bound to a port of 127.0.0.1, without listen() (T11).
  No other process listens on the port while this socket is open.
*/
class BoundTCPSocket {
private:
    int M_fd;
    int M_port;

    // nocopyable
    BoundTCPSocket( const BoundTCPSocket & ) = delete;
    BoundTCPSocket & operator=( const BoundTCPSocket & ) = delete;

public:
    BoundTCPSocket()
        : M_fd( -1 ),
          M_port( 0 )
      {
          M_fd = ::socket( AF_INET, SOCK_STREAM, 0 );
          if ( M_fd == -1 )
          {
              return;
          }
          ::fcntl( M_fd, F_SETFD, FD_CLOEXEC );

          struct sockaddr_in addr;
          std::memset( &addr, 0, sizeof( addr ) );
          addr.sin_family = AF_INET;
          addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
          addr.sin_port = 0;
          socklen_t len = sizeof( addr );
          if ( ::bind( M_fd, reinterpret_cast< struct sockaddr * >( &addr ), sizeof( addr ) ) != 0
               || ::getsockname( M_fd, reinterpret_cast< struct sockaddr * >( &addr ), &len ) != 0 )
          {
              ::close( M_fd );
              M_fd = -1;
              return;
          }
          M_port = ntohs( addr.sin_port );
      }

    ~BoundTCPSocket()
      {
          if ( M_fd != -1 )
          {
              ::close( M_fd );
          }
      }

    bool isOpen() const
      {
          return M_fd != -1;
      }

    int port() const
      {
          return M_port;
      }
};

/*!
  \brief connect a blocking TCP socket to a port of 127.0.0.1 (T21)
  \return the socket, or -1
*/
int
connect_blocking( const int port )
{
    const int fd = ::socket( AF_INET, SOCK_STREAM, 0 );
    if ( fd == -1 )
    {
        return -1;
    }
    ::fcntl( fd, F_SETFD, FD_CLOEXEC );

    struct sockaddr_in addr;
    std::memset( &addr, 0, sizeof( addr ) );
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
    addr.sin_port = htons( static_cast< uint16_t >( port ) );
    if ( ::connect( fd, reinterpret_cast< struct sockaddr * >( &addr ), sizeof( addr ) ) != 0 )
    {
        ::close( fd );
        return -1;
    }
    return fd;
}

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
  \class OnlineClientTCPTest
  \brief OnlineClient over TCP (T1-T11, T13-T15, T17-T21, T27-T30, T33, T34)

  The expected strings of the events assume SHORT_INTERVAL_MSEC = 20, e.g.
  "T(2,40)" is the second timeout.
*/
class OnlineClientTCPTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( OnlineClientTCPTest );
    CPPUNIT_TEST( testRoundTrip );
    CPPUNIT_TEST( testTwoMessagesInOneWrite );
    CPPUNIT_TEST( testSplitMessage );
    CPPUNIT_TEST( testEmptyMessage );
    CPPUNIT_TEST( testLongMessage );
    CPPUNIT_TEST( testTooLongMessage );
    CPPUNIT_TEST( testServerClose );
    CPPUNIT_TEST( testServerReset );
    CPPUNIT_TEST( testCloseWithoutReading );
    CPPUNIT_TEST( testNoSigpipe );
    CPPUNIT_TEST( testCommandLength );
    CPPUNIT_TEST( testRefused );
    CPPUNIT_TEST( testServerNotReading );
    CPPUNIT_TEST( testManyMessages );
    CPPUNIT_TEST( testCompression );
    CPPUNIT_TEST( testByeBeforeClose );
    CPPUNIT_TEST( testNewline );
    CPPUNIT_TEST( testMessagesAfterSendFailure );
    CPPUNIT_TEST( testCloseOnExec );
    CPPUNIT_TEST( testConnectTimeout );
    CPPUNIT_TEST( testSupportedTransport );
    CPPUNIT_TEST( testUnknownTransport );
    CPPUNIT_TEST( testNotConnected );
    CPPUNIT_TEST( testInvalidAddress );
    CPPUNIT_TEST( testOfflineLog );
    CPPUNIT_TEST( testReconnect );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the interval of the tests that wait for timeouts
    static constexpr int SHORT_INTERVAL_MSEC = 20;

    //! the interval of the tests that expect a message before a timeout
    static constexpr int LONG_INTERVAL_MSEC = rcsc::test::WAIT_LIMIT_MSEC;

    //! the limit of the timeouts in the tests that write a large data in the
    //! handlers. smaller than the number of the events that ScriptedAgent
    //! records (ScriptedAgent::DEFAULT_MAX_EVENTS), so that the test stops
    //! the loop by this limit.
    static constexpr int MAX_TIMEOUTS = 200;

    std::unique_ptr< FakeTCPServer > M_server;
    std::shared_ptr< OnlineClient > M_client;
    std::unique_ptr< ScriptedAgent > M_agent;

    //! the messages received by the agent
    std::vector< std::string > M_received;

    //! the return values of receiveMessage() for M_received
    std::vector< int > M_lengths;

    //! the last return value of receiveMessage() in receiveAll()
    int M_last_receive;

public:

    void setUp() override
      {
          M_server = std::make_unique< FakeTCPServer >();
          CPPUNIT_ASSERT( M_server->isListening() );
          M_client = std::make_shared< OnlineClient >( "tcp" );
          M_agent = std::make_unique< ScriptedAgent >();
          M_received.clear();
          M_lengths.clear();
          M_last_receive = 0;
      }

    void tearDown() override
      {
          M_agent.reset();
          M_client.reset();
          M_server.reset();
      }

    /*!
      \brief connect the client, set the interval, send the init command,
      accept the connection, and receive the init command by the fake server.
      The init command must end with one null character.
      \return true if the fake server receives the init command
    */
    bool start( const int interval_msec )
      {
          if ( ! M_client->connectTo( "127.0.0.1", M_server->port() ) )
          {
              return false;
          }

          M_client->setIntervalMSec( interval_msec );

          if ( M_client->sendMessage( "(init test)" ) <= 0
               || ! M_server->accept() )
          {
              return false;
          }

          const std::string expected = null_terminated( "(init test)" );
          std::string bytes;
          return M_server->receiveBytes( &bytes, expected.size() )
              && bytes == expected;
      }

    /*!
      \brief receive all the messages by the client, and keep them
    */
    void receiveAll()
      {
          while ( true )
          {
              const int n = M_client->receiveMessage();
              M_last_receive = n;
              if ( n <= 0 )
              {
                  break;
              }
              M_received.push_back( std::string( M_client->message() ) );
              M_lengths.push_back( n );
          }
      }

    /*!
      \brief call receiveMessage() until it returns -1, up to about one second
      \return true if it returns -1
    */
    bool receiveUntilClosed()
      {
          for ( int i = 0; i < 1000; ++i )
          {
              receiveAll();
              if ( M_last_receive < 0 )
              {
                  return true;
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
          }
          return false;
      }

    /*!
      \brief call sendMessage() until it returns -1, up to about one second
      \return true if it returns -1
    */
    bool sendUntilFailure( const char * msg )
      {
          for ( int i = 0; i < 1000; ++i )
          {
              if ( M_client->sendMessage( msg ) < 0 )
              {
                  return true;
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
          }
          return false;
      }

    /*!
      \brief end the loop of run()
    */
    void stop()
      {
          M_client->setServerAlive( false );
      }

    /*!
      \brief run the loop of the client with the agent
    */
    void run()
      {
          M_agent->setClient( M_client );
          M_client->run( M_agent.get() );
          CPPUNIT_ASSERT_MESSAGE( M_agent->eventString(), ! M_agent->overflow() );
      }

    /*!
      \brief count the events of a type
    */
    int countEvents( const ScriptedAgent::EventType type ) const
      {
          int count = 0;
          for ( const ScriptedAgent::Event & e : M_agent->events() )
          {
              if ( e.type_ == type )
              {
                  ++count;
              }
          }
          return count;
      }

    /*!
      \brief check that no byte arrives at the fake server for a short time
    */
    void assertNoMoreBytes()
      {
          std::this_thread::sleep_for( std::chrono::milliseconds( 50 ) );
          M_server->readAvailable();
          CPPUNIT_ASSERT_EQUAL( std::string(), M_server->takeInput() );
      }

    // T1
    void testRoundTrip()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( LONG_INTERVAL_MSEC )
                                            && M_server->send( null_terminated( "(init l 1 before_kick_off)" ) );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(turn 10)" ) );
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );

          // the message without the null character
          const std::vector< std::string > expected = { "(init l 1 before_kick_off)" };
          CPPUNIT_ASSERT( expected == M_received );
          CPPUNIT_ASSERT_EQUAL( static_cast< int >( expected.front().size() ), M_lengths.front() );

          // the command ends with one null character, and nothing follows
          const std::string command = null_terminated( "(turn 10)" );
          std::string bytes;
          CPPUNIT_ASSERT( M_server->receiveBytes( &bytes, command.size() ) );
          CPPUNIT_ASSERT( command == bytes );
          assertNoMoreBytes();
      }

    // T2
    void testTwoMessagesInOneWrite()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( LONG_INTERVAL_MSEC )
                                            && M_server->send( null_terminated( "(a)" ) + null_terminated( "(bc)" ) );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );

          const std::vector< std::string > expected = { "(a)", "(bc)" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // T3
    void testSplitMessage()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC )
                                            && M_server->send( "(see 0 ((b) 1" );
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          if ( count == 2 )
                                          {
                                              CPPUNIT_ASSERT( M_server->send( null_terminated( " 2))" ) ) );
                                              // the rest must end the next wait, even on a loaded machine
                                              M_client->setIntervalMSec( LONG_INTERVAL_MSEC );
                                          }
                                          else if ( 3 <= count )
                                          {
                                              stop();
                                          }
                                      } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) T(2,40) M E" ), M_agent->eventString() );

          // the part of the message does not end the wait before its time
          // limit: the first timeout comes after the interval
          CPPUNIT_ASSERT( static_cast< double >( SHORT_INTERVAL_MSEC ) <= M_agent->elapsedMSec( 0, 1 ) );
          CPPUNIT_ASSERT( static_cast< double >( SHORT_INTERVAL_MSEC ) <= M_agent->elapsedMSec( 1, 2 ) );

          const std::vector< std::string > expected = { "(see 0 ((b) 1 2))" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // T4
    void testEmptyMessage()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC )
                                            && M_server->send( std::string( 1, '\0' ) );
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          if ( count == 1 )
                                          {
                                              CPPUNIT_ASSERT( M_server->send( null_terminated( "(a)" ) ) );
                                              // the message must end the next wait, even on a loaded machine
                                              M_client->setIntervalMSec( LONG_INTERVAL_MSEC );
                                          }
                                          else
                                          {
                                              stop();
                                          }
                                      } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) M E" ), M_agent->eventString() );

          const std::vector< std::string > expected = { "(a)" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // T5
    void testLongMessage()
      {
          const std::string message = "(" + std::string( 20000 - 2, 'x' ) + ")";

          M_agent->setStartHandler( [this, &message]() -> bool
                                    {
                                        if ( ! start( SHORT_INTERVAL_MSEC ) )
                                        {
                                            return false;
                                        }
                                        M_server->queue( null_terminated( message ) );
                                        M_server->flush();
                                        return true;
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          // the rest of the message
                                          M_server->flush();
                                          if ( MAX_TIMEOUTS <= count )
                                          {
                                              stop();
                                          }
                                      } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( M_agent->eventString(), 1, countEvents( ScriptedAgent::MESSAGE ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), M_received.size() );
          CPPUNIT_ASSERT( message == M_received.front() );
          CPPUNIT_ASSERT_EQUAL( 20000, M_lengths.front() );
      }

    // T6
    void testTooLongMessage()
      {
          // no terminator in 1 MiB + 1 bytes
          const std::string data( 1024 * 1024 + 1, 'y' );

          StderrCapture capture;
          M_agent->setStartHandler( [this, &data]() -> bool
                                    {
                                        if ( ! start( SHORT_INTERVAL_MSEC ) )
                                        {
                                            return false;
                                        }
                                        M_server->queue( data );
                                        M_server->flush();
                                        return true;
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          M_server->flush();
                                          if ( MAX_TIMEOUTS <= count )
                                          {
                                              stop();
                                          }
                                      } );
          run();
          const std::string text = capture.stop();

          // the connection is closed, and run() ends without the limit of the timeouts
          CPPUNIT_ASSERT_EQUAL_MESSAGE( M_agent->eventString(), 0, countEvents( ScriptedAgent::MESSAGE ) );
          CPPUNIT_ASSERT_MESSAGE( M_agent->eventString(),
                                  countEvents( ScriptedAgent::TIMEOUT ) < MAX_TIMEOUTS );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "longer than 1048576 bytes" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, CONNECTION_ENDED ) );
      }

    // T7: closed normally
    void testServerClose()
      {
          StderrCapture capture;
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( LONG_INTERVAL_MSEC )
                                             || ! M_server->send( null_terminated( "(a)" ) + null_terminated( "(bc)" ) ) )
                                        {
                                            return false;
                                        }
                                        M_server->closeConnection();
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          // the end of the stream may arrive after the messages
                                          CPPUNIT_ASSERT( receiveUntilClosed() );
                                          // known in the handler, before the next wait
                                          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
                                      } );
          run();
          const std::string text = capture.stop();

          // all the messages are given, then receiveMessage() returns -1
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );
          const std::vector< std::string > expected = { "(a)", "(bc)" };
          CPPUNIT_ASSERT( expected == M_received );
          CPPUNIT_ASSERT_EQUAL( -1, M_last_receive );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, CONNECTION_ENDED ) );
      }

    // T7: reset
    void testServerReset()
      {
          StderrCapture capture;
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( LONG_INTERVAL_MSEC )
                                             || ! M_server->send( null_terminated( "(a)" ) + null_terminated( "(bc)" ) ) )
                                        {
                                            return false;
                                        }
                                        M_server->resetConnection();
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                      } );
          run();
          const std::string text = capture.stop();

          // run() ends without a timeout. The messages given are whole, and in order.
          const std::string events = M_agent->eventString();
          const std::vector< std::string > all = { "(a)", "(bc)" };
#ifdef __linux__
          // Linux keeps the bytes received before the reset readable
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, std::string( "S M E" ), events );
          CPPUNIT_ASSERT_MESSAGE( text, all == M_received );
#else
          CPPUNIT_ASSERT_MESSAGE( events, events == "S M E" || events == "S E" );
          CPPUNIT_ASSERT_MESSAGE( text, M_received.size() <= all.size() );
          for ( std::size_t i = 0; i < M_received.size(); ++i )
          {
              CPPUNIT_ASSERT_EQUAL( all[i], M_received[i] );
          }
#endif
          // a normal end: only its line is printed
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, CONNECTION_ENDED ) );
      }

    // T8
    void testCloseWithoutReading()
      {
          StderrCapture capture;
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( LONG_INTERVAL_MSEC ) )
                                        {
                                            return false;
                                        }
                                        M_server->closeConnection();
                                        return true;
                                    } );
          // no handler of the messages and the timeouts: the agent does not
          // call receiveMessage(), and a timeout would end the loop
          run();
          const std::string text = capture.stop();

          // the wait ends without the interval
          CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), M_agent->eventString() );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, CONNECTION_ENDED ) );

          // finalize() of the agents sends "(bye)" only when the server is
          // regarded as alive. The later commands are not sent either.
          CPPUNIT_ASSERT( M_client->sendMessage( "(bye)" ) < 0 );
      }

    // T9
    void testNoSigpipe()
      {
          SigpipeHandler handler;
          CPPUNIT_ASSERT( handler.installed() );

          StderrCapture capture;
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );
          M_server->closeConnection();

          // the first commands may be written before the client knows the end
          CPPUNIT_ASSERT( sendUntilFailure( "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, static_cast< int >( g_sigpipe ) );

          // also the later commands
          CPPUNIT_ASSERT_EQUAL( -1, M_client->sendMessage( "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, M_client->sendMessage( "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, static_cast< int >( g_sigpipe ) );
          capture.stop();
      }

    // T10
    void testCommandLength()
      {
          StderrCapture capture;
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );

          // 8191 bytes before the null character
          const std::string longest = "(" + std::string( 8189, 'a' ) + ")";
          CPPUNIT_ASSERT_EQUAL( 8192, M_client->sendMessage( longest.c_str() ) );
          std::string bytes;
          CPPUNIT_ASSERT( M_server->receiveBytes( &bytes, longest.size() + 1 ) );
          CPPUNIT_ASSERT( null_terminated( longest ) == bytes );

          // 8192 bytes: not sent, and the connection is kept
          const std::string too_long = "(" + std::string( 8190, 'b' ) + ")";
          CPPUNIT_ASSERT_EQUAL( -1, M_client->sendMessage( too_long.c_str() ) );
          CPPUNIT_ASSERT( M_client->isServerAlive() );

          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(turn 10)" ) );
          const std::string command = null_terminated( "(turn 10)" );
          CPPUNIT_ASSERT( M_server->receiveBytes( &bytes, command.size() ) );
          CPPUNIT_ASSERT( command == bytes );
          assertNoMoreBytes();

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "longer than 8191 bytes" ) );
      }

    // T11
    void testRefused()
      {
          BoundTCPSocket bound;
          CPPUNIT_ASSERT( bound.isOpen() );

          M_client->setServerAlive( true ); // changed by the failure
          StderrCapture capture;
          CPPUNIT_ASSERT( ! M_client->connectTo( "127.0.0.1", bound.port() ) );
          const std::string text = capture.stop();

          // one line with the address, the reason, and the parameters of rcssserver
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "" ) );
          const std::string address = "[127.0.0.1:" + std::to_string( bound.port() ) + "]";
          for ( const std::string & str : { address, std::string( std::strerror( ECONNREFUSED ) ),
                                            std::string( "server::tcp_port" ),
                                            std::string( "server::tcp_olcoach_port" ),
                                            std::string( "server::tcp_coach_port" ) } )
          {
              CPPUNIT_ASSERT_EQUAL_MESSAGE( str + " in " + text, 1, count_lines_containing( text, str ) );
          }

          // the closed connection is kept, as the closed socket of UDP
          CPPUNIT_ASSERT_EQUAL( -1, M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, M_client->receiveMessage() );

          // each of them finds that the connection is closed, even if the
          // agent regards the server as alive
          StderrCapture end_capture;
          M_client->setServerAlive( true );
          CPPUNIT_ASSERT_EQUAL( -1, M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          M_client->setServerAlive( true );
          CPPUNIT_ASSERT_EQUAL( -1, M_client->receiveMessage() );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          end_capture.stop();
      }

    // T13
    void testServerNotReading()
      {
          StderrCapture capture;
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );

          // the fake server does not read. The buffers become full, and
          // sendMessage() returns -1 without waiting.
          const std::string command = "(say " + std::string( 8000, 'c' ) + ")";
          bool failed = false;
          for ( int i = 0; i < 20000; ++i )
          {
              if ( M_client->sendMessage( command.c_str() ) < 0 )
              {
                  failed = true;
                  break;
              }
          }
          capture.stop();
          CPPUNIT_ASSERT( failed );
      }

    // T14
    void testManyMessages()
      {
          // more than one call of the reads can take (16 reads of 8192 bytes)
          const int count = 300;
          std::vector< std::string > expected;
          std::string data;
          for ( int i = 0; i < count; ++i )
          {
              expected.push_back( "(m " + std::to_string( i ) + " " + std::string( 1000, 'z' ) + ")" );
              data += null_terminated( expected.back() );
          }

          M_agent->setStartHandler( [this, &data]() -> bool
                                    {
                                        if ( ! start( SHORT_INTERVAL_MSEC ) )
                                        {
                                            return false;
                                        }
                                        M_server->queue( data );
                                        M_server->flush();
                                        return true;
                                    } );
          M_agent->setTimeoutHandler( [this]( const int timeout_count, const int ) -> void
                                      {
                                          M_server->flush();
                                          if ( MAX_TIMEOUTS <= timeout_count )
                                          {
                                              stop();
                                          }
                                      } );
          M_agent->setMessageHandler( [this, &expected]() -> void
                                      {
                                          M_server->flush();
                                          receiveAll();
                                          if ( expected.size() <= M_received.size() )
                                          {
                                              stop();
                                          }
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( M_agent->eventString(), expected.size(), M_received.size() );
          CPPUNIT_ASSERT( expected == M_received );
      }

    // T15
    void testCompression()
      {
#ifdef HAVE_LIBZ
          StderrCapture capture;
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );

          M_client->setCompressionLevel( 1 );
          CPPUNIT_ASSERT_EQUAL( 1, M_client->compressionLevel() );

          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->compressionLevel() );

          // again: printed once
          M_client->setCompressionLevel( 1 );
          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(turn 20)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->compressionLevel() );

          // not compressed
          const std::string commands = null_terminated( "(turn 10)" ) + null_terminated( "(turn 20)" );
          std::string bytes;
          CPPUNIT_ASSERT( M_server->receiveBytes( &bytes, commands.size() ) );
          CPPUNIT_ASSERT( commands == bytes );

          // also before receiving
          M_client->setCompressionLevel( 1 );
          CPPUNIT_ASSERT( M_server->send( null_terminated( "(ok compression 1)" ) ) );
          M_received.clear();
          for ( int i = 0; i < 1000 && M_received.empty(); ++i )
          {
              receiveAll();
              std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
          }
          CPPUNIT_ASSERT_EQUAL( 0, M_client->compressionLevel() );
          const std::vector< std::string > expected = { "(ok compression 1)" };
          CPPUNIT_ASSERT( expected == M_received );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "the compression is not used on TCP" ) );
#else
          std::cout << " (skipped: no zlib) ";
#endif
      }

    // T17
    void testByeBeforeClose()
      {
          StderrCapture capture;
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( LONG_INTERVAL_MSEC )
                                            && M_server->send( null_terminated( "(hear 0 referee time_over)" ) );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          // as the players and the coach at the end of the game
                                          receiveAll();
                                          CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(bye)" ) );
                                          stop();

                                          // the server closes the connection after "(bye)"
                                          std::string msg;
                                          CPPUNIT_ASSERT( M_server->receiveMessage( &msg ) );
                                          CPPUNIT_ASSERT_EQUAL( std::string( "(bye)" ), msg );
                                          M_server->closeConnection();

                                          // the agent continues reading
                                          CPPUNIT_ASSERT( receiveUntilClosed() );
                                      } );
          run();
          const std::string text = capture.stop();

          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 0, count_lines_containing( text, CONNECTION_ENDED ) );
      }

    // T18
    void testNewline()
      {
          StderrCapture capture;
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );

          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(say a\nb)" ) );
          CPPUNIT_ASSERT_EQUAL( 10, M_client->sendMessage( "(say a\nb)" ) );

          const std::string commands = null_terminated( "(say a\nb)" ) + null_terminated( "(say a\nb)" );
          std::string bytes;
          CPPUNIT_ASSERT( M_server->receiveBytes( &bytes, commands.size() ) );
          CPPUNIT_ASSERT( commands == bytes );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "contains a newline" ) );
      }

    // T19
    void testMessagesAfterSendFailure()
      {
          StderrCapture capture;
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( LONG_INTERVAL_MSEC )
                                             || ! M_server->send( null_terminated( "(a)" ) + null_terminated( "(bc)" ) ) )
                                        {
                                            return false;
                                        }
                                        M_server->closeConnection();

                                        // before reading the messages
                                        return sendUntilFailure( "(turn 10)" );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                      } );
          run();
          const std::string text = capture.stop();

          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, std::string( "S M E" ), M_agent->eventString() );
          const std::vector< std::string > expected = { "(a)", "(bc)" };
          CPPUNIT_ASSERT_MESSAGE( text, expected == M_received );
          CPPUNIT_ASSERT_EQUAL( -1, M_last_receive );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
      }

    // T20
    void testCloseOnExec()
      {
          const std::set< int > before = open_descriptors();
          CPPUNIT_ASSERT( M_client->connectTo( "127.0.0.1", M_server->port() ) );
          const std::set< int > after = open_descriptors();

          int count = 0;
          for ( const int fd : after )
          {
              if ( before.count( fd ) != 0 )
              {
                  continue;
              }

              ++count;
              const int flags = ::fcntl( fd, F_GETFD );
              CPPUNIT_ASSERT_MESSAGE( "no close-on-exec: the descriptor " + std::to_string( fd ),
                                      flags != -1
                                      && ( flags & FD_CLOEXEC ) != 0 );
          }

          // the socket at least
          CPPUNIT_ASSERT( 1 <= count );
      }

    // T21: the limit of the time to connect (S4)
    void testConnectTimeout()
      {
          // The queue of the listening socket with the backlog 0 is full
          // with one connection that is not accepted. Linux does not answer
          // the next connection request.
          FakeTCPServer server( 0 );
          CPPUNIT_ASSERT( server.isListening() );
          const int filler = connect_blocking( server.port() );
          CPPUNIT_ASSERT( filler != -1 );

          M_client->setServerAlive( true ); // changed by the failure
          StderrCapture capture;
          const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
          const bool connected = M_client->connectTo( "127.0.0.1", server.port() );
          const std::chrono::duration< double, std::milli > elapsed = std::chrono::steady_clock::now() - start;
          const std::string text = capture.stop();
          ::close( filler );

          CPPUNIT_ASSERT_MESSAGE( text, ! connected );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_MESSAGE( std::to_string( elapsed.count() ) + " msec", 5000.0 <= elapsed.count() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "no answer within 5000 milliseconds" ) );
          // the server did not refuse the connection
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 0, count_lines_containing( text, "server::tcp_port" ) );
      }

    // T27: the names of the transports (case-insensitive)
    void testSupportedTransport()
      {
          for ( const char * name : { "udp", "tcp", "UDP", "TCP", "Tcp" } )
          {
              CPPUNIT_ASSERT_MESSAGE( name, OnlineClient::isSupportedTransport( name ) );
          }

          for ( const char * name : { "", "ws", "sctp", "tcp ", "tcp6" } )
          {
              CPPUNIT_ASSERT_MESSAGE( name, ! OnlineClient::isSupportedTransport( name ) );
          }

          // an upper case name connects by TCP
          M_client = std::make_shared< OnlineClient >( "TCP" );
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );
      }

    // T28: an unknown transport
    void testUnknownTransport()
      {
          StderrCapture capture;
          M_client = std::make_shared< OnlineClient >( "ws" );
          M_client->setServerAlive( true ); // changed by the failure
          CPPUNIT_ASSERT( ! M_client->connectTo( "127.0.0.1", M_server->port() ) );
          const std::string text = capture.stop();

          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "unknown transport [ws]" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );
          CPPUNIT_ASSERT( ! M_server->accept( 0 ) );
      }

    // T29: before connectTo()
    void testNotConnected()
      {
          CPPUNIT_ASSERT_EQUAL( 0, M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );

          // the loop ends without waiting, even if the agent regards the server as alive
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        M_client->setIntervalMSec( LONG_INTERVAL_MSEC );
                                        M_client->setServerAlive( true );
                                        return true;
                                    } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), M_agent->eventString() );
      }

    // T30: a port number out of the range must not be cut to 16 bits, which
    // would connect to another port, and there must be a host name
    void testInvalidAddress()
      {
          const std::string localhost = "127.0.0.1";
          const std::string empty;
          struct Address {
              const char * host_;
              int port_;
              const char * reason_;
          };
          const Address addresses[] = {
              { localhost.c_str(), M_server->port() + 65536, "the port number is out of range" },
              { localhost.c_str(), M_server->port() - 65536, "the port number is out of range" },
              { localhost.c_str(), -1, "the port number is out of range" },
              { nullptr, M_server->port(), "no host name" },
              { empty.c_str(), M_server->port(), "no host name" },
          };

          for ( const Address & a : addresses )
          {
              const std::string name = std::string( a.host_ ? a.host_ : "(null)" ) + ":" + std::to_string( a.port_ );
              M_client->setServerAlive( true ); // changed by the failure
              StderrCapture capture;
              const bool connected = M_client->connectTo( a.host_, a.port_ );
              const std::string text = capture.stop();
              CPPUNIT_ASSERT_MESSAGE( name, ! connected );
              CPPUNIT_ASSERT_MESSAGE( name, ! M_client->isServerAlive() );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( name + ": " + text, 1, count_lines_containing( text, "" ) );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( name + ": " + text, 1, count_lines_containing( text, a.reason_ ) );
              CPPUNIT_ASSERT_MESSAGE( name, ! M_server->accept( 0 ) );
          }
      }

    // T33: the messages are written to the offline log, as over UDP
    void testOfflineLog()
      {
          const TempDir dir;
          CPPUNIT_ASSERT( ! dir.path().empty() );
          const std::string path = dir.path() + "/offline.log";

          M_agent->setStartHandler( [this, &path]() -> bool
                                    {
                                        return start( LONG_INTERVAL_MSEC )
                                            && M_client->openOfflineLog( path )
                                            && M_server->send( null_terminated( "(see 1)" ) + null_terminated( "(see 2)" ) );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receiveAll();
                                          M_client->printOfflineThink();
                                          stop();
                                      } );
          run();
          M_agent.reset();
          M_client.reset(); // close the file

          std::ifstream fin( path );
          CPPUNIT_ASSERT( fin.is_open() );
          std::ostringstream content;
          content << fin.rdbuf();
          CPPUNIT_ASSERT_EQUAL( std::string( "(see 1)\n(see 2)\n(think)\n" ), content.str() );
      }

    // T34: connectTo() called again closes the previous connection
    void testReconnect()
      {
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );
          // a message of the previous connection, which is not received
          CPPUNIT_ASSERT( M_server->send( null_terminated( "(old)" ) ) );

          const std::unique_ptr< FakeTCPServer > old_server = std::move( M_server );
          M_server = std::make_unique< FakeTCPServer >();
          CPPUNIT_ASSERT( M_server->isListening() );
          CPPUNIT_ASSERT( start( LONG_INTERVAL_MSEC ) );

          std::string msg;
          CPPUNIT_ASSERT( ! old_server->receiveMessage( &msg ) );
          CPPUNIT_ASSERT( old_server->inputEnded() );

          CPPUNIT_ASSERT( M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientTCPTest );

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
