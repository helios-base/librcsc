// -*-c++-*-

/*!
  \file test_online_client_tcp.cpp
  \brief unit tests of rcsc::OnlineClient over TCP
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

// OnlineClientTCPTest: rcsc::OnlineClient over TCP (T1-T15, T17-T21 of
// docs/plan/2026-12-30-00_net-asio.md 6.1). rcssserver ends each message by
// one null character on TCP, in both directions.
//
// A fake server (rcsc::test::FakeTCPServer, written with the POSIX sockets)
// accepts the connection on 127.0.0.1. As in test_online_client.cpp, a
// ScriptedAgent records the calls of its event handlers, and the fake server
// is driven in the handlers (the client and the fake server run in the same
// thread). The order of the events is checked, and the time only by its lower
// bound. (docs/plan/2026-12-30-00_net-asio.md 4.4, S20)
//
// main() runs these tests for each implementation of the TCP connection,
// selected by the environment variable RCSC_NET_BACKEND (posix, then asio).
// The fixture checks that the expected implementation is made.
// TCPSelectionTest (T16, and B2 for TCP) checks the selection by the variable,
// and runs once. (docs/plan/2026-12-30-00_net-asio.md 4.4, S8, S20, D14, D18)
// TCPMessageStreamTest (T22-T26) checks the rules shared by the two
// implementations with a fake socket, and runs once.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include "detail/client_transport.h"
#include "detail/tcp_message_stream.h"
#include "detail/test_support.h"

#include <cppunit/extensions/HelperMacros.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

using rcsc::OnlineClient;
using rcsc::test::BackendVariable;
using rcsc::test::FakeTCPServer;
using rcsc::test::ScriptedAgent;
using rcsc::test::StderrCapture;
using rcsc::test::count_lines_containing;
using rcsc::test::null_terminated;
using rcsc::test::open_descriptors;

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

//! set by the handler of SIGPIPE in T9
volatile std::sig_atomic_t g_sigpipe = 0;

void
on_sigpipe( int )
{
    g_sigpipe = 1;
}

/*!
  \class SigpipeHandler
  \brief installs the handler that sets g_sigpipe, and restores the previous
  handler by the destructor (T9)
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
  \class FakeStreamSocket
  \brief the socket operations of rcsc::TCPMessageStream, given by the test
  (TCPMessageStreamTest). The results of write() and read() are queued by the
  test. write() takes all the bytes, and read() returns WOULD_BLOCK, when no
  result is queued. waitReadable() returns at once: 1 if a result of read()
  is queued, or 0 as if the time limit has passed.
*/
class FakeStreamSocket final
    : public rcsc::TCPMessageStream::Socket {
public:
    using IOStatus = rcsc::TCPMessageStream::IOStatus;

private:

    //! a result of write(): the status, and the number of the bytes taken with OK
    struct WriteResult {
        IOStatus status_;
        std::size_t max_bytes_;
    };

    //! a result of read(): the status, and the bytes given with OK
    struct ReadResult {
        IOStatus status_;
        std::string bytes_;
    };

    std::deque< WriteResult > M_write_results;
    std::deque< ReadResult > M_read_results;

    //! called once at the beginning of the next write(), as a signal handler
    std::function< void() > M_write_hook;

    //! called once at the beginning of the next close(), as a signal handler
    std::function< void() > M_close_hook;

    //! the bytes taken by write()
    std::string M_written;

    int M_write_count;
    int M_read_count;
    int M_close_count;

public:

    FakeStreamSocket()
        : M_write_count( 0 ),
          M_read_count( 0 ),
          M_close_count( 0 )
      { }

    void addWriteResult( const IOStatus status,
                         const std::size_t max_bytes )
      {
          M_write_results.push_back( WriteResult{ status, max_bytes } );
      }

    void addRead( const std::string & bytes )
      {
          M_read_results.push_back( ReadResult{ IOStatus::OK, bytes } );
      }

    void addReadStatus( const IOStatus status )
      {
          M_read_results.push_back( ReadResult{ status, std::string() } );
      }

    void setWriteHook( const std::function< void() > & hook )
      {
          M_write_hook = hook;
      }

    void setCloseHook( const std::function< void() > & hook )
      {
          M_close_hook = hook;
      }

    const std::string & written() const
      {
          return M_written;
      }

    int writeCount() const
      {
          return M_write_count;
      }

    int readCount() const
      {
          return M_read_count;
      }

    int closeCount() const
      {
          return M_close_count;
      }

    IOStatus write( const char * data,
                    const std::size_t len,
                    std::size_t & written,
                    std::string & reason ) override
      {
          ++M_write_count;
          written = 0;

          if ( M_write_hook )
          {
              std::function< void() > hook;
              hook.swap( M_write_hook );
              hook();
          }

          if ( M_write_results.empty() )
          {
              M_written.append( data, len );
              written = len;
              return IOStatus::OK;
          }

          const WriteResult result = M_write_results.front();
          M_write_results.pop_front();
          if ( result.status_ == IOStatus::OK )
          {
              written = std::min( len, result.max_bytes_ );
              M_written.append( data, written );
          }
          else if ( result.status_ == IOStatus::FAILURE )
          {
              reason = "fake failure";
          }
          return result.status_;
      }

    IOStatus read( char * buf,
                   const std::size_t len,
                   std::size_t & n,
                   std::string & reason ) override
      {
          ++M_read_count;
          n = 0;

          if ( M_read_results.empty() )
          {
              return IOStatus::WOULD_BLOCK;
          }

          ReadResult & front = M_read_results.front();
          if ( front.status_ != IOStatus::OK )
          {
              const IOStatus status = front.status_;
              if ( status == IOStatus::FAILURE )
              {
                  reason = "fake failure";
              }
              M_read_results.pop_front();
              return status;
          }

          n = std::min( len, front.bytes_.size() );
          std::memcpy( buf, front.bytes_.data(), n );
          front.bytes_.erase( 0, n );
          if ( front.bytes_.empty() )
          {
              M_read_results.pop_front();
          }
          return IOStatus::OK;
      }

    int waitReadable( const std::chrono::steady_clock::time_point & ) override
      {
          return ( M_read_results.empty() ? 0 : 1 );
      }

    void close() override
      {
          ++M_close_count;

          if ( M_close_hook )
          {
              std::function< void() > hook;
              hook.swap( M_close_hook );
              hook();
          }
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class OnlineClientTCPTest
  \brief OnlineClient over TCP, for each implementation of the TCP connection.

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
    CPPUNIT_TEST( testName );
    CPPUNIT_TEST( testServerNotReading );
    CPPUNIT_TEST( testManyMessages );
    CPPUNIT_TEST( testCompression );
    CPPUNIT_TEST( testByeBeforeClose );
    CPPUNIT_TEST( testNewline );
    CPPUNIT_TEST( testMessagesAfterSendFailure );
    CPPUNIT_TEST( testCloseOnExec );
    CPPUNIT_TEST( testConnectTimeout );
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
          CPPUNIT_ASSERT_EQUAL( rcsc::test::expected_tcp_transport_name(),
                                rcsc::test::created_tcp_transport_name() );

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
          // limit: the first timeout comes after the interval (S17)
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
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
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

          StderrCapture capture;
          CPPUNIT_ASSERT( ! M_client->connectTo( "127.0.0.1", bound.port() ) );
          const std::string text = capture.stop();

          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "server::tcp_port" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "server::tcp_olcoach_port" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "server::tcp_coach_port" ) );
      }

    // T12
    void testName()
      {
          const std::string name = rcsc::test::created_tcp_transport_name();
          CPPUNIT_ASSERT_EQUAL( rcsc::test::expected_tcp_transport_name(), name );
          CPPUNIT_ASSERT( name == "posix-tcp" || name == "asio-tcp" );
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
          M_agent->setMessageHandler( [this, count]() -> void
                                      {
                                          M_server->flush();
                                          receiveAll();
                                          if ( count <= static_cast< int >( M_received.size() ) )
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

    // T21: the limit of the time to connect (S15, S30)
    void testConnectTimeout()
      {
          // The queue of the listening socket with the backlog 0 is full
          // with one connection that is not accepted. Linux does not answer
          // the next connection request.
          FakeTCPServer server( 0 );
          CPPUNIT_ASSERT( server.isListening() );
          const int filler = connect_blocking( server.port() );
          CPPUNIT_ASSERT( filler != -1 );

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
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientTCPTest );

/*-------------------------------------------------------------------*/
/*!
  \class TCPSelectionTest
  \brief the transport names accepted by OnlineClient, and the selection of
  the implementation of the TCP connection by RCSC_NET_BACKEND (T16, and B2
  for TCP, of docs/plan/2026-12-30-00_net-asio.md 6.1). Registered in the
  registry "selection", which main() runs once.
*/
class TCPSelectionTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( TCPSelectionTest );
    CPPUNIT_TEST( testSupportedTransport );
    CPPUNIT_TEST( testUnknownTransport );
    CPPUNIT_TEST( testDefault );
    CPPUNIT_TEST( testBackendValues );
    CPPUNIT_TEST( testUnknownBackend );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the implementation used when RCSC_NET_BACKEND is not set or empty.
    //! The same default as UDP. (DEFAULT_BACKEND in client_transport.cpp,
    //! changed in Phase 6 of docs/plan/2026-12-30-00_net-asio.md. D18)
    static constexpr const char * DEFAULT_TRANSPORT_NAME = "posix-tcp";

public:

    // the names of the transports (case-insensitive)
    void testSupportedTransport()
      {
          const char * const supported[] = { "udp", "tcp", "UDP", "TCP", "Tcp" };
          for ( const char * name : supported )
          {
              CPPUNIT_ASSERT_MESSAGE( name, OnlineClient::isSupportedTransport( name ) );
          }

          const char * const unknown[] = { "", "ws", "sctp", "posix", "asio", "tcp " };
          for ( const char * name : unknown )
          {
              CPPUNIT_ASSERT_MESSAGE( name, ! OnlineClient::isSupportedTransport( name ) );
          }

          // an upper case name connects by TCP
          BackendVariable variable;
          variable.unset();
          FakeTCPServer server;
          CPPUNIT_ASSERT( server.isListening() );
          OnlineClient client( "TCP" );
          CPPUNIT_ASSERT( client.connectTo( "127.0.0.1", server.port() ) );
          CPPUNIT_ASSERT( 0 < client.sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT( server.accept() );
          std::string msg;
          CPPUNIT_ASSERT( server.receiveMessage( &msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(init test)" ), msg );
      }

    // an unknown transport: connectTo() fails
    void testUnknownTransport()
      {
          FakeTCPServer server;
          CPPUNIT_ASSERT( server.isListening() );

          StderrCapture capture;
          OnlineClient client( "ws" );
          CPPUNIT_ASSERT( ! client.connectTo( "127.0.0.1", server.port() ) );
          const std::string text = capture.stop();

          CPPUNIT_ASSERT( ! client.isServerAlive() );
          CPPUNIT_ASSERT_EQUAL( 0, client.sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "unknown transport [ws]" ) );
      }

    // B2 for TCP
    void testDefault()
      {
          BackendVariable variable;

          variable.unset();
          CPPUNIT_ASSERT_EQUAL( std::string( DEFAULT_TRANSPORT_NAME ),
                                rcsc::test::created_tcp_transport_name() );

          variable.set( "" );
          CPPUNIT_ASSERT_EQUAL( std::string( DEFAULT_TRANSPORT_NAME ),
                                rcsc::test::created_tcp_transport_name() );
      }

    // T16: the two values, case-insensitive
    void testBackendValues()
      {
          BackendVariable variable;

          const char * const posix_values[] = { "posix", "POSIX", "Posix" };
          for ( const char * value : posix_values )
          {
              variable.set( value );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( value,
                                            std::string( "posix-tcp" ),
                                            rcsc::test::created_tcp_transport_name() );
          }

          const char * const asio_values[] = { "asio", "ASIO", "Asio" };
          for ( const char * value : asio_values )
          {
              variable.set( value );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( value,
                                            std::string( "asio-tcp" ),
                                            rcsc::test::created_tcp_transport_name() );
          }
      }

    // T16: an unknown value, including "legacy" (D16)
    void testUnknownBackend()
      {
          BackendVariable variable;
          FakeTCPServer server;
          CPPUNIT_ASSERT( server.isListening() );

          const char * const unknown_values[] = { "legacy", "select", "epoll" };
          for ( const char * value : unknown_values )
          {
              variable.set( value );
              CPPUNIT_ASSERT_MESSAGE( value, ! rcsc::ClientTransport::create( "tcp" ) );

              OnlineClient client( "tcp" );
              CPPUNIT_ASSERT_MESSAGE( value, ! client.connectTo( "127.0.0.1", server.port() ) );
              CPPUNIT_ASSERT_MESSAGE( value, ! client.isServerAlive() );
          }
      }
};

CPPUNIT_TEST_SUITE_NAMED_REGISTRATION( TCPSelectionTest, "selection" );

/*-------------------------------------------------------------------*/
/*!
  \class TCPMessageStreamTest
  \brief the rules of rcsc::TCPMessageStream for the results of the socket
  operations that a real socket cannot give at will: nothing written, a part
  written, a failed write, the limit of the reads, and a send() by a signal
  handler (T22-T26 of docs/plan/2026-12-30-00_net-asio.md 6.1). The socket is
  FakeStreamSocket. Registered in the registry "stream", which main() runs once.
*/
class TCPMessageStreamTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( TCPMessageStreamTest );
    CPPUNIT_TEST( testNothingWritten );
    CPPUNIT_TEST( testPartialWrite );
    CPPUNIT_TEST( testWriteFailure );
    CPPUNIT_TEST( testReadLimit );
    CPPUNIT_TEST( testSendInSignalHandler );
    CPPUNIT_TEST_SUITE_END();

private:

    using IOStatus = rcsc::TCPMessageStream::IOStatus;

    /*!
      \brief send a command with its null character
    */
    static int sendCommand( rcsc::TCPMessageStream & stream,
                            const std::string & command )
      {
          const std::string bytes = null_terminated( command );
          return stream.send( bytes.data(), bytes.size() );
      }

public:

    // T22: nothing is written. The command is dropped, and the connection is kept.
    void testNothingWritten()
      {
          FakeStreamSocket socket;
          rcsc::TCPMessageStream stream( "fake-tcp", socket );
          stream.start();

          StderrCapture capture;
          socket.addWriteResult( IOStatus::WOULD_BLOCK, 0 );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string(), socket.written() );

          // the later commands are written
          CPPUNIT_ASSERT_EQUAL( 10, sendCommand( stream, "(turn 20)" ) );
          CPPUNIT_ASSERT( null_terminated( "(turn 20)" ) == socket.written() );

          // the receive and the wait do not close the connection
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 0, stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( 0, stream.wait( 10 ) );
          CPPUNIT_ASSERT( stream.isOpen() );
          CPPUNIT_ASSERT_EQUAL( 0, socket.closeCount() );

          // dropped without a line, as a UDP datagram that cannot be sent
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL( std::string(), text );
      }

    // T23: a part is written. No more commands are written, and the next
    // receive closes the connection after the received messages are read.
    void testPartialWrite()
      {
          FakeStreamSocket socket;
          rcsc::TCPMessageStream stream( "fake-tcp", socket );
          stream.start();

          StderrCapture capture;
          socket.addWriteResult( IOStatus::OK, 3 );
          socket.addWriteResult( IOStatus::WOULD_BLOCK, 0 );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(tu" ), socket.written() );
          const int writes = socket.writeCount();

          // without a system call. send() does not close the socket.
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(turn 20)" ) );
          CPPUNIT_ASSERT_EQUAL( writes, socket.writeCount() );
          CPPUNIT_ASSERT( stream.isOpen() );
          CPPUNIT_ASSERT_EQUAL( 0, socket.closeCount() );

          // the received messages are given, and the connection is closed
          // when all the received bytes are read
          socket.addRead( null_terminated( "(a)" ) + null_terminated( "(bc)" ) );
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( 3, stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(a)" ), msg );
          CPPUNIT_ASSERT_EQUAL( 1, socket.closeCount() );
          CPPUNIT_ASSERT( stream.isOpen() );
          CPPUNIT_ASSERT_EQUAL( 1, stream.wait( 10 ) );
          CPPUNIT_ASSERT_EQUAL( 4, stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(bc)" ), msg );

          CPPUNIT_ASSERT_EQUAL( -1, stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( -1, stream.wait( 10 ) );
          CPPUNIT_ASSERT( ! stream.isOpen() );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(bye)" ) );
          CPPUNIT_ASSERT_EQUAL( writes, socket.writeCount() );
          CPPUNIT_ASSERT_EQUAL( 1, socket.closeCount() );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "a part of a command is sent" ) );
      }

    // T24: the write fails. No more commands are written, and the next wait
    // closes the connection after the received bytes are read.
    void testWriteFailure()
      {
          FakeStreamSocket socket;
          rcsc::TCPMessageStream stream( "fake-tcp", socket );
          stream.start();

          StderrCapture capture;
          socket.addWriteResult( IOStatus::FAILURE, 0 );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, sendCommand( stream, "(turn 20)" ) );
          CPPUNIT_ASSERT_EQUAL( 1, socket.writeCount() );
          CPPUNIT_ASSERT_EQUAL( 0, socket.closeCount() );
          CPPUNIT_ASSERT( stream.isOpen() );

          // without waiting for the time limit
          CPPUNIT_ASSERT_EQUAL( -1, stream.wait( 10 ) );
          CPPUNIT_ASSERT_EQUAL( 1, socket.closeCount() );
          CPPUNIT_ASSERT( ! stream.isOpen() );

          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, count_lines_containing( text, "failed to send a command: fake failure" ) );
      }

    // T25: a receive reads up to a limit. The rest is read by the later
    // calls, in order, and the connection is kept.
    void testReadLimit()
      {
          FakeStreamSocket socket;
          rcsc::TCPMessageStream stream( "fake-tcp", socket );
          stream.start();

          const int count = 100;
          for ( int i = 0; i < count; ++i )
          {
              socket.addRead( null_terminated( "(m " + std::to_string( i ) + ")" ) );
          }

          std::string msg;
          CPPUNIT_ASSERT( 0 < stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(m 0)" ), msg );
          const int reads = socket.readCount();
          CPPUNIT_ASSERT_MESSAGE( std::to_string( reads ), 1 < reads && reads < count );

          for ( int i = 1; i < count; ++i )
          {
              CPPUNIT_ASSERT( 0 < stream.receive( msg ) );
              CPPUNIT_ASSERT_EQUAL( "(m " + std::to_string( i ) + ")", msg );
          }
          CPPUNIT_ASSERT_EQUAL( 0, stream.receive( msg ) );
          CPPUNIT_ASSERT( stream.isOpen() );
          CPPUNIT_ASSERT_EQUAL( 0, socket.closeCount() );
      }

    // T26: send() by a signal handler that interrupted a send() or the close
    // writes nothing (S11, S31)
    void testSendInSignalHandler()
      {
          FakeStreamSocket socket;
          rcsc::TCPMessageStream stream( "fake-tcp", socket );
          stream.start();

          // in the middle of a write
          int inner = 0;
          int writes_in_handler = 0;
          socket.setWriteHook( [&stream, &socket, &inner, &writes_in_handler]() -> void
                               {
                                   inner = sendCommand( stream, "(bye)" );
                                   writes_in_handler = socket.writeCount();
                               } );
          CPPUNIT_ASSERT_EQUAL( 10, sendCommand( stream, "(turn 10)" ) );
          CPPUNIT_ASSERT_EQUAL( -1, inner );
          CPPUNIT_ASSERT_EQUAL( 1, writes_in_handler );
          CPPUNIT_ASSERT( null_terminated( "(turn 10)" ) == socket.written() );

          // after the send
          CPPUNIT_ASSERT_EQUAL( 6, sendCommand( stream, "(bye)" ) );
          CPPUNIT_ASSERT( null_terminated( "(turn 10)" ) + null_terminated( "(bye)" ) == socket.written() );

          // in the middle of the close: the connection is already closed
          const int writes = socket.writeCount();
          inner = 0;
          socket.setCloseHook( [&stream, &inner]() -> void
                               {
                                   inner = sendCommand( stream, "(bye)" );
                               } );
          socket.addReadStatus( IOStatus::END_OF_STREAM );
          std::string msg;
          CPPUNIT_ASSERT_EQUAL( -1, stream.receive( msg ) );
          CPPUNIT_ASSERT_EQUAL( 1, socket.closeCount() );
          CPPUNIT_ASSERT_EQUAL( -1, inner );
          CPPUNIT_ASSERT_EQUAL( writes, socket.writeCount() );
      }
};

CPPUNIT_TEST_SUITE_NAMED_REGISTRATION( TCPMessageStreamTest, "stream" );

/*-------------------------------------------------------------------*/

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/extensions/TestFactoryRegistry.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>

namespace {

/*!
  \brief run the tests of a registry, and print the result
  \param name the name of the registry
  \return true if the tests pass
*/
bool
run_registry( const std::string & name )
{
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
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry( name ).makeTest() );
    runner.run( controller );

    // output results in a compiler compatible format
    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful();
}

}

int
main( int, char ** )
{
    rcsc::test::start_watchdog();

    bool result = true;

    // the selection by RCSC_NET_BACKEND (T16, B2): once
    if ( ! run_registry( "selection" ) )
    {
        result = false;
    }

    // TCPMessageStream with a fake socket (T22-T26): once
    if ( ! run_registry( "stream" ) )
    {
        result = false;
    }

    // the other tests: for each implementation of the TCP connection
    if ( ! rcsc::test::run_for_each_backend( []() -> bool
                                             {
                                                 return run_registry( "All Tests" );
                                             } ) )
    {
        result = false;
    }

    return result ? 0 : 1;
}
