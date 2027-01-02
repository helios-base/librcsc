// -*-c++-*-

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

// PlayerMatcher::Assignment and PlayerMatcherDefault are tested directly, with the players
// made by hand. (docs/plan/2027-01-01-00_player-matcher.md 4.3, 6.1 M1-M7)
// The matching through WorldModel is tested by test_world_model_players.cpp.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "player_matcher.h"
#include "player_matcher_default.h"
#include "world_model.h"

#include <rcsc/common/detail/test_support.h>
#include <rcsc/common/player_type.h>
#include <rcsc/common/server_param.h>

#include <cppunit/extensions/HelperMacros.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

using rcsc::Hetero_Default;
using rcsc::LEFT;
using rcsc::Localization;
using rcsc::NEUTRAL;
using rcsc::PlayerMatcher;
using rcsc::PlayerMatcherDefault;
using rcsc::PlayerObject;
using rcsc::RIGHT;
using rcsc::SideID;
using rcsc::Unum_Unknown;
using rcsc::Vector2D;

namespace {

const std::size_t NONE = PlayerMatcher::Assignment::NOT_ASSIGNED;
const double IMPOSSIBLE = PlayerMatcherDefault::IMPOSSIBLE;
const int NEVER = 1000; //!< the count of the player that has never been seen or heard

//! remembered player and the side of the list that has it
struct Remembered {
    SideID side_;
    PlayerObject player_;
};

/*!
  \brief create the localized player. The error of the distance is added to the movable distance twice: 0.5 m by default.
*/
Localization::PlayerT
seen( const SideID side,
      const int unum,
      const double x,
      const double y,
      const double dist_error = 0.25 )
{
    Localization::PlayerT p;
    p.side_ = side;
    p.unum_ = unum;
    p.pos_.assign( x, y );
    p.rpos_ = p.pos_;
    p.dist_error_ = dist_error;
    return p;
}

/*!
  \brief create the remembered player that was seen seen_count cycles ago and heard heard_count cycles ago.
  The movable distance is 1.1 m (the speed 1.0 and the noise 0.1) in each cycle.
*/
Remembered
remember( const SideID side,
          const int unum,
          const Vector2D & seen_pos,
          const int seen_count,
          const Vector2D & heard_pos = Vector2D::INVALIDATED,
          const int heard_count = NEVER )
{
    PlayerObject p;
    const int age = std::max( seen_count < NEVER ? seen_count : 0,
                              heard_count < NEVER ? heard_count : 0 );
    for ( int i = age; 0 <= i; --i )
    {
        if ( i == seen_count )
        {
            p.updateBySee( side, seen( side, unum, seen_pos.x, seen_pos.y ) );
        }
        if ( i == heard_count )
        {
            p.updateByHear( side, unum, false, heard_pos );
        }
        if ( 0 < i )
        {
            p.update();
        }
    }
    p.setTeam( side, unum, false );
    p.setPlayerType( Hetero_Default );
    return { side, p };
}

PlayerMatcher::SeenInput
create_input( const std::vector< Localization::PlayerT > & seen_players,
              const std::vector< Remembered > & memory,
              const SideID our_side = LEFT )
{
    PlayerMatcher::SeenInput input;
    input.our_side_ = our_side;
    input.seen_ = seen_players;
    for ( const Remembered & r : memory )
    {
        input.memory_.push_back( { r.side_, &r.player_ } );
    }
    return input;
}

/*!
  \brief write the index of the remembered player of each seen player. "-" means no pair.
*/
std::string
to_string( const PlayerMatcher::SeenInput & input,
           const PlayerMatcher::Assignment & assignment )
{
    std::string result;
    for ( std::size_t i = 0; i < input.seen_.size(); ++i )
    {
        result += ( i == 0 ? "" : " " );
        result += ( assignment.isAssigned( i )
                    ? std::to_string( assignment.memoryIndex( i ) )
                    : std::string( "-" ) );
    }
    return result;
}

/*!
  \brief get the pairs of the default matcher in the format of to_string()
*/
std::string
match( const std::vector< Localization::PlayerT > & seen_players,
       const std::vector< Remembered > & memory,
       const SideID our_side = LEFT )
{
    const rcsc::WorldModel wm; // not initialized: the default matcher does not use it
    const PlayerMatcher::SeenInput input = create_input( seen_players, memory, our_side );
    PlayerMatcher::Assignment assignment( input );
    PlayerMatcherDefault().matchSeen( wm, input, assignment );
    CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), assignment.rejectedCount() );
    return to_string( input, assignment );
}

