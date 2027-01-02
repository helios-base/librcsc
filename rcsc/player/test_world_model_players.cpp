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

// The players that WorldModel has after the messages of each cycle.
// The scripts are described in detail/test_player_scene.h.
// The expected values are those of the matching before it is separated from
// WorldModel, including its quirks (Q1-Q4). Do not change them in the
// refactoring. (docs/plan/2027-01-01-00_player-matcher.md 2.2, 2.3, 4.1, S10)
// The cases of the fixed bugs (B1-B11) are at the end. (2.4, 4.2, 4.5)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "detail/test_player_scene.h"

#include <rcsc/common/detail/test_support.h>
#include <rcsc/common/player_type.h>
#include <rcsc/common/server_param.h>

#include <cppunit/extensions/HelperMacros.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <vector>

using rcsc::PlayerObject;
using rcsc::PlayerType;
using rcsc::PlayerTypeSet;
using rcsc::ServerParam;
using rcsc::Vector2D;
using rcsc::test::CerrCapture;
using rcsc::test::PlayerScene;
using rcsc::test::SceneLocalization;

namespace {

struct Case {
    const char * script;
    const char * expected;
};

struct OrderCase {
    const char * before;
    std::vector< std::string > messages; // given in all the orders
    const char * after;
    const char * expected;
};

// 10 teammates (the numbers except for self, 7), 11 opponents, and 6 unknown players
const std::string TEAMMATES = "t1(15,20) t2(20,20) t3(25,20) t4(30,20) t5(35,20) t6(40,20) t8(50,20) t9(55,20) t10(60,20) t11(65,20) ";
const std::string OPPONENTS = "o1(15,-20) o2(20,-20) o3(25,-20) o4(30,-20) o5(35,-20) o6(40,-20) o7(45,-20) o8(50,-20) o9(55,-20) o10(60,-20) o11(65,-20) ";
const std::string UNKNOWNS = "u(15,0) u(20,0) u(25,0) u(30,0) u(35,0) u(40,0) ";

}

/*-------------------------------------------------------------------*/
/*!
  \class WorldModelPlayersTest
*/
class WorldModelPlayersTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( WorldModelPlayersTest );
    // matching of the seen players
    CPPUNIT_TEST( testSeenNumber );
    CPPUNIT_TEST( testSeenDistance );
    CPPUNIT_TEST( testSeenDistanceOfType );
    CPPUNIT_TEST( testSeenHeardPosition );
    CPPUNIT_TEST( testSeenTie );
    CPPUNIT_TEST( testSeenSide );
    CPPUNIT_TEST( testSeenOrder );
    CPPUNIT_TEST( testSeenList );
    CPPUNIT_TEST( testSeenOverflow );
    CPPUNIT_TEST( testSeenFailure );
    CPPUNIT_TEST( testSeenGuessedNumber );
    CPPUNIT_TEST( testSeenTypeAndGhost );
    CPPUNIT_TEST( testSeenPlayerRand );
    CPPUNIT_TEST( testSeenValues );
    CPPUNIT_TEST( testSeenLocalization );
    CPPUNIT_TEST( testSeenObject );
    // matching of the heard players
    CPPUNIT_TEST( testHeardNumber );
    CPPUNIT_TEST( testHeardDistance );
    CPPUNIT_TEST( testHeardList );
    CPPUNIT_TEST( testHeardSeveral );
    CPPUNIT_TEST( testHeardGoalie );
    CPPUNIT_TEST( testHeardGoalieArea );
    CPPUNIT_TEST( testHeardIgnored );
    CPPUNIT_TEST( testHeardBody );
    CPPUNIT_TEST( testHeardType );
    CPPUNIT_TEST( testHeardGuessedNumber );
    CPPUNIT_TEST( testHeardSeveralGuessedNumber );
    CPPUNIT_TEST( testHeardGuessedGoalie );
    CPPUNIT_TEST( testHeardTypeOfNumber );
    CPPUNIT_TEST( testRightSide );
    // order of the messages
    CPPUNIT_TEST( testOrder );
    CPPUNIT_TEST( testHeardBall );
    CPPUNIT_TEST( testLateSee );
    CPPUNIT_TEST( testNoDecision );
    CPPUNIT_TEST( testCardAndFullstate );
    CPPUNIT_TEST( testKickable );
    // fixed bugs
    CPPUNIT_TEST( testManyGoalies );
    CPPUNIT_TEST( testNewPlayer );
    CPPUNIT_TEST( testNoPlayerType );
    CPPUNIT_TEST( testLostKickable );
    CPPUNIT_TEST( testHeardGoalieOfUnknownPlayers );
    CPPUNIT_TEST( testId );
    CPPUNIT_TEST( testSeenVelCount );
    CPPUNIT_TEST( testLostKickableByFullstate );
    CPPUNIT_TEST( testUnregisteredType );
    CPPUNIT_TEST( testNewPlayerVelocity );
    CPPUNIT_TEST( testIllegalNumber );
    CPPUNIT_TEST_SUITE_END();

private:

    void check( const std::vector< Case > & cases,
                const Vector2D & self_pos = Vector2D( 0.0, 0.0 ),
                const rcsc::SideID our_side = rcsc::LEFT )
      {
          for ( const Case & c : cases )
          {
              PlayerScene scene( self_pos, our_side );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( c.script, std::string( c.expected ), scene.play( c.script ) );
          }
      }

    void checkIds( const std::string & expected,
                   const std::string & script )
      {
          PlayerScene scene;
          scene.play( script );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( script, expected, scene.ids() );
      }

    void checkOrders( const std::vector< OrderCase > & cases )
      {
          for ( OrderCase c : cases )
          {
              std::sort( c.messages.begin(), c.messages.end() );
              do
              {
                  std::string script = std::string( c.before ) + " | ";
                  for ( const std::string & m : c.messages ) script += m + ' ';
                  script += c.after;

                  PlayerScene scene;
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( script, std::string( c.expected ), scene.play( script ) );
              }
              while ( std::next_permutation( c.messages.begin(), c.messages.end() ) );
          }
      }

    static
    std::vector< const PlayerObject * > objects( const PlayerScene & scene )
      {
          std::vector< const PlayerObject * > result;
          for ( const PlayerObject::List * players : { &scene.wm_.teammateObjects(), &scene.wm_.opponentObjects(), &scene.wm_.unknownPlayerObjects() } )
          {
              for ( const PlayerObject & p : *players ) result.push_back( &p );
          }
          return result;
      }

    // the velocity, body, face, and arm (value/count), the kick, and the count of the tackle
    static
    std::string values( const PlayerScene & scene )
      {
          std::string result;
          for ( const PlayerObject * p : objects( scene ) )
          {
              char buf[160];
              std::snprintf( buf, sizeof( buf ), "%g/%d %g/%d %g/%d %g/%d %d %d, ",
                             p->vel().x, p->velCount(), p->body().degree(), p->bodyCount(), p->face().degree(), p->faceCount(),
                             p->pointtoAngle().degree(), p->pointtoCount(), p->isKicking() ? 1 : 0, p->tackleCount() );
              result += buf;
          }
          return result;
      }

    // the type that has the largest kickable area. Call it after generate().
    static
    const PlayerType & largestType()
      {
          const PlayerType * result = PlayerTypeSet::i().get( rcsc::Hetero_Default );
          const double default_area = result->kickableArea();
          for ( const PlayerTypeSet::Map::value_type & t : PlayerTypeSet::i().playerTypeMap() )
          {
              if ( result->kickableArea() < t.second.kickableArea() ) result = &t.second;
          }
          CPPUNIT_ASSERT( default_area + 0.05 < result->kickableArea() );
          return *result;
      }

