// -*-c++-*-

/*!
  \file test_coach_visual_sensor.cpp
  \brief the unit test of rcsc::CoachVisualSensor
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

// CoachVisualSensor skips the head of the message ("(see_global ", "(see " or
// "(ok look "), and then the time and the goals. The conditions to choose the
// length to skip were inverted, and an unknown message was parsed as if it were
// a visual message. (docs/plan/2026-12-16-00_cxx20-migration.md 4.3.2, D13)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <rcsc/coach/coach_visual_sensor.h>
#include <rcsc/game_time.h>

#include <cppunit/extensions/HelperMacros.h>

#include <iostream>
#include <sstream>
#include <string>

using rcsc::CoachVisualSensor;
using rcsc::GameTime;
using rcsc::Vector2D;

namespace {

/*!
  \brief discard std::cerr while this object is alive (for the expected errors)
*/
class CerrSilencer {
private:
    std::ostringstream M_buf;
    std::streambuf * M_old;

public:
    CerrSilencer()
        : M_buf(),
          M_old( std::cerr.rdbuf( M_buf.rdbuf() ) )
      { }

    ~CerrSilencer()
      {
          std::cerr.rdbuf( M_old );
      }
};

// the times of the messages: the length of the time changes where the goals start
const char * const TIMES[] = { "0", "12", "123", "1234", "12345" };

/*!
  \brief a visual message of the protocol version 7 or later
*/
std::string
message_v7( const std::string & head,
            const std::string & time )
{
    return head + time
        + " ((g l) -52.5 0) ((g r) 52.5 0) ((b) 1.5 -2.5 0.3 -0.4)"
        + " ((p \"HELIOS\" 1 goalie) -50 0 0 0 10 20)"
        + " ((p \"HELIOS\" 2) -10 5 0.1 0.2 30 -40 45 k y)"
        + " ((p \"opp\" 3) 10 -5 0 0 180 0 t))";
}

/*!
  \brief a visual message of the protocol version 6 or older
*/
std::string
message_v6( const std::string & head,
            const std::string & time )
{
    return head + time
        + " ((goal l) -52.5 0) ((goal r) 52.5 0) ((ball) 1.5 -2.5 0.3 -0.4)"
        + " ((player \"HELIOS\" 1 goalie) -50 0 0 0 10 20)"
        + " ((player \"HELIOS\" 2) -10 5 0.1 0.2 30 -40)"
        + " ((player \"opp\" 3) 10 -5 0 0 180 0))";
}

/*!
  \brief check the objects in message_v7() and message_v6()
  \param msg the message parsed
  \param sensor the sensor that parsed the message
  \param check_team_names if true, check the team names.
  parseV6() keeps the team names as they are in the message (with the double quotes).
*/
void
assert_objects( const std::string & msg,
                const CoachVisualSensor & sensor,
                const bool check_team_names = true )
{
    CPPUNIT_ASSERT_MESSAGE( msg, sensor.ball().pos().equals( Vector2D( 1.5, -2.5 ) ) );
    CPPUNIT_ASSERT_MESSAGE( msg, sensor.ball().vel().equals( Vector2D( 0.3, -0.4 ) ) );

    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, size_t( 3 ), sensor.players().size() );

    const rcsc::CoachPlayerObject & p1 = sensor.players()[0];
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, rcsc::LEFT, p1.side() );
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, 1, p1.unum() );
    CPPUNIT_ASSERT_MESSAGE( msg, p1.goalie() );
    CPPUNIT_ASSERT_MESSAGE( msg, p1.pos().equals( Vector2D( -50.0, 0.0 ) ) );

    const rcsc::CoachPlayerObject & p2 = sensor.players()[1];
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, rcsc::LEFT, p2.side() );
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, 2, p2.unum() );
    CPPUNIT_ASSERT_MESSAGE( msg, ! p2.goalie() );
    CPPUNIT_ASSERT_MESSAGE( msg, p2.pos().equals( Vector2D( -10.0, 5.0 ) ) );

    const rcsc::CoachPlayerObject & p3 = sensor.players()[2];
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, rcsc::RIGHT, p3.side() );
    CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, 3, p3.unum() );
    CPPUNIT_ASSERT_MESSAGE( msg, p3.pos().equals( Vector2D( 10.0, -5.0 ) ) );

    if ( check_team_names )
    {
        CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, std::string( "HELIOS" ), sensor.teamNameLeft() );
        CPPUNIT_ASSERT_EQUAL_MESSAGE( msg, std::string( "opp" ), sensor.teamNameRight() );
    }
}

}

