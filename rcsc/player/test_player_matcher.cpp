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
// made by hand. (docs/plan/2027-01-01-00_player-matcher.md 4.3, 4.4, 6.1 M1-M10)
// The default matching through WorldModel is tested by test_world_model_players.cpp.
// The matchers set by WorldModel::setPlayerMatcher() are tested at the end. (4.5, 6.1 U1-U10)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "player_matcher.h"
#include "player_matcher_default.h"
#include "world_model.h"
#include "detail/test_player_scene.h"

#include <rcsc/common/detail/test_support.h>
#include <rcsc/common/player_type.h>
#include <rcsc/common/server_param.h>
#include <rcsc/param/cmd_line_parser.h>

#include <cppunit/extensions/HelperMacros.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>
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
using rcsc::WorldModel;
using rcsc::test::CerrCapture;
using rcsc::test::PlayerScene;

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
  \brief write the index of the remembered player of each seen or heard player. "-" means no pair.
*/
std::string
to_string( const std::size_t size,
           const PlayerMatcher::Assignment & assignment )
{
    std::string result;
    for ( std::size_t i = 0; i < size; ++i )
    {
        result += ( i == 0 ? "" : " " );
        result += ( assignment.isAssigned( i )
                    ? std::to_string( assignment.memoryIndex( i ) )
                    : std::string( "-" ) );
    }
    return result;
}

std::string
to_string( const PlayerMatcher::SeenInput & input,
           const PlayerMatcher::Assignment & assignment )
{
    return to_string( input.seen_.size(), assignment );
}

std::string
to_string( const PlayerMatcher::HeardInput & input,
           const PlayerMatcher::Assignment & assignment )
{
    return to_string( input.heard_.size(), assignment );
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

/*!
  \brief create the player heard with the uniform number
*/
PlayerMatcher::HeardPlayer
heard( const SideID side,
       const int unum,
       const double x,
       const double y )
{
    return { side, unum, false, Vector2D( x, y ), -360.0 };
}

/*!
  \brief create the opponent heard as the goalie. Our side is LEFT.
*/
PlayerMatcher::HeardPlayer
heard_goalie( const int unum,
              const double x,
              const double y )
{
    return { RIGHT, unum, true, Vector2D( x, y ), 0.0 };
}

/*!
  \brief create the remembered player seen count cycles ago.
  The heard player can be 1.2 m in each cycle and 0.06 * dist_from_self away from it.
*/
Remembered
remember_far( const SideID side,
              const int unum,
              const Vector2D & pos,
              const int count,
              const double dist_from_self = 0.0,
              const bool goalie = false )
{
    Remembered r = remember( side, unum, pos, count );
    r.player_.setTeam( side, unum, goalie );
    r.player_.updateSelfBallRelated( Vector2D( pos.x - dist_from_self, pos.y ), Vector2D( 0.0, 0.0 ) );
    return r;
}

PlayerMatcher::HeardInput
create_heard_input( const std::vector< PlayerMatcher::HeardPlayer > & heard_players,
                    const std::vector< Remembered > & memory )
{
    PlayerMatcher::HeardInput input;
    input.heard_ = heard_players;
    for ( const Remembered & r : memory )
    {
        input.memory_.push_back( { r.side_, &r.player_ } );
    }
    return input;
}

/*!
  \brief get the pairs of the heard players by the default matcher in the format of to_string()
*/
std::string
match_heard( const std::vector< PlayerMatcher::HeardPlayer > & heard_players,
             const std::vector< Remembered > & memory )
{
    const rcsc::WorldModel wm; // not initialized: the default matcher does not use it
    const PlayerMatcher::HeardInput input = create_heard_input( heard_players, memory );
    PlayerMatcher::Assignment assignment( input );
    PlayerMatcherDefault().matchHeard( wm, input, assignment );
    CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), assignment.rejectedCount() );
    return to_string( input, assignment );
}

/*-------------------------------------------------------------------*/
// matchers set by WorldModel::setPlayerMatcher()

/*!
  \brief the example of the comment of PlayerMatcher (player_matcher.h). Keep them the same.
*/
class ShortestPairFirstMatcher
    : public rcsc::PlayerMatcherDefault { // matchHeard() is not changed
public:
    void matchSeen( const rcsc::WorldModel &,
                    const SeenInput & input,
                    Assignment & assignment ) override
      {
          struct Pair {
              double dist_;
              std::size_t seen_;
              std::size_t memory_;
          };

          assign_same_unum( input, assignment );

          std::vector< Pair > pairs;
          for ( std::size_t s = 0; s < input.seen_.size(); ++s )
          {
              for ( std::size_t m = 0; m < input.memory_.size(); ++m )
              {
                  const double dist = movable_distance( input, s, m );
                  if ( assignment.canAssign( s, m )
                       && dist < IMPOSSIBLE )
                  {
                      pairs.push_back( { dist, s, m } );
                  }
              }
          }

          std::stable_sort( pairs.begin(), pairs.end(),
                            []( const Pair & lhs, const Pair & rhs ) { return lhs.dist_ < rhs.dist_; } );

          for ( const Pair & p : pairs )
          {
              if ( assignment.canAssign( p.seen_, p.memory_ ) )
              {
                  assignment.assign( p.seen_, p.memory_ );
              }
          }
      }
};

