// -*-c++-*-

/*!
  \file test_online_client.cpp
  \brief the unit test of rcsc::OnlineClient: the destination of the messages,
  the loop of run(), and the implementations of the UDP connection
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
// docs/plan/2026-12-30-00_net-asio.md 2.7, S7)
//
// Two UDP sockets on 127.0.0.1 act as the initial port and the dedicated port.
//
// OnlineClientRunTest: the loop of OnlineClient::run() (R1-R15 of
// docs/plan/2026-12-30-00_net-asio.md 6.1).
// A ScriptedAgent records the calls of its event handlers, and the fake server
// is driven in the handlers (and by a thread only in R6). The order of the
// events is checked. The time is checked only by its lower bound (e.g. N
// timeouts take N times the interval or longer), so that a slow machine does
// not fail the tests. (docs/plan/2026-12-30-00_net-asio.md 4.1, S20)
//
// The implementations of the UDP connection: main() runs these tests and
// OnlineClientBackendTest (B4-B7) for each implementation, selected by the
// environment variable RCSC_NET_BACKEND (legacy, then asio). Each fixture
// checks that the expected implementation is made. ClientTransportSelectionTest
// (B1-B3) checks the selection by the variable, and runs once.
// (docs/plan/2026-12-30-00_net-asio.md 4.3, S8, S20)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include "detail/client_transport.h"
#include "detail/test_support.h"

#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>
#ifdef HAVE_LIBZ
#include <rcsc/gz/gzcompressor.h>
#endif

#include <cppunit/extensions/HelperMacros.h>

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

using rcsc::HostAddress;
using rcsc::OnlineClient;
using rcsc::UDPSocket;
using rcsc::test::ScriptedAgent;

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
  \brief get the open descriptors of this process (B4).
  The descriptors below 1024 are checked: the tests open only a few.
*/
std::set< int >
open_descriptors()
{
    std::set< int > fds;
    for ( int fd = 0; fd < 1024; ++fd )
    {
        if ( ::fcntl( fd, F_GETFD ) != -1 )
        {
            fds.insert( fd );
        }
    }
    return fds;
}

/*!
  \class BackendVariable
  \brief keeps the value of RCSC_NET_BACKEND, and restores it by the destructor
*/
class BackendVariable {
private:
    bool M_set;
    std::string M_value;

    // nocopyable
    BackendVariable( const BackendVariable & ) = delete;
    BackendVariable & operator=( const BackendVariable & ) = delete;

public:
    BackendVariable()
        : M_set( false )
      {
          const char * value = std::getenv( "RCSC_NET_BACKEND" );
          if ( value )
          {
              M_set = true;
              M_value = value;
          }
      }

    ~BackendVariable()
      {
          if ( M_set )
          {
              ::setenv( "RCSC_NET_BACKEND", M_value.c_str(), 1 );
          }
          else
          {
              ::unsetenv( "RCSC_NET_BACKEND" );
          }
      }

    void set( const char * value )
      {
          ::setenv( "RCSC_NET_BACKEND", value, 1 );
      }

