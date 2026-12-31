// -*-c++-*-

/*!
  \file test_online_client.cpp
  \brief the unit test of rcsc::OnlineClient: the destination of the messages,
  the loop of run(), the UDP socket, and the wait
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

// OnlineClientTest: the destination of the messages.
// rcssserver receives the init command at the initial port, and replies from
// the port dedicated to the client. The client sends its later commands to the
// dedicated port. A datagram from the initial port must not switch the
// destination back to the initial port, where the server accepts only the init
// command. (docs/plan/2026-12-21-00_maintenance.md 4.1, S2;
// docs/plan/2026-12-31-00_tcp-posix.md 2.1)
//
// Two UDP sockets on 127.0.0.1 act as the initial port and the dedicated port.
//
// OnlineClientRunTest: the loop of OnlineClient::run() (R1-R15 of
// docs/plan/2026-12-31-00_tcp-posix.md 6.1).
// A ScriptedAgent records the calls of its event handlers, and the fake server
// is driven in the handlers (and by a thread only in R6). The order of the
// events is checked. The time is checked only by its lower bound (e.g. N
// timeouts take N times the interval or longer), so that a slow machine does
// not fail the tests.
//
// OnlineClientUDPTest: the UDP socket of the client, and the compressed
// messages (B4, B5 and B7 of docs/plan/2026-12-31-00_tcp-posix.md 6.1), and the
// failures of UDPSocket (4.2 of the plan).
//
// PollWaitTest: the wait by poll() (P1-P3 of the same section, and 4.2).

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include "detail/test_support.h"

#include <rcsc/net/detail/poll_wait.h>
#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>
#ifdef HAVE_LIBZ
#include <rcsc/gz/gzcompressor.h>
#endif

#include <cppunit/extensions/HelperMacros.h>

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

using rcsc::HostAddress;
using rcsc::OnlineClient;
using rcsc::UDPSocket;
using rcsc::test::ScriptedAgent;
using rcsc::test::open_descriptors;

// A copy would close the descriptor of the original socket.
// (docs/plan/2026-12-31-00_tcp-posix.md S15)
static_assert( ! std::is_copy_constructible< UDPSocket >::value );
static_assert( ! std::is_copy_assignable< UDPSocket >::value );

namespace {

/*!
  \brief get the port number that the system assigned to the socket bound to the port 0
*/
int
local_port( const UDPSocket & sock )
{
    struct sockaddr_in addr;
    socklen_t len = sizeof( addr );
    if ( ::getsockname( sock.fd(), reinterpret_cast< struct sockaddr * >( &addr ), &len ) != 0 )
    {
        return 0;
    }
    return ntohs( addr.sin_port );
}

/*!
  \brief receive a datagram by the socket of the fake server
  \param sock the socket
  \param msg the received message without the null character
  \param from the sender of the datagram
  \param timeout_msec how long to wait for the datagram
  \return true if a datagram is received
*/
bool
server_receive( UDPSocket & sock,
                std::string * msg,
                HostAddress * from,
                const int timeout_msec = 1000 )
{
    fd_set fds;
    FD_ZERO( &fds );
    FD_SET( sock.fd(), &fds );
    struct timeval tv;
    tv.tv_sec = timeout_msec / 1000;
    tv.tv_usec = ( timeout_msec % 1000 ) * 1000;
    if ( ::select( sock.fd() + 1, &fds, nullptr, nullptr, &tv ) <= 0 )
    {
        return false;
    }

    char buf[8192];
    int n = sock.readDatagram( buf, sizeof( buf ), from );
    if ( n <= 0 )
    {
        return false;
    }
    if ( buf[n - 1] == '\0' )
    {
        --n;
    }
    msg->assign( buf, n );
    return true;
}

/*!
  \brief send a null terminated message from the socket of the fake server
*/
bool
server_send( UDPSocket & sock,
             const char * msg,
             const HostAddress & to )
{
    const int len = static_cast< int >( std::strlen( msg ) ) + 1;
    return sock.writeDatagram( msg, len, to ) == len;
}

#ifdef HAVE_LIBZ
/*!
  \brief receive a datagram by the socket of the fake server, as it is
  (e.g. compressed data, which may contain null characters). Used only by B7,
  which needs zlib.
  \param sock the socket
  \param data the received data
  \param from the sender of the datagram
  \return true if a datagram is received
*/
bool
server_receive_raw( UDPSocket & sock,
                    std::string * data,
                    HostAddress * from )
{
    fd_set fds;
    FD_ZERO( &fds );
    FD_SET( sock.fd(), &fds );
    struct timeval tv;
    tv.tv_sec = 1;
    tv.tv_usec = 0;
    if ( ::select( sock.fd() + 1, &fds, nullptr, nullptr, &tv ) <= 0 )
    {
        return false;
    }

    char buf[8192];
    const int n = sock.readDatagram( buf, sizeof( buf ), from );
    if ( n <= 0 )
    {
        return false;
    }
    data->assign( buf, n );
    return true;
}
#endif