/*!
  \brief writes the input of each call to a string, and leaves the decision to the default

  see l: o5(20) t(30) < t3#2 o5#1    our side is LEFT. the seen players (x), and the remembered players (id).
  hear: o5(20)80 o1g(45)90 < t3#2    the heard players (x) and the body angle. "?": playerTypePtr() is null
*/
class RecordingMatcher
    : public PlayerMatcherDefault {
private:
    static
    char type( const WorldModel & wm,
               const SideID side )
      {
          return ( side == wm.ourSide()
                   ? 't'
                   : side == wm.theirSide()
                   ? 'o'
                   : 'u' );
      }

    void append( const WorldModel & wm,
                 const SideID side,
                 const int unum,
                 const bool goalie )
      {
          log_ += ' ';
          log_ += type( wm, side );
          if ( unum != Unum_Unknown ) log_ += std::to_string( unum );
          if ( goalie ) log_ += 'g';
      }

    void appendNumber( const char * format,
                       const double value )
      {
          char buf[32];
          std::snprintf( buf, sizeof( buf ), format, value );
          log_ += buf;
      }

    void append( const WorldModel & wm,
                 const std::vector< MemoryPlayer > & memory )
      {
          log_ += " <";
          for ( const MemoryPlayer & m : memory )
          {
              append( wm, m.side_, m.player_->unum(), m.player_->goalie() );
              log_ += '#' + std::to_string( m.player_->id() );
              if ( ! m.player_->playerTypePtr() ) log_ += '?';
          }
          log_ += '\n';
      }

public:
    std::string log_;

    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) override
      {
          log_ += ( input.our_side_ == LEFT ? "see l:" : input.our_side_ == RIGHT ? "see r:" : "see ?:" );
          for ( const Localization::PlayerT & p : input.seen_ )
          {
              append( wm, p.side_, p.unum_, p.goalie_ );
              appendNumber( "(%g)", p.pos_.x );
          }
          append( wm, input.memory_ );

          PlayerMatcherDefault::matchSeen( wm, input, assignment );
      }

    void matchHeard( const WorldModel & wm,
                     const HeardInput & input,
                     Assignment & assignment ) override
      {
          log_ += "hear:";
          for ( const HeardPlayer & p : input.heard_ )
          {
              append( wm, p.side_, p.unum_, p.goalie_ );
              appendNumber( "(%g)", p.pos_.x );
              appendNumber( "%g", p.body_ );
          }
          append( wm, input.memory_ );

          PlayerMatcherDefault::matchHeard( wm, input, assignment );
      }

    /*!
      \brief get the calls after the last call of this function
    */
    std::string take()
      {
          std::string result;
          result.swap( log_ );
          return result;
      }
};

/*!
  \brief decides one pair, and leaves the rest to the default
*/
class PartialMatcher
    : public PlayerMatcherDefault {
public:
    // the last seen player is the remembered player 5
    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) override
      {
          assignLast( input.seen_.size(), input.memory_, assignment );
          PlayerMatcherDefault::matchSeen( wm, input, assignment );
      }

    // the last heard player is the remembered player 5
    void matchHeard( const WorldModel & wm,
                     const HeardInput & input,
                     Assignment & assignment ) override
      {
          assignLast( input.heard_.size(), input.memory_, assignment );
          PlayerMatcherDefault::matchHeard( wm, input, assignment );
      }

private:
    static
    void assignLast( const std::size_t size,
                     const std::vector< MemoryPlayer > & memory,
                     Assignment & assignment )
      {
          for ( std::size_t m = 0; m < memory.size(); ++m )
          {
              if ( memory[m].player_->unum() == 5 )
              {
                  assignment.assign( size - 1, m );
              }
          }
      }
};

/*!
  \brief assigns all the pairs, including the indexes out of the range
*/
class AllPairsMatcher
    : public PlayerMatcherDefault {
public:
    void matchSeen( const WorldModel &,
                    const SeenInput & input,
                    Assignment & assignment ) override
      {
          assignAll( input.seen_.size(), input.memory_.size(), assignment );
      }

    void matchHeard( const WorldModel &,
                     const HeardInput & input,
                     Assignment & assignment ) override
      {
          assignAll( input.heard_.size(), input.memory_.size(), assignment );
      }

private:
    static
    void assignAll( const std::size_t size,
                    const std::size_t memory_size,
                    Assignment & assignment )
      {
          for ( std::size_t i = 0; i <= size; ++i )
          {
              for ( std::size_t m = 0; m <= memory_size; ++m )
              {
                  assignment.assign( i, m );
              }
          }
      }
};

/*!
  \brief assigns a pair, and then throws an exception
*/
class ThrowingMatcher
    : public PlayerMatcherDefault {
public:
    void matchSeen( const WorldModel &,
                    const SeenInput &,
                    Assignment & assignment ) override
      {
          assignment.assign( 0, 0 );
          throw std::runtime_error( "matchSeen" );
      }

    void matchHeard( const WorldModel &,
                     const HeardInput &,
                     Assignment & assignment ) override
      {
          assignment.assign( 0, 0 );
          throw std::runtime_error( "matchHeard" );
      }
};

