// -*-c++-*-

/*!
  \file test_debug_client.cpp
  \brief the unit test of the shapes and the heatmaps written by rcsc::DebugClient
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

// Each heatmap is another message after the main message.
// (docs/plan/2026-12-26-00_heatmap.md 4.2, S9, S10, S13)
//
// A UDP socket on 127.0.0.1 acts as the debug server.
// The text of the heatmap itself is tested by rcsc/common/test_heatmap.cpp.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "debug_client.h"
#include "action_effector.h"
#include "body_sensor.h"
#include "localization_default.h"
#include "player_agent.h"
#include "world_model.h"

#include <rcsc/game_mode.h>
#include <rcsc/game_time.h>
#include <rcsc/net/host_address.h>
#include <rcsc/net/udp_socket.h>

#include <cppunit/extensions/HelperMacros.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

using rcsc::DebugClient;
using rcsc::GameMode;
using rcsc::GameTime;
using rcsc::Heatmap;
using rcsc::HostAddress;
using rcsc::Rect2D;
using rcsc::UDPSocket;
using rcsc::Vector2D;
using rcsc::WorldModel;

namespace {

const std::size_t MAX_DATAGRAM_SIZE = 65507; // the largest size of UDP on IPv4

const std::string HEADER = "(debug-heatmap 1234,0 (l 7) ";
const std::string FOOTER = ")";

/*!
  \brief an agent that does nothing, which is needed to create rcsc::ActionEffector
*/
class TestAgent
    : public rcsc::PlayerAgent {
protected:
    void actionImpl() override
      { }
};

/*!
  \brief a temporary directory, removed by the destructor
*/
class TempDir {
private:
    std::filesystem::path M_path;
public:
    TempDir()
        : M_path( std::filesystem::temp_directory_path()
                  / ( "rcsc_test_debug_client_" + std::to_string( ::getpid() ) ) )
      {
          std::filesystem::create_directory( M_path );
      }

    ~TempDir()
      {
          std::error_code ec;
          std::filesystem::remove_all( M_path, ec );
      }

    std::string path() const
      {
          return M_path.string();
      }
};

/*!
  \brief keep the text written to std::cerr while this object is alive
*/
class CerrCapture {
private:
    std::ostringstream M_buf;
    std::streambuf * M_old;
public:
    CerrCapture()
        : M_buf(),
          M_old( std::cerr.rdbuf( M_buf.rdbuf() ) )
      { }

    ~CerrCapture()
      {
          std::cerr.rdbuf( M_old );
      }

    std::string str() const
      {
          return M_buf.str();
      }
};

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
  \brief create a heatmap that has the value at the first cell
*/
Heatmap
create_heatmap( const std::string & name,
                const double value )
{
    Heatmap heatmap( name, Rect2D::from_corners( -10.0, -5.0, 10.0, 5.0 ), 1.0, 1.0 );
    CPPUNIT_ASSERT( heatmap.setValue( 0, 0, value ) );
    CPPUNIT_ASSERT( heatmap.setValue( 1, 0, 100.0 ) );
    return heatmap;
}

/*!
  \brief create a heatmap whose message has the size including the NUL character at the end
*/
Heatmap
create_heatmap_of_size( const std::size_t message_size )
{
    std::mt19937 engine( 1 );
    std::vector< double > values( 50000 );
    for ( double & v : values )
    {
        v = engine() % 255; // not compressed
    }
    values[0] = 0.0;
    values[1] = 254.0;

    // The size is adjusted by the number of the cells, and then by the length of the name.
    for ( int cols = 50000; 40000 < cols; --cols )
    {
        std::string name = "x";
        for ( int i = 0; i < 2; ++i )
        {
            Heatmap heatmap = Heatmap::from_first_cell( name, Vector2D( 0.0, 0.0 ), 1.0, 1.0, cols, 1 );
            for ( int col = 0; col < cols; ++col )
            {
                heatmap.setValue( col, 0, values[col] );
            }

            const std::size_t size
                = HEADER.length() + heatmap.encode( Heatmap::Precision::bits8() ).length() + FOOTER.length() + 1;
            if ( size == message_size )
            {
                return heatmap;
            }
            if ( message_size < size
                 || Heatmap::MAX_NAME_LENGTH <= static_cast< int >( message_size - size ) )
            {
                break;
            }
            name.append( message_size - size, 'x' );
        }
    }

    CPPUNIT_FAIL( "no heatmap has a message of the size" );
    return Heatmap();
}

}