/*!
  \brief receive a message by the client, waiting for it up to about one second
  \return the received message, or an empty string
*/
std::string
client_receive( OnlineClient & client )
{
    for ( int i = 0; i < 1000; ++i )
    {
        if ( 0 < client.receiveMessage() )
        {
            return std::string( client.message() );
        }
        std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
    }
    return std::string();
}

/*!
  \brief a temporary directory made by mkdtemp(), removed by the destructor
*/
class TempDir {
private:
    std::string M_path;

    // nocopyable
    TempDir( const TempDir & ) = delete;
    TempDir & operator=( const TempDir & ) = delete;

public:
    TempDir()
      {
          // the temporary directory of the system, as the other tests
          // (std::filesystem::temp_directory_path(): e.g. TMPDIR, or /tmp)
          const std::string templ = ( std::filesystem::temp_directory_path()
                                      / "rcsc_test_online_client_XXXXXX" ).string();
          std::vector< char > buf( templ.begin(), templ.end() );
          buf.push_back( '\0' );
          if ( ::mkdtemp( buf.data() ) )
          {
              M_path = buf.data();
          }
      }

    ~TempDir()
      {
          if ( ! M_path.empty() )
          {
              std::error_code ec;
              std::filesystem::remove_all( M_path, ec );
          }
      }