/*!
  \brief makes no pair, but sets the default matcher to WorldModel in the call
*/
class ReplacingMatcher
    : public PlayerMatcherDefault {
private:
    WorldModel & M_wm;
    int & M_destroyed_count;

public:
    ReplacingMatcher( WorldModel & wm,
                      int & destroyed_count )
        : M_wm( wm ),
          M_destroyed_count( destroyed_count )
      { }

    ~ReplacingMatcher() override
      {
          ++M_destroyed_count;
      }

    void matchSeen( const WorldModel &,
                    const SeenInput &,
                    Assignment & ) override
      {
          replace();
      }

    void matchHeard( const WorldModel &,
                     const HeardInput &,
                     Assignment & ) override
      {
          replace();
      }

private:
    void replace()
      {
          M_wm.setPlayerMatcher( nullptr );
          CPPUNIT_ASSERT_EQUAL( 0, M_destroyed_count ); // this object still exists
      }
};

/*!
  \brief makes no pair
*/
class NoPairMatcher
    : public PlayerMatcher {
public:
    void matchSeen( const WorldModel &,
                    const SeenInput &,
                    Assignment & ) override
      { }

    void matchHeard( const WorldModel &,
                     const HeardInput &,
                     Assignment & ) override
      { }
};

/*!
  \brief makes no pair of the heard players. matchSeen() is not changed.
*/
class NoHeardPairMatcher
    : public PlayerMatcherDefault {
public:
    void matchHeard( const WorldModel &,
                     const HeardInput &,
                     Assignment & ) override
      { }
};

/*!
  \brief agent that sets the matcher in the constructor or in initImpl()
*/
class MatcherAgent
    : public rcsc::PlayerAgent {
public:
    enum Place {
        NOWHERE,
        CONSTRUCTOR,
        INIT_IMPL,
    };

private:
    const Place M_place;

public:
    const std::shared_ptr< RecordingMatcher > matcher_;

    explicit
    MatcherAgent( const Place place )
        : M_place( place ),
          matcher_( std::make_shared< RecordingMatcher >() )
      {
          if ( M_place == CONSTRUCTOR )
          {
              M_worldmodel.setPlayerMatcher( matcher_ );
          }
      }

    bool initImpl( rcsc::CmdLineParser & cmd_parser ) override
      {
          const bool result = rcsc::PlayerAgent::initImpl( cmd_parser );
          if ( M_place == INIT_IMPL )
          {
              M_worldmodel.setPlayerMatcher( matcher_ );
          }
          return result;
      }

    void actionImpl() override
      { }

    void removeMatcher()
      {
          M_worldmodel.setPlayerMatcher( nullptr );
      }

    /*!
      \brief give a see message to the world model. The exact positions are used.
      \param cycle the current cycle
    */
    void see( const int cycle )
      {
          const rcsc::GameTime current( cycle, 0 );
          if ( cycle == 1 )
          {
              M_worldmodel.setLocalization( std::make_shared< rcsc::test::SceneLocalization >() );
              M_worldmodel.init( "our", LEFT, 7, false, 18.0 );
          }

          rcsc::VisualSensor visual;
          visual.parse( ( "(see " + std::to_string( cycle ) + " ((b) 5 0) ((p \"opp\" 5) 120 0))" ).c_str(),
                        "our", 18.0, current );
          M_worldmodel.updateAfterSee( visual, rcsc::BodySensor(), M_effector, current );
      }
};

