// -*-c++-*-

/*!
  \file test_player_predicate.cpp
  \brief the unit test of the player predicates of rcsc/player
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

// The predicates are given only by reference (docs/plan/2026-12-21-00_maintenance.md
// 4.3, S7). The forms taking a raw pointer, which deleted the predicate, and the
// forms taking std::shared_ptr were removed (docs/plan/2026-12-28-00_maintenance.md
// 4.4, S7, D11). The static_assert below checks that a pointer is not accepted by
// the other forms either, so the old calls with "new" do not compile (S8).
//
// The predicates copy the given predicates by clone(), so temporary objects can
// be given.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "player_predicate.h"
#include "abstract_player_object.h"
#include "world_model.h"

#include <cppunit/extensions/HelperMacros.h>

#include <memory>
#include <type_traits>
#include <vector>

using rcsc::AbstractPlayerObject;
using rcsc::AndPlayerPredicate;
using rcsc::ExistNearPlayerPlayerPredicate;
using rcsc::NotPlayerPredicate;
using rcsc::OrPlayerPredicate;
using rcsc::PlayerPredicate;
using rcsc::TeammatePlayerPredicate;
using rcsc::Vector2D;
using rcsc::WorldModel;
using rcsc::XCoordinateBackwardPlayerPredicate;
using rcsc::YCoordinatePlusPlayerPredicate;

namespace {

/*!
  \brief a player with the given side, uniform number and position
*/
class TestPlayer
    : public AbstractPlayerObject {
public:
    TestPlayer( const rcsc::SideID side,
                const int unum,
                const Vector2D & pos )
        : AbstractPlayerObject( unum )
      {
          M_side = side;
          M_unum = unum;
          M_pos = pos;
      }

    bool isTackling() const override
      {
          return false;
      }
};

/*!
  \brief a predicate (x < threshold) that counts its destruction
*/
class CountedPredicate
    : public PlayerPredicate {
private:
    double M_threshold;
    int * M_destroyed;

public:
    CountedPredicate( const double threshold,
                      int * destroyed )
        : M_threshold( threshold ),
          M_destroyed( destroyed )
      { }

    ~CountedPredicate() override
      {
          if ( M_destroyed )
          {
              ++( *M_destroyed );
          }
      }

    bool operator()( const AbstractPlayerObject & p ) const override
      {
          return p.pos().x < M_threshold;
      }

    // the clones do not count their destruction
    Ptr clone() const override
      {
          return std::make_shared< CountedPredicate >( M_threshold, nullptr );
      }
};

/*!
  \brief the players used by the tests
*/
struct Players {
    std::vector< std::unique_ptr< TestPlayer > > instances_;
    AbstractPlayerObject::Cont cont_;

    Players()
      {
          add( rcsc::LEFT, 1, Vector2D( -50.0, 0.0 ) );
          add( rcsc::LEFT, 2, Vector2D( -10.0, 5.0 ) );
          add( rcsc::LEFT, 3, Vector2D( 10.0, -5.0 ) );
          add( rcsc::RIGHT, 1, Vector2D( 50.0, 0.0 ) );
          add( rcsc::RIGHT, 2, Vector2D( -20.0, 10.0 ) );
      }

    void add( const rcsc::SideID side,
              const int unum,
              const Vector2D & pos )
      {
          instances_.push_back( std::make_unique< TestPlayer >( side, unum, pos ) );
          cont_.push_back( instances_.back().get() );
      }
};

/*!
  \brief the players matched with the predicate
*/
std::vector< const AbstractPlayerObject * >
matched( const AbstractPlayerObject::Cont & cont,
         const PlayerPredicate & predicate )
{
    std::vector< const AbstractPlayerObject * > result;
    for ( const AbstractPlayerObject * p : cont )
    {
        if ( predicate( *p ) )
        {
            result.push_back( p );
        }
    }
    return result;
}

//
// a pointer (a raw pointer or std::shared_ptr) is not accepted by any form (S8, D11).
// The forms taking a reference are also checked, so that the checks of the
// pointers do not pass by mistake.
//

