// -*-c++-*-

/*!
  \file test_coach_world_state.cpp
  \brief the unit test of the players of rcsc::CoachWorldState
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

// CoachWorldState holds its player objects by value (CoachPlayerObject::List),
// and the other containers refer to them. A state made from the previous state
// has the copies of the previous players, updated by the new data.
// (docs/plan/2026-12-21-00_maintenance.md 4.3, S9)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "coach_world_state.h"
#include "coach_player_object.h"

#include <rcsc/rcg/types.h>
#include <rcsc/game_mode.h>
#include <rcsc/game_time.h>

#include <cppunit/extensions/HelperMacros.h>

#include <iostream>
#include <memory>
#include <sstream>

using rcsc::CoachPlayerObject;
using rcsc::CoachWorldState;
using rcsc::GameMode;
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

/*!
  \brief the position of the player in the display data made by make_disp()
*/
Vector2D
player_pos( const rcsc::SideID side,
            const int unum,
            const double offset )
{
    return Vector2D( ( side == rcsc::LEFT ? -1.0 : 1.0 ) * ( 5.0 + unum ) + offset,
                     unum );
}

/*!
  \brief the display data of 22 players
*/
rcsc::rcg::DispInfoT
make_disp( const double offset )
{
    rcsc::rcg::DispInfoT disp;
    for ( int i = 0; i < 22; ++i )
    {
        const rcsc::SideID side = ( i < 11 ? rcsc::LEFT : rcsc::RIGHT );
        const int unum = i % 11 + 1;
        const Vector2D pos = player_pos( side, unum, offset );

        rcsc::rcg::PlayerT & p = disp.show_.player_[i];
        p.state_ = rcsc::rcg::STAND; // an alive player
        p.side_ = ( side == rcsc::LEFT ? 'l' : 'r' );
        p.unum_ = unum;
        p.x_ = static_cast< float >( pos.x );
        p.y_ = static_cast< float >( pos.y );
    }
    return disp;
}

}

/*-------------------------------------------------------------------*/
/*!
  \class CoachWorldStateTest
*/
class CoachWorldStateTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CoachWorldStateTest );
    CPPUNIT_TEST( testPlayers );
    CPPUNIT_TEST( testPreviousState );
    CPPUNIT_TEST( testIllegalNumber );
    CPPUNIT_TEST_SUITE_END();

public:

    void testPlayers()
      {
          const CoachWorldState state( make_disp( 0.0 ), GameTime( 1, 0 ), GameMode(), CoachWorldState::Ptr() );

          CPPUNIT_ASSERT_EQUAL( size_t( 22 ), state.allPlayers().size() );
          CPPUNIT_ASSERT_EQUAL( size_t( 11 ), state.teammates().size() );
          CPPUNIT_ASSERT_EQUAL( size_t( 11 ), state.opponents().size() );

          for ( int unum = 1; unum <= 11; ++unum )
          {
              for ( const rcsc::SideID side : { rcsc::LEFT, rcsc::RIGHT } )
              {
                  const CoachPlayerObject * p = state.getPlayer( side, unum );
                  CPPUNIT_ASSERT( p );
                  CPPUNIT_ASSERT_EQUAL( side, p->side() );
                  CPPUNIT_ASSERT_EQUAL( unum, p->unum() );
                  CPPUNIT_ASSERT( p->pos().equals( player_pos( side, unum, 0.0 ) ) );
              }
          }
      }

    // the players are copied from the previous state, and kept after it is destroyed
    void testPreviousState()
      {
          CoachWorldState::Ptr prev = std::make_shared< CoachWorldState >( make_disp( 0.0 ), GameTime( 1, 0 ),
                                                                           GameMode(), CoachWorldState::Ptr() );
          const CoachWorldState state( make_disp( 1.0 ), GameTime( 2, 0 ), GameMode(), prev );

          for ( const CoachPlayerObject * p : state.allPlayers() )
          {
              CPPUNIT_ASSERT( p != prev->getPlayer( p->side(), p->unum() ) );
          }
          prev.reset();

          CPPUNIT_ASSERT_EQUAL( size_t( 22 ), state.allPlayers().size() );
          for ( const CoachPlayerObject * p : state.allPlayers() )
          {
              CPPUNIT_ASSERT( p->pos().equals( player_pos( p->side(), p->unum(), 1.0 ) ) );
          }
      }

    // a player with an illegal number is kept in allPlayers(), but not in the teams
    void testIllegalNumber()
      {
          rcsc::rcg::DispInfoT disp = make_disp( 0.0 );
          disp.show_.player_[5].unum_ = 0;

          CerrSilencer silencer;
          const CoachWorldState state( disp, GameTime( 1, 0 ), GameMode(), CoachWorldState::Ptr() );

          CPPUNIT_ASSERT_EQUAL( size_t( 22 ), state.allPlayers().size() );
          CPPUNIT_ASSERT_EQUAL( size_t( 10 ), state.teammates().size() );
          CPPUNIT_ASSERT_EQUAL( size_t( 11 ), state.opponents().size() );
          CPPUNIT_ASSERT( ! state.getPlayer( rcsc::LEFT, 6 ) );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachWorldStateTest );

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