/*!
  \brief play the script by the matcher set after the first script
*/
std::string
play( const std::string & before,
      std::shared_ptr< PlayerMatcher > matcher,
      const std::string & script )
{
    PlayerScene scene;
    scene.play( before );
    scene.wm_.setPlayerMatcher( matcher );
    return scene.play( script );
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
    CPPUNIT_TEST( testHeardAssignment );
    CPPUNIT_TEST( testHeardNumber );
    CPPUNIT_TEST( testHeardDistance );
    CPPUNIT_TEST( testHeardGoalie );
    CPPUNIT_TEST( testHeardGoalieDistance );
    CPPUNIT_TEST( testHeardTie );
    CPPUNIT_TEST( testHeardOrder );
    CPPUNIT_TEST( testKeepHeardPairs );
    // matchers set by WorldModel::setPlayerMatcher()
    CPPUNIT_TEST( testCalls );
    CPPUNIT_TEST( testInputs );
    CPPUNIT_TEST( testSetByAgent );
    CPPUNIT_TEST( testExample );
    CPPUNIT_TEST( testPartialMatcher );
    CPPUNIT_TEST( testIllegalPairs );
    CPPUNIT_TEST( testException );
    CPPUNIT_TEST( testReplaceInCall );
    CPPUNIT_TEST( testNoPair );
    CPPUNIT_TEST( testReplaceHeardOnly );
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

    // M8: the result made from the heard players
    void testHeardAssignment()
      {
          const std::vector< Remembered > memory = {
              remember( LEFT, 3, Vector2D( 0.0, 0.0 ), 1 ),
              remember( RIGHT, 5, Vector2D( 0.0, 0.0 ), 1 ),
              remember( NEUTRAL, Unum_Unknown, Vector2D( 0.0, 0.0 ), 1 ),
          };
          PlayerMatcher::HeardInput input
              = create_heard_input( { heard( RIGHT, 5, 0.0, 0.0 ), heard( LEFT, 3, 0.0, 0.0 ) }, memory );
          PlayerMatcher::Assignment assignment( input );

          // no reference to the input is kept
          input.heard_.clear();
          input.memory_.clear();

          CPPUNIT_ASSERT( ! assignment.assign( 0, 0 ) ); // a teammate and an opponent
          CPPUNIT_ASSERT( ! assignment.assign( 1, 1 ) );
          CPPUNIT_ASSERT( ! assignment.assign( 2, 2 ) ); // out of range
          CPPUNIT_ASSERT( ! assignment.assign( 0, 3 ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), assignment.rejectedCount() );
          CPPUNIT_ASSERT_EQUAL( std::string( "- -" ), to_string( 2, assignment ) );

          CPPUNIT_ASSERT( assignment.canAssign( 0, 1 ) );
          CPPUNIT_ASSERT( assignment.canAssign( 1, 0 ) );
          CPPUNIT_ASSERT( assignment.assign( 0, 2 ) );
          CPPUNIT_ASSERT( ! assignment.canAssign( 1, 2 ) );
          CPPUNIT_ASSERT( assignment.assign( 1, 0 ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "2 0" ), to_string( 2, assignment ) );

          // no player
          CPPUNIT_ASSERT_EQUAL( std::string(), match_heard( {}, {} ) );
          CPPUNIT_ASSERT_EQUAL( std::string(), match_heard( {}, memory ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "- -" ), match_heard( { heard( RIGHT, 5, 0.0, 0.0 ), heard_goalie( 1, 45.0, 0.0 ) }, {} ) );
      }

    // M8: the team and the uniform number
    void testHeardNumber()
      {
          const Vector2D pos( 0.0, 0.0 );

          for ( const SideID side : { LEFT, RIGHT } )
          {
              const SideID other_side = ( side == LEFT ? RIGHT : LEFT );

              // the first one that has the number, regardless of the distance
              CPPUNIT_ASSERT_EQUAL( std::string( "3" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) },
                                                 { remember_far( other_side, 5, pos, 1, 10.0 ),
                                                   remember_far( side, Unum_Unknown, pos, 1, 10.0 ),
                                                   remember_far( side, 6, pos, 1, 10.0 ),
                                                   remember_far( side, 5, Vector2D( -50.0, 30.0 ), 0 ),
                                                   remember_far( side, 5, pos, 1, 10.0 ),
                                                   remember_far( NEUTRAL, 5, pos, 1, 10.0 ) } ) );

              // the nearest one is found only from the players of the same team that have no number, and
              // the players of the unknown team
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) },
                                                 { remember_far( other_side, 5, pos, 1, 10.0 ),
                                                   remember_far( other_side, Unum_Unknown, pos, 1, 10.0 ),
                                                   remember_far( side, 6, pos, 1, 10.0 ) } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "1" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) },
                                                 { remember_far( side, Unum_Unknown, Vector2D( 1.0, 0.0 ), 1, 10.0 ),
                                                   remember_far( side, Unum_Unknown, Vector2D( 0.5, 0.0 ), 1, 10.0 ) } ) );

              // the number of the player of the unknown team is not checked
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) }, { remember_far( NEUTRAL, 6, pos, 1, 10.0 ) } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) }, { remember_far( NEUTRAL, 5, Vector2D( 50.0, 0.0 ), 1, 10.0 ) } ) );

              // the goalie is not special
              CPPUNIT_ASSERT_EQUAL( std::string( "1" ),
                                    match_heard( { heard( side, 5, 0.0, 0.0 ) },
                                                 { remember_far( side, 1, pos, 1, 10.0, true ),
                                                   remember_far( side, Unum_Unknown, pos, 1, 10.0, true ) } ) );
          }
      }

    // M8: the limit of the distance
    void testHeardDistance()
      {
          const Vector2D pos( -10.0, 5.0 );

          for ( const SideID memory_side : { LEFT, NEUTRAL } )
          {
              // 1.2 m in each cycle, and 0.06 of the distance from self
              const std::vector< Remembered > memory( 1, remember_far( memory_side, Unum_Unknown, pos, 3, 10.0 ) );
              CPPUNIT_ASSERT_EQUAL( 3, memory.front().player_.posCount() );
              CPPUNIT_ASSERT_DOUBLES_EQUAL( 10.0, memory.front().player_.distFromSelf(), 1.0e-9 );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard( LEFT, 5, -10.0 + 4.19, 5.0 ) }, memory ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, -10.0 + 4.21, 5.0 ) }, memory ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard( LEFT, 5, -10.0, 5.0 - 4.19 ) }, memory ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, -10.0, 5.0 - 4.21 ) }, memory ) );

              // the limit itself is not included
              const std::vector< Remembered > five( 1, remember_far( memory_side, Unum_Unknown, Vector2D( 0.0, 0.0 ), 5 ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard( LEFT, 5, 5.99, 0.0 ) }, five ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, 6.0, 0.0 ) }, five ) );
              const std::vector< Remembered > now( 1, remember_far( memory_side, Unum_Unknown, pos, 0 ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, pos.x, pos.y ) }, now ) );

              // the upper limit, 1000 m
              Remembered forgotten = remember_far( memory_side, Unum_Unknown, Vector2D( 0.0, 0.0 ), 1 );
              forgotten.player_.forget();
              CPPUNIT_ASSERT_EQUAL( NEVER, forgotten.player_.posCount() );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard( LEFT, 5, 999.9, 0.0 ) }, { forgotten } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, 1000.0, 0.0 ) }, { forgotten } ) );

              // the heard position is not valid
              const double nan = std::numeric_limits< double >::quiet_NaN();
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard( LEFT, 5, nan, 0.0 ) }, { forgotten } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                    match_heard( { heard( LEFT, 5, Vector2D::ERROR_VALUE, Vector2D::ERROR_VALUE ) }, { forgotten } ) );
          }
      }

    // M9: the opponent heard as the goalie
    void testHeardGoalie()
      {
          const Vector2D pos( 45.0, 0.0 );

          // the first goalie of the opponents, regardless of the distance, the penalty area, and the number
          CPPUNIT_ASSERT_EQUAL( std::string( "4" ),
                                match_heard( { heard_goalie( 1, 45.0, 0.0 ) },
                                             { remember_far( LEFT, 1, pos, 1, 10.0, true ),
                                               remember_far( RIGHT, Unum_Unknown, pos, 1, 10.0 ),
                                               remember_far( RIGHT, 1, pos, 1, 10.0 ),
                                               remember_far( NEUTRAL, Unum_Unknown, pos, 1, 10.0, true ),
                                               remember_far( RIGHT, 7, Vector2D( -50.0, 30.0 ), 0, 0.0, true ),
                                               remember_far( RIGHT, 1, pos, 1, 10.0, true ) } ) );

          // the opponent that has the number of the goalie is not the goalie
          CPPUNIT_ASSERT_EQUAL( std::string( "-" ),
                                match_heard( { heard_goalie( 1, 45.0, 0.0 ) },
                                             { remember_far( LEFT, Unum_Unknown, pos, 1, 10.0 ),
                                               remember_far( RIGHT, 1, pos, 1, 10.0 ),
                                               remember_far( RIGHT, 2, pos, 1, 10.0 ) } ) );

          // the nearest one, also if the number of the goalie is not known
          for ( const int unum : { 1, int( Unum_Unknown ) } )
          {
              CPPUNIT_ASSERT_EQUAL( std::string( "1" ),
                                    match_heard( { heard_goalie( unum, 45.0, 0.0 ) },
                                                 { remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 1.0 ), 1, 10.0 ),
                                                   remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 0.5 ), 1, 10.0 ),
                                                   remember_far( NEUTRAL, Unum_Unknown, Vector2D( 46.0, 0.0 ), 1, 10.0 ) } ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "1" ),
                                    match_heard( { heard_goalie( unum, 45.0, 0.0 ) },
                                                 { remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 1.0 ), 1, 10.0 ),
                                                   remember_far( NEUTRAL, 3, Vector2D( 45.5, 0.0 ), 1, 10.0 ) } ) );
          }
      }

    // M9: the limit of the distance, and their penalty area
    void testHeardGoalieDistance()
      {
          const rcsc::ServerParam & SP = rcsc::ServerParam::i();
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 1.05, SP.defaultPlayerSpeedMax(), 1.0e-9 );

          const double line_x = SP.theirPenaltyAreaLineX();
          const double half_width = SP.penaltyAreaHalfWidth();

          for ( const SideID memory_side : { RIGHT, NEUTRAL } )
          {
              // 1.05 m in each cycle, and 0.06 of the distance from self
              const std::vector< Remembered > memory( 1, remember_far( memory_side, Unum_Unknown, Vector2D( 45.0, 0.0 ), 3, 10.0 ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard_goalie( 1, 45.0, 3.74 ) }, memory ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "-" ), match_heard( { heard_goalie( 1, 45.0, 3.76 ) }, memory ) );
              // the same player heard with the uniform number
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ), match_heard( { heard( RIGHT, 1, 45.0, 3.76 ) }, memory ) );

              // the remembered position must be in the penalty area. The line is included.
              struct AreaCase {
                  double x_;
                  double y_;
                  bool inside_;
              };
              const AreaCase cases[] = {
                  { line_x, 0.0, true },
                  { line_x - 0.01, 0.0, false },
                  { 45.0, half_width, true },
                  { 45.0, half_width + 0.01, false },
                  { 45.0, -half_width, true },
                  { 45.0, -half_width - 0.01, false },
                  { -45.0, 0.0, false },
              };
              for ( const AreaCase & c : cases )
              {
                  const std::vector< Remembered > player( 1, remember_far( memory_side, Unum_Unknown, Vector2D( c.x_, c.y_ ), 3, 10.0 ) );
                  const std::string message = "(" + std::to_string( c.x_ ) + ", " + std::to_string( c.y_ ) + ")";
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( message,
                                                std::string( c.inside_ ? "0" : "-" ),
                                                match_heard( { heard_goalie( 1, c.x_, c.y_ ) }, player ) );
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( message,
                                                std::string( "0" ),
                                                match_heard( { heard( RIGHT, 1, c.x_, c.y_ ) }, player ) );
              }
          }
      }

    // M8, M9: the remembered players at the same distance. The first one, unlike the seen players.
    void testHeardTie()
      {
          const Vector2D upper( 45.0, -1.0 );
          const Vector2D lower( 45.0, 1.0 );

          for ( const PlayerMatcher::HeardPlayer & h : { heard( RIGHT, 5, 45.0, 0.0 ), heard_goalie( 1, 45.0, 0.0 ) } )
          {
              for ( const SideID side : { RIGHT, NEUTRAL } )
              {
                  CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                        match_heard( { h }, { remember_far( side, Unum_Unknown, upper, 1, 10.0 ),
                                                              remember_far( side, Unum_Unknown, lower, 1, 10.0 ) } ) );
              }
              CPPUNIT_ASSERT_EQUAL( std::string( "0" ),
                                    match_heard( { h }, { remember_far( RIGHT, Unum_Unknown, upper, 1, 10.0 ),
                                                          remember_far( NEUTRAL, Unum_Unknown, lower, 1, 10.0 ) } ) );
          }
      }

    // the heard players are processed one by one
    void testHeardOrder()
      {
          const Remembered near = remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 0.0 ), 1, 10.0 );
          const Remembered far = remember_far( NEUTRAL, Unum_Unknown, Vector2D( 45.0, 1.0 ), 1, 10.0 );

          // the former one takes the nearest one, even if the latter one is nearer
          CPPUNIT_ASSERT_EQUAL( std::string( "0 1 -" ),
                                match_heard( { heard( RIGHT, 5, 45.0, 0.1 ), heard( RIGHT, 6, 45.0, 0.0 ), heard( RIGHT, 7, 45.0, 0.0 ) },
                                             { near, far } ) );

          // the goalie and the other players in the same call
          const Remembered goalie = remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 0.0 ), 1, 10.0, true );
          CPPUNIT_ASSERT_EQUAL( std::string( "0 1" ),
                                match_heard( { heard( RIGHT, 5, 45.0, 0.0 ), heard_goalie( 1, 45.0, 0.0 ) }, { goalie, far } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "0 1" ),
                                match_heard( { heard_goalie( 1, 45.0, 0.0 ), heard( RIGHT, 5, 45.0, 0.0 ) }, { goalie, far } ) );
      }

    // M10: the pairs already in the assignment are kept
    void testKeepHeardPairs()
      {
          const rcsc::WorldModel wm;
          const std::vector< Remembered > memory = {
              remember_far( RIGHT, 5, Vector2D( 45.0, 0.0 ), 1, 10.0 ),
              remember_far( RIGHT, 7, Vector2D( 45.0, 0.0 ), 1, 10.0, true ),
              remember_far( RIGHT, Unum_Unknown, Vector2D( 45.0, 0.0 ), 1, 10.0 ),
              remember_far( NEUTRAL, Unum_Unknown, Vector2D( 45.0, 1.0 ), 1, 10.0 ),
          };
          const PlayerMatcher::HeardInput input
              = create_heard_input( { heard( RIGHT, 5, 45.0, 0.0 ), heard_goalie( 1, 45.0, 0.0 ), heard( RIGHT, 6, -45.0, 0.0 ), heard( RIGHT, 8, -45.0, 0.0 ) },
                                    memory );

          // without them
          {
              PlayerMatcher::Assignment assignment( input );
              PlayerMatcherDefault().matchHeard( wm, input, assignment );
              CPPUNIT_ASSERT_EQUAL( std::string( "0 1 - -" ), to_string( input, assignment ) );
          }

          // the remembered player 5 and the goalie are given to the far players
          PlayerMatcher::Assignment assignment( input );
          CPPUNIT_ASSERT( assignment.assign( 2, 0 ) );
          CPPUNIT_ASSERT( assignment.assign( 3, 1 ) );
          PlayerMatcherDefault().matchHeard( wm, input, assignment );
          CPPUNIT_ASSERT_EQUAL( std::string( "2 3 0 1" ), to_string( input, assignment ) );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 0 ), assignment.rejectedCount() );
      }

    // U1: when the matcher is not called
    void testCalls()
      {
          PlayerScene scene;
          const std::shared_ptr< RecordingMatcher > matcher = std::make_shared< RecordingMatcher >();
          scene.wm_.setPlayerMatcher( matcher );

          // nothing was heard
          scene.play( "o5(20,0)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "see l: o5(20) <\n" ), matcher->take() );

          // nothing was seen
          scene.play( "h16(20,8)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "hear: o5(20)-360 < o5#1\n" ), matcher->take() );

          // no decision
          scene.play( "h16(20,8) skip" );
          CPPUNIT_ASSERT_EQUAL( std::string(), matcher->take() );

          // the fullstate message of the cycle is used
          scene.play( "fo5(20,0) o5(20,0) h16(20,8)" );
          CPPUNIT_ASSERT_EQUAL( std::string(), matcher->take() );

          // the position of self is not valid
          PlayerScene lost;
          lost.localization_->self_pos_valid_ = false;
          lost.wm_.setPlayerMatcher( matcher );
          lost.play( "o5(20,0) h16(20,8)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "hear: o5(20)-360 <\n" ), matcher->take() );
      }

    // U2: the order, the sides, the types, and the reports of the same player
    void testInputs()
      {
          const std::string seen_players = "u(10,0) t(12,0) t3(14,0) o(17,0) o(16,0) o5(18,0)";

          for ( const SideID side : { LEFT, RIGHT } )
          {
              PlayerScene scene( Vector2D( 0.0, 0.0 ), side );
              const std::shared_ptr< RecordingMatcher > matcher = std::make_shared< RecordingMatcher >();
              scene.wm_.setPlayerMatcher( matcher );

              const std::string see = ( side == LEFT ? "see l:" : "see r:" );
              const std::string seen_input = " o5(18) o(16) o(17) t3(14) t(12) u(10) <";
              const std::string memory = " t3#4 t#5 o5#1 o#2 o#3 u#6\n";

              scene.play( seen_players );
              CPPUNIT_ASSERT_EQUAL( see + seen_input + "\n", matcher->take() );
              scene.play( seen_players );
              CPPUNIT_ASSERT_EQUAL( see + seen_input + memory, matcher->take() );

              // the average of the reports of the goalie, and the first report of each number
              scene.play( "h16(18,1,30) h3(14,1) h16(19,1,40) hg(44,0,80) h4(50,0) hg(46,0,100)" );
              CPPUNIT_ASSERT_EQUAL( "hear: og(45)90 <" + memory
                                    + "hear: o5(18)30 t3(14)-360 t4(50)-360 < t3#4 t#5 o5#1 o#2 o#3 og#7 u#6\n",
                                    matcher->take() );
          }

          // the type is never null, even after the cycle without a decision (B3, S20)
          for ( const std::string & script : { std::string( "o9(30,0)" ), std::string( "h20(30,0)" ) } )
          {
              PlayerScene scene;
              const std::shared_ptr< RecordingMatcher > matcher = std::make_shared< RecordingMatcher >();
              scene.wm_.setPlayerMatcher( matcher );
              CPPUNIT_ASSERT_EQUAL( std::string( "o9#1(30,0)?" ), scene.play( "fo9(30,0) skip" ) );
              scene.play( script );
              CPPUNIT_ASSERT_EQUAL( std::string( script == "o9(30,0)" ? "see l: o9(30)" : "hear: o9(30)-360" ) + " < o9#1\n",
                                    matcher->take() );
          }

          // the illegal number is not given (B11)
          {
              const CerrCapture cerr;
              PlayerScene scene;
              const std::shared_ptr< RecordingMatcher > matcher = std::make_shared< RecordingMatcher >();
              scene.wm_.setPlayerMatcher( matcher );
              scene.play( "o12(20,0) t0(30,0)" );
              CPPUNIT_ASSERT_EQUAL( std::string( "see l: o(20) t(30) <\n" ), matcher->take() );
          }
      }

    // U3: the matcher can be set in the constructor or initImpl() of the agent. null is the default.
    void testSetByAgent()
      {
          for ( const MatcherAgent::Place place : { MatcherAgent::NOWHERE, MatcherAgent::CONSTRUCTOR, MatcherAgent::INIT_IMPL } )
          {
              MatcherAgent agent( place );
              const char * argv[] = { "test" };
              rcsc::CmdLineParser cmd_parser( 1, argv );
              CPPUNIT_ASSERT( agent.init( cmd_parser ) );

              PlayerObject::reset_player_count();
              agent.see( 1 );
              CPPUNIT_ASSERT_EQUAL( std::string( place == MatcherAgent::NOWHERE ? "" : "see l: o5(20) <\n" ), agent.matcher_->take() );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), agent.world().opponentObjects().size() );

              agent.removeMatcher();
              agent.see( 2 );
              CPPUNIT_ASSERT_EQUAL( std::string(), agent.matcher_->take() );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), agent.world().opponentObjects().size() );
          }

          // null is the default, not "no matcher"
          const std::string before = "o5(20,0) o(24,0) t(30,0) u(40,0)";
          const std::string script = "o5(21,0) o(24.5,0) t(30.5,0) o(40.5,0) h3(30,0)";
          const std::string expected = play( before, std::make_shared< PlayerMatcherDefault >(), script );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(30.5,0)h0 o5#1(21,0) o#2(24.5,0) o#4(40.5,0)" ), expected );

          PlayerScene scene;
          scene.wm_.setPlayerMatcher( std::make_shared< NoPairMatcher >() );
          scene.wm_.setPlayerMatcher( nullptr );
          scene.play( before );
          CPPUNIT_ASSERT_EQUAL( expected, scene.play( script ) );
      }

    // U4: the example makes different pairs from the default
    void testExample()
      {
          const std::shared_ptr< PlayerMatcher > example = std::make_shared< ShortestPairFirstMatcher >();
          const std::string before = "o(20,0) o(22,0)";
          const std::string script = "o(21.1,0) o(22.5,0)";

          // The first seen player takes the nearest one (0.9 m), and 2.5 m is left for the other.
          CPPUNIT_ASSERT_EQUAL( std::string( "o#2(21.1,0) o#1(22.5,0)" ), play( before, nullptr, script ) );
          // The pair of 0.5 m is the first, and 1.1 m is left.
          CPPUNIT_ASSERT_EQUAL( std::string( "o#1(21.1,0) o#2(22.5,0)" ), play( before, example, script ) );

          // the same number is before the distance
          CPPUNIT_ASSERT_EQUAL( std::string( "o6#2(20,0) o5#1(22,0)" ), play( "o5(20,0) o6(22,0)", example, "o5(22,0) o6(20,0)" ) );

          // the heard players are matched by the default
          CPPUNIT_ASSERT_EQUAL( play( before, nullptr, "h16(20,0) h3(40,0)" ), play( before, example, "h16(20,0) h3(40,0)" ) );
      }

    // U5: some of the pairs are given to the default
    void testPartialMatcher()
      {
          const std::shared_ptr< PlayerMatcher > partial = std::make_shared< PartialMatcher >();

          const std::string before = "o5(25,0) o6(30,0) t3(40,0)";
          const std::string see = "o(25,0) o(30,0) t3(40,0) u(60,0)";
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(40,0) o5#1(25,0) o6#2(30,0) u#4(60,0)" ), play( before, nullptr, see ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(40,0) o#4(25,0) o6#2(30,0) o5#1(60,0)" ), play( before, partial, see ) );

          const std::string hear = "h17(30,8) h18(60,8)";
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(40,0)s1 o5#1(25,0)s1 o6#2(30,8)s1h0 o7#4(60,8)s1000h0" ), play( before, nullptr, hear ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(40,0)s1 o7#1(60,8)s1h0 o6#2(30,8)s1h0" ), play( before, partial, hear ) );
      }

    // U6: the legal pairs are used, and the illegal pairs are reported in one line for each call
    void testIllegalPairs()
      {
          const std::string before = "o5(20,0) t3(30,0) u(40,0)";
          const std::shared_ptr< PlayerMatcher > all_pairs = std::make_shared< AllPairsMatcher >();
          const std::string error = "our : 7 [2, 0] ***ERROR*** (WorldModel::";

          {
              const CerrCapture cerr;
              CPPUNIT_ASSERT_EQUAL( std::string( "t3#2(70,0) o5#1(60,0) u#3(80,0)" ), play( before, all_pairs, "o(60,0) t(70,0) u(80,0)" ) );
              CPPUNIT_ASSERT_EQUAL( error + "updateSeenPlayers) 13 illegal pair(s) assigned by the player matcher were ignored.\n", cerr.str() );
          }
          {
              const CerrCapture cerr;
              play( before, all_pairs, "h17(60,0) h4(70,0) hg(45,0)" );
              CPPUNIT_ASSERT_EQUAL( error + "updateHeardPlayers) 7 illegal pair(s) assigned by the player matcher were ignored.\n"
                                    + error + "updateHeardPlayers) 10 illegal pair(s) assigned by the player matcher were ignored.\n",
                                    cerr.str() );
          }
          {
              const CerrCapture cerr;
              play( before, nullptr, "o(60,0) t(70,0) u(80,0) h17(60,0) h4(70,0) hg(45,0)" );
              CPPUNIT_ASSERT_EQUAL( std::string(), cerr.str() );
          }
      }

    // U7: the players are not changed by the call that threw an exception
    void testException()
      {
          const std::string before = "o5(20,0) t3(30,0) u(40,0)";
          const std::string expected = play( before, nullptr, "sense skip" );

          for ( const std::string & script : { std::string( "o5(21,0) o6(31,0) skip" ), std::string( "h16(21,0) h17(31,0)" ) } )
          {
              PlayerScene scene;
              scene.play( before );
              const PlayerObject * opponent = &scene.wm_.opponentObjects().front();
              scene.wm_.setPlayerMatcher( std::make_shared< ThrowingMatcher >() );
              CPPUNIT_ASSERT_THROW( scene.play( script ), std::runtime_error );
              CPPUNIT_ASSERT_EQUAL( expected, scene.players() );
              CPPUNIT_ASSERT( opponent == &scene.wm_.opponentObjects().front() );

              // WorldModel can be used after that
              scene.wm_.setPlayerMatcher( nullptr );
              CPPUNIT_ASSERT_EQUAL( std::string( "t3#2(31,0) o5#1(21,0) u#3(40,0)s2" ), scene.play( "o5(21,0) t3(31,0)" ) );
          }
      }

    // U8: the matcher exists until it returns, and the new one is used from the next call
    void testReplaceInCall()
      {
          for ( const std::string & script : { std::string( "o5(20,0)" ), std::string( "h16(20,0)" ) } )
          {
              int destroyed_count = 0;
              PlayerScene scene;
              scene.play( "o5(20,0)" );
              scene.wm_.setPlayerMatcher( std::make_shared< ReplacingMatcher >( scene.wm_, destroyed_count ) );
              scene.play( script );
              CPPUNIT_ASSERT_EQUAL( 1, destroyed_count );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), scene.wm_.opponentObjects().size() ); // no pair
              scene.play( script );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), scene.wm_.opponentObjects().size() ); // the default
          }
      }

    // U9: no pair is made. The see messages arrive also after the decision. (B1, B4)
    void testNoPair()
      {
          const CerrCapture cerr; // WorldModel reports the second see message of each cycle
          PlayerScene scene;
          scene.wm_.setPlayerMatcher( std::make_shared< NoPairMatcher >() );

          std::string players = "o1g(50,0) ";
          for ( int i = 2; i <= 11; ++i )
          {
              players += 'o' + std::to_string( i ) + '(' + std::to_string( 3 * i ) + ",5) ";
          }
          for ( int i = 0; i < 100; ++i )
          {
              scene.play( players + "h16(20,0) h3(30,0) hg(45,0) decide see " + players );
              const std::size_t size = ( scene.wm_.teammateObjects().size()
                                         + scene.wm_.opponentObjects().size()
                                         + scene.wm_.unknownPlayerObjects().size() );
              CPPUNIT_ASSERT( 11 <= size );
              CPPUNIT_ASSERT( size <= 25 );
          }
      }

    // U10: only matchHeard() is replaced
    void testReplaceHeardOnly()
      {
          const std::shared_ptr< PlayerMatcher > matcher = std::make_shared< NoHeardPairMatcher >();
          const std::string before = "o5(20,0) o(24,0) t3(30,0) u(40,0)";
          const std::string see = "o5(21,0) o(24.5,0) t(30.5,0) o(40.5,0)";
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(30.5,0) o5#1(21,0) o#2(24.5,0) o#4(40.5,0)" ), play( before, matcher, see ) );

          CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(25,8)s1h0" ), play( "o5(25,0)", nullptr, "h16(25,8)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(25,0)s1 o5#2(25,8)s1000h0" ), play( "o5(25,0)", matcher, "h16(25,8)" ) );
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
