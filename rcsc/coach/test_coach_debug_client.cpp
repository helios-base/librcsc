// -*-c++-*-

/*!
  \file test_coach_debug_client.cpp
  \brief the unit test of the shapes written by rcsc::CoachDebugClient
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

// A UDP socket on 127.0.0.1 acts as the debug server.
// The debug client of the players is tested by rcsc/player/test_debug_client.cpp.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "coach_debug_client.h"
#include "coach_world_model.h"

#include <rcsc/geom/rect_2d.h>
#include <rcsc/geom/vector_2d.h>
#include <rcsc/net/host_address.h>
#include <rcsc/net/udp_socket.h>

#include <cppunit/extensions/HelperMacros.h>

#include <string>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

using rcsc::CoachDebugClient;
using rcsc::CoachWorldModel;
using rcsc::HostAddress;
using rcsc::Rect2D;
using rcsc::UDPSocket;
using rcsc::Vector2D;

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
  \brief receive a datagram, which must have the NUL character at the end
  \return the text without the NUL character. empty if nothing arrives in a second.
*/
std::string
receive( UDPSocket & server )
{
    fd_set fds;
    FD_ZERO( &fds );
    FD_SET( server.fd(), &fds );
    struct timeval tv;
    tv.tv_sec = 1;
    tv.tv_usec = 0;
    if ( ::select( server.fd() + 1, &fds, nullptr, nullptr, &tv ) <= 0 )
    {
        return std::string();
    }

    std::vector< char > buf( 65536 );
    HostAddress from;
    const int n = server.readDatagram( buf.data(), buf.size(), &from );
    CPPUNIT_ASSERT( 0 < n );
    CPPUNIT_ASSERT_EQUAL( '\0', buf[n - 1] );
    return std::string( buf.data(), n - 1 );
}

}

/*-------------------------------------------------------------------*/
/*!
  \class CoachDebugClientTest
*/
class CoachDebugClientTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CoachDebugClientTest );
    CPPUNIT_TEST( testShapes );
    CPPUNIT_TEST_SUITE_END();

public:

    void testShapes()
      {
          UDPSocket server( 0 );
          CPPUNIT_ASSERT( server.fd() != -1 );

          CoachWorldModel world;
          world.init( "team", rcsc::LEFT, 18 );

          CoachDebugClient client;
          CPPUNIT_ASSERT( client.connect( "127.0.0.1", local_port( server ) ) );

          const Vector2D a( 1.0, 2.0 );
          const Vector2D b( 3.0, 4.0 );
          const Vector2D c( 5.0, 7.0 );
          const Rect2D rect = Rect2D::from_corners( 1.0, 2.0, 3.0, 5.0 );

          // the color is written only if it is specified
          client.addLine( a, b, "red" );
          client.addLine( a, b );
          client.addTriangle( a, b, c, "green" );
          client.addTriangle( a, b, c );
          client.addRectangle( rect, "blue" );
          client.addRectangle( rect );
          client.addCircle( a, 3.0, "#ff0000" );
          client.addCircle( a, 3.0 );
          client.writeAll( world );

          const std::string message = receive( server );
          CPPUNIT_ASSERT( message.starts_with( "((debug (format-version 5)) (time " ) );
          CPPUNIT_ASSERT( message.find( " (s l c)" ) != std::string::npos );

          const std::string::size_type shapes = message.find( " (line " );
          CPPUNIT_ASSERT( shapes != std::string::npos );
          CPPUNIT_ASSERT_EQUAL( std::string( " (line 1 2 3 4 \"red\") (line 1 2 3 4)"
                                             " (tri 1 2 3 4 5 7 \"green\") (tri 1 2 3 4 5 7)"
                                             " (rect 1 2 3 5 \"blue\") (rect 1 2 3 5)"
                                             " (circle 1 2 3 \"#ff0000\") (circle 1 2 3))" ),
                                message.substr( shapes ) );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachDebugClientTest );

/*-------------------------------------------------------------------*/

#include <cppunit/BriefTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
#include <cppunit/extensions/TestFactoryRegistry.h>
#include <cppunit/TestResult.h>
#include <cppunit/TestResultCollector.h>
#include <cppunit/TestRunner.h>

#include <iostream>

int
main()
{
    CPPUNIT_NS::TestResult controller;

    CPPUNIT_NS::TestResultCollector result;
    controller.addListener( &result );

    CPPUNIT_NS::BriefTestProgressListener progress;
    controller.addListener( &progress );

    CPPUNIT_NS::TestRunner runner;
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry().makeTest() );
    runner.run( controller );

    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful() ? 0 : 1;
}