/*-------------------------------------------------------------------*/
/*!
  \brief the head of the visual messages
*/
class CoachVisualSensorTest
    : public CppUnit::TestFixture {

    CPPUNIT_TEST_SUITE( CoachVisualSensorTest );
    CPPUNIT_TEST( testSeeGlobal );
    CPPUNIT_TEST( testOkLookV7 );
    CPPUNIT_TEST( testSeeV6 );
    CPPUNIT_TEST( testOkLookV6 );
    CPPUNIT_TEST( testUnknownMessage );
    CPPUNIT_TEST_SUITE_END();

public:

    void testSeeGlobal()
      {
          for ( const char * time : TIMES )
          {
              const std::string msg = message_v7( "(see_global ", time );
              CoachVisualSensor sensor;
              sensor.parse( msg.c_str(), 18.0, GameTime( 1, 0 ) );
              assert_objects( msg, sensor );
          }
      }

    void testOkLookV7()
      {
          for ( const char * time : TIMES )
          {
              const std::string msg = message_v7( "(ok look ", time );
              CoachVisualSensor sensor;
              sensor.parse( msg.c_str(), 18.0, GameTime( 1, 0 ) );
              assert_objects( msg, sensor );
          }
      }

    void testSeeV6()
      {
          for ( const char * time : TIMES )
          {
              const std::string msg = message_v6( "(see ", time );
              CoachVisualSensor sensor;
              sensor.parse( msg.c_str(), 6.0, GameTime( 1, 0 ) );
              assert_objects( msg, sensor, false );
          }
      }

    void testOkLookV6()
      {
          for ( const char * time : TIMES )
          {
              const std::string msg = message_v6( "(ok look ", time );
              CoachVisualSensor sensor;
              sensor.parse( msg.c_str(), 6.0, GameTime( 1, 0 ) );
              assert_objects( msg, sensor, false );
          }
      }

    // the other messages are not parsed: the ball is not changed, and the players are cleared
    void testUnknownMessage()
      {
          struct Case {
              const char * head_;
              double version_;
          };
          const Case cases[] = {
              { "(see_globalx ", 18.0 },
              { "(hear ", 18.0 },
              { "(seex ", 6.0 },
              { "(hear ", 6.0 },
          };

          for ( const Case & c : cases )
          {
              CoachVisualSensor sensor;
              const std::string valid = ( 7.0 <= c.version_
                                          ? message_v7( "(see_global ", "1" )
                                          : message_v6( "(see ", "1" ) );
              sensor.parse( valid.c_str(), c.version_, GameTime( 1, 0 ) );
              assert_objects( valid, sensor, 7.0 <= c.version_ );

              std::string msg = ( 7.0 <= c.version_
                                  ? message_v7( c.head_, "2" )
                                  : message_v6( c.head_, "2" ) );
              // move the ball, to see whether the message is parsed
              msg.replace( msg.find( "1.5 -2.5" ), 8, "9.0  9.0" );

              {
                  CerrSilencer silencer;
                  sensor.parse( msg.c_str(), c.version_, GameTime( 2, 0 ) );
              }
              CPPUNIT_ASSERT_MESSAGE( msg, sensor.ball().pos().equals( Vector2D( 1.5, -2.5 ) ) );
              CPPUNIT_ASSERT_MESSAGE( msg, sensor.players().empty() );
          }
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachVisualSensorTest );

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