/*-------------------------------------------------------------------*/
/*!
  \class DebugClientTest
*/
class DebugClientTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( DebugClientTest );
    CPPUNIT_TEST( testShapes );
    CPPUNIT_TEST( testNoHeatmap );
    CPPUNIT_TEST( testMessages );
    CPPUNIT_TEST( testHeaderRange );
    CPPUNIT_TEST( testIndex );
    CPPUNIT_TEST( testReplace );
    CPPUNIT_TEST( testNextCycle );
    CPPUNIT_TEST( testRightSide );
    CPPUNIT_TEST( testBeforeKickOff );
    CPPUNIT_TEST( testStoppedTime );
    CPPUNIT_TEST( testLargestDatagram );
    CPPUNIT_TEST( testTooLarge );
    CPPUNIT_TEST( testTooLargeIndex );
    CPPUNIT_TEST( testInvalidHeatmap );
    CPPUNIT_TEST( testNotConnected );
    CPPUNIT_TEST_SUITE_END();

private:

    std::unique_ptr< TempDir > M_dir;
    std::unique_ptr< UDPSocket > M_server;
    std::unique_ptr< TestAgent > M_agent;
    std::unique_ptr< WorldModel > M_world;
    std::unique_ptr< DebugClient > M_client;

public:

    void setUp() override
      {
          M_dir = std::make_unique< TempDir >();
          M_server = std::make_unique< UDPSocket >( 0 );
          CPPUNIT_ASSERT( M_server->fd() != -1 );
          M_agent = std::make_unique< TestAgent >();
          createWorld( rcsc::LEFT );
          setTime( GameTime( 1234, 0 ), GameMode::PlayOn );

          M_client = std::make_unique< DebugClient >();
          M_client->connect( "127.0.0.1", local_port( *M_server ) );
          CPPUNIT_ASSERT( M_client->open( M_dir->path(), "team", 7 ) );
      }

    void tearDown() override
      {
          M_client.reset();
          M_world.reset();
          M_agent.reset();
          M_server.reset();
          M_dir.reset();
      }

    void createWorld( const rcsc::SideID side )
      {
          M_world = std::make_unique< WorldModel >();
          M_world->setLocalization( std::make_shared< rcsc::LocalizationDefault >() );
          CPPUNIT_ASSERT( M_world->init( "team", side, 7, false, 18.0 ) );
      }

    void setTime( const GameTime & time,
                  const GameMode::Type mode )
      {
          // no information of the body, so that only the time is updated
          M_world->updateAfterSenseBody( rcsc::BodySensor(), M_agent->effector(), time );
          M_world->updateGameMode( GameMode( mode, rcsc::NEUTRAL, time, 0, 0 ), time );
          CPPUNIT_ASSERT( M_world->time() == time );
      }

    void writeAll()
      {
          M_client->writeAll( *M_world, M_agent->effector() );
      }

    /*!
      \brief receive all datagrams. Each of them must have the NUL character at the end, which is removed.
    */
    std::vector< std::string > receiveAll()
      {
          std::vector< std::string > messages;
          std::vector< char > buf( 65536 );
          while ( true )
          {
              fd_set fds;
              FD_ZERO( &fds );
              FD_SET( M_server->fd(), &fds );
              struct timeval tv;
              tv.tv_sec = 0;
              tv.tv_usec = 50 * 1000; // the datagrams on 127.0.0.1 have already arrived
              if ( ::select( M_server->fd() + 1, &fds, nullptr, nullptr, &tv ) <= 0 )
              {
                  return messages;
              }

              HostAddress from;
              const int n = M_server->readDatagram( buf.data(), buf.size(), &from );
              CPPUNIT_ASSERT( 0 < n );
              CPPUNIT_ASSERT_EQUAL( '\0', buf[n - 1] );
              messages.emplace_back( buf.data(), n - 1 );
          }
      }

    /*!
      \brief read the lines of the file. The debug client must have been destroyed.
    */
    std::vector< std::string > closeAndReadFile()
      {
          M_client.reset();

          std::vector< std::string > lines;
          std::ifstream fin( M_dir->path() + "/team-7.dcl" );
          CPPUNIT_ASSERT( fin.is_open() );
          std::string line;
          while ( std::getline( fin, line ) )
          {
              lines.push_back( line );
          }
          return lines;
      }

    void assertMainMessage( const std::string & message )
      {
          const std::string expected = "((debug (format-version 5)) (time 1234,0)";
          CPPUNIT_ASSERT_EQUAL( expected, message.substr( 0, expected.length() ) );
      }

    void testShapes()
      {
          const Vector2D a( 1.0, 2.0 );
          const Vector2D b( 3.0, 4.0 );
          const Vector2D c( 5.0, 7.0 );
          const Rect2D rect = Rect2D::from_corners( 1.0, 2.0, 3.0, 5.0 );

          // the color is written only if it is specified
          M_client->addLine( a, b, "red" );
          M_client->addLine( a, b );
          M_client->addTriangle( a, b, c, "green" );
          M_client->addTriangle( a, b, c );
          M_client->addRectangle( rect, "blue" );
          M_client->addRectangle( rect );
          M_client->addCircle( a, 3.0, "#ff0000" );
          M_client->addCircle( a, 3.0 );
          writeAll();

          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), messages.size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "((debug (format-version 5)) (time 1234,0)"
                                             " (line 1 2 3 4 \"red\") (line 1 2 3 4)"
                                             " (tri 1 2 3 4 5 7 \"green\") (tri 1 2 3 4 5 7)"
                                             " (rect 1 2 3 5 \"blue\") (rect 1 2 3 5)"
                                             " (circle 1 2 3 \"#ff0000\") (circle 1 2 3))" ),
                                messages[0] );
      }

    void testNoHeatmap()
      {
          M_client->addMessage( "message" );
          M_client->addLine( Vector2D( 1.0, 2.0 ), Vector2D( 3.0, 4.0 ), "red" );
          writeAll();
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), messages.size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "((debug (format-version 5)) (time 1234,0)"
                                             " (message \"message|\") (line 1 2 3 4 \"red\"))" ),
                                messages[0] );

          // the main message does not depend on the heatmap
          M_client->addMessage( "message" );
          M_client->addLine( Vector2D( 1.0, 2.0 ), Vector2D( 3.0, 4.0 ), "red" );
          M_client->addHeatmap( create_heatmap( "value", 1.0 ) );
          writeAll();
          const std::vector< std::string > with_heatmap = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), with_heatmap.size() );
          CPPUNIT_ASSERT_EQUAL( messages[0], with_heatmap[0] );

          const std::vector< std::string > lines = closeAndReadFile();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 5 ), lines.size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "%% step 1234" ), lines[0] );
          CPPUNIT_ASSERT_EQUAL( "%% debug [" + messages[0] + "]", lines[1] );
          CPPUNIT_ASSERT_EQUAL( std::string( "%% step 1234" ), lines[2] );
          CPPUNIT_ASSERT_EQUAL( "%% debug [" + messages[0] + "]", lines[3] );
          CPPUNIT_ASSERT_EQUAL( "%% debug [" + with_heatmap[1] + "]", lines[4] );
      }

    void testMessages()
      {
          const Heatmap a = create_heatmap( "a", 1.23456 );
          const Heatmap b = create_heatmap( "b", 2.0 );
          M_client->addHeatmap( a );
          M_client->addHeatmap( b, Heatmap::Precision::bits8() );
          M_client->addHeatmap( create_heatmap( "c", 3.0 ), 1 );
          writeAll();

          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), messages.size() );
          assertMainMessage( messages[0] );
          CPPUNIT_ASSERT_EQUAL( HEADER + a.encode() + FOOTER, messages[1] );
          CPPUNIT_ASSERT_EQUAL( HEADER + b.encode( Heatmap::Precision::bits8() ) + FOOTER, messages[2] );
          CPPUNIT_ASSERT_EQUAL( HEADER + create_heatmap( "c", 3.0 ).encode( 1 ) + FOOTER, messages[3] );

          // the text can be read
          const std::string_view text
              = std::string_view( messages[1] ).substr( HEADER.length(),
                                                        messages[1].length() - HEADER.length() - FOOTER.length() );
          const std::optional< Heatmap > result = Heatmap::parse( text );
          CPPUNIT_ASSERT( result.has_value() );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 1.235, result->value( 0, 0 ), 1.0e-5 );
      }

    void testHeaderRange()
      {
          Heatmap heatmap = create_heatmap( "a", 1.0 );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -50.0, 200.0 ) );
          heatmap.setIndex( 0, 0, 10 );
          M_client->addHeatmap( heatmap );
          writeAll();

          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), messages.size() );
          CPPUNIT_ASSERT( messages[1].starts_with( HEADER + "a 20 10 -10 -5 1 1 -50 200 " ) );
          CPPUNIT_ASSERT( messages[2].starts_with( HEADER + "a#index 20 10 -10 -5 1 1 10 10 " ) );
      }

    void testIndex()
      {
          Heatmap a = create_heatmap( "a", 1.0 );
          a.setIndex( 0, 0, 10 );
          M_client->addHeatmap( a );
          M_client->addHeatmap( create_heatmap( "b", 2.0 ) );
          writeAll();

          // the index numbers are just after the values
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), messages.size() );
          CPPUNIT_ASSERT_EQUAL( HEADER + a.encode() + FOOTER, messages[1] );
          CPPUNIT_ASSERT_EQUAL( HEADER + a.encodeIndex() + FOOTER, messages[2] );
          CPPUNIT_ASSERT( messages[2].starts_with( HEADER + "a#index " ) );
          CPPUNIT_ASSERT( messages[3].starts_with( HEADER + "b " ) );

          const std::vector< std::string > lines = closeAndReadFile();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 5 ), lines.size() );
          for ( std::size_t i = 0; i < messages.size(); ++i )
          {
              CPPUNIT_ASSERT_EQUAL( "%% debug [" + messages[i] + "]", lines[i + 1] );
          }
      }

    void testReplace()
      {
          Heatmap first = create_heatmap( "a", 1.0 );
          first.setIndex( 0, 0, 10 );
          M_client->addHeatmap( first );
          M_client->addHeatmap( create_heatmap( "b", 2.0 ) );
          const Heatmap second = create_heatmap( "a", 3.0 );
          M_client->addHeatmap( second );
          writeAll();

          // the index numbers of the replaced heatmap are not sent, either
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), messages.size() );
          CPPUNIT_ASSERT_EQUAL( HEADER + second.encode() + FOOTER, messages[1] );
          CPPUNIT_ASSERT( messages[2].starts_with( HEADER + "b " ) );
      }

    void testNextCycle()
      {
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          writeAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), receiveAll().size() );

          setTime( GameTime( 1235, 0 ), GameMode::PlayOn );
          writeAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), receiveAll().size() );

          // clear() is used by the agent if the debug client is not used
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          M_client->clear();
          writeAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), receiveAll().size() );
      }

    void testRightSide()
      {
          createWorld( rcsc::RIGHT );
          setTime( GameTime( 10, 0 ), GameMode::PlayOn );
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          writeAll();
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          CPPUNIT_ASSERT( messages[1].starts_with( "(debug-heatmap 10,0 (r 7) a 20 10 " ) );
      }

    void testBeforeKickOff()
      {
          setTime( GameTime( 0, 25 ), GameMode::BeforeKickOff );
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          writeAll();

          // the stopped time is always 0, as in the main message
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          CPPUNIT_ASSERT( messages[0].starts_with( "((debug (format-version 5)) (time 0,0)" ) );
          CPPUNIT_ASSERT( messages[1].starts_with( "(debug-heatmap 0,0 (l 7) a " ) );

          setTime( GameTime( 6000, 0 ), GameMode::TimeOver );
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          writeAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), receiveAll().size() );

          // nothing is written to the file before the kick-off and after the game
          CPPUNIT_ASSERT( closeAndReadFile().empty() );
      }

    void testStoppedTime()
      {
          setTime( GameTime( 300, 12 ), GameMode::KickOff_ );
          M_client->addHeatmap( create_heatmap( "a", 1.0 ) );
          writeAll();
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          CPPUNIT_ASSERT( messages[0].starts_with( "((debug (format-version 5)) (time 300,12)" ) );
          CPPUNIT_ASSERT( messages[1].starts_with( "(debug-heatmap 300,12 (l 7) a " ) );
      }

    void testLargestDatagram()
      {
          const Heatmap heatmap = create_heatmap_of_size( MAX_DATAGRAM_SIZE );
          CerrCapture cerr_capture;
          M_client->addHeatmap( heatmap, Heatmap::Precision::bits8() );
          writeAll();

          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::string(), cerr_capture.str() );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          CPPUNIT_ASSERT_EQUAL( MAX_DATAGRAM_SIZE, messages[1].length() + 1 );
          CPPUNIT_ASSERT( HEADER + heatmap.encode( Heatmap::Precision::bits8() ) + FOOTER == messages[1] );
      }

    void testTooLarge()
      {
          const Heatmap heatmap = create_heatmap_of_size( MAX_DATAGRAM_SIZE + 1 );
          std::string warning;
          {
              CerrCapture cerr_capture;
              M_client->addHeatmap( heatmap, Heatmap::Precision::bits8() );
              M_client->addHeatmap( create_heatmap( "small", 1.0 ) );
              writeAll();
              warning = cerr_capture.str();
          }
          CPPUNIT_ASSERT( warning.find( ' ' + heatmap.name() + ' ' ) != std::string::npos );
          CPPUNIT_ASSERT( warning.find( " 65508 bytes" ) != std::string::npos );

          // the others are sent
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          assertMainMessage( messages[0] );
          CPPUNIT_ASSERT( messages[1].starts_with( HEADER + "small " ) );

          // the warning is shown only once for each name
          setTime( GameTime( 1235, 0 ), GameMode::PlayOn );
          {
              CerrCapture cerr_capture;
              M_client->addHeatmap( heatmap, Heatmap::Precision::bits8() );
              writeAll();
              CPPUNIT_ASSERT_EQUAL( std::string(), cerr_capture.str() );
          }

          // all heatmaps are written to the file
          const std::vector< std::string > lines = closeAndReadFile();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 7 ), lines.size() );
          CPPUNIT_ASSERT( "%% debug [" + HEADER + heatmap.encode( Heatmap::Precision::bits8() ) + FOOTER + "]"
                          == lines[2] );
          CPPUNIT_ASSERT_EQUAL( "%% debug [" + messages[1] + "]", lines[3] );
      }

    void testTooLargeIndex()
      {
          // The values fit in a datagram, but the index numbers do not, whether they are compressed or not.
          std::mt19937 engine( 1 );
          Heatmap heatmap = Heatmap::from_first_cell( "a", Vector2D( 0.0, 0.0 ), 1.0, 1.0, 40000, 1 );
          for ( int col = 0; col < heatmap.cols(); ++col )
          {
              heatmap.setValue( col, 0, col % 2 );
              heatmap.setIndex( col, 0, static_cast< int >( engine() % 60000 ) );
          }

          std::string warning;
          {
              CerrCapture cerr_capture;
              M_client->addHeatmap( heatmap, Heatmap::Precision::bits8() );
              writeAll();
              warning = cerr_capture.str();
          }
          CPPUNIT_ASSERT( warning.find( " a (the index numbers) " ) != std::string::npos );

          // the values are sent
          const std::vector< std::string > messages = receiveAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), messages.size() );
          assertMainMessage( messages[0] );
          CPPUNIT_ASSERT( HEADER + heatmap.encode( Heatmap::Precision::bits8() ) + FOOTER == messages[1] );

          // both are written to the file
          const std::vector< std::string > lines = closeAndReadFile();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), lines.size() );
          CPPUNIT_ASSERT( "%% debug [" + messages[1] + "]" == lines[2] );
          CPPUNIT_ASSERT( "%% debug [" + HEADER + heatmap.encodeIndex() + FOOTER + "]" == lines[3] );
      }

    void testInvalidHeatmap()
      {
          const Heatmap invalid( "a", Rect2D::from_corners( 0.0, 0.0, 1.0, 1.0 ), 0.0, 1.0 );
          CPPUNIT_ASSERT( ! invalid.isValid() );
          {
              CerrCapture cerr_capture;
              M_client->addHeatmap( invalid );
              const std::string first = cerr_capture.str();
              CPPUNIT_ASSERT( first.find( "illegal" ) != std::string::npos );

              // only once
              M_client->addHeatmap( invalid );
              CPPUNIT_ASSERT_EQUAL( first, cerr_capture.str() );
          }
          writeAll();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), receiveAll().size() );
      }

    void testNotConnected()
      {
          // nothing is kept before the connection
          DebugClient client;
          client.addHeatmap( create_heatmap( "a", 1.0 ) );
          client.connect( "127.0.0.1", local_port( *M_server ) );
          client.writeAll( *M_world, M_agent->effector() );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), receiveAll().size() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( DebugClientTest );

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