    void unset()
      {
          ::unsetenv( "RCSC_NET_BACKEND" );
      }
};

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
          CPPUNIT_ASSERT_EQUAL( rcsc::test::expected_udp_transport_name(),
                                rcsc::test::created_udp_transport_name() );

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

          // nothing to read yet: 0, not -1
          CPPUNIT_ASSERT_EQUAL( 0, M_client->receiveMessage() );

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
          CPPUNIT_ASSERT_EQUAL( rcsc::test::expected_udp_transport_name(),
                                rcsc::test::created_udp_transport_name() );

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
          M_agent->setTimeoutHandler( [this, new_interval]( const int count, const int ) -> void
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

          M_agent->setStartHandler( [this, interval_msec, &begin, &cpu_begin]() -> bool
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
  \class OnlineClientBackendTest
  \brief the cases of each implementation of the UDP connection, including the
  known differences between them (B4-B7 of docs/plan/2026-12-30-00_net-asio.md 6.1)
*/
class OnlineClientBackendTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( OnlineClientBackendTest );
    CPPUNIT_TEST( testCloseOnExec );
    CPPUNIT_TEST( testIPv6Address );
    CPPUNIT_TEST( testPortOutOfRange );
    CPPUNIT_TEST( testCompression );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< UDPSocket > M_server;
    std::unique_ptr< OnlineClient > M_client;

    static
    bool is_legacy()
      {
          return rcsc::test::expected_udp_transport_name() == "legacy-udp";
      }

public:

    void setUp() override
      {
          CPPUNIT_ASSERT_EQUAL( rcsc::test::expected_udp_transport_name(),
                                rcsc::test::created_udp_transport_name() );

          M_server = std::make_unique< UDPSocket >( 0 );
          M_client = std::make_unique< OnlineClient >();
          CPPUNIT_ASSERT( M_server->fd() != -1 );
      }

    void tearDown() override
      {
          M_client.reset();
          M_server.reset();
      }

    // B4
    void testCloseOnExec()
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
              const int flags = ::fcntl( fd, F_GETFD );
              CPPUNIT_ASSERT_MESSAGE( "no close-on-exec: the descriptor " + std::to_string( fd ),
                                      flags != -1
                                      && ( flags & FD_CLOEXEC ) != 0 );
          }

          // the socket at least
          CPPUNIT_ASSERT( 1 <= count );
      }

    // B5
    void testIPv6Address()
      {
          CPPUNIT_ASSERT( ! M_client->connectTo( "::1", local_port( *M_server ) ) );
      }

    // B6
    void testPortOutOfRange()
      {
          const int port = local_port( *M_server ) + 65536;
          if ( is_legacy() )
          {
              // truncated to 16 bits: the datagram reaches the server
              CPPUNIT_ASSERT( M_client->connectTo( "127.0.0.1", port ) );
              CPPUNIT_ASSERT( 0 < M_client->sendMessage( "(init test)" ) );

              std::string msg;
              HostAddress from;
              CPPUNIT_ASSERT( server_receive( *M_server, &msg, &from ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "(init test)" ), msg );
          }
          else
          {
              CPPUNIT_ASSERT( ! M_client->connectTo( "127.0.0.1", port ) );
              CPPUNIT_ASSERT( ! M_client->connectTo( "127.0.0.1", -1 ) );
          }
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

CPPUNIT_TEST_SUITE_REGISTRATION( OnlineClientBackendTest );

/*-------------------------------------------------------------------*/
/*!
  \class ClientTransportSelectionTest
  \brief the selection of the implementation of the UDP connection by
  RCSC_NET_BACKEND (B1-B3 of docs/plan/2026-12-30-00_net-asio.md 6.1).
  Registered in the registry "selection", which main() runs once.
*/
class ClientTransportSelectionTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( ClientTransportSelectionTest );
    CPPUNIT_TEST( testUnknownValue );
    CPPUNIT_TEST( testDefault );
    CPPUNIT_TEST( testCaseInsensitive );
    CPPUNIT_TEST_SUITE_END();

private:

    //! the implementation used when RCSC_NET_BACKEND is not set or empty.
    //! (DEFAULT_UDP_BACKEND in client_transport.cpp, changed in Phase 6 of
    //! docs/plan/2026-12-30-00_net-asio.md)
    static constexpr const char * DEFAULT_TRANSPORT_NAME = "legacy-udp";

public:

    // B1
    void testUnknownValue()
      {
          BackendVariable variable;
          UDPSocket server( 0 );
          CPPUNIT_ASSERT( server.fd() != -1 );

          variable.set( "select" );
          CPPUNIT_ASSERT( ! rcsc::ClientTransport::create( "udp" ) );

          OnlineClient client;
          CPPUNIT_ASSERT( ! client.connectTo( "127.0.0.1", local_port( server ) ) );
          CPPUNIT_ASSERT( ! client.isServerAlive() );
          CPPUNIT_ASSERT_EQUAL( 0, client.sendMessage( "(init test)" ) );
      }

    // B2
    void testDefault()
      {
          BackendVariable variable;

          variable.unset();
          CPPUNIT_ASSERT_EQUAL( std::string( DEFAULT_TRANSPORT_NAME ),
                                rcsc::test::created_udp_transport_name() );

          variable.set( "" );
          CPPUNIT_ASSERT_EQUAL( std::string( DEFAULT_TRANSPORT_NAME ),
                                rcsc::test::created_udp_transport_name() );
      }

    // B3
    void testCaseInsensitive()
      {
          BackendVariable variable;

          const char * const legacy_values[] = { "legacy", "LEGACY", "Legacy" };
          for ( const char * value : legacy_values )
          {
              variable.set( value );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( value,
                                            std::string( "legacy-udp" ),
                                            rcsc::test::created_udp_transport_name() );
          }

          const char * const asio_values[] = { "asio", "ASIO", "Asio" };
          for ( const char * value : asio_values )
          {
              variable.set( value );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( value,
                                            std::string( "asio-udp" ),
                                            rcsc::test::created_udp_transport_name() );
          }
      }
};

CPPUNIT_TEST_SUITE_NAMED_REGISTRATION( ClientTransportSelectionTest, "selection" );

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

    // the selection by RCSC_NET_BACKEND (B1-B3): once
    if ( ! run_registry( "selection" ) )
    {
        result = false;
    }

    // the other tests: for each implementation of the UDP connection
    if ( ! rcsc::test::run_for_each_udp_backend( []() -> bool
                                                 {
                                                     return run_registry( "All Tests" );
                                                 } ) )
    {
        result = false;
    }

    return result ? 0 : 1;
}