    const std::string & path() const
      {
          return M_path;
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class OnlineClientTest
  \brief the destination of the messages
*/
class OnlineClientTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( OnlineClientTest );
    CPPUNIT_TEST( testDestinationAfterReply );
    CPPUNIT_TEST( testErrorFromInitialPort );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< UDPSocket > M_init_port;
    std::unique_ptr< UDPSocket > M_dedicated_port;
    std::unique_ptr< OnlineClient > M_client;
    HostAddress M_client_address;

public:

    void setUp() override
      {
          M_init_port = std::make_unique< UDPSocket >( 0 );
          M_dedicated_port = std::make_unique< UDPSocket >( 0 );
          M_client = std::make_unique< OnlineClient >();
      }

    void tearDown() override
      {
          M_client.reset();
          M_dedicated_port.reset();
          M_init_port.reset();
      }

    /*!
      \brief connect the client, send the init command, and reply from the dedicated port
    */
    void connect()
      {
          CPPUNIT_ASSERT( M_init_port->fd() != -1 );
          CPPUNIT_ASSERT( M_dedicated_port->fd() != -1 );
          CPPUNIT_ASSERT( M_client->connectTo( "127.0.0.1", local_port( *M_init_port ) ) );

          std::string msg;

          // the init command goes to the initial port
          CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT( server_receive( *M_init_port, &msg, &M_client_address ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(init test)" ), msg );

          // the server replies from the dedicated port
          CPPUNIT_ASSERT( server_send( *M_dedicated_port, "(init l ok)", M_client_address ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(init l ok)" ), client_receive( *M_client ) );
      }

    void testDestinationAfterReply()
      {
          connect();

          std::string msg;
          HostAddress from;
          CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(eye on)" ) );
          CPPUNIT_ASSERT_MESSAGE( "the command must go to the dedicated port",
                                  server_receive( *M_dedicated_port, &msg, &from ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(eye on)" ), msg );
          CPPUNIT_ASSERT( ! server_receive( *M_init_port, &msg, &from, 0 ) );
      }

    void testErrorFromInitialPort()
      {
          connect();

          // a datagram from the initial port. Its content does not matter: no
          // datagram from the initial port changes the destination.
          CPPUNIT_ASSERT( server_send( *M_init_port,
                                       "(error only_init_allowed_on_init_port)",
                                       M_client_address ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(error only_init_allowed_on_init_port)" ),
                                client_receive( *M_client ) );

          std::string msg;
          HostAddress from;
          CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(done)" ) );
          CPPUNIT_ASSERT_MESSAGE( "the command must still go to the dedicated port",
                                  server_receive( *M_dedicated_port, &msg, &from ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(done)" ), msg );
          CPPUNIT_ASSERT( ! server_receive( *M_init_port, &msg, &from, 0 ) );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientTest );

/*-------------------------------------------------------------------*/
/*!
  \class OnlineClientRunTest
  \brief the loop of OnlineClient::run() (R1-R15)

  The expected strings of the events assume SHORT_INTERVAL_MSEC = 20, e.g.
  "T(2,40)" is the second timeout.
*/
class OnlineClientRunTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( OnlineClientRunTest );
    CPPUNIT_TEST( testStartFailure );
    CPPUNIT_TEST( testTimeoutCount );
    CPPUNIT_TEST( testIntervalChange );
    CPPUNIT_TEST( testMessageAfterTimeout );
    CPPUNIT_TEST( testMessageBeforeWait );
    CPPUNIT_TEST( testMessageDuringWait );
    CPPUNIT_TEST( testReadAllMessages );
    CPPUNIT_TEST( testReadOneMessage );
    CPPUNIT_TEST( testEmptyDatagram );
    CPPUNIT_TEST( testStopInHandler );
    CPPUNIT_TEST( testNotConnected );
    CPPUNIT_TEST( testOfflineLog );
    CPPUNIT_TEST( testIdleCpuTime );
    CPPUNIT_TEST( testMessageSentInHandler );
    CPPUNIT_TEST( testMessageReadInTimeout );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the interval of the tests that wait for timeouts
    static constexpr int SHORT_INTERVAL_MSEC = 20;

    //! the time to let the datagrams sent by the fake server arrive before the wait
    static constexpr int ARRIVAL_MSEC = 100;

    std::unique_ptr< UDPSocket > M_server;
    std::shared_ptr< OnlineClient > M_client;
    std::unique_ptr< ScriptedAgent > M_agent;
    HostAddress M_client_address;

    //! the thread that sends a message during the wait (R6)
    std::thread M_sender;

    //! the messages received by the agent
    std::vector< std::string > M_received;

public:

    void setUp() override
      {
          M_server = std::make_unique< UDPSocket >( 0 );
          M_client = std::make_shared< OnlineClient >();
          M_agent = std::make_unique< ScriptedAgent >();
      }

    void tearDown() override
      {
          if ( M_sender.joinable() )
          {
              M_sender.join();
          }
          M_agent.reset();
          M_client.reset();
          M_server.reset();
      }

    /*!
      \brief connect the client, set the interval, send the init command, and
      receive it by the fake server. called in handleStart().
      \return true if the fake server receives the init command
    */
    bool start( const int interval_msec )
      {
          if ( M_server->fd() == -1
               || ! M_client->connectTo( "127.0.0.1", local_port( *M_server ) ) )
          {
              return false;
          }

          M_client->setIntervalMSec( interval_msec );

          if ( M_client->sendMessage( "(init test)" ) <= 0 )
          {
              return false;
          }

          std::string msg;
          return server_receive( *M_server, &msg, &M_client_address )
              && msg == "(init test)";
      }

    /*!
      \brief send a message from the fake server to the client
    */
    bool send( const char * msg )
      {
          return server_send( *M_server, msg, M_client_address );
      }

    /*!
      \brief receive a message by the client, and keep it
    */
    void receive()
      {
          M_received.push_back( client_receive( *M_client ) );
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
      \brief wait for the datagrams sent by the fake server to arrive
    */
    static
    void waitArrival()
      {
          std::this_thread::sleep_for( std::chrono::milliseconds( ARRIVAL_MSEC ) );
      }

    /*!
      \brief make the list of one message, to compare with M_received
    */
    static
    std::vector< std::string > messages( const char * msg )
      {
          return std::vector< std::string >{ msg };
      }

    // R1
    void testStartFailure()
      {
          // handleStart() returns false after connecting
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        CPPUNIT_ASSERT( start( SHORT_INTERVAL_MSEC ) );
                                        return false;
                                    } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), M_agent->eventString() );

          // handleStart() returns true without connecting
          M_client = std::make_shared< OnlineClient >();
          M_agent = std::make_unique< ScriptedAgent >();
          M_agent->setStartHandler( []() -> bool
                                    {
                                        return true;
                                    } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), M_agent->eventString() );
      }

    // R2
    void testTimeoutCount()
      {
          // the end of handleStart(): the first wait starts after it
          std::chrono::steady_clock::time_point wait_start;

          M_agent->setStartHandler( [this, &wait_start]() -> bool
                                    {
                                        const bool result = start( SHORT_INTERVAL_MSEC );
                                        wait_start = std::chrono::steady_clock::now();
                                        return result;
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          if ( 5 <= count )
                                          {
                                              stop();
                                          }
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) T(2,40) T(3,60) T(4,80) T(5,100) E" ),
                                M_agent->eventString() );

          // 5 timeouts take 5 times the interval or longer, from the start of the first wait
          const std::chrono::duration< double, std::milli > waited = M_agent->events()[5].time_ - wait_start;
          CPPUNIT_ASSERT( 5.0 * SHORT_INTERVAL_MSEC <= waited.count() );
      }

    // R3
    void testIntervalChange()
      {
          const int new_interval = 60;

          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC );
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          if ( count == 1 )
                                          {
                                              // used from the next wait
                                              M_client->setIntervalMSec( new_interval );
                                          }
                                          else
                                          {
                                              stop();
                                          }
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) T(2,80) E" ),
                                M_agent->eventString() );
          CPPUNIT_ASSERT( static_cast< double >( new_interval ) <= M_agent->elapsedMSec( 1, 2 ) );
      }

    // R4
    void testMessageAfterTimeout()
      {
          bool got_message = false;

          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC );
                                    } );
          M_agent->setTimeoutHandler( [this, &got_message]( const int count, const int ) -> void
                                      {
                                          if ( got_message
                                               || 3 <= count )
                                          {
                                              stop();
                                          }
                                          else if ( count == 2 )
                                          {
                                              CPPUNIT_ASSERT( send( "(see 1)" ) );
                                              // the message must come before the next timeout
                                              M_client->setIntervalMSec( rcsc::test::WAIT_LIMIT_MSEC );
                                          }
                                      } );
          M_agent->setMessageHandler( [this, &got_message]() -> void
                                      {
                                          receive();
                                          got_message = true;
                                          M_client->setIntervalMSec( SHORT_INTERVAL_MSEC );
                                      } );
          run();
          // the counts are reset by the message
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) T(2,40) M T(1,20) E" ),
                                M_agent->eventString() );
          CPPUNIT_ASSERT( messages( "(see 1)" ) == M_received );
      }

    // R5
    void testMessageBeforeWait()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( rcsc::test::WAIT_LIMIT_MSEC )
                                             || ! send( "(see 1)" ) )
                                        {
                                            return false;
                                        }
                                        waitArrival();
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receive();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );
          CPPUNIT_ASSERT( messages( "(see 1)" ) == M_received );
      }

    // R6
    void testMessageDuringWait()
      {
          const int delay_msec = 200;

          M_agent->setStartHandler( [this, delay_msec]() -> bool
                                    {
                                        if ( ! start( rcsc::test::WAIT_LIMIT_MSEC ) )
                                        {
                                            return false;
                                        }
                                        // send while the client waits. If the message is not
                                        // sent, the test fails by a timeout.
                                        M_sender = std::thread( [this, delay_msec]() -> void
                                                                {
                                                                    std::this_thread::sleep_for( std::chrono::milliseconds( delay_msec ) );
                                                                    send( "(see 1)" );
                                                                } );
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          receive();
                                          stop();
                                      } );
          run();
          M_sender.join();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );
          CPPUNIT_ASSERT( messages( "(see 1)" ) == M_received );
          CPPUNIT_ASSERT( static_cast< double >( delay_msec ) <= M_agent->elapsedMSec( 0, 1 ) );
      }

    // R7
    void testReadAllMessages()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( rcsc::test::WAIT_LIMIT_MSEC )
                                             || ! send( "(m 1)" )
                                             || ! send( "(m 2)" )
                                             || ! send( "(m 3)" ) )
                                        {
                                            return false;
                                        }
                                        waitArrival();
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          if ( ! M_received.empty() )
                                          {
                                              stop(); // not expected
                                              return;
                                          }
                                          receive();
                                          receive();
                                          receive();
                                          M_client->setIntervalMSec( SHORT_INTERVAL_MSEC );
                                      } );
          M_agent->setTimeoutHandler( [this]( const int, const int ) -> void
                                      {
                                          stop();
                                      } );
          run();
          // no handleMessage() after all the messages are read
          CPPUNIT_ASSERT_EQUAL( std::string( "S M T(1,20) E" ), M_agent->eventString() );
          const std::vector< std::string > expected = { "(m 1)", "(m 2)", "(m 3)" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // R8
    void testReadOneMessage()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        if ( ! start( rcsc::test::WAIT_LIMIT_MSEC )
                                             || ! send( "(m 1)" )
                                             || ! send( "(m 2)" )
                                             || ! send( "(m 3)" ) )
                                        {
                                            return false;
                                        }
                                        waitArrival();
                                        return true;
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          // read only one message in each call
                                          receive();
                                          if ( M_received.size() == 3 )
                                          {
                                              M_client->setIntervalMSec( SHORT_INTERVAL_MSEC );
                                          }
                                          else if ( 3 < M_received.size() )
                                          {
                                              stop(); // not expected
                                          }
                                      } );
          M_agent->setTimeoutHandler( [this]( const int, const int ) -> void
                                      {
                                          stop();
                                      } );
          run();
          // handleMessage() is called again for the unread messages without waiting
          CPPUNIT_ASSERT_EQUAL( std::string( "S M M M T(1,20) E" ), M_agent->eventString() );
          const std::vector< std::string > expected = { "(m 1)", "(m 2)", "(m 3)" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // R9
    void testEmptyDatagram()
      {
          bool first = true;
          int first_result = -1;

          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        // an empty datagram
                                        return start( rcsc::test::WAIT_LIMIT_MSEC )
                                            && M_server->writeDatagram( "", 0, M_client_address ) == 0;
                                    } );
          M_agent->setMessageHandler( [this, &first, &first_result]() -> void
                                      {
                                          if ( first )
                                          {
                                              first = false;
                                              first_result = M_client->receiveMessage();
                                              CPPUNIT_ASSERT( send( "(hello)" ) );
                                              return;
                                          }
                                          receive();
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M M E" ), M_agent->eventString() );
          CPPUNIT_ASSERT_EQUAL( 0, first_result );
          CPPUNIT_ASSERT( messages( "(hello)" ) == M_received );
      }

    // R10
    void testStopInHandler()
      {
          // stop in handleMessage(), without reading the message
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( rcsc::test::WAIT_LIMIT_MSEC )
                                            && send( "(see 1)" );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S M E" ), M_agent->eventString() );

          // stop in handleTimeout()
          M_client = std::make_shared< OnlineClient >();
          M_agent = std::make_unique< ScriptedAgent >();
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC );
                                    } );
          M_agent->setTimeoutHandler( [this]( const int, const int ) -> void
                                      {
                                          stop();
                                      } );
          run();
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) E" ), M_agent->eventString() );
      }

    // R11
    void testNotConnected()
      {
          CPPUNIT_ASSERT_EQUAL( 0, M_client->sendMessage( "(init test)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );
      }

    // R12
    void testOfflineLog()
      {
          TempDir dir;
          CPPUNIT_ASSERT( ! dir.path().empty() );
          const std::string path = dir.path() + "/offline.log";

          CPPUNIT_ASSERT( start( SHORT_INTERVAL_MSEC ) );
          CPPUNIT_ASSERT( M_client->openOfflineLog( path ) );

          CPPUNIT_ASSERT( send( "(see 1)" ) );
          CPPUNIT_ASSERT( send( "(see 2)" ) );
          receive();
          receive();
          M_client->printOfflineThink();
          M_client.reset(); // close the file

          const std::vector< std::string > expected = { "(see 1)", "(see 2)" };
          CPPUNIT_ASSERT( expected == M_received );

          std::ifstream fin( path );
          CPPUNIT_ASSERT( fin.is_open() );
          std::ostringstream content;
          content << fin.rdbuf();
          CPPUNIT_ASSERT_EQUAL( std::string( "(see 1)\n(see 2)\n(think)\n" ), content.str() );
      }

    // R13
    void testIdleCpuTime()
      {
          const int interval_msec = 10;
          const std::chrono::milliseconds duration( 1000 );

          std::chrono::steady_clock::time_point begin;
          double cpu_begin = 0.0;

          M_agent->setStartHandler( [this, &begin, &cpu_begin]() -> bool
                                    {
                                        begin = std::chrono::steady_clock::now();
                                        cpu_begin = rcsc::test::process_cpu_seconds();
                                        return start( interval_msec );
                                    } );
          M_agent->setTimeoutHandler( [this, duration, &begin]( const int, const int ) -> void
                                      {
                                          if ( duration <= std::chrono::steady_clock::now() - begin )
                                          {
                                              stop();
                                          }
                                      } );
          run();

          const std::chrono::duration< double > wall = std::chrono::steady_clock::now() - begin;
          const double cpu = rcsc::test::process_cpu_seconds() - cpu_begin;

          // only the timeouts
          const std::vector< ScriptedAgent::Event > & events = M_agent->events();
          CPPUNIT_ASSERT( 3 <= events.size() );
          CPPUNIT_ASSERT( events.front().type_ == ScriptedAgent::START );
          CPPUNIT_ASSERT( events.back().type_ == ScriptedAgent::EXIT );
          for ( std::size_t i = 1; i + 1 < events.size(); ++i )
          {
              CPPUNIT_ASSERT( events[i].type_ == ScriptedAgent::TIMEOUT );
          }

          // the wait does not spin
          std::ostringstream msg;
          msg << "CPU time " << cpu << " s in " << wall.count() << " s";
          CPPUNIT_ASSERT_MESSAGE( msg.str(), cpu * 2.0 < wall.count() );
      }

    // R14
    void testMessageSentInHandler()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( rcsc::test::WAIT_LIMIT_MSEC )
                                            && send( "(m 1)" );
                                    } );
          M_agent->setMessageHandler( [this]() -> void
                                      {
                                          if ( ! M_received.empty() )
                                          {
                                              stop(); // not expected
                                              return;
                                          }
                                          receive();
                                          // another message arrives while the agent handles the first one
                                          CPPUNIT_ASSERT( send( "(m 2)" ) );
                                          receive();
                                          M_client->setIntervalMSec( SHORT_INTERVAL_MSEC );
                                      } );
          M_agent->setTimeoutHandler( [this]( const int, const int ) -> void
                                      {
                                          stop();
                                      } );
          run();
          // no handleMessage() for the message read in the handler
          CPPUNIT_ASSERT_EQUAL( std::string( "S M T(1,20) E" ), M_agent->eventString() );
          const std::vector< std::string > expected = { "(m 1)", "(m 2)" };
          CPPUNIT_ASSERT( expected == M_received );
      }

    // R15
    void testMessageReadInTimeout()
      {
          M_agent->setStartHandler( [this]() -> bool
                                    {
                                        return start( SHORT_INTERVAL_MSEC );
                                    } );
          M_agent->setTimeoutHandler( [this]( const int count, const int ) -> void
                                      {
                                          if ( count == 1 )
                                          {
                                              // a message arrives after the timeout, and is read at once
                                              CPPUNIT_ASSERT( send( "(m 1)" ) );
                                              receive();
                                          }
                                          else
                                          {
                                              stop();
                                          }
                                      } );
          run();
          // no handleMessage() for the message read in the handler
          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) T(2,40) E" ), M_agent->eventString() );
          CPPUNIT_ASSERT( messages( "(m 1)" ) == M_received );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientRunTest );

/*-------------------------------------------------------------------*/
/*!
  \class OnlineClientUDPTest
  \brief the UDP socket of the client, and the compressed messages (B4, B5, B7),
  and the failures of UDPSocket (4.2)
*/
class OnlineClientUDPTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( OnlineClientUDPTest );
    CPPUNIT_TEST( testDescriptorFlags );
    CPPUNIT_TEST( testIPv6Address );
    CPPUNIT_TEST( testSocketFailures );
    CPPUNIT_TEST( testCompression );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< UDPSocket > M_server;
    std::unique_ptr< OnlineClient > M_client;

public:

    void setUp() override
      {
          M_server = std::make_unique< UDPSocket >( 0 );
          M_client = std::make_unique< OnlineClient >();
          CPPUNIT_ASSERT( M_server->fd() != -1 );
      }

    void tearDown() override
      {
          M_client.reset();
          M_server.reset();
      }

    // make a socket that must fail, and check the socket, the descriptors, and the output
    void checkFailure( const std::string & name,
                       const std::function< std::unique_ptr< UDPSocket >() > & create )
      {
          const std::set< int > before = open_descriptors();

          std::ostringstream err;
          std::streambuf * const cerr_buf = std::cerr.rdbuf( err.rdbuf() );
          const std::unique_ptr< UDPSocket > sock = create();
          const bool cerr_good = std::cerr.good();
          std::cerr.rdbuf( cerr_buf ); // this also clears the error state

          CPPUNIT_ASSERT_MESSAGE( name, ! sock->isOpen() );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( name, -1, sock->fd() );
          CPPUNIT_ASSERT_MESSAGE( name, before == open_descriptors() );

          const std::string output = err.str();
          CPPUNIT_ASSERT_MESSAGE( name + ": std::cerr", cerr_good );
          CPPUNIT_ASSERT_MESSAGE( name + ": " + output, output.find( "(UDPSocket) ***ERROR*** " ) == 0 );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( name + ": " + output, output.size() - 1, output.find( '\n' ) );
      }

    // B4, and the result of receiveMessage() when nothing has arrived.
    // The client must not wait in the system calls: a blocking socket would
    // stop the agent in receiveMessage(). It is called after the flags are
    // checked, so that a blocking socket fails this test, instead of stopping
    // the program. (The other tests call it after a message is sent to the
    // client, or before the client is connected.)
    void testDescriptorFlags()
      {
          const std::set< int > before = open_descriptors();
          CPPUNIT_ASSERT( M_client->connectTo( "127.0.0.1", local_port( *M_server ) ) );
          const std::set< int > after = open_descriptors();

          int count = 0;
          for ( const int fd : after )
          {
              if ( before.count( fd ) != 0 )
              {
                  continue;
              }

              ++count;
              const int fd_flags = ::fcntl( fd, F_GETFD );
              CPPUNIT_ASSERT_MESSAGE( "no close-on-exec: the descriptor " + std::to_string( fd ),
                                      fd_flags != -1
                                      && ( fd_flags & FD_CLOEXEC ) != 0 );
              const int status_flags = ::fcntl( fd, F_GETFL );
              CPPUNIT_ASSERT_MESSAGE( "blocking: the descriptor " + std::to_string( fd ),
                                      status_flags != -1
                                      && ( status_flags & O_NONBLOCK ) != 0 );
          }

          // the socket at least
          CPPUNIT_ASSERT( 1 <= count );

          // nothing to read: 0, not -1
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );
      }

    // B5
    void testIPv6Address()
      {
          CPPUNIT_ASSERT( ! M_client->connectTo( "::1", local_port( *M_server ) ) );
      }

    // The constructors of UDPSocket fail: the socket is closed, no descriptor
    // is left open, and the reason is printed as one line.
    void testSocketFailures()
      {
          const int port = local_port( *M_server );

          checkFailure( "no host name (null)",
                        [port]() { return std::make_unique< UDPSocket >( nullptr, port ); } );
          checkFailure( "no host name (empty)",
                        [port]() { return std::make_unique< UDPSocket >( "", port ); } );
          checkFailure( "an IPv6 address",
                        [port]() { return std::make_unique< UDPSocket >( "::1", port ); } );
          checkFailure( "a port that is already used",
                        [port]() { return std::make_unique< UDPSocket >( port ); } );
      }

    // B7
    void testCompression()
      {
#ifdef HAVE_LIBZ
          CPPUNIT_ASSERT( M_client->connectTo( "127.0.0.1", local_port( *M_server ) ) );
          M_client->setCompressionLevel( 1 );

          // a command compressed by the client
          CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(turn 10)" ) );

          std::string data;
          HostAddress client_address;
          CPPUNIT_ASSERT( server_receive_raw( *M_server, &data, &client_address ) );

          rcsc::GZDecompressor decompressor;
          std::string command;
          decompressor.decompress( data.data(), static_cast< int >( data.size() ), command );
          // compress() compresses the null character too
          CPPUNIT_ASSERT( std::string( "(turn 10)", 10 ) == command );

          // a message compressed by the server. The message is chosen so that
          // the data cut at its first null character does not decompress back
          // to the message: a receive path that drops the data from the first
          // null character on changes message(). (A repeated character gives
          // a back-reference, whose code makes a null byte in the middle.)
          rcsc::GZCompressor compressor( 1 );
          std::string message;
          std::string compressed;
          for ( int n = 1; n < 64; ++n )
          {
              message = "(hear 0 referee " + std::string( n, 'a' ) + ")";
              compressor.compress( message.c_str(), static_cast< int >( message.size() ) + 1, compressed );
              const std::string::size_type pos = compressed.find( '\0' );
              if ( pos != std::string::npos
                   && pos + 1 < compressed.size() )
              {
                  rcsc::GZDecompressor cut_decompressor;
                  std::string cut;
                  cut_decompressor.decompress( compressed.data(), static_cast< int >( pos ), cut );
                  if ( std::string( cut.c_str() ) != message )
                  {
                      break;
                  }
              }
              compressed.clear();
          }
          CPPUNIT_ASSERT_MESSAGE( "no compressed data with a null character in the middle",
                                  ! compressed.empty() );

          CPPUNIT_ASSERT_EQUAL( static_cast< int >( compressed.size() ),
                                M_server->writeDatagram( compressed.data(), compressed.size(),
                                                         client_address ) );
          int received = 0;
          for ( int i = 0; i < 1000; ++i )
          {
              received = M_client->receiveMessage();
              if ( 0 < received )
              {
                  break;
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
          }
          // the whole datagram is received
          CPPUNIT_ASSERT_EQUAL( static_cast< int >( compressed.size() ), received );
          CPPUNIT_ASSERT_EQUAL( message, std::string( M_client->message() ) );
#else
          std::cout << " (skipped: no zlib) ";
#endif
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientUDPTest );

/*-------------------------------------------------------------------*/
/*!
  \class PollWaitTest
  \brief the wait by poll() (P1-P3), and the loop of run() with a socket that is
  not connected or is changed in a handler, which select() did not support
*/
class PollWaitTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( PollWaitTest );
    CPPUNIT_TEST( testInvalidDescriptor );
    CPPUNIT_TEST( testLargeDescriptor );
    CPPUNIT_TEST( testPassedDeadline );
    CPPUNIT_TEST( testRunWithoutConnection );
    CPPUNIT_TEST( testReconnectInHandler );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the smallest number of the descriptor that select() cannot use
    static constexpr int LARGE_DESCRIPTOR = FD_SETSIZE;

    /*!
      \brief raise the limit of the descriptors, and restore it by the destructor
    */
    class DescriptorLimit {
    private:
        struct rlimit M_saved;
        bool M_raised;

        // nocopyable
        DescriptorLimit( const DescriptorLimit & ) = delete;
        DescriptorLimit & operator=( const DescriptorLimit & ) = delete;

    public:
        /*!
          \param count the number of the descriptors to be available
        */
        explicit
        DescriptorLimit( const rlim_t count )
            : M_raised( false )
          {
              if ( ::getrlimit( RLIMIT_NOFILE, &M_saved ) != 0 )
              {
                  return;
              }

              struct rlimit limit = M_saved;
              if ( limit.rlim_cur < count )
              {
                  limit.rlim_cur = count;
              }
              M_raised = ( ::setrlimit( RLIMIT_NOFILE, &limit ) == 0 );
          }

        ~DescriptorLimit()
          {
              if ( M_raised )
              {
                  ::setrlimit( RLIMIT_NOFILE, &M_saved );
              }
          }

        bool raised() const
          {
              return M_raised;
          }
    };

    /*!
      \brief get the deadline, WAIT_LIMIT_MSEC from now
    */
    static
    std::chrono::steady_clock::time_point deadline()
      {
          return std::chrono::steady_clock::now()
              + std::chrono::milliseconds( rcsc::test::WAIT_LIMIT_MSEC );
      }

    /*!
      \brief get a deadline that has already passed
    */
    static
    std::chrono::steady_clock::time_point passed_deadline()
      {
          return std::chrono::steady_clock::now() - std::chrono::milliseconds( 1 );
      }

    /*!
      \brief send a datagram to a socket bound to a port on 127.0.0.1
    */
    static
    bool send_to( const UDPSocket & sock,
                  const char * msg )
      {
          UDPSocket sender( "127.0.0.1", local_port( sock ) );
          return server_send( sender, msg, sender.peerAddress() );
      }

public:

    // P1. poll() ignores a negative descriptor, and would return 0 (timeout)
    void testInvalidDescriptor()
      {
          const std::chrono::steady_clock::time_point limit = deadline();

          errno = 0;
          CPPUNIT_ASSERT_EQUAL( -1, rcsc::detail::poll_descriptor( -1, POLLIN, limit ) );
          CPPUNIT_ASSERT_EQUAL( EBADF, errno );
          CPPUNIT_ASSERT_EQUAL( -1, rcsc::detail::wait_readable( -1, limit ) );

          // a closed descriptor
          int closed_fd = -1;
          {
              UDPSocket sock( 0 );
              closed_fd = sock.fd();
              CPPUNIT_ASSERT( closed_fd != -1 );
          }
          errno = 0;
          CPPUNIT_ASSERT_EQUAL( -1, rcsc::detail::poll_descriptor( closed_fd, POLLIN, limit ) );
          CPPUNIT_ASSERT_EQUAL( EBADF, errno );

          // without waiting for the deadline
          CPPUNIT_ASSERT( std::chrono::steady_clock::now() < limit );
      }

    // P2
    void testLargeDescriptor()
      {
          DescriptorLimit limit( LARGE_DESCRIPTOR + 16 );
          if ( ! limit.raised() )
          {
              std::cout << " (skipped: the limit of the descriptors) ";
              return;
          }

          UDPSocket sock( 0 );
          CPPUNIT_ASSERT( sock.fd() != -1 );
          const int fd = ::fcntl( sock.fd(), F_DUPFD_CLOEXEC, LARGE_DESCRIPTOR );
          CPPUNIT_ASSERT( LARGE_DESCRIPTOR <= fd );

          const int before = rcsc::detail::wait_readable( fd, passed_deadline() );
          const bool sent = send_to( sock, "(hello)" );
          const int after = rcsc::detail::wait_readable( fd, deadline() );
          ::close( fd );

          CPPUNIT_ASSERT_EQUAL( 0, before );
          CPPUNIT_ASSERT( sent );
          CPPUNIT_ASSERT_EQUAL( 1, after );
      }

    // P3
    void testPassedDeadline()
      {
          UDPSocket sock( 0 );
          CPPUNIT_ASSERT( sock.fd() != -1 );

          // nothing has arrived: a timeout, without waiting
          CPPUNIT_ASSERT_EQUAL( 0, rcsc::detail::wait_readable( sock.fd(), passed_deadline() ) );

          // the descriptor is checked even after the deadline
          CPPUNIT_ASSERT( send_to( sock, "(hello)" ) );
          CPPUNIT_ASSERT_EQUAL( 1, rcsc::detail::wait_readable( sock.fd(), deadline() ) );
          CPPUNIT_ASSERT_EQUAL( 1, rcsc::detail::wait_readable( sock.fd(), passed_deadline() ) );
      }

    // the agent calls setServerAlive( true ) by itself: the loop ends at once
    void testRunWithoutConnection()
      {
          // without connectTo()
          {
              const std::shared_ptr< OnlineClient > client = std::make_shared< OnlineClient >();
              ScriptedAgent agent;
              agent.setStartHandler( [&client]() -> bool
                                     {
                                         client->setServerAlive( true );
                                         return true;
                                     } );
              agent.setClient( client );
              client->run( &agent );
              CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), agent.eventString() );
          }

          // after connectTo() fails
          {
              const std::shared_ptr< OnlineClient > client = std::make_shared< OnlineClient >();
              ScriptedAgent agent;
              agent.setStartHandler( [&client]() -> bool
                                     {
                                         CPPUNIT_ASSERT( ! client->connectTo( "::1", 6000 ) );
                                         client->setServerAlive( true );
                                         return true;
                                     } );
              agent.setClient( client );
              client->run( &agent );
              CPPUNIT_ASSERT_EQUAL( std::string( "S E" ), agent.eventString() );
          }
      }

    // a handler connects the client to another server: the loop waits for it
    void testReconnectInHandler()
      {
          UDPSocket first( 0 );
          UDPSocket second( 0 );
          CPPUNIT_ASSERT( first.fd() != -1 );
          CPPUNIT_ASSERT( second.fd() != -1 );

          const std::shared_ptr< OnlineClient > client = std::make_shared< OnlineClient >();
          std::string received;

          ScriptedAgent agent;
          agent.setStartHandler( [&client, &first]() -> bool
                                 {
                                     client->setIntervalMSec( 20 );
                                     return client->connectTo( "127.0.0.1", local_port( first ) );
                                 } );
          agent.setTimeoutHandler( [&client, &second]( const int count, const int ) -> void
                                   {
                                       if ( 2 <= count )
                                       {
                                           // the message has not come
                                           client->setServerAlive( false );
                                           return;
                                       }

                                       std::string msg;
                                       HostAddress from;
                                       CPPUNIT_ASSERT( client->connectTo( "127.0.0.1", local_port( second ) ) );
                                       CPPUNIT_ASSERT( 0 < client->sendMessage( "(init test)" ) );
                                       CPPUNIT_ASSERT( server_receive( second, &msg, &from ) );
                                       CPPUNIT_ASSERT( server_send( second, "(init l ok)", from ) );
                                       // the message must come before the next timeout
                                       client->setIntervalMSec( rcsc::test::WAIT_LIMIT_MSEC );
                                   } );
          agent.setMessageHandler( [&client, &received]() -> void
                                   {
                                       received = client_receive( *client );
                                       client->setServerAlive( false );
                                   } );
          agent.setClient( client );
          client->run( &agent );

          CPPUNIT_ASSERT_EQUAL( std::string( "S T(1,20) M E" ), agent.eventString() );
          CPPUNIT_ASSERT_EQUAL( std::string( "(init l ok)" ), received );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( PollWaitTest );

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