public:

    // Only the default type is used, unless the test generates the other types.
    // (The fastest type is used for the opponents without the number and the players of the unknown team.)
    void setUp() override
      {
          PlayerTypeSet::instance().clear();
      }

    void testSeenNumber()
      {
          check( {
              // the distance is not checked if the number is the same
              { "o5(20,0) t3(20,10) | o5(90,30) t3(80,-40)", "t3#2(80,-40) o5#1(90,30)" },
              { "o5(20,0) | o5(90,30) o(20,0)", "o5#1(90,30) o#2(20,0)" },
              // never the other team
              { "o5(20,0) | t5(20,0)", "t5#2(20,0) o5#1(20,0)s1" },
              // never the other number
              { "o5(20,0) | o6(20,0)", "o5#1(20,0)s1 o6#2(20,0)" },
              { "t5(20,0) | t6(20,0)", "t5#1(20,0)s1 t6#2(20,0)" },
              { "o5(20,0) o(21,0) | o6(20,0)", "o5#1(20,0)s1 o6#2(20,0)" },
              // the number is not seen, or is seen now
              { "o5(20,0) | o(20,0)", "o5#1(20,0)" },
              { "t5(20,0) | t(20,0)", "t5#1(20,0)" },
              { "o(20,0) | o5(20,0)", "o5#1(20,0)" },
              { "t(20,0) | t5(20,0)", "t5#1(20,0)" },
          } );
      }

    // the limit: 1.0 (speed) * 1.1 * n cycles + 1.0 + 0.25 (error of the distance) * 2.0
    void testSeenDistance()
      {
          check( {
              { "o(20,0) | o(22.59,0)", "o#1(22.59,0)" },
              { "o(20,0) | o(22.61,0)", "o#1(20,0)s1 o#2(22.61,0)" },
              { "t(20,0) | t(22.59,0)", "t#1(22.59,0)" },
              { "t(20,0) | t(22.61,0)", "t#1(20,0)s1 t#2(22.61,0)" },
              { "u(20,0) | o(22.59,0)", "o#1(22.59,0)" },
              { "u(20,0) | o(22.61,0)", "o#2(22.61,0) u#1(20,0)s1" },
              { "u(20,0) | t(22.59,0)", "t#1(22.59,0)" },
              { "u(20,0) | t(22.61,0)", "t#2(22.61,0) u#1(20,0)s1" },
              { "o(20,0) | u(22.59,0)", "o#1(22.59,0)" },
              { "o(20,0) | u(22.61,0)", "o#1(20,0)s1 u#2(22.61,0)" },
              { "t(20,0) | u(22.59,0)", "t#1(22.59,0)" },
              { "t(20,0) | u(22.61,0)", "t#1(20,0)s1 u#2(22.61,0)" },
              { "u(20,0) | u(22.59,0)", "u#1(22.59,0)" },
              { "u(20,0) | u(22.61,0)", "u#2(22.61,0) u#1(20,0)s1" },
              // 4 cycles
              { "o(20,0) | x3 | o(25.89,0)", "o#1(25.89,0)" },
              { "o(20,0) | x3 | o(25.91,0)", "o#1(20,0)s4 o#2(25.91,0)" },
              { "t(20,0) | x3 | t(25.89,0)", "t#1(25.89,0)" },
              { "t(20,0) | x3 | t(25.91,0)", "t#1(20,0)s4 t#2(25.91,0)" },
              { "u(20,0) | x3 | o(25.91,0)", "o#2(25.91,0) u#1(20,0)s4" },
              { "u(20,0) | x3 | t(25.91,0)", "t#2(25.91,0) u#1(20,0)s4" },
              { "o(20,0) | x3 | u(25.91,0)", "o#1(20,0)s4 u#2(25.91,0)" },
              { "t(20,0) | x3 | u(25.91,0)", "t#1(20,0)s4 u#2(25.91,0)" },
              { "u(20,0) | x3 | u(25.91,0)", "u#2(25.91,0) u#1(20,0)s4" },
              // more than 10 m is possible (Q3)
              { "o(20,0) | x11 | o(32,0)", "o#1(32,0)" },
              { "t(20,0) | x11 | t(32,0)", "t#1(32,0)" },
              { "u(20,0) | x11 | o(32,0)", "o#1(32,0)" },
              { "u(20,0) | x11 | t(32,0)", "t#1(32,0)" },
              { "o(20,0) | x11 | u(32,0)", "o#1(32,0)" },
              { "t(20,0) | x11 | u(32,0)", "t#1(32,0)" },
              { "u(20,0) | x11 | u(32,0)", "u#1(32,0)" },
              // just the limit is possible (10 cycles: 12.5, without a rounding error)
              { "o(20,0) | x9 | o(20,12.5)", "o#1(20,12.5)" },
              { "t(20,0) | x9 | t(20,12.5)", "t#1(20,12.5)" },
              { "u(20,0) | x9 | o(20,12.5)", "o#1(20,12.5)" },
              { "u(20,0) | x9 | t(20,12.5)", "t#1(20,12.5)" },
              { "o(20,0) | x9 | u(20,12.5)", "o#1(20,12.5)" },
              { "t(20,0) | x9 | u(20,12.5)", "t#1(20,12.5)" },
              { "u(20,0) | x9 | u(20,12.5)", "u#1(20,12.5)" },
              // from the last seen position (21,0), not from pos() moved by the velocity (21.4,0)
              { "o(20,0) | o(21,0) | o(23.61,0)", "o#1(21.4,0)s1 o#2(23.61,0)" },
              { "t(20,0) | t(21,0) | t(23.61,0)", "t#1(21.4,0)s1 t#2(23.61,0)" },
              { "u(20,0) | u(21,0) | o(23.61,0)", "o#2(23.61,0) u#1(21.4,0)s1" },
              { "u(20,0) | u(21,0) | t(23.61,0)", "t#2(23.61,0) u#1(21.4,0)s1" },
              { "o(20,0) | o(21,0) | u(23.61,0)", "o#1(21.4,0)s1 u#2(23.61,0)" },
              { "t(20,0) | t(21,0) | u(23.61,0)", "t#1(21.4,0)s1 u#2(23.61,0)" },
              { "u(20,0) | u(21,0) | u(23.61,0)", "u#2(23.61,0) u#1(21.4,0)s1" },
          } );
      }

    void testSeenDistanceOfType()
      {
          PlayerTypeSet::instance().generate( 5 );

          // the type is used from the next cycle
          checkOrders( {
              { "o5(20,0)", { "sense", "type:o5=3", "o(22.59,0)" }, "", "o5#1(22.59,0)" },
              { "o5(20,0)", { "sense", "type:o5=3", "o(22.61,0)" }, "", "o5#1(20,0)s1 o#2(22.61,0)" },
          } );

          // The opponents without the number and the players of the unknown team have the fastest type (-1).
          struct TypeCase {
              const char * before;
              const char * after;
              int type;
              const char * inside; // ids() if the distance is in the limit
              const char * outside;
          };
          const std::vector< TypeCase > cases = {
              { "o5", "o", 3, "/ 1 / ", "/ 1 2 / " },
              { "t3", "t", 4, "1 / / ", "1 2 / / " },
              { "u", "o", -1, "/ 1 / ", "/ 2 / 1 " },
              { "u", "t", -1, "1 / / ", "2 / / 1 " },
              { "o5", "u", 3, "/ 1 / ", "/ 1 / 2 " },
              { "t3", "u", 4, "1 / / ", "1 / / 2 " },
              { "u", "u", -1, "/ / 1 ", "/ / 2 1 " },
              { "o", "u", -1, "/ 1 / ", "/ 1 / 2 " },
          };
          for ( const TypeCase & c : cases )
          {
              for ( const double margin : { -0.01, 0.01 } )
              {
                  PlayerScene scene; // the fastest type is decided here
                  scene.wm_.setTheirPlayerType( 5, 3 );
                  scene.wm_.setOurPlayerType( 3, 4 );
                  const double d = PlayerTypeSet::i().get( c.type )->realSpeedMax() * 1.1 * 5 + 1.5 + margin;
                  const std::string script = std::string( c.before ) + "(20,0) | x4 | " + c.after + "(" + std::to_string( 20.0 + d ) + ",0)";
                  scene.play( script );
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( script, std::string( margin < 0.0 ? c.inside : c.outside ), scene.ids() );
              }
          }
      }

    // The newer one of the seen position and the heard position is used.
    // The error of the heard position is 2.0.
    void testSeenHeardPosition()
      {
          check( {
              // heard after seen
              { "o5(20,0) | h16(20,8) | o(20,0)", "o5#1(20,0)s2h1 o#2(20,0)" },
              { "o5(20,0) | h16(20,8) | o(20,12.59)", "o5#1(20,12.59)h1" },
              { "o5(20,0) | h16(20,8) | o(20,12.61)", "o5#1(20,0)s2h1 o#2(20,12.61)" },
              { "t3(20,0) | h3(20,8) | t(20,0)", "t3#1(20,0)s2h1 t#2(20,0)" },
              { "t3(20,0) | h3(20,8) | t(20,12.59)", "t3#1(20,12.59)h1" },
              { "t3(20,0) | h3(20,8) | t(20,12.61)", "t3#1(20,0)s2h1 t#2(20,12.61)" },
              { "o5(20,0) | h16(20,8) | u(20,0)", "o5#1(20,0)s2h1 u#2(20,0)" },
              { "o5(20,0) | h16(20,8) | u(20,12.59)", "o5#1(20,12.59)h1" },
              { "o5(20,0) | h16(20,8) | u(20,12.61)", "o5#1(20,0)s2h1 u#2(20,12.61)" },
              { "t3(20,0) | h3(20,8) | u(20,0)", "t3#1(20,0)s2h1 u#2(20,0)" },
              { "t3(20,0) | h3(20,8) | u(20,12.59)", "t3#1(20,12.59)h1" },
              { "t3(20,0) | h3(20,8) | u(20,12.61)", "t3#1(20,0)s2h1 u#2(20,12.61)" },
              // seen and heard in the same cycle. Only the pair of a teammate and
              // a player without the side uses the heard position (Q1).
              { "o5(20,0) h16(20,8) | o(20,0)", "o5#1(20,0)h1" },
              { "o5(20,0) h16(20,8) | o(20,8)", "o5#1(20,0)s1h1 o#2(20,8)" },
              { "t3(20,0) h3(20,8) | t(20,0)", "t3#1(20,0)h1" },
              { "t3(20,0) h3(20,8) | t(20,8)", "t3#1(20,0)s1h1 t#2(20,8)" },
              { "o5(20,0) h16(20,8) | u(20,0)", "o5#1(20,0)h1" },
              { "o5(20,0) h16(20,8) | u(20,8)", "o5#1(20,0)s1h1 u#2(20,8)" },
              { "t3(20,0) h3(20,8) | u(20,0)", "t3#1(20,0)s1h1 u#2(20,0)" },
              { "t3(20,0) h3(20,8) | u(20,8)", "t3#1(20,8)h1" },
              // seen after heard
              { "h16(20,8) | o5(20,0) | o(20,8)", "o5#1(20,0)s1h2 o#2(20,8)" },
              { "h3(20,8) | t3(20,0) | t(20,8)", "t3#1(20,0)s1h2 t#2(20,8)" },
              { "h16(20,8) | o5(20,0) | u(20,8)", "o5#1(20,0)s1h2 u#2(20,8)" },
              { "h3(20,8) | t3(20,0) | u(20,8)", "t3#1(20,0)s1h2 u#2(20,8)" },
              // never seen
              { "h16(20,0) | o(20,4.59)", "o5#1(20,4.59)h1" },
              { "h3(20,0) | t(20,4.59)", "t3#1(20,4.59)h1" },
              { "h16(20,0) | u(20,4.59)", "o5#1(20,4.59)h1" },
              { "h3(20,0) | u(20,4.59)", "t3#1(20,4.59)h1" },
          } );
      }

    void testSeenTie()
      {
          check( {
              // the first one in the list
              { "u(20,1) u(20,-1) | o(20,0)", "o#1(20,0) u#2(20,-1)s1" },
              { "u(20,1) u(20,-1) | t(20,0)", "t#1(20,0) u#2(20,-1)s1" },
              { "u(20,1) u(20,-1) | u(20,0)", "u#1(20,0) u#2(20,-1)s1" },
              { "o5(20,1) o6(20,-1) | o(20,0)", "o6#2(20,-1)s1 o5#1(20,0)" },
              { "o5(20,1) o6(20,-1) | u(20,0)", "o6#2(20,-1)s1 o5#1(20,0)" },
              { "t3(20,1) t4(20,-1) | t(20,0)", "t4#2(20,-1)s1 t3#1(20,0)" },
              { "t3(20,1) t4(20,-1) | u(20,0)", "t4#2(20,-1)s1 t3#1(20,0)" },
              // in two lists: a new player (Q2)
              { "o5(20,1) u(20,-1) | o(20,0)", "o5#1(20,1)s1 o#3(20,0) u#2(20,-1)s1" },
              { "t3(20,1) u(20,-1) | t(20,0)", "t3#1(20,1)s1 t#3(20,0) u#2(20,-1)s1" },
              { "o5(20,1) t3(20,-1) | u(20,0)", "t3#2(20,-1)s1 o5#1(20,1)s1 u#3(20,0)" },
              { "o5(20,1) u(20,-1) | u(20,0)", "o5#1(20,1)s1 u#3(20,0) u#2(20,-1)s1" },
              { "t3(20,1) u(20,-1) | u(20,0)", "t3#1(20,1)s1 u#3(20,0) u#2(20,-1)s1" },
              { "o5(20,1) t3(20,-1) u(21,0) | u(20,0)", "t3#2(20,-1)s1 o5#1(20,1)s1 u#4(20,0) u#3(21,0)s1" },
              // one of the two lists has a nearer one after the same distance
              { "o5(20,1) u(20,-1) u(20.5,0) | o(20,0)", "o5#1(20,1)s1 o#3(20,0) u#2(20,-1)s1" },
              // the third list has a nearer one
              { "o5(20,1) t3(20,-1) u(20.5,0) | u(20,0)", "t3#2(20,-1)s1 o5#1(20,1)s1 u#3(20,0)" },
              { "o5(20,0.5) t3(20,-1) u(21,0) | u(20,0)", "t3#2(20,-1)s1 o5#1(20,0) u#3(21,0)s1" },
          } );
      }

    void testSeenSide()
      {
          check( {
              { "u(20,0) | o(21,0)", "o#1(21,0)" },
              { "u(20,0) | o5(21,0)", "o5#1(21,0)" },
              { "u(20,0) | t(21,0)", "t#1(21,0)" },
              { "u(20,0) | t3(21,0)", "t3#1(21,0)" },
              { "u(20,0) o(21,0) | o(20.4,0)", "o#1(21,0)s1 o#2(20.4,0)" },
              { "t3(20,0) | u(21,0)", "t3#1(21,0)" },
              { "o5(20,0) | u(21,0)", "o5#1(21,0)" },
              { "u(20,0) | u(21,0)", "u#1(21,0)" },
              // the velocity (0.4,0) is given by the matched player
              { "t3(20,0) | u(21,0) | see", "t3#1(21.4,0)s1" },
              { "o5(20,0) | u(21,0) | see", "o5#1(21.4,0)s1" },
              { "u(20,0) | u(21,0) | see", "u#1(21.4,0)s1" },
              { "t3(20,0) o5(22,0) u(24,0) | u(20.1,0) u(22.1,0) u(24.1,0)", "t3#2(20.1,0) o5#1(22.1,0) u#3(24.1,0)" },
          } );
      }

    // o5, o, t3, t, u. The nearest player from self is the first in each of them.
    void testSeenOrder()
      {
          check( {
              { "u(20,0) | o(20,0) o5(21,0)", "o5#1(21,0) o#2(20,0)" },
              { "u(20,0) | t3(20,0) o(21,0)", "t3#2(20,0) o#1(21,0)" },
              { "u(20,0) | t(20,0) t3(21,0)", "t3#1(21,0) t#2(20,0)" },
              { "u(20,0) | u(20,0) t(21,0)", "t#1(21,0) u#2(20,0)" },
              { "o(20,0) | o(20,0) o(19,0)", "o#1(19,0) o#2(20,0)" },
              { "t(20,0) | t(20,0) t(19,0)", "t#1(19,0) t#2(20,0)" },
              // the nearest one is already taken, and the other one is out of the limit: a new player
              { "o(20,0) o(22,0) | o(21.1,0) o(22.9,0)", "o#1(20,0)s1 o#2(21.1,0) o#3(22.9,0)" },
          } );
      }

    void testSeenList()
      {
          checkIds( "/ 1 2 / ", "o5(20,0) o6(30,0) | o5(20,0) o6(30,0)" );
          // id() is given in the order of the matching
          const std::string first = "u(10,20) t(12,20) t3(14,20) o(16,20) o5(18,20) o6(17,20)";
          const std::string second = " | o5(18,20) t8(60,20) u(70,0) o9(70,20)";
          checkIds( "4 5 / 1 2 3 / 6 ", first );
          // the players seen now are the last of the teammates and the opponents, and the first of the unknown players
          checkIds( "4 5 8 / 1 3 2 7 / 9 6 ", first + second );
          checkIds( "5 8 4 / 3 2 7 1 / 9 6 ", first + second + " | o6(18,20) t3(14,20)" );
          checkIds( "/ / 4 2 1 3 ", "u(20,0) u(30,0) u(40,0) | x1 | u(30,0) | u(60,0)" );

          check( {
              // the new players and the matched players are added in the order of the matching
              { "o5(20,0) t3(20,20) | o6(10,0) o5(20,0) t4(10,20) t3(20,20)", "t4#4(10,20) t3#2(20,20) o6#3(10,0) o5#1(20,0)" },
              // the players are forgotten after 30 cycles
              { "o5(20,0) t3(20,5) u(20,-5) | x29", "t3#2(20,5)s29 o5#1(20,0)s29 u#3(20,-5)s29" },
              { "o5(20,0) t3(20,5) u(20,-5) | x30", "" },
          } );

          // self moves
          PlayerScene moved;
          moved.play( "o5(20,0) t(30,0)" );
          moved.localization_->self_pos_.assign( 10.0, 0.0 );
          CPPUNIT_ASSERT_EQUAL( std::string( "t#2(30,0) o5#1(20,0)" ), moved.play( "o5(20,0) t(30,0)" ) );
      }

    void testSeenOverflow()
      {
          // 10 teammates. A player with the number is not removed before a player without it, even if the latter is seen now.
          checkIds( "1 2 3 4 5 6 7 8 9 10 / / ", TEAMMATES + "| t(20,-20)" );
          checkIds( "1 2 4 5 6 7 8 9 10 3 / / ", TEAMMATES + "| t3(25,20) t(20,-20)" );
          checkIds( "3 4 5 6 7 8 9 10 11 12 / / ", "t(20,-20) t(30,-20) | " + TEAMMATES );
          // 11 opponents
          checkIds( "/ 1 2 3 4 5 6 7 8 9 10 11 / ", OPPONENTS + "| o(20,0)" );
          checkIds( "/ 5 6 7 8 9 10 11 12 13 14 15 / ",
                    "o(15,20) o(20,20) o(25,20) o(30,20) | o(35,20) o(40,20) o(45,20) o(50,20) |"
                    "o(15,-20) o(20,-20) o(25,-20) o(30,-20) o(35,-20) o(40,-20) o(45,-20)" );
          // 25 players, but the players seen now are not removed
          const std::string known = "12 13 14 15 16 17 18 19 20 21 / 1 2 3 4 5 6 7 8 9 10 11 / ";
          const std::string all = TEAMMATES + OPPONENTS + UNKNOWNS;
          checkIds( known + "22 23 24 25 26 27 ", all );
          checkIds( known + "22 23 24 25 ", all + "| see" );
          checkIds( known + "28 22 23 24 ", all + "| see | u(50,0)" );
          // the players removed from the teams are not counted
          checkIds( known + "22 23 24 25 ", TEAMMATES + OPPONENTS + "u(15,0) u(20,0) u(25,0) u(30,0) | t(50,-50)" );

          // a ghost (#2) is removed before an older player (#1)
          checkIds( "/ 1 3 4 5 6 7 8 9 10 11 12 / ",
                    "o(65,20) | see | o(-20,0) | see |"
                    "o(15,-20) o(20,-20) o(25,-20) o(30,-20) o(35,-20) o(40,-20) o(45,-20) o(50,-20) o(55,-20) o(60,-20)" );
          PlayerScene ghost;
          ghost.play( "u(0,60) | see | u(-50,0) | see" );
          ghost.localization_->face_ = 0.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "u#1(0,60)s4 u#2(-50,0)s2g1" ), ghost.play( "see" ) );
          // the heard goalie (#2) is not removed before the players with the number
          checkIds( "/ 2 3 4 5 6 7 8 9 10 11 12 / ",
                    "o11(65,-20) hg(65,20) | " + OPPONENTS.substr( 0, OPPONENTS.find( "o11" ) ) );
          // the player heard later (#3) is not removed before the player seen earlier (#1)
          checkIds( "/ 2 3 4 5 6 7 8 9 10 11 12 / ",
                    "o10(60,-20) hg(65,20) | see | h22(65,-20) | " + OPPONENTS.substr( 0, OPPONENTS.find( "o10" ) ) );

          // the limits are not checked after the heard players are added
          checkIds( "1 2 3 4 5 6 7 8 9 10 11 / / ",
                    TEAMMATES.substr( 0, TEAMMATES.find( "t11" ) ) + "| t(20,-20) h11(65,20)" );
          checkIds( "/ 1 2 3 4 5 6 7 8 9 10 11 12 / ",
                    OPPONENTS.substr( 0, OPPONENTS.find( "o11" ) ) + "| o(20,0) h22(65,-20)" );
      }

    void testSeenFailure()
      {
          check( {
              // the players at y = 99 are not localized. The others are used.
              { "o5(20,0) | o5(20,99) o6(30,0)", "o5#1(20,0)s1 o6#2(30,0)" },
              { "o5(20,99) o6(30,0) o(20,99) o(40,0) t3(20,99) t4(30,20) t(20,99) t(40,20) u(20,99) u(40,10)",
                "t4#3(30,20) t#4(40,20) o6#1(30,0) o#2(40,0) u#5(40,10)" },
          } );

          // the old position and the old face are used if they were valid in the last cycle
          for ( bool SceneLocalization::* valid : { &SceneLocalization::self_pos_valid_, &SceneLocalization::face_valid_ } )
          {
              PlayerScene never;
              never.localization_.get()->*valid = false;
              CPPUNIT_ASSERT_EQUAL( std::string( "" ), never.play( "o5(20,0)" ) );

              PlayerScene once;
              once.play( "o5(20,0)" );
              once.localization_.get()->*valid = false;
              CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(21,0)" ), once.play( "o5(21,0)" ) );
          }

          // the old face is used for 4 cycles
          for ( const Case & c : { Case{ "x3 | o5(21,0)", "o5#1(21,0)" }, Case{ "x4 | o5(21,0)", "o5#1(20,0)s5" } } )
          {
              PlayerScene old;
              old.play( "o5(20,0)" );
              old.localization_->face_valid_ = false;
              CPPUNIT_ASSERT_EQUAL_MESSAGE( c.script, std::string( c.expected ), old.play( c.script ) );
          }

          // The players are matched without the ball, but the lists of the decision are not made.
          PlayerScene no_ball;
          no_ball.localization_->ball_valid_ = false;
          CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(20,0)h0 u#2(31,0)" ), no_ball.play( "o5(20,0) u(30,0) | o(20,0) u(31,0) h16(20,1)" ) );
          CPPUNIT_ASSERT( no_ball.wm_.allPlayers().empty() );
      }

    // Localization can give the number. The players are matched one by one in the order of
    // testSeenOrder(), and the same number does not take precedence over the order.
    void testSeenGuessedNumber()
      {
          PlayerScene scene;
          scene.play( "o5(20,0) o6(24,0)" );
          scene.localization_->guess_unum_ = 5;
          scene.localization_->guess_x_ = 21.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "o6#2(24,0)s1 o5#1(20.5,0) o5#3(21.5,0)" ), scene.play( "o(20.5,0) o(21.5,0)" ) );
          // the first one of the players with the same number
          scene.localization_->guess_x_ = 1000.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "o6#2(24,0)s2 o5#3(21.5,0)s1 o5#1(60,0)" ), scene.play( "o5(60,0)" ) );
          // all of them are forgotten by the card
          CPPUNIT_ASSERT_EQUAL( std::string( "o6#2(24,0)s3" ), scene.play( "card:o5 sense see" ) );

          // the number is not compared if the team is not seen
          for ( const std::string & t : { std::string( "o" ), std::string( "t" ) } )
          {
              PlayerScene other;
              other.play( t + "6(20,0)" );
              other.localization_->guess_unum_ = 5;
              other.localization_->guess_x_ = 0.0;
              CPPUNIT_ASSERT_EQUAL( t + "5#1(20.5,0)", other.play( "u(20.5,0)" ) );

              PlayerScene same;
              same.play( t + "5(20,0) " + t + "(24,0)" );
              same.localization_->guess_unum_ = 5;
              same.localization_->guess_x_ = 0.0;
              CPPUNIT_ASSERT_EQUAL( t + "5#1(20,0)s1 " + t + "5#2(24.1,0)", same.play( "u(24.1,0)" ) );
          }

          // the number is not compared with the players of the unknown team (Q4)
          PlayerScene unknown;
          unknown.localization_->guess_unum_ = 1;
          unknown.localization_->guess_x_ = 0.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "u1#1(20,0)" ), unknown.play( "u(20,0)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "u1#2(60,0) u1#1(20,0)s1" ), unknown.play( "u(60,0)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "o1#3(40,0) u1#2(60,0)s1 u1#1(20,0)s2" ), unknown.play( "o1(40,0)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "o1#3(40,0)s1 o5#1(21,0) u1#2(60,0)s2" ), unknown.play( "o5(21,0)" ) );
      }

    void testSeenTypeAndGhost()
      {
          PlayerTypeSet::instance().generate( 5 );

          PlayerScene scene;
          scene.play( "type:o5=3 type:t3=4 o5(20,0) o(30,0) t3(20,5) t(30,5) u(20,-5) u(50,5)" );

          std::string types;
          for ( const rcsc::AbstractPlayerObject * p : scene.wm_.allPlayers() )
          {
              if ( ! p->isSelf() ) types += std::to_string( p->playerTypePtr()->id() ) + ' ';
          }
          CPPUNIT_ASSERT_EQUAL( std::string( "4 0 3 -1 -1 -1 " ), types );

          // the velocity is limited by the type that the player had before the matching
          for ( const Case & c : { Case{ "u(20,0) | o5(22,0)", "-1" }, Case{ "u(20,0) | t3(22,0)", "-1" },
                                   Case{ "o5(20,0) | u(22,0)", "3" }, Case{ "t3(20,0) | u(22,0)", "4" } } )
          {
              PlayerScene fast;
              fast.play( std::string( "type:o5=3 type:t3=4 " ) + c.script );
              const PlayerType * type = PlayerTypeSet::i().get( std::stoi( c.expected ) );
              CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( c.script, type->realSpeedMax() * type->playerDecay(),
                                                    objects( fast ).front()->vel().x, 1.0e-6 );
          }

          // the players that must be seen but are not seen. The unknown player is removed at once if it is near.
          scene.localization_->face_ = 0.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(20,5)s1g1 t#4(30,5)s1g1 o5#1(20,0)s1g1 o#2(30,0)s1g1 u#6(50,5)s1g1" ), scene.play( "see" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(20,5)s2g2 t#4(30,5)s2g2 o5#1(20,0)s2g2 o#2(30,0)s2g2" ), scene.play( "see" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(20,5)s3g3 t#4(30,5)s3g3 o#2(30,0)s3g3 o5#1(20,0)" ), scene.play( "o5(20,0)" ) );

          // the ghosts are checked if self was localized in the last 10 cycles
          for ( const Case & c : { Case{ "x9 | see", "o5#1(20,0)s10g1" }, Case{ "x10 | see", "o5#1(20,0)s11" } } )
          {
              PlayerScene lost;
              lost.play( "o5(20,0)" );
              lost.localization_->face_ = 0.0;
              lost.localization_->self_pos_valid_ = false;
              CPPUNIT_ASSERT_EQUAL_MESSAGE( c.script, std::string( c.expected ), lost.play( c.script ) );
          }
      }

    // player_rand is given by the server after WorldModel is created
    void testSeenPlayerRand()
      {
          check( {
              { "o(20,0) | o(22.61,0)", "o#1(20,0)s1 o#2(22.61,0)" },
              { "u(20,0) | u(22.61,0)", "u#2(22.61,0) u#1(20,0)s1" },
          } );

          PlayerScene scene; // created before player_rand is given
          ServerParam::instance().parse( "(server_param (player_rand 0.2))", 18.0 );
          const std::string result = scene.play( "o(20,0) u(20,20) | o(22.69,0) u(22.69,20)" );
          ServerParam::instance().parse( "(server_param (player_rand 0.1))", 18.0 ); // the default value
          CPPUNIT_ASSERT_EQUAL( std::string( "o#1(22.69,0) u#2(22.69,20)" ), result );
      }

    // All the values given by Localization are used, and they are not mixed with those of the other players.
    void testSeenValues()
      {
          class FullLocalization
              : public SceneLocalization {
          public:
              bool localizePlayer( const rcsc::WorldModel & wm, const rcsc::VisualSensor::PlayerT & from,
                                   const double face, const double face_err, const Vector2D & self_pos, const Vector2D & self_vel,
                                   PlayerT * to ) const override
                {
                    const bool result = SceneLocalization::localizePlayer( wm, from, face, face_err, self_pos, self_vel, to );
                    if ( to->pos_.x < 35.0 )
                    {
                        to->vel_.assign( 0.25, 0.0 );
                        to->has_face_ = true;
                        to->body_ = 10.0;
                        to->face_ = 20.0;
                        to->pointto_ = true;
                        to->arm_ = 30.0;
                        to->kicking_ = true;
                        to->tackle_ = true;
                    }
                    return result;
                }
          };
          const std::string full = "0.25/0 10/0 20/0 30/0 1 0, ";
          const std::string none = "0/1000 0/1000 0/1000 0/1000 0 1000, ";

          // new players
          PlayerScene scene;
          scene.localization_ = std::make_shared< FullLocalization >();
          scene.wm_.setLocalization( scene.localization_ );
          scene.play( "o5(30,0) o(30,10) t3(30,20) t(30,-10) u(30,-20) o6(41,0) o(41,10) t4(41,20) t(41,-10) u(41,-20)" );
          CPPUNIT_ASSERT_EQUAL( full + none + full + none + full + none + full + none + full + none, values( scene ) );

          // matched players
          for ( const std::string & before : { std::string( "o5" ), std::string( "o" ), std::string( "t3" ), std::string( "t" ), std::string( "u" ) } )
          {
              for ( const std::string & seen : { before, std::string( "u" ) } )
              {
                  PlayerScene matched;
                  matched.play( before + "(34,0)" );
                  matched.localization_ = std::make_shared< FullLocalization >();
                  matched.wm_.setLocalization( matched.localization_ );
                  matched.play( seen + "(34.5,0)" );
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( before + ' ' + seen, full, values( matched ) );
              }
          }
      }

    // Self and the ball are already localized when Localization::localizePlayer() is called.
    void testSeenLocalization()
      {
          class CheckLocalization
              : public SceneLocalization {
          public:
              mutable std::string result_;

              bool localizePlayer( const rcsc::WorldModel & wm, const rcsc::VisualSensor::PlayerT & from,
                                   const double face, const double face_err, const Vector2D & self_pos, const Vector2D & self_vel,
                                   PlayerT * to ) const override
                {
                    CPPUNIT_ASSERT( self_pos.equals( wm.self().pos() ) );
                    CPPUNIT_ASSERT( self_vel.equals( wm.self().vel() ) );
                    char buf[100];
                    std::snprintf( buf, sizeof( buf ), "%g %g (%g,%g) %.2f %g, ",
                                   face, face_err, self_pos.x, self_pos.y, self_vel.r(), wm.ball().pos().x );
                    result_ += buf;
                    return SceneLocalization::localizePlayer( wm, from, face, face_err, self_pos, self_vel, to );
                }
          };

          PlayerScene scene;
          const std::shared_ptr< CheckLocalization > localization = std::make_shared< CheckLocalization >();
          scene.localization_ = localization;
          scene.wm_.setLocalization( localization );
          scene.play( "see" );
          localization->self_pos_.assign( 2.0, 1.0 );
          localization->face_ = 170.0;
          scene.speed_ = "0.3 0";
          scene.neck_ = "30";
          scene.play( "o5(20,0) o(21,0) t3(22,0) t(23,0) u(24,0)" );

          const std::string expected = "170 0.5 (2,1) 0.30 -3, ";
          CPPUNIT_ASSERT_EQUAL( expected + expected + expected + expected + expected, localization->result_ );
      }

    // The objects are not copied, because the lists of the last decision have the pointers to them when a see
    // message arrives after the decision.
    void testSeenObject()
      {
          PlayerScene scene;
          scene.play( "o5(20,0) o(50,0) t3(30,0) t4(60,0) u(40,0) u(70,0) u(80,0)" );
          const std::vector< const PlayerObject * > before = objects( scene );
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#3(31,0) t4#4(61,0) t#6(71,0) o5#1(21,0) o#5(41,0) o#2(51,0) u#7(81,0)" ),
                                scene.play( "decide o5(21,0) u(51,0) t3(31,0) t(61,0) o(41,0) t(71,0) u(81,0)" ) );
          const std::vector< const PlayerObject * > after = objects( scene );
          CPPUNIT_ASSERT( std::set< const PlayerObject * >( before.begin(), before.end() )
                          == std::set< const PlayerObject * >( after.begin(), after.end() ) );

          // the lists are not changed until the next decision
          CPPUNIT_ASSERT_EQUAL( std::size_t( 8 ), scene.wm_.allPlayers().size() ); // with self
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), scene.wm_.teammates().size() );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 5 ), scene.wm_.opponents().size() ); // with the unknown players
          scene.play( "see" );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), scene.wm_.teammates().size() );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 4 ), scene.wm_.opponents().size() );
      }

    void testHeardNumber()
      {
          check( {
              // The distance is not checked if the number is the same. The position is not changed if the player was seen
              // in the last cycle within 20 m from self.
              { "t3(15,0) o5(10,0) | h3(-30,20) h16(-30,-20)", "t3#2(15,0)s1h0 o5#1(10,0)s1h0" },
              { "t3(40,0) o5(30,0) | h3(-30,20) h16(-30,-20)", "t3#2(-30,20)s1h0 o5#1(-30,-20)s1h0" },
              { "t3(15,0) o5(10,0) | see | h3(-30,20) h16(-30,-20)", "t3#2(-30,20)s2h0 o5#1(-30,-20)s2h0" },
              // never the other number, never the other team
              { "o6(10,0) | h16(10,0)", "o6#1(10,0)s1 o5#2(10,0)s1000h0" },
              { "t5(10,0) | h3(10,0)", "t5#1(10,0)s1 t3#2(10,0)s1000h0" },
              { "t(10,0) | h16(10,0)", "t#1(10,0)s1 o5#2(10,0)s1000h0" },
              { "o(10,0) | h3(10,0)", "t3#2(10,0)s1000h0 o#1(10,0)s1" },
              // new players
              { "h16(10,0) h3(20,0)", "t3#2(20,0)s1000h0 o5#1(10,0)s1000h0" },
              { "h5(10,0) h16(20,0)", "t5#1(10,0)s1000h0 o5#2(20,0)s1000h0" },
              { "h11(10,0) h22(20,0)", "t11#1(10,0)s1000h0 o11#2(20,0)s1000h0" },
              { "h18(20,0)", "o7#1(20,0)s1000h0" }, // the number of self, but in their team
          } );
      }

    // the limit: 1.2 * n cycles + 0.06 * the distance from self
    void testHeardDistance()
      {
          check( {
              { "o(10,0) | h16(11.79,0)", "o5#1(10,0)s1h0" },
              { "o(10,0) | h16(11.81,0)", "o#1(10,0)s1 o5#2(11.81,0)s1000h0" },
              { "t(10,0) | h3(11.79,0)", "t3#1(10,0)s1h0" },
              { "t(10,0) | h3(11.81,0)", "t#1(10,0)s1 t3#2(11.81,0)s1000h0" },
              { "u(10,0) | h16(11.79,0)", "o5#1(10,0)s1h0" },
              { "u(10,0) | h16(11.81,0)", "o5#2(11.81,0)s1000h0 u#1(10,0)s1" },
              { "u(10,0) | h3(11.79,0)", "t3#1(10,0)s1h0" },
              { "u(10,0) | h3(11.81,0)", "t3#2(11.81,0)s1000h0 u#1(10,0)s1" },
              { "o(10,0) | x2 | h16(14.19,0)", "o5#1(14.19,0)s3h0" },
              { "o(10,0) | x2 | h16(14.21,0)", "o#1(10,0)s3 o5#2(14.21,0)s1000h0" },
              { "u(10,0) | x2 | h3(14.19,0)", "t3#1(14.19,0)s3h0" },
              { "u(10,0) | x2 | h3(14.21,0)", "t3#2(14.21,0)s1000h0 u#1(10,0)s3" },
              // seen in this cycle: the position seen now, and the distance from self at the last decision (a new player: now)
              { "o(10,0) h16(10.59,0)", "o5#1(10,0)h0" },
              { "o(10,0) h16(10.61,0)", "o#1(10,0) o5#2(10.61,0)s1000h0" },
              { "o(20,0) | o(22,0) h16(23.19,0)", "o5#1(22,0)h0" },
              { "o(20,0) | o(22,0) h16(23.21,0)", "o#1(22,0) o5#2(23.21,0)s1000h0" },
              { "u(20,0) | u(22,0) h16(23.21,0)", "o5#2(23.21,0)s1000h0 u#1(22,0)" },
              // just the limit is impossible (50 * 0.06 is 3.0, without a rounding error)
              { "o(50,0) h16(50,2.9)", "o5#1(50,0)h0" },
              { "o(50,0) h16(50,3)", "o#1(50,0) o5#2(50,3)s1000h0" },
              { "u(50,0) h16(50,2.9)", "o5#1(50,0)h0" },
              { "u(50,0) h16(50,3)", "o5#2(50,3)s1000h0 u#1(50,0)" },
              // more than 10 m is possible
              { "o(10,0) | x9 | h16(21,0)", "o5#1(21,0)s10h0" },
              { "u(10,0) | x9 | h16(21,0)", "o5#1(21,0)s10h0" },
              // from pos() moved by the velocity (21.4,0), not from the last seen position (21,0)
              { "o(20,0) | o(21,0) | h16(23.8,0)", "o5#1(23.8,0)s1h0" },
              { "u(20,0) | u(21,0) | h16(23.8,0)", "o5#1(23.8,0)s1h0" },
              // never seen. (Without "see", self is not localized, and the distance from self is 1000.)
              { "see hg(30,0) | h12(34.1,0)", "o1g#1(34.1,0)s1000h0" },
              { "see hg(30,0) | h12(50,0)", "og#1(30,0)s1000h1 o1#2(50,0)s1000h0" },
          } );
      }

    void testHeardList()
      {
          check( {
              // the unknown player becomes the last one of the team. The other players do not move.
              { "u(10,0) o6(20,0) o8(30,0) | h16(10,0)", "o6#1(20,0)s1 o8#2(30,0)s1 o5#3(10,0)s1h0" },
              { "u(10,0) t4(20,0) t8(30,0) | h3(10,0)", "t4#1(20,0)s1 t8#2(30,0)s1 t3#3(10,0)s1h0" },
              { "o(10,0) o6(20,0) | o(10,0) o6(20,0) | h16(10,0) h17(20,0)", "o6#1(20,0)s1h0 o5#2(10,0)s1h0" },
              // the same distance: the first one. The players of the team are before the unknown players.
              { "u(10,1) o(10,-1) | h16(10,0)", "o5#1(10,-1)s1h0 u#2(10,1)s1" },
              { "u(10,1) t(10,-1) | h3(10,0)", "t3#1(10,-1)s1h0 u#2(10,1)s1" },
              { "o(10,1) o(10,-1) | h16(10,0)", "o5#1(10,1)s1h0 o#2(10,-1)s1" },
              { "u(10,1) u(10,-1) | h16(10,0)", "o5#1(10,1)s1h0 u#2(10,-1)s1" },
              // the nearer one
              { "u(10,0.9) o(10,-1) | h16(10,0)", "o#1(10,-1)s1 o5#2(10,0.9)s1h0" },
              { "o(10,1) o(10,-0.9) | h16(10,0)", "o#1(10,1)s1 o5#2(10,-0.9)s1h0" },
              { "u(10,1) u(10,-0.9) | h16(10,0)", "o5#2(10,-0.9)s1h0 u#1(10,1)s1" },
              // the new players and the matched unknown players are added in the order in which they were heard
              { "u(10,0) | h17(30,0) h16(10,0)", "o6#2(30,0)s1000h0 o5#1(10,0)s1h0" },
              // the ghosts are also used, and are not the ghosts any more
              { "u(-50,5) t3(-20,5) | see", "t3#1(-20,5)s1g1 u#2(-50,5)s1g1" },
              { "u(-50,5) t3(-20,5) | see | h3(-40,5) h16(-50,5)", "t3#1(-40,5)s2h0 o5#2(-50,5)s2h0" },
          } );
      }

    void testHeardSeveral()
      {
          check( {
              // the reports are used one by one, in the order in which they were heard
              { "h16(30,0) h16(40,0)", "o5#1(40,0)s1000h0" },
              { "o5(30,0) | see | h16(36,0) h16(35,0)", "o5#1(35,0)s2h0" },
              { "o(30,0) | h16(30.5,0) h16(40,0)", "o5#1(40,0)s1h0" },
              { "u(10,0) | h3(10.5,0) h16(10.5,0)", "t3#1(10,0)s1h0 o5#2(10.5,0)s1000h0" },
              { "u(10,0) | h16(10.5,0) h3(10.5,0)", "t3#2(10.5,0)s1000h0 o5#1(10,0)s1h0" },
              { "o(10,0) | h17(10.4,0) h16(10.1,0)", "o6#1(10,0)s1h0 o5#2(10.1,0)s1000h0" },
              // the average of the reports about the goalie
              { "hg(40,0) hg(50,4)", "og#1(45,2)s1000h0" },
          } );
      }

    // self is at (40,0). The limit: 1.05 (player_speed_max) * n cycles + 0.06 * the distance from self
    void testHeardGoalie()
      {
          check( {
              // the known goalie: the distance is not checked
              { "o1g(48,0) | see | hg(50,15)", "o1g#1(50,15)s2h0" },
              { "o1g(48,0) o2g(50,0) | see | hg(50,15)", "o1g#1(50,15)s2h0 o2g#2(50,0)s2" }, // the first one
              // Nothing is changed if its position and body angle are seen now. (The body angle is given by the movement.)
              { "o1g(48,0) | o1g(48.5,0) hg(50,15)", "o1g#1(48.5,0)" },
              { "o1g(48,0) | o1g(48,0) hg(50,15)", "o1g#1(48,0)h0" },
              { "o1g(48,0) | see | o1g(48.5,0) hg(50,15)", "o1g#1(48.5,0)h0" },
              { "o1g(48,0) | o1g(48.5,0) h12(50,0)", "o1g#1(48.5,0)h0" },
              // the nearest player in the limit
              { "o(48,0) | hg(49.52,0)", "og#1(48,0)s1h0" },
              { "o(48,0) | hg(49.54,0)", "o#1(48,0)s1 og#2(49.54,0)s1000h0" },
              { "o(48,1) o(48,-1) | hg(48,0)", "og#1(48,1)s1h0 o#2(48,-1)s1" },
              { "u(48,1) o(48,-1) | hg(48,0)", "og#1(48,-1)s1h0 u#2(48,1)s1" },
              { "o(48,1) o(48,-0.9) | hg(48,0)", "o#1(48,1)s1 og#2(48,-0.9)s1h0" },
              { "u(48,0) | hg(49.54,0)", "og#2(49.54,0)s1000h0 u#1(48,0)s1" },
              { "o(40,0) | x11 | hg(51.5,0)", "og#1(51.5,0)s12h0" }, // more than 10 m is possible
              { "o(44,0) | o(45,0) | hg(46.7,0)", "og#1(45.4,0)s1h0" }, // from pos(), not from the last seen position
              { "u(44,0) | u(45,0) | hg(43.8,0)", "og#2(43.8,0)s1000h0 u#1(45.4,0)s1" },
              // seen in this cycle: the distance from self is that of the last decision
              { "o(48,0) | o(48.5,0) hg(48.5,0)", "og#1(48.5,0)h0" },
              { "o(44,0) | o(46,0) hg(46.3,0)", "o#1(46,0) og#2(46.3,0)s1000h0" },
              { "u(44,0) | u(46,0) hg(46.3,0)", "og#2(46.3,0)s1000h0 u#1(46,0)" },
              // the unknown player becomes the goalie, and is also heard with the number
              { "u(48,0) | hg(48,0) h12(48,0)", "o1g#1(48,0)s1h0" },
              { "u(48,0) | hg(49.52,0) h12(49.52,0)", "o1g#1(48,0)s1h0" },
              { "u(48,1) u(48,-0.9) | hg(48,0) h12(48,-0.9)", "o1g#2(48,-0.9)s1h0 u#1(48,1)s1" },
              { "u(48,0.9) o(48,-1) | hg(48,0) h12(48,0.9)", "o#1(48,-1)s1 o1g#2(48,0.9)s1h0" },
              // never a player with the number, never a teammate
              { "o5(48,0) | hg(48,0)", "o5#1(48,0)s1 og#2(48,0)s1000h0" },
              { "t(48,0) | hg(48,0)", "t#1(48,0)s1 og#2(48,0)s1000h0" },
              // the goalie is decided before the players with the number
              { "o(48,0) | h12(48,0) hg(48,0)", "o1g#1(48,0)s1h0" },
              { "o(48,0) | h16(48,0) hg(48,0)", "o5g#1(48,0)s1h0" },
              { "hg(50,0) h12(50,0)", "o1g#1(50,0)s1000h0" },
              { "o1g(48,0) | see | hg(48,0) h12(50,0)", "o1g#1(50,0)s2h0" },
              // the number of the goalie is known after the goalie is forgotten
              { "o1g(48,0) | x30 | hg(48,0)", "o1g#2(48,0)s1000h0" },
              { "o1g(48,0) | x29 | o(48,0) | hg(48,0)", "o1g#2(48,0)s1h0" },
              { "o1g(48,0) | x30 | h12(48,0)", "o1#2(48,0)s1000h0" },
              { "o1g(48,0) | x29 | o(48,0) | h12(48,0)", "o1#2(48,0)s1h0" },
              { "o1g(48,0) | o1(48,0) | hg(48,0) h12(50,0)", "o1#1(48,0)s1h0 o1g#2(48,0)s1000h0" },
          },
              Vector2D( 40.0, 0.0 ) );

          PlayerScene scene( Vector2D( 40.0, 0.0 ) );
          scene.play( "hg(50,0)" );
          scene.wm_.setTheirGoalieUnum( 1 );
          CPPUNIT_ASSERT_EQUAL( std::string( "o1g#1(50,0)s1000h0" ), scene.play( "hg(50,0)" ) );
      }

    // self is at (30,0). The penalty area: 36.0 <= x, |y| <= 20.16
    void testHeardGoalieArea()
      {
          check( {
              { "o(36.01,0) | hg(36.1,0)", "og#1(36.01,0)s1h0" },
              { "o(35.99,0) | hg(36.1,0)", "o#1(35.99,0)s1 og#2(36.1,0)s1000h0" },
              { "o(35,20.15) | hg(35,20)", "o#1(35,20.15)s1 og#2(35,20)s1000h0" },
              { "o(40,20.15) | hg(40,20)", "og#1(40,20)s1h0" },
              { "o(40,20.17) | hg(40,20)", "o#1(40,20.17)s1 og#2(40,20)s1000h0" },
              { "o(40,-20.17) | hg(40,-20)", "o#1(40,-20.17)s1 og#2(40,-20)s1000h0" },
              { "u(35.99,0) | hg(36.1,0)", "og#2(36.1,0)s1000h0 u#1(35.99,0)s1" },
              { "u(40,20.17) | hg(40,20)", "og#2(40,20)s1000h0 u#1(40,20.17)s1" },
              { "o(36,0) | hg(36.1,0)", "og#1(36,0)s1h0" },
              { "o(40,20.16) | hg(40,20)", "og#1(40,20)s1h0" },
          },
              Vector2D( 30.0, 0.0 ) );

          check( {
              // not our penalty area
              { "o(-50,0) | hg(-50,0)", "o#1(-50,0)s1 og#2(-50,0)s1000h0" },
              { "u(-50,0) | hg(-50,0)", "og#2(-50,0)s1000h0 u#1(-50,0)s1" },
              // just the limit of the distance is impossible (50 * 0.06)
              { "o(50,0) hg(50,2.9)", "og#1(50,0)h0" },
              { "o(50,0) hg(50,3)", "o#1(50,0) og#2(50,3)s1000h0" },
              { "u(50,0) hg(50,3)", "og#2(50,3)s1000h0 u#1(50,0)" },
          } );
      }

    void testHeardIgnored()
      {
          check( {
              { "h7(10,0)", "" }, // self
              { "h7(10,0) h16(20,0)", "o5#1(20,0)s1000h0" },
              // the reports of the last cycle
              { "h16(20,0) | see", "o5#1(20,0)s1000h1" },
              { "hg(50,0) | see", "og#1(50,0)s1000h1" },
              { "see h16(20,0) | hg(50,0)", "o5#1(20,0)s1000h1 og#2(50,0)s1000h0" },
              { "see hg(50,0) | h16(20,0)", "og#1(50,0)s1000h1 o5#2(20,0)s1000h0" },
          } );

          // The unknown number (-1) is ignored, and the illegal numbers are also printed. The next report is used.
          rcsc::test::StderrCapture capture;
          check( { { "h-1(10,0) h0(10,0) h23(10,0) h16(20,0)", "o5#1(20,0)s1000h0" } } );
          CPPUNIT_ASSERT_EQUAL( 2, rcsc::test::count_lines_containing( capture.stop(), "Illegal unum" ) );
      }

    // the body angle of the heard player, and its count
    void testHeardBody()
      {
          struct BodyCase {
              const char * heard;
              double body;
              int count;
          };

          // matched with the known goalie or with the nearest player, and the new player
          for ( const std::string & before : { std::string( "o1g(48,0) | see" ), std::string( "o(48,0) | see" ), std::string( "see" ) } )
          {
              for ( const BodyCase & c : { BodyCase{ "hg(48,0,30)", 30.0, 1 },
                                           BodyCase{ "hg(48,0,10) hg(48,0,40)", 25.0, 1 },
                                           BodyCase{ "hg(48,0,170) hg(48,0,-170)", 0.0, 1 } } ) // the average of the numbers
              {
                  PlayerScene scene( Vector2D( 40.0, 0.0 ) );
                  scene.play( before + " | " + c.heard );
                  const PlayerObject & p = scene.wm_.opponentObjects().front();
                  CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( before + c.heard, c.body, p.body().degree(), 1.0e-6 );
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( before + c.heard, c.count, p.bodyCount() );
              }
          }

          for ( const std::string & before : { std::string( "o5(20,0) | see" ), std::string( "o(20,0) | see" ),
                                               std::string( "u(20,0) | see" ), std::string( "see" ) } )
          {
              for ( const BodyCase & c : { BodyCase{ "h16(20,0,30)", 30.0, 1 },
                                           BodyCase{ "h16(20,0)", 0.0, 1000 },
                                           BodyCase{ "h16(20,0) h16(20,0,30) h16(20,0,60)", 30.0, 1 } } ) // the first one
              {
                  PlayerScene scene;
                  scene.play( before + " | " + c.heard );
                  const PlayerObject & p = scene.wm_.opponentObjects().front();
                  CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( before + c.heard, c.body, p.body().degree(), 1.0e-6 );
                  CPPUNIT_ASSERT_EQUAL_MESSAGE( before + c.heard, c.count, p.bodyCount() );
              }
          }
      }

    // The type of the player heard with the number is set before the kickable players are decided.
    void testHeardType()
      {
          PlayerTypeSet::instance().generate( 5 );
          const PlayerType & type = largestType();
          const std::string id = std::to_string( type.id() );
          // The ball is at (-5,0). The player at this distance can kick the ball only if the type is used.
          const double y = ( PlayerTypeSet::i().get( rcsc::Hetero_Default )->kickableArea() + type.kickableArea() ) * 0.5;
          const std::string our = "(-5," + std::to_string( y ) + ")";
          const std::string their = "(-5," + std::to_string( y + 0.2 ) + ")"; // 0.2: the margin for the opponents

          for ( const std::string & before : { std::string( "see" ), "u" + their, "o" + their, "o5" + their } )
          {
              PlayerScene scene;
              scene.play( "type:o5=" + id + ' ' + before + " | h16" + their );
              CPPUNIT_ASSERT_MESSAGE( before, scene.wm_.kickableOpponent() );
          }
          for ( const std::string & before : { std::string( "see" ), "u" + our, "t" + our, "t3" + our } )
          {
              PlayerScene scene;
              scene.play( "type:t3=" + id + ' ' + before + " | h3" + our );
              CPPUNIT_ASSERT_MESSAGE( before, scene.wm_.kickableTeammate() );
          }

          // the type changed in this cycle is used only for the heard player
          PlayerScene heard;
          heard.play( "o5" + their + " | type:o5=" + id + " h16" + their );
          CPPUNIT_ASSERT( heard.wm_.kickableOpponent() );
          PlayerScene other;
          other.play( "o5" + their + " | type:o5=" + id + " h17(20,0)" );
          CPPUNIT_ASSERT( ! other.wm_.kickableOpponent() );
      }

    // The number given by Localization to the players of the unknown team is not used (Q4).
    void testHeardGuessedNumber()
      {
          PlayerScene other;
          other.localization_->guess_unum_ = 1;
          other.localization_->guess_x_ = 0.0;
          other.play( "u(20,0)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(20,0)s1h0" ), other.play( "h16(20,0)" ) );

          PlayerScene same;
          same.localization_->guess_unum_ = 5;
          same.localization_->guess_x_ = 0.0;
          same.play( "u(20,0)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "o5#2(60,0)s1000h0 u5#1(20,0)s1" ), same.play( "h16(60,0)" ) );
      }

    // All the reports are matched before they are applied, and the reports of the same number are always
    // of the same player, even if the number is not changed by them because it was given in this cycle. (D15)
    void testHeardSeveralGuessedNumber()
      {
          const Case cases[] = {
              { "u(20,0) h16(20,0) h12(40,0)", "o1#1(20,0)h0 o1#2(40,0)s1000h0" },
              { "u(20,0) h16(20,0) h16(20,0)", "o1#1(20,0)h0" },
          };
          for ( const Case & c : cases )
          {
              PlayerScene scene;
              scene.localization_->guess_unum_ = 1;
              scene.localization_->guess_x_ = 0.0;
              CPPUNIT_ASSERT_EQUAL_MESSAGE( c.script, std::string( c.expected ), scene.play( c.script ) );
          }
      }

    // Only the goalie in the list of the opponents is not updated when it is seen at the current time.
    void testHeardGuessedGoalie()
      {
          PlayerScene scene( Vector2D( 40.0, 0.0 ) );
          scene.localization_->guess_goalie_ = true;
          scene.localization_->guess_x_ = 0.0;
          CPPUNIT_ASSERT_EQUAL( std::string( "ug#1(48,0)" ), scene.play( "u(48,0)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "og#1(48.5,0)h0" ), scene.play( "u(48.5,0) hg(48.6,0)" ) );
          CPPUNIT_ASSERT_EQUAL( 0, scene.wm_.opponentObjects().front().bodyCount() ); // the direction of the move
          CPPUNIT_ASSERT_EQUAL( std::string( "og#1(49,0)h1" ), scene.play( "o(49,0) hg(49.1,0)" ) );
      }

    // which number is used for the type that decides the kickable players
    void testHeardTypeOfNumber()
      {
          PlayerTypeSet::instance().generate( 5 );
          const PlayerType & type = largestType();
          const double default_area = PlayerTypeSet::i().get( rcsc::Hetero_Default )->kickableArea();
          const double fastest_area = PlayerTypeSet::i().get( rcsc::Hetero_Unknown )->kickableArea();
          CPPUNIT_ASSERT( 0.02 < type.kickableArea() - std::max( default_area, fastest_area ) );
          // only the player of the largest type can kick the ball (the same as testHeardType())
          const double y = ( std::max( default_area, fastest_area ) + type.kickableArea() ) * 0.5 + 0.2;
          const std::string id = std::to_string( type.id() );

          // the heard number, even if the number given in this cycle is kept
          for ( const int unum : { 1, 5 } )
          {
              const std::string pos = "(-5," + std::to_string( y ) + ")";
              PlayerScene scene;
              scene.localization_->guess_unum_ = 1;
              scene.localization_->guess_x_ = -10.0;
              scene.play( "type:o1=0 type:o5=0 type:o" + std::to_string( unum ) + "=" + id + " u" + pos + " h16" + pos );
              CPPUNIT_ASSERT_EQUAL( 1, scene.wm_.opponentObjects().front().unum() );
              CPPUNIT_ASSERT_EQUAL( unum == 5, scene.wm_.kickableOpponent() != nullptr );
          }

          // the kept number for the goalie
          for ( const int unum : { 1, 5 } )
          {
              const std::string pos = "(40," + std::to_string( y ) + ")";
              PlayerScene scene( Vector2D( 45.0, 0.0 ) );
              scene.localization_->guess_unum_ = 5;
              scene.localization_->guess_goalie_ = true;
              scene.localization_->guess_x_ = 0.0;
              scene.wm_.setTheirGoalieUnum( 1 );
              scene.play( "type:o1=0 type:o5=0 type:o" + std::to_string( unum ) + "=" + id + " o" + pos + " hg" + pos );
              CPPUNIT_ASSERT_EQUAL( 5, scene.wm_.opponentObjects().front().unum() );
              CPPUNIT_ASSERT_EQUAL( 0, scene.wm_.opponentObjects().front().heardPosCount() );
              CPPUNIT_ASSERT_EQUAL( unum == 5, scene.wm_.kickableOpponent() != nullptr );
          }
      }

    void testRightSide()
      {
          check( {
              { "o5(20,0) t3(30,0) u(40,0) u(50,0) u(60,0) h3(30,8) | u(20,1) u(30,8) t(40,1) o(50,1) u(60,1)",
                "t#3(40,1) t3#2(30,8)h1 o#4(50,1) o5#1(20,1) u#5(60,1)" },
              { "u(10,0) t3(40,0) | h16(10,0) h3(40,8)", "t3#1(40,8)s1h0 o5#2(10,0)s1h0" },
              { "h16(10,0) h3(20,0)", "t3#2(20,0)s1000h0 o5#1(10,0)s1000h0" },
              { "o(50,0) | hg(50,0)", "og#1(50,0)s1h0" },
              { "hg(50,0)", "og#1(50,0)s1000h0" },
              { "o1g(48,0) | see | hg(50,15)", "o1g#1(50,15)s2h0" },
          },
              Vector2D( 0.0, 0.0 ), rcsc::RIGHT );
      }

    // The result does not depend on the order of sense_body, see, and hear in the cycle.
    void testOrder()
      {
          checkOrders( {
              { "o5(20,0)", { "sense", "o5(21,0)", "h16(21,5)" }, "", "o5#1(21,0)h0" },
              { "o5(20,0) | see", { "sense", "see", "h16(40,0)" }, "", "o5#1(40,0)s2h0" },
              { "o5(20,0)", { "sense", "u(21,0)", "h16(21,0)" }, "", "o5#1(21,0)h0" },
              { "u(20,0)", { "sense", "u(21,0)", "h16(21,1)" }, "", "o5#1(21,0)h0" },
              { "u(20,0)", { "sense", "o6(21,0)", "h16(21,0)" }, "", "o6#1(21,0) o5#2(21,0)s1000h0" },
              { "", { "sense", "u(21,0)", "h16(21,1)" }, "", "o5#1(21,0)h0" },
              { "", { "sense", "u(21,0)", "h16(25,1)" }, "", "o5#2(25,1)s1000h0 u#1(21,0)" },
              { "o5(20,0) | see", { "sense", "o(40,0)", "h16(40,0)" }, "", "o5#1(40,0)s2h0 o#2(40,0)" },
              { "o(50,0)", { "sense", "o(50,0)", "hg(50,0)", "h3(20,0)" }, "", "t3#2(20,0)s1000h0 og#1(50,0)h0" },
          } );
      }

    // The ball heard from the teammate nearest to the ball is used. The position of the teammate is the one seen in the cycle.
    void testHeardBall()
      {
          PlayerScene scene;
          scene.play( "t3(-30,0) t4(30,0)" ); // the ball is at (-5,0)
          scene.localization_->ball_valid_ = false;
          scene.play( "skip | skip | hb3(-10,0) hb4(-20,0) t3(30,0) t4(-6,0)" );
          CPPUNIT_ASSERT_EQUAL( -20.0, scene.wm_.ball().pos().x );

          // the position heard in the cycle is not used yet
          PlayerScene heard;
          heard.play( "t3(-30,0) t4(30,0)" );
          heard.localization_->ball_valid_ = false;
          heard.play( "skip | skip | hb3(-10,0) hb4(-20,0) h3(30,0) h4(-6,0)" );
          CPPUNIT_ASSERT_EQUAL( -10.0, heard.wm_.ball().pos().x );
      }

    // the see message after the decision (big synch_see_offset)
    void testLateSee()
      {
          check( {
              { "o5(20,0) t3(30,0) u(40,0) | decide o5(21,0) t(31,0) o(41,0) | x1", "t3#2(31.4,0)s1 o5#1(21.4,0)s1 o#3(41,0)s1" },
              { "o5(20,0) t3(30,0) u(40,0) | decide o5(21,0) t(31,0) o(41,0) | u(21,1) u(31,1) u(41,1)", "t3#2(31,1) o5#1(21,1) o#3(41,1)" },
              // heard before the decision, or heard after it (not used)
              { "o5(20,0) | h16(40,0) decide o5(41,0) | see", "o5#1(41,0)s1h1" },
              { "o5(20,0) | decide h16(40,0) o5(21,0) | see", "o5#1(21.4,0)s1" },
              // the ghosts are checked
              { "o5(-20,0) | decide see", "o5#1(-20,0)s1g1" },
          } );

          // the second see message of the cycle is not used
          rcsc::test::StderrCapture capture;
          check( { { "o5(20,0) | o5(21,0) see o5(22,0) u(30,0)", "o5#1(21,0)" } } );
          CPPUNIT_ASSERT_EQUAL( 1, rcsc::test::count_lines_containing( capture.stop(), "called twice" ) );
      }

    // The seen players are used, and the heard players are not used.
    void testNoDecision()
      {
          checkOrders( {
              { "o5(20,0)", { "sense", "o5(21,0)", "h16(21,0)" }, "skip | see", "o5#1(21.4,0)s1" },
              { "u(20,0)", { "sense", "o(21,0)", "h16(21,0)" }, "skip | o(22,0)", "o#1(22,0)" },
              { "", { "sense", "o(21,0) t(21,9) u(21,-9)" }, "skip | o(22,0) t(22,9) u(22,-9)", "t#2(22,9) o#1(22,0) u#3(22,-9)" },
          } );

          check( {
              { "o5(20,0) | skip | see", "o5#1(20,0)s2" },
              // sense_body arrives after the decision
              { "o5(20,0) | h16(40,0) h3(40,5) decide sense", "t3#2(40,5)s1000h0 o5#1(20,0)s1h0" },
          } );
      }

    // The card and the fullstate message in the order of the server: the card is the first message of the cycle,
    // and fullstate is just after sense_body.
    void testCardAndFullstate()
      {
          check( {
              // the player that got a card is forgotten
              { "o5(20,0) | card:o5 sense o5(21,0)", "o5#2(21,0)" },
              { "o5(20,0) | card:o5 sense o(21,0) h16(40,0)", "o#2(21,0) o5#3(40,0)s1000h0" },
              { "t3(20,0) | card:t3 sense t3(21,0)", "t3#2(21,0)" },
              // the card after sense_body: the player can be matched at any distance below 100 m in this cycle (Q3)
              { "o5(20,0) t3(20,5) | sense card:o5 card:t3 o(60,0) t(60,5)", "t3#2(60,5) o5#1(60,0)" },
              { "o5(20,0) t3(20,5) | sense card:o5 card:t3 see", "" },
              // the see message after fullstate and the heard players are not used. The unknown players are removed.
              { "o5(20,0) t3(40,0) o(50,0) u(60,0) | ft3(40,5) fo5(22,0) o5(21,0) o6(30,0) u(70,0) h3(30,0) h16(30,0) h17(50,0) hg(50,0)",
                "t3#3(40,5) o5#1(22,0) o#2(50,0)s1" },
              { "ft3(40,5) ft4(30,5) fo5(22,0) fo6(23,0)", "t3#1(40,5) t4#2(30,5) o5#3(22,0) o6#4(23,0)" },
              { "o5(20,0) t3(20,5) | o5(21,0) t3(21,5) u(30,0) fo5(40,0) ft3(40,5)", "t3#2(40,5) o5#1(40,0)" },
              { "o5(20,0) t3(20,5) | fo5(21,0) sense", "t3#2(20,5)s1 o5#1(21,0)" },
              // they are seen and heard again in the next cycle
              { "o5(20,0) t3(20,5) | fo5(21,0) ft3(21,5) | o5(22,0) t(22,5) h16(40,0)", "t3#2(22,5) o5#1(22,0)h0" },
              // the ghosts are not checked
              { "o5(-20,0) t3(20,5) | ft3(20,0) see", "t3#2(20,0) o5#1(-20,0)s1" },
          } );

          // the second fullstate message of the cycle is not used
          rcsc::test::StderrCapture capture;
          check( { { "o5(20,0) | fo5(21,0) see fo5(22,0) fo6(30,0)", "o5#1(21,0)" } } );
          CPPUNIT_ASSERT_EQUAL( 1, rcsc::test::count_lines_containing( capture.stop(), "called twice" ) );

          // a player that was not in the fullstate message is heard as the goalie in the next cycle
          check( { { "t3(20,0) o(48,0) | ft3(20,0) | hg(48,0.5)", "t3#2(20,0)s1 og#1(48,0.5)s2h0" } }, Vector2D( 40.0, 0.0 ) );
      }

    // The ball is at (-5,0).
    void testKickable()
      {
          PlayerScene scene;
          scene.play( "t3(-5.5,0) o5(-4.5,0)" );
          CPPUNIT_ASSERT( &scene.wm_.teammateObjects().front() == scene.wm_.kickableTeammate() );
          CPPUNIT_ASSERT( &scene.wm_.opponentObjects().front() == scene.wm_.kickableOpponent() );
          scene.play( "t3(20,0) o5(20,5)" );
          CPPUNIT_ASSERT( ! scene.wm_.kickableTeammate() );
          CPPUNIT_ASSERT( ! scene.wm_.kickableOpponent() );
          CPPUNIT_ASSERT( ! scene.wm_.maybeKickableOpponent() );

          // the see message and the fullstate message after the decision do not change them
          for ( const char * late : { "t3(20,0) o5(20,5) u(20,-5)", "ft3(20,0) fo5(20,5)" } )
          {
              PlayerScene kept;
              kept.play( std::string( "t3(-5.5,0) o5(-4.5,0) | decide " ) + late );
              CPPUNIT_ASSERT_MESSAGE( late, &kept.wm_.teammateObjects().front() == kept.wm_.kickableTeammate() );
              CPPUNIT_ASSERT_MESSAGE( late, &kept.wm_.opponentObjects().front() == kept.wm_.kickableOpponent() );
          }

          // They are decided with the type that the player object already has.
          // The type set after the see message is used from the next cycle.
          PlayerTypeSet::instance().generate( 5 );
          const PlayerType & type = largestType();
          const double d = ( PlayerTypeSet::i().get( rcsc::Hetero_Default )->kickableArea() + type.kickableArea() ) * 0.5;
          const std::string pos = "(" + std::to_string( -5.0 - d ) + ",0)";

          PlayerScene changed; // after the see message
          changed.play( "t3" + pos + " type:t3=" + std::to_string( type.id() ) );
          CPPUNIT_ASSERT( ! changed.wm_.kickableTeammate() );

          for ( const char * after : { "", " see" } )
          {
              PlayerScene fullstate; // the type 0 in the fullstate message is used from the next cycle
              fullstate.wm_.setOurPlayerType( 3, type.id() );
              fullstate.play( "t3(20,0) | ft3" + pos + after );
              CPPUNIT_ASSERT( fullstate.wm_.kickableTeammate() );
          }
      }

    // B1: two or more goalies in 17 or more players. std::sort() read the outside of the array,
    // if the goalies were at two of the second, the middle and the last of it (GCC).
    void testManyGoalies()
      {
          for ( int goalies = 2; goalies <= 30; ++goalies )
          {
              std::string script;
              for ( int i = 0; i < 30; ++i )
              {
                  script += ( i < goalies ? "o1g(" : "o(" ) + std::to_string( 10 + i * 3 ) + ",0) ";
              }

              PlayerScene scene;
              scene.play( script );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 11 ), scene.wm_.opponentObjects().size() );
              // the goalies are not removed before the other players
              CPPUNIT_ASSERT_EQUAL( std::min( goalies, 11 ),
                                    static_cast< int >( std::count_if( scene.wm_.opponentObjects().begin(), scene.wm_.opponentObjects().end(),
                                                                       []( const PlayerObject & p ) { return p.goalie(); } ) ) );
          }

          // the goalies are compared in the same way as the other players: the one (#1) without the number is removed
          checkIds( "/ 2 3 4 5 6 7 8 9 10 11 12 / ",
                    "hg(65,-20) | o1g(20,0) o1g(25,0) o1g(30,0) o1g(35,0) o1g(40,0) o1g(45,0) o1g(50,0) o1g(55,0) o1g(60,0) o1g(65,0) o1g(70,0)" );
      }

    // B2: some values of a new seen player were the old contents of the memory
    void testNewPlayer()
      {
          rcsc::Localization::PlayerT seen;
          seen.pos_.assign( 20.0, 0.0 );

          alignas( PlayerObject ) unsigned char memory[sizeof( PlayerObject )];
          std::memset( memory, 0xff, sizeof( memory ) );
          PlayerObject * player = new ( memory ) PlayerObject( rcsc::RIGHT, seen );
          const rcsc::Card card = player->card();
          const Vector2D move = player->lastSeenMove();
          const int move_accuracy = player->lastSeenMoveAccuracy();
          player->~PlayerObject();

          CPPUNIT_ASSERT_EQUAL( static_cast< int >( rcsc::NO_CARD ), static_cast< int >( card ) );
          CPPUNIT_ASSERT( ! move.isValid() );
          CPPUNIT_ASSERT_EQUAL( 1000, move_accuracy );
      }

    // B3: the matching used the null type. The default type is used instead.
    void testNoPlayerType()
      {
          check( {
              // no decision after fullstate
              { "fo5(20,0) ft3(30,0) skip | o(21,0) t(31,0)", "t3#1(31,0) o5#2(21,0)" },
              { "fo5(20,0) ft3(30,0) skip | u(22.59,0) u(32.61,0)", "t3#1(30,0)s1 o5#2(22.59,0) u#3(32.61,0)" },
          } );

          // not the fastest type: the player is between the limits of the two types after 10 cycles without decisions
          PlayerTypeSet::instance().generate( 5 );
          PlayerScene scene; // the fastest type is decided here
          const double default_speed = PlayerTypeSet::i().get( rcsc::Hetero_Default )->realSpeedMax();
          const double fastest_speed = PlayerTypeSet::i().get( rcsc::Hetero_Unknown )->realSpeedMax();
          CPPUNIT_ASSERT( default_speed + 0.01 < fastest_speed );
          const double d = ( default_speed + fastest_speed ) * 0.5 * 1.1 * 10 + 1.5;
          scene.play( "fo5(20,0) skip | skip | skip | skip | skip | skip | skip | skip | skip | skip | u(" + std::to_string( 20.0 + d ) + ",0)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "/ 1 / 2 " ), scene.ids() );
      }

    // B4: the kickable player is removed by the see message after the decision. The next update() read the removed player.
    // The ball is at (-5,0).
    void testLostKickable()
      {
          // by the limit of the number of players. The numbers 10 and 11 are not estimated from the other numbers.
          PlayerScene limit;
          limit.play( TEAMMATES.substr( 0, TEAMMATES.find( "t10" ) ) + "t(-5,0.5) t(70,20)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "1 2 3 4 5 6 7 8 9 10 / / " ), limit.ids() );
          CPPUNIT_ASSERT( limit.wm_.kickableTeammate() );
          CPPUNIT_ASSERT_EQUAL( 9, limit.wm_.kickableTeammate()->id() );
          limit.play( "decide t10(60,20) t11(65,20)" );
          CPPUNIT_ASSERT_EQUAL( std::string( "1 2 3 4 5 6 7 8 11 12 / / " ), limit.ids() );
          CPPUNIT_ASSERT( ! limit.wm_.kickableTeammate() );
          limit.play( "see" );

          // by the ghost check
          PlayerScene ghost;
          ghost.play( "u(-5,0.5)" );
          CPPUNIT_ASSERT( ghost.wm_.kickableOpponent() );
          CPPUNIT_ASSERT_EQUAL( std::string( "" ), ghost.play( "decide see" ) );
          CPPUNIT_ASSERT( ! ghost.wm_.kickableOpponent() );
          ghost.play( "see" );

          // only the removed one
          PlayerScene teammate;
          teammate.play( "u(-5,0.5) t3(-5,-0.5)" );
          CPPUNIT_ASSERT( teammate.wm_.kickableTeammate() );
          CPPUNIT_ASSERT( teammate.wm_.kickableOpponent() );
          teammate.play( "decide see" );
          CPPUNIT_ASSERT( &teammate.wm_.teammateObjects().front() == teammate.wm_.kickableTeammate() );
          CPPUNIT_ASSERT( ! teammate.wm_.kickableOpponent() );

          for ( const std::string & player : { std::string( "o5" ), std::string( "u" ) } )
          {
              PlayerScene opponent; // without the kickable teammate
              opponent.play( player + "(-5,0.5)" );
              const PlayerObject * kickable = opponent.wm_.kickableOpponent();
              CPPUNIT_ASSERT_MESSAGE( player, kickable );
              opponent.play( "decide " + player + "(-5,0.5)" );
              CPPUNIT_ASSERT_MESSAGE( player, kickable == opponent.wm_.kickableOpponent() );
          }
      }

    // B5: the player of the unknown team stayed in the list of the unknown players after it was heard as the goalie,
    // and the type of the heard goalie was not set before the kickable players were decided.
    void testHeardGoalieOfUnknownPlayers()
      {
          check( {
              { "u(50,0) | hg(50,0)", "og#1(50,0)s1h0" },
              { "u(50,0) o5(60,0) u(60,30) | hg(50,1)", "o5#1(60,0)s1 og#2(50,0)s1h0 u#3(60,30)s1" }, // the last one of the opponents
              { "u(50,0) | hg(50,1) | hg(50,2.9)", "og#1(50,2.9)s2h0" }, // the same goalie
              { "u(48,0) | h12(48,0) hg(48,0)", "o1g#1(48,0)s1h0" },
              { "u(48,1) o(48,-1.1) | hg(48,0)", "o#1(48,-1.1)s1 og#2(48,1)s1h0" },
          },
              Vector2D( 40.0, 0.0 ) );

          PlayerTypeSet::instance().generate( 5 );

          PlayerScene scene( Vector2D( 40.0, 0.0 ) );
          scene.wm_.setTheirGoalieUnum( 1 );
          scene.play( "type:o1=3 u(50,0) | hg(50,0)" );
          CPPUNIT_ASSERT( scene.wm_.getTheirGoalie() );
          CPPUNIT_ASSERT( scene.wm_.getTheirGoalie() == scene.wm_.theirPlayer( 1 ) );
          CPPUNIT_ASSERT_EQUAL( 3, scene.wm_.getTheirGoalie()->playerTypePtr()->id() );

          // The ball is at (40,0). The goalie can kick the ball only if the type is used (the same as testHeardType()).
          const PlayerType & type = largestType();
          const double y = ( PlayerTypeSet::i().get( rcsc::Hetero_Default )->kickableArea() + type.kickableArea() ) * 0.5 + 0.2;
          const std::string pos = "(40," + std::to_string( y ) + ")";
          for ( const std::string & before : { "o1g" + pos, "o" + pos, "u" + pos, std::string( "see" ) } )
          {
              PlayerScene kickable( Vector2D( 45.0, 0.0 ) );
              kickable.wm_.setTheirGoalieUnum( 1 );
              kickable.play( before + " | type:o1=" + std::to_string( type.id() ) + " hg" + pos );
              CPPUNIT_ASSERT_MESSAGE( before, kickable.wm_.kickableOpponent() );
              CPPUNIT_ASSERT_MESSAGE( before, kickable.wm_.kickableOpponent() == kickable.wm_.getTheirGoalie() );
          }

          // The type of the goalie without the number is the fastest one. (the new player, and then the known goalie)
          PlayerScene unknown( Vector2D( 45.0, 0.0 ) );
          const double default_area = PlayerTypeSet::i().get( rcsc::Hetero_Default )->kickableArea();
          const double fastest_area = PlayerTypeSet::i().get( rcsc::Hetero_Unknown )->kickableArea();
          CPPUNIT_ASSERT( 0.05 < std::fabs( fastest_area - default_area ) );
          const std::string goalie = "hg(40," + std::to_string( ( default_area + fastest_area ) * 0.5 + 0.2 ) + ")";
          for ( const char * before : { "see ", "" } )
          {
              unknown.play( before + goalie );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( before, default_area < fastest_area, unknown.wm_.kickableOpponent() != nullptr );
          }
      }

    // B6: id() restarted from 1, although the players that have the values were still in the lists
    void testId()
      {
          // fullstate: #1 and #2 remain, #3 is removed, and the others are new
          PlayerScene scene;
          CPPUNIT_ASSERT_EQUAL( std::string( "t3#2(40,0) t4#4(40,10) o5#1(20,0) o8#5(50,0)" ),
                                scene.play( "t3(40,0) o5(20,0) u(60,0) | ft3(40,0) ft4(40,10) fo5(20,0) fo8(50,0)" ) );

          // The value is not reused after the players are cleared before the kick-off, or in another WorldModel.
          PlayerScene other; // restarts the values for this test
          CPPUNIT_ASSERT_EQUAL( std::string( "o5#1(20,0)" ), other.play( "o5(20,0)" ) );
          scene.play( "o7(60,0)" ); // 2
          other.wm_.updateGameMode( rcsc::GameMode( rcsc::GameMode::BeforeKickOff, rcsc::NEUTRAL, other.now(), 0, 0 ), other.now() );
          CPPUNIT_ASSERT_EQUAL( std::string( "o8#3(60,0)" ), other.play( "o8(60,0)" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "o9#4(70,0)" ), other.play( "o9(70,0)" ) );
      }

    // B7: seenVelCount() stayed 0 after the velocity was seen once
    void testSeenVelCount()
      {
          rcsc::Localization::PlayerT seen;
          seen.pos_ = seen.rpos_ = Vector2D( 20.0, 0.0 );
          seen.vel_.assign( 0.5, 0.0 );

          PlayerObject player( rcsc::RIGHT, seen );
          player.updateBySee( rcsc::RIGHT, seen );
          for ( int i = 0; i <= 3; ++i )
          {
              CPPUNIT_ASSERT_EQUAL( i, player.seenVelCount() );
              player.update();
          }
          player.updateBySee( rcsc::RIGHT, seen );
          CPPUNIT_ASSERT_EQUAL( 0, player.seenVelCount() );

          // the upper limit is the same as that of the other counts
          player.forget();
          player.update();
          CPPUNIT_ASSERT_EQUAL( 1000, player.seenVelCount() );

          // the velocity given by the movement
          PlayerScene scene;
          for ( const Case & c : { Case{ "o5(20,0) | o5(20.5,0)", "0" }, Case{ "see", "1" }, Case{ "x3", "4" }, Case{ "fo5(21,0)", "0" }, Case{ "see", "1" } } )
          {
              scene.play( c.script );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( c.script, std::stoi( c.expected ), scene.wm_.opponentObjects().front().seenVelCount() );
          }
      }

    // B8: the kickable player of the unknown team is removed by the fullstate message after the decision.
    // The new player can have the same address, so it is not enough that the pointer is in the lists.
    void testLostKickableByFullstate()
      {
          for ( const char * late : { "decide fo5(20,0)", "decide ft3(20,0)" } )
          {
              PlayerScene scene;
              scene.play( "u(-5,0.5) t3(-5,-0.5)" );
              CPPUNIT_ASSERT( scene.wm_.kickableTeammate() );
              CPPUNIT_ASSERT( scene.wm_.kickableOpponent() );
              scene.play( late );
              CPPUNIT_ASSERT_MESSAGE( late, &scene.wm_.teammateObjects().front() == scene.wm_.kickableTeammate() );
              CPPUNIT_ASSERT_MESSAGE( late, ! scene.wm_.kickableOpponent() );
              scene.play( "see" );
          }
      }

    // B9: the type was null if it was not registered, and was used in the matching and the decision
    void testUnregisteredType()
      {
          check( {
              { "type:o5=3 type:t3=3 o5(20,0) t3(30,0) | o(21,0) t(31,0)", "t3#2(31,0) o5#1(21,0)" },
              { "type:o5=3 type:t3=3 o5(20,0) t3(30,0) | u(22.59,0) u(32.61,0)", "t3#2(30,0)s1 o5#1(22.59,0) u#3(32.61,0)" },
              // the defense line by the opponent that is not seen in the cycle, and the teammate that could kick the ball at (-5,0)
              { "type:o5=3 o5(20,0) | see", "o5#1(20,0)s1" },
              { "type:t3=3 t3(-5,0.5) | t3(-6,3)", "t3#1(-6,3)" },
              // the heard players
              { "type:o5=3 type:t3=3 h16(20,0) h3(30,0) | see", "t3#2(30,0)s1000h1 o5#1(20,0)s1000h1" },
          } );

          PlayerTypeSet::instance().generate( 5 );

          PlayerObject player;
          CPPUNIT_ASSERT( ! player.playerTypePtr() );
          for ( const int id : { 3, 99, 4, static_cast< int >( rcsc::Hetero_Unknown ), 99 } )
          {
              player.setPlayerType( id );
              CPPUNIT_ASSERT( player.playerTypePtr() );
              CPPUNIT_ASSERT_EQUAL( id == 99 ? static_cast< int >( rcsc::Hetero_Default ) : id, player.playerTypePtr()->id() );
          }
      }

    // B10: seenVel() and seenVelCount() were not set by the first observation of the player
    void testNewPlayerVelocity()
      {
          rcsc::Localization::PlayerT seen;
          seen.pos_ = seen.rpos_ = Vector2D( 20.0, 0.0 );

          PlayerObject not_seen( rcsc::RIGHT, seen );
          CPPUNIT_ASSERT_EQUAL( 1000, not_seen.seenVelCount() );
          CPPUNIT_ASSERT_EQUAL( 1000, not_seen.velCount() );

          seen.vel_.assign( 0.5, -0.25 );
          PlayerObject player( rcsc::RIGHT, seen );
          not_seen.updateBySee( rcsc::RIGHT, seen ); // now seen
          for ( PlayerObject * p : { &player, &not_seen } ) // the same values as those of the known player
          {
              for ( int i = 0; i <= 2; ++i )
              {
                  CPPUNIT_ASSERT_EQUAL( 0.5, p->seenVel().x );
                  CPPUNIT_ASSERT_EQUAL( -0.25, p->seenVel().y );
                  CPPUNIT_ASSERT_EQUAL( i, p->seenVelCount() );
                  CPPUNIT_ASSERT_EQUAL( i, p->velCount() );
                  p->update();
              }
          }
      }

    // B11: the number other than 1-11 was used as the index of the arrays of ourPlayer() and theirPlayer()
    void testIllegalNumber()
      {
          // The number 0 is written in the range of the arrays. Check it first, so that the test fails
          // without writing out of the range if the numbers are not checked.
          for ( const int unum : { 0, 12, 99, -2, 1000000 } )
          {
              PlayerScene scene;
              scene.localization_->guess_unum_ = unum;
              scene.localization_->guess_x_ = 0.0;

              const CerrCapture cerr;
              CPPUNIT_ASSERT_EQUAL( std::string( "t#3(25,0) o5#1(20,0) o#2(30,0) u#4(40,0)" ),
                                    scene.play( "o5(20,0) o(30,0) t(25,0) u(40,0)" ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "our : 7 [1, 0] ***ERROR*** (WorldModel::localizeSeenPlayers)"
                                                 " 3 illegal uniform number(s) of the seen players were ignored.\n" ),
                                    cerr.str() );
              CPPUNIT_ASSERT( ! scene.wm_.ourPlayer( unum ) );
              CPPUNIT_ASSERT( ! scene.wm_.theirPlayer( unum ) );
              CPPUNIT_ASSERT( scene.wm_.theirPlayer( 5 ) == &scene.wm_.opponentObjects().front() );

              // the same as the players without the number: matched by the distance, and the known number is kept
              CPPUNIT_ASSERT_EQUAL( std::string( "t#3(25.5,0) o5#1(20.5,0) o#2(30.5,0) u#4(40.5,0)" ),
                                    scene.play( "o(20.5,0) o(30.5,0) t(25.5,0) u(40.5,0)" ) );
          }

          // the number in the see message
          const CerrCapture cerr;
          check( {
              { "o0(20,0) t0(30,0)", "t#2(30,0) o#1(20,0)" },
              { "o12(20,0) t12(30,0)", "t#2(30,0) o#1(20,0)" },
              { "o1(20,0) o11(30,0) t1(40,0) t11(50,0)", "t1#3(40,0) t11#4(50,0) o1#1(20,0) o11#2(30,0)" },
          } );
          CPPUNIT_ASSERT_EQUAL( std::string( "our : 7 [1, 0] ***ERROR*** (WorldModel::localizeSeenPlayers)"
                                             " 2 illegal uniform number(s) of the seen players were ignored.\n"
                                             "our : 7 [1, 0] ***ERROR*** (WorldModel::localizeSeenPlayers)"
                                             " 2 illegal uniform number(s) of the seen players were ignored.\n" ),
                                cerr.str() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( WorldModelPlayersTest );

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