/*!
  \brief get the movable distance of a pair
*/
double
distance( const Localization::PlayerT & seen_player,
          const Remembered & memory )
{
    const std::vector< Remembered > players( 1, memory );
    return PlayerMatcherDefault::movable_distance( create_input( { seen_player }, players ), 0, 0 );
}

}

/*-------------------------------------------------------------------*/
/*!
  \class PlayerMatcherTest
*/
class PlayerMatcherTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( PlayerMatcherTest );
    CPPUNIT_TEST( testAssignment );
    CPPUNIT_TEST( testAssignmentOutOfRange );
    CPPUNIT_TEST( testSameUnum );
    CPPUNIT_TEST( testMovableDistance );
    CPPUNIT_TEST( testMovableDistanceOfPair );
    CPPUNIT_TEST( testSeenHeardPosition );
    CPPUNIT_TEST( testInvalidPosition );
    CPPUNIT_TEST( testTie );
    CPPUNIT_TEST( testOrder );
    CPPUNIT_TEST( testKeepPairs );
    CPPUNIT_TEST_SUITE_END();

public:

    // M1: the illegal pairs are not assigned, but counted
    void testAssignment()
      {
          const std::vector< Remembered > memory = {
              remember( LEFT, 3, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ),
              remember( NEUTRAL, Unum_Unknown, Vector2D( 0.0, 0.0 ), 1 ),
          };
          const PlayerMatcher::SeenInput input
              = create_input( { seen( RIGHT, Unum_Unknown, 0.0, 0.0 ),
                                seen( LEFT, Unum_Unknown, 0.0, 0.0 ),
                                seen( NEUTRAL, Unum_Unknown, 0.0, 0.0 ) },
                              memory );
          PlayerMatcher::Assignment assignment( input );

          // only the pair of a teammate and an opponent is illegal
          for ( std::size_t i = 0; i < 3; ++i )
          {
              for ( std::size_t m = 0; m < 3; ++m )
              {
                  const bool different_team = ( ( i == 0 && m == 0 )
                                                || ( i == 1 && m == 1 ) );
                  CPPUNIT_ASSERT_EQUAL( ! different_team, assignment.canAssign( i, m ) );
              }
          }
          CPPUNIT_ASSERT( ! assignment.assign( 0, 0 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 1, 1 ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), assignment.rejectedCount() );
          CPPUNIT_ASSERT_EQUAL( std::string( "- - -" ), to_string( input, assignment ) );

          CPPUNIT_ASSERT( assignment.assign( 0, 1 ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), assignment.rejectedCount() );

          CPPUNIT_ASSERT( ! assignment.canAssign( 0, 2 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 0, 2 ) ); // the seen player already has a pair
          CPPUNIT_ASSERT( ! assignment.canAssign( 2, 1 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 2, 1 ) ); // the remembered player already has a pair
          CPPUNIT_ASSERT( ! assignment.assign( 0, 1 ) ); // the same pair
          CPPUNIT_ASSERT_EQUAL( std::size_t( 5 ), assignment.rejectedCount() );

          CPPUNIT_ASSERT_EQUAL( std::string( "1 - -" ), to_string( input, assignment ) );
          CPPUNIT_ASSERT( ! assignment.isUsed( 0 ) );
          CPPUNIT_ASSERT( assignment.isUsed( 1 ) );
          CPPUNIT_ASSERT( ! assignment.isUsed( 2 ) );

          CPPUNIT_ASSERT( assignment.assign( 2, 0 ) ); // NEUTRAL can be a teammate
          CPPUNIT_ASSERT( assignment.assign( 1, 2 ) ); // and vice versa
          CPPUNIT_ASSERT_EQUAL( std::string( "1 2 0" ), to_string( input, assignment ) );

          // no reference to the input is kept
          PlayerMatcher::SeenInput temporary = input;
          PlayerMatcher::Assignment independent( temporary );
          temporary.seen_.clear();
          temporary.memory_.clear();
          CPPUNIT_ASSERT( ! independent.assign( 0, 0 ) );
          CPPUNIT_ASSERT( independent.assign( 0, 1 ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), independent.memoryIndex( 0 ) );
      }

    // M2: the indices out of range
    void testAssignmentOutOfRange()
      {
          const std::vector< Remembered > memory( 2, remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ) );
          const PlayerMatcher::SeenInput input = create_input( { seen( RIGHT, 5, 0.0, 0.0 ) }, memory );
          PlayerMatcher::Assignment assignment( input );

          CPPUNIT_ASSERT( ! assignment.assign( 1, 0 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 0, 2 ) );
          CPPUNIT_ASSERT( ! assignment.assign( NONE, 0 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 0, NONE ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), assignment.rejectedCount() );
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ), to_string( input, assignment ) );

          for ( const std::size_t i : { std::size_t( 1 ), std::size_t( 2 ), NONE } )
          {
              CPPUNIT_ASSERT( ! assignment.canAssign( i, 0 ) );
              CPPUNIT_ASSERT( ! assignment.isAssigned( i ) );
              CPPUNIT_ASSERT_EQUAL( NONE, assignment.memoryIndex( i ) );
          }
          CPPUNIT_ASSERT( ! assignment.isUsed( 2 ) );
          CPPUNIT_ASSERT( ! assignment.isUsed( NONE ) );

          // no player
          const PlayerMatcher::SeenInput empty;
          PlayerMatcher::Assignment empty_assignment( empty );
          CPPUNIT_ASSERT( ! empty_assignment.canAssign( 0, 0 ) );
          CPPUNIT_ASSERT( ! empty_assignment.isAssigned( 0 ) );
          CPPUNIT_ASSERT( ! empty_assignment.isUsed( 0 ) );
          CPPUNIT_ASSERT_EQUAL( std::string(), match( {}, {} ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match( { seen( RIGHT, 5, 0.0, 0.0 ) }, {} ) );
      }

    // M3: the pairs of the same uniform number
    void testSameUnum()
      {
          const std::vector< Remembered > memory = {
              remember( NEUTRAL, 5, Vector2D( 0.0, 0.0 ), 1 ), // the number given by Localization
              remember( LEFT, 5, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, 6, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, 5, Vector2D( 50.0, 0.0 ), 1 ),
              remember( RIGHT, Unum_Unknown, Vector2D( 0.0, 0.0 ), 1 ),
          };
          const PlayerMatcher::SeenInput input
              = create_input( { seen( RIGHT, 5, 50.0, 0.0 ), // the first one that has the number, not the nearest one
                                seen( RIGHT, 7, 0.0, 0.0 ),
                                seen( RIGHT, Unum_Unknown, 0.0, 0.0 ),
                                seen( RIGHT, 5, 0.0, 0.0 ), // the next one that has the number
                                seen( RIGHT, 5, 0.0, 0.0 ),
                                seen( LEFT, 6, 0.0, 0.0 ),
                                seen( NEUTRAL, 5, 0.0, 0.0 ),
                                seen( LEFT, 5, 30.0, 0.0 ) },
                              memory );
          PlayerMatcher::Assignment assignment( input );
          PlayerMatcherDefault::assign_same_unum( input, assignment );
          CPPUNIT_ASSERT_EQUAL( std::string( "3 - - 4 - - - 1" ), to_string( input, assignment ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), assignment.rejectedCount() );
      }

    // M3, M4: the distance, and its limits
    void testMovableDistance()
      {
          // the default values used by the expected values of this file
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 1.0, rcsc::PlayerTypeSet::i().get( Hetero_Default )->realSpeedMax(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.1, rcsc::ServerParam::i().playerRand(), 1.0e-9 );

          const Vector2D origin( 0.0, 0.0 );
          for ( const SideID side : { LEFT, RIGHT, NEUTRAL } )
          {
              // 1.0 m, and the error of the seen distance twice
              const Remembered now = remember( side, Unum_Unknown, origin, 0 );
              CPPUNIT_ASSERT_EQUAL( 0.0, distance( seen( side, Unum_Unknown, 0.0, 0.0 ), now ) );
              CPPUNIT_ASSERT_EQUAL( 1.5, distance( seen( side, Unum_Unknown, 1.5, 0.0 ), now ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 1.51, 0.0 ), now ) );
              CPPUNIT_ASSERT_EQUAL( 5.0, distance( seen( side, Unum_Unknown, 3.0, 4.0, 2.0 ), now ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 3.0, 4.1, 2.0 ), now ) );

              // and 1.1 m in each cycle
              const Remembered old = remember( side, Unum_Unknown, origin, 3 );
              CPPUNIT_ASSERT_EQUAL( 4.79, distance( seen( side, Unum_Unknown, 4.79, 0.0 ), old ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 4.81, 0.0 ), old ) );

              // and 2.0 m for the heard position
              const Remembered heard = remember( side, Unum_Unknown, Vector2D( 50.0, 0.0 ), 4, origin, 3 );
              CPPUNIT_ASSERT_EQUAL( 6.79, distance( seen( side, Unum_Unknown, 6.79, 0.0 ), heard ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 6.81, 0.0 ), heard ) );

              // the upper limit, 100 m (Q3)
              const Remembered very_old = remember( side, Unum_Unknown, origin, 200 );
              CPPUNIT_ASSERT_EQUAL( 99.99, distance( seen( side, Unum_Unknown, 99.99, 0.0 ), very_old ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 100.0, 0.0 ), very_old ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match( { seen( side, Unum_Unknown, 99.99, 0.0 ) }, { very_old } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match( { seen( side, Unum_Unknown, 100.0, 0.0 ) }, { very_old } ) );
          }
      }

    // M3: the team and the uniform number
    void testMovableDistanceOfPair()
      {
          struct PairCase {
              SideID seen_side_;
              int seen_unum_;
              SideID memory_side_;
              int memory_unum_;
              bool possible_;
          };

          const PairCase cases[] = {
              // the same team
              { RIGHT, 5, RIGHT, 5, true },
              { RIGHT, 5, RIGHT, 6, false },
              { RIGHT, 5, RIGHT, Unum_Unknown, true },
              { RIGHT, Unum_Unknown, RIGHT, 5, true },
              { LEFT, 5, LEFT, 6, false },
              // a teammate and an opponent
              { LEFT, 5, RIGHT, 5, false },
              { RIGHT, Unum_Unknown, LEFT, Unum_Unknown, false },
              // the number of the player of the unknown team is not checked (Q4)
              { RIGHT, 5, NEUTRAL, 6, true },
              { LEFT, 5, NEUTRAL, 6, true },
              { NEUTRAL, 5, RIGHT, 6, true },
              { NEUTRAL, 5, LEFT, 6, true },
              { NEUTRAL, 5, NEUTRAL, 6, true },
          };

          for ( const PairCase & c : cases )
          {
              const std::string message = std::string( rcsc::side_str( c.seen_side_ ) ) + std::to_string( c.seen_unum_ )
                  + " - " + rcsc::side_str( c.memory_side_ ) + std::to_string( c.memory_unum_ );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( message,
                                            ( c.possible_ ? 1.0 : IMPOSSIBLE ),
                                            distance( seen( c.seen_side_, c.seen_unum_, 1.0, 0.0 ),
                                                      remember( c.memory_side_, c.memory_unum_, Vector2D( 0.0, 0.0 ), 1 ) ) );
          }

          // it does not check if the players already have a pair
          const std::vector< Remembered > memory( 1, remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ) );
          const PlayerMatcher::SeenInput input = create_input( { seen( RIGHT, 5, 1.0, 0.0 ) }, memory );
          PlayerMatcher::Assignment assignment( input );
          CPPUNIT_ASSERT( assignment.assign( 0, 0 ) );
          CPPUNIT_ASSERT_EQUAL( 1.0, PlayerMatcherDefault::movable_distance( input, 0, 0 ) );
      }

    // M5: the newer one of the seen position and the heard position
    void testSeenHeardPosition()
      {
          const Vector2D seen_pos( 0.0, 0.0 );
          const Vector2D heard_pos( 0.0, 20.0 );

          for ( const SideID our_side : { LEFT, RIGHT } )
          {
              for ( const SideID memory_side : { LEFT, RIGHT, NEUTRAL } )
              {
                  const std::vector< Remembered > heard_newer( 1, remember( memory_side, Unum_Unknown, seen_pos, 3, heard_pos, 1 ) );
                  const std::vector< Remembered > equal( 1, remember( memory_side, Unum_Unknown, seen_pos, 1, heard_pos, 1 ) );
                  const std::vector< Remembered > seen_newer( 1, remember( memory_side, Unum_Unknown, seen_pos, 1, heard_pos, 3 ) );

                  for ( const SideID seen_side : { LEFT, RIGHT, NEUTRAL } )
                  {
                      if ( seen_side != NEUTRAL
                           && memory_side != NEUTRAL
                           && seen_side != memory_side )
                      {
                          continue;
                      }

                      const std::vector< Localization::PlayerT > at_seen( 1, seen( seen_side, Unum_Unknown, 0.0, 0.0 ) );
                      const std::vector< Localization::PlayerT > at_heard( 1, seen( seen_side, Unum_Unknown, 0.0, 20.0 ) );

                      CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match( at_seen, heard_newer, our_side ) );
                      CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match( at_heard, heard_newer, our_side ) );
                      CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match( at_seen, seen_newer, our_side ) );
                      CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match( at_heard, seen_newer, our_side ) );

                      // equally old: the heard one only for the seen player of the unknown team and a teammate (Q1)
                      const bool use_heard = ( seen_side == NEUTRAL
                                               && memory_side == our_side );
                      CPPUNIT_ASSERT_EQUAL( std::string( use_heard ? "-" : "0" ), match( at_seen, equal, our_side ) );
                      CPPUNIT_ASSERT_EQUAL( std::string( use_heard ? "0" : "-" ), match( at_heard, equal, our_side ) );
                  }
              }
          }
      }

    // M4, M5: the invalid positions, and the count 1000
    void testInvalidPosition()
      {
          const double nan = std::numeric_limits< double >::quiet_NaN();

          for ( const SideID side : { LEFT, RIGHT, NEUTRAL } )
          {
              // never seen, never heard
              const Remembered never = remember( side, Unum_Unknown, Vector2D::INVALIDATED, NEVER );
              CPPUNIT_ASSERT_EQUAL( NEVER, never.player_.seenPosCount() );
              CPPUNIT_ASSERT_EQUAL( NEVER, never.player_.heardPosCount() );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 0.0, 0.0 ), never ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( NEUTRAL, Unum_Unknown, 0.0, 0.0 ), never ) );

              // only heard
              const Remembered heard = remember( side, Unum_Unknown, Vector2D::INVALIDATED, NEVER, Vector2D( 0.0, 0.0 ), 1 );
              CPPUNIT_ASSERT_EQUAL( 1.0, distance( seen( side, Unum_Unknown, 1.0, 0.0 ), heard ) );

              // forgotten by WorldModel, but not removed yet. The positions are left.
              Remembered forgotten = remember( side, Unum_Unknown, Vector2D( 0.0, 0.0 ), 1, Vector2D( 0.0, 0.0 ), 1 );
              forgotten.player_.forget();
              CPPUNIT_ASSERT_EQUAL( NEVER, forgotten.player_.seenPosCount() );
              CPPUNIT_ASSERT_EQUAL( 99.0, distance( seen( side, Unum_Unknown, 99.0, 0.0 ), forgotten ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, 100.0, 0.0 ), forgotten ) );

              // the seen position is not valid
              const Remembered old = remember( side, Unum_Unknown, Vector2D( 0.0, 0.0 ), 200 );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, nan, 0.0 ), old ) );
              CPPUNIT_ASSERT_EQUAL( IMPOSSIBLE, distance( seen( side, Unum_Unknown, Vector2D::ERROR_VALUE, Vector2D::ERROR_VALUE ), old ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "- 0" ),
                                    match( { seen( side, Unum_Unknown, nan, 0.0 ), seen( side, Unum_Unknown, 0.0, 0.0 ) },
                                           { old } ) );
          }
      }

    // M6: the remembered players at the same distance
    void testTie()
      {
          const Vector2D upper( 0.0, -1.0 );
          const Vector2D lower( 0.0, 1.0 );
          const Vector2D near( 0.5, 0.0 );
          const Localization::PlayerT unknown = seen( NEUTRAL, Unum_Unknown, 0.0, 0.0 );
          const Localization::PlayerT opponent = seen( RIGHT, Unum_Unknown, 0.0, 0.0 );

          // the same team: the first one
          for ( const SideID side : { LEFT, RIGHT, NEUTRAL } )
          {
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                    match( { unknown }, { remember( side, 1, upper, 1 ), remember( side, 2, lower, 1 ) } ) );
          }

          // the different teams: no one (Q2)
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                match( { unknown }, { remember( LEFT, 1, upper, 1 ), remember( RIGHT, 1, lower, 1 ) } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                match( { unknown }, { remember( LEFT, 1, upper, 1 ), remember( NEUTRAL, Unum_Unknown, lower, 1 ) } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                match( { unknown }, { remember( RIGHT, 1, upper, 1 ), remember( NEUTRAL, Unum_Unknown, lower, 1 ) } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                match( { opponent }, { remember( RIGHT, 1, upper, 1 ), remember( NEUTRAL, Unum_Unknown, lower, 1 ) } ) );

          // the nearer one cancels the tie, regardless of the order
          CPPUNIT_ASSERT_EQUAL( std::string( "2" ),
                                match( { unknown }, { remember( LEFT, 1, upper, 1 ), remember( RIGHT, 1, lower, 1 ), remember( NEUTRAL, Unum_Unknown, near, 1 ) } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                match( { unknown }, { remember( LEFT, 1, near, 1 ), remember( RIGHT, 1, upper, 1 ), remember( NEUTRAL, Unum_Unknown, lower, 1 ) } ) );

          // the player that cannot be the same player does not make the tie
          CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                match( { opponent }, { remember( RIGHT, 1, upper, 1 ), remember( LEFT, 1, lower, 1 ) } ) );
          // nor the player that already has a pair
          CPPUNIT_ASSERT_EQUAL( std::string( "1 0" ),
                                match( { seen( RIGHT, 2, 0.0, 0.0 ), unknown },
                                       { remember( LEFT, 1, upper, 1 ), remember( RIGHT, 2, lower, 1 ), remember( NEUTRAL, Unum_Unknown, Vector2D( 0.0, 1.1 ), 1 ) } ) );
      }

    // the seen players are processed one by one
    void testOrder()
      {
          const Remembered o5 = remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 );
          const Remembered o = remember( RIGHT, Unum_Unknown, Vector2D( 2.0, 0.0 ), 1 );

          // the former one takes the nearest one, even if the latter one is nearer
          CPPUNIT_ASSERT_EQUAL( std::string( "0 -" ),
                                match( { seen( RIGHT, Unum_Unknown, 1.0, 0.0 ), seen( RIGHT, Unum_Unknown, 0.0, 0.0 ) }, { o5 } ) );
          // also if the latter one has the uniform number
          CPPUNIT_ASSERT_EQUAL( std::string( "0 1" ),
                                match( { seen( RIGHT, Unum_Unknown, 0.0, 0.0 ), seen( RIGHT, 5, 0.0, 0.0 ) }, { o5, o } ) );
          // the same uniform number is prior to the distance
          CPPUNIT_ASSERT_EQUAL( std::string( "0 1" ),
                                match( { seen( RIGHT, 5, 2.0, 0.0 ), seen( RIGHT, Unum_Unknown, 0.0, 0.0 ) }, { o5, o } ) );
      }

    // M7: the pairs already in the assignment are kept
    void testKeepPairs()
      {
          const rcsc::WorldModel wm;
          const std::vector< Remembered > memory = {
              remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, Unum_Unknown, Vector2D( 1.0, 0.0 ), 1 ),
          };
          const PlayerMatcher::SeenInput input
              = create_input( { seen( RIGHT, 5, 0.0, 0.0 ), seen( RIGHT, Unum_Unknown, 80.0, 0.0 ) }, memory );

          // the remembered player 5 is given to the far player
          PlayerMatcher::Assignment assignment( input );
          CPPUNIT_ASSERT( assignment.assign( 1, 0 ) );
          PlayerMatcherDefault().matchSeen( wm, input, assignment );
          CPPUNIT_ASSERT_EQUAL( std::string( "1 0" ), to_string( input, assignment ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), assignment.rejectedCount() );

          PlayerMatcher::Assignment unum_assignment( input );
          CPPUNIT_ASSERT( unum_assignment.assign( 1, 0 ) );
          PlayerMatcherDefault::assign_same_unum( input, unum_assignment );
          CPPUNIT_ASSERT_EQUAL( std::string( "- 0" ), to_string( input, unum_assignment ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), unum_assignment.rejectedCount() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( PlayerMatcherTest );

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