// the predicates taking other predicates
static_assert( ! std::is_constructible_v< AndPlayerPredicate, const PlayerPredicate *, const PlayerPredicate * > );
static_assert( ! std::is_constructible_v< AndPlayerPredicate, CountedPredicate *, CountedPredicate *, CountedPredicate * > );
static_assert( ! std::is_constructible_v< AndPlayerPredicate, PlayerPredicate::ConstPtr, PlayerPredicate::ConstPtr > );
static_assert( ! std::is_constructible_v< OrPlayerPredicate, const PlayerPredicate *, const PlayerPredicate * > );
static_assert( ! std::is_constructible_v< OrPlayerPredicate, CountedPredicate *, CountedPredicate *, CountedPredicate * > );
static_assert( ! std::is_constructible_v< OrPlayerPredicate, PlayerPredicate::ConstPtr, PlayerPredicate::ConstPtr > );
static_assert( ! std::is_constructible_v< NotPlayerPredicate, const PlayerPredicate * > );
static_assert( ! std::is_constructible_v< NotPlayerPredicate, CountedPredicate * > );
static_assert( ! std::is_constructible_v< NotPlayerPredicate, PlayerPredicate::ConstPtr > );
static_assert( ! std::is_constructible_v< NotPlayerPredicate, PlayerPredicate::Ptr > );
static_assert( ! std::is_constructible_v< ExistNearPlayerPlayerPredicate, const WorldModel &, const PlayerPredicate *, double > );
static_assert( ! std::is_constructible_v< ExistNearPlayerPlayerPredicate, const WorldModel &, PlayerPredicate::ConstPtr, double > );
static_assert( ! std::is_constructible_v< ExistNearPlayerPlayerPredicate, const WorldModel &, PlayerPredicate::Ptr, double > );

static_assert( std::is_constructible_v< AndPlayerPredicate, const CountedPredicate &, const CountedPredicate & > );
static_assert( std::is_constructible_v< OrPlayerPredicate, const CountedPredicate &, const CountedPredicate & > );
static_assert( std::is_constructible_v< NotPlayerPredicate, const CountedPredicate & > );
static_assert( std::is_constructible_v< ExistNearPlayerPlayerPredicate, const WorldModel &, const CountedPredicate &, double > );

// the functions of WorldModel
template < typename Predicate >
constexpr bool get_players_accepts = requires( const WorldModel & wm, Predicate predicate ) {
    wm.getPlayers( predicate );
};

template < typename Predicate >
constexpr bool get_players_to_accepts = requires( const WorldModel & wm,
                                                  AbstractPlayerObject::Cont & result,
                                                  Predicate predicate ) {
    wm.getPlayers( result, predicate );
};

template < typename Predicate >
constexpr bool count_player_accepts = requires( const WorldModel & wm, Predicate predicate ) {
    wm.countPlayer( predicate );
};

static_assert( ! get_players_accepts< const PlayerPredicate * > );
static_assert( ! get_players_accepts< CountedPredicate * > );
static_assert( ! get_players_accepts< PlayerPredicate::ConstPtr > );
static_assert( ! get_players_accepts< PlayerPredicate::Ptr > );
static_assert( ! get_players_to_accepts< const PlayerPredicate * > );
static_assert( ! get_players_to_accepts< CountedPredicate * > );
static_assert( ! get_players_to_accepts< PlayerPredicate::ConstPtr > );
static_assert( ! get_players_to_accepts< PlayerPredicate::Ptr > );
static_assert( ! count_player_accepts< const PlayerPredicate * > );
static_assert( ! count_player_accepts< CountedPredicate * > );
static_assert( ! count_player_accepts< PlayerPredicate::ConstPtr > );
static_assert( ! count_player_accepts< PlayerPredicate::Ptr > );

static_assert( get_players_accepts< const CountedPredicate & > );
static_assert( get_players_to_accepts< const CountedPredicate & > );
static_assert( count_player_accepts< const CountedPredicate & > );

}

/*-------------------------------------------------------------------*/
/*!
  \class PlayerPredicateTest
*/
class PlayerPredicateTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( PlayerPredicateTest );
    CPPUNIT_TEST( testComposite );
    CPPUNIT_TEST( testCompositeCopies );
    CPPUNIT_TEST( testWorldModel );
    CPPUNIT_TEST( testExistNearPlayer );
    CPPUNIT_TEST_SUITE_END();

