// -*-c++-*-

/*!
  \file test_online_client.cpp
  \brief the unit test of the destination of rcsc::OnlineClient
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

// rcssserver receives the init command at the initial port, and replies from
// the port dedicated to the client. The client sends its later commands to the
// dedicated port. A datagram from the initial port (e.g. the error to a command
// sent there by mistake) must not switch the destination back to the initial
// port, where the server rejects every command.
// (docs/plan/2026-12-21-00_maintenance.md 4.1, S2)
//
// Two UDP sockets on 127.0.0.1 act as the initial port and the dedicated port.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>

#include <cppunit/extensions/HelperMacros.h>

#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

using rcsc::HostAddress;
using rcsc::OnlineClient;
using rcsc::UDPSocket;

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

}

/*-------------------------------------------------------------------*/
/*!
  \class OnlineClientTest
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

          // an error from the initial port, e.g. to a command sent there by mistake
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

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/extensions/TestFactoryRegistry.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>

int
main( int, char ** )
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
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry().makeTest() );
    runner.run( controller );

    // output results in a compiler compatible format
    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful() ? 0 : 1;
}