public:

    // the composite predicates of temporary objects give the logical results of the children
    void testComposite()
      {
          const Players players;
          const TeammatePlayerPredicate teammate( rcsc::LEFT, 1 );
          const XCoordinateBackwardPlayerPredicate backward( 0.0 );
          const YCoordinatePlusPlayerPredicate plus( 0.0 );

          const AndPlayerPredicate and2( TeammatePlayerPredicate( rcsc::LEFT, 1 ),
                                         XCoordinateBackwardPlayerPredicate( 0.0 ) );
          const AndPlayerPredicate and3( TeammatePlayerPredicate( rcsc::LEFT, 1 ),
                                         XCoordinateBackwardPlayerPredicate( 0.0 ),
                                         YCoordinatePlusPlayerPredicate( 0.0 ) );
          const OrPlayerPredicate or2( TeammatePlayerPredicate( rcsc::LEFT, 1 ),
                                       XCoordinateBackwardPlayerPredicate( 0.0 ) );
          const NotPlayerPredicate not1( XCoordinateBackwardPlayerPredicate( 0.0 ) );

          for ( const AbstractPlayerObject * p : players.cont_ )
          {
              CPPUNIT_ASSERT_EQUAL( teammate( *p ) && backward( *p ), and2( *p ) );
              CPPUNIT_ASSERT_EQUAL( teammate( *p ) && backward( *p ) && plus( *p ), and3( *p ) );
              CPPUNIT_ASSERT_EQUAL( teammate( *p ) || backward( *p ), or2( *p ) );
              CPPUNIT_ASSERT_EQUAL( ! backward( *p ), not1( *p ) );
          }

          // LEFT 2 only
          CPPUNIT_ASSERT_EQUAL( size_t( 1 ), matched( players.cont_, and2 ).size() );
          CPPUNIT_ASSERT_EQUAL( 2, matched( players.cont_, and2 ).front()->unum() );

          // a composite of composites, and the clones
          const AndPlayerPredicate nested( or2, NotPlayerPredicate( and2 ) );
          const PlayerPredicate::Ptr clone = nested.clone();
          const PlayerPredicate::Ptr not_clone = not1.clone();
          for ( const AbstractPlayerObject * p : players.cont_ )
          {
              CPPUNIT_ASSERT_EQUAL( or2( *p ) && ! and2( *p ), nested( *p ) );
              CPPUNIT_ASSERT_EQUAL( nested( *p ), ( *clone )( *p ) );
              CPPUNIT_ASSERT_EQUAL( not1( *p ), ( *not_clone )( *p ) );
          }
      }

    // the composite predicates keep the copies of the given predicates
    void testCompositeCopies()
      {
          const Players players;
          int destroyed = 0;
          std::unique_ptr< AndPlayerPredicate > and2;
          std::unique_ptr< NotPlayerPredicate > not1;
          {
              const CountedPredicate less0( 0.0, &destroyed );
              const CountedPredicate less20( 20.0, &destroyed );
              and2 = std::make_unique< AndPlayerPredicate >( less0, less20 );
              not1 = std::make_unique< NotPlayerPredicate >( less0 );
          }
          // the given predicates are destroyed only by the caller
          CPPUNIT_ASSERT_EQUAL( 2, destroyed );

          for ( const AbstractPlayerObject * p : players.cont_ )
          {
              CPPUNIT_ASSERT_EQUAL( p->pos().x < 0.0, ( *and2 )( *p ) );
              CPPUNIT_ASSERT_EQUAL( ! ( p->pos().x < 0.0 ), ( *not1 )( *p ) );
          }
      }

    // WorldModel does not delete the predicate given by reference
    void testWorldModel()
      {
          const WorldModel wm;
          int destroyed = 0;
          {
              const CountedPredicate less0( 0.0, &destroyed );
              CPPUNIT_ASSERT( matched( wm.allPlayers(), less0 ) == wm.getPlayers( less0 ) );

              AbstractPlayerObject::Cont cont;
              wm.getPlayers( cont, less0 );
              CPPUNIT_ASSERT( matched( wm.allPlayers(), less0 ) == cont );

              CPPUNIT_ASSERT_EQUAL( matched( wm.allPlayers(), less0 ).size(), wm.countPlayer( less0 ) );

              // temporary objects
              CPPUNIT_ASSERT_EQUAL( wm.allPlayers().size(),
                                    wm.countPlayer( NotPlayerPredicate( CountedPredicate( -1.0e10, nullptr ) ) ) );
              CPPUNIT_ASSERT_EQUAL( 0, destroyed );
          }
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );
      }

    // ExistNearPlayerPlayerPredicate keeps a copy of the given predicate (D11).
    // The WorldModel made by the default constructor has no player, so no player
    // exists near any player.
    void testExistNearPlayer()
      {
          const Players players;
          const WorldModel wm;
          int destroyed = 0;
          std::unique_ptr< ExistNearPlayerPlayerPredicate > near;
          {
              const CountedPredicate less0( 0.0, &destroyed );
              near = std::make_unique< ExistNearPlayerPlayerPredicate >( wm, less0, 100.0 );
          }
          // the given predicate is destroyed only by the caller
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );

          // a temporary object, and the clone
          const ExistNearPlayerPlayerPredicate near_temporary( wm, CountedPredicate( 0.0, nullptr ), 100.0 );
          const PlayerPredicate::Ptr clone = near->clone();
          for ( const AbstractPlayerObject * p : players.cont_ )
          {
              CPPUNIT_ASSERT( ! ( *near )( *p ) );
              CPPUNIT_ASSERT( ! near_temporary( *p ) );
              CPPUNIT_ASSERT( ! ( *clone )( *p ) );
          }
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( PlayerPredicateTest );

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
