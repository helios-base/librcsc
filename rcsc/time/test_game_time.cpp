// -*-c++-*-

/*!
  \file test_game_time.cpp
  \brief the unit test of the comparison operators of rcsc::GameTime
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

// The comparison operators of GameTime are the defaulted operator== and
// operator<=> of C++20, and they compare the cycle and then the stopped cycle,
// as the six operators before them. (docs/plan/2026-12-16-00_cxx20-migration.md S7)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <rcsc/game_time.h>

#include <cppunit/extensions/HelperMacros.h>

#include <compare>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

using rcsc::GameTime;

namespace {

/*!
  \brief the order of the six operators before C++20: the cycle, and then the stopped cycle
*/
int
expected_order( const GameTime & lhs,
                const GameTime & rhs )
{
    if ( lhs.cycle() != rhs.cycle() )
    {
        return lhs.cycle() < rhs.cycle() ? -1 : 1;
    }
    if ( lhs.stopped() != rhs.stopped() )
    {
        return lhs.stopped() < rhs.stopped() ? -1 : 1;
    }
    return 0;
}

std::string
to_string( const GameTime & lhs,
           const GameTime & rhs )
{
    std::ostringstream os;
    os << lhs << " " << rhs;
    return os.str();
}

}

/*-------------------------------------------------------------------*/
/*!

 */
class GameTimeTest
    : public CppUnit::TestFixture {

    CPPUNIT_TEST_SUITE( GameTimeTest );
    CPPUNIT_TEST( testOperators );
    CPPUNIT_TEST( testSameCycle );
    CPPUNIT_TEST( testThreeWay );
    CPPUNIT_TEST( testContainers );
    CPPUNIT_TEST_SUITE_END();

public:
    void setUp() override
      { }

    void tearDown() override
      { }

protected:
    void testOperators();
    void testSameCycle();
    void testThreeWay();
    void testContainers();
};

CPPUNIT_TEST_SUITE_REGISTRATION( GameTimeTest );

/*-------------------------------------------------------------------*/
/*!
  \brief all the pairs of the times: the six operators give the order of the cycle and the stopped cycle
*/
void
GameTimeTest::testOperators()
{
    const std::vector< GameTime > times = {
        GameTime( -1, 0 ), GameTime( 0, 0 ), GameTime( 0, 1 ), GameTime( 0, 5 ),
        GameTime( 1, 0 ), GameTime( 1, 3 ), GameTime( 100, 0 ), GameTime( 100, 2 ),
        GameTime( 6000, 0 ), GameTime( 2147483647, 2147483647 ),
    };

    for ( const GameTime & lhs : times )
    {
        for ( const GameTime & rhs : times )
        {
            const std::string message = to_string( lhs, rhs );
            const int order = expected_order( lhs, rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order == 0, lhs == rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order != 0, lhs != rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order < 0, lhs < rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order <= 0, lhs <= rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order > 0, lhs > rhs );
            CPPUNIT_ASSERT_EQUAL_MESSAGE( message, order >= 0, lhs >= rhs );
        }
    }
}

/*-------------------------------------------------------------------*/
/*!
  \brief the same cycle and the different stopped cycles
*/
void
GameTimeTest::testSameCycle()
{
    const GameTime a( 10, 2 );
    const GameTime b( 10, 3 );

    CPPUNIT_ASSERT( ! ( a == b ) );
    CPPUNIT_ASSERT( a != b );
    CPPUNIT_ASSERT( a < b );
    CPPUNIT_ASSERT( a <= b );
    CPPUNIT_ASSERT( ! ( a > b ) );
    CPPUNIT_ASSERT( ! ( a >= b ) );

    // a larger cycle is later, whatever the stopped cycle is
    CPPUNIT_ASSERT( GameTime( 10, 100 ) < GameTime( 11, 0 ) );
}

/*-------------------------------------------------------------------*/
/*!
  \brief operator<=> gives std::strong_ordering
*/
void
GameTimeTest::testThreeWay()
{
    static_assert( std::is_same_v< decltype( GameTime() <=> GameTime() ), std::strong_ordering > );

    CPPUNIT_ASSERT( ( GameTime( 1, 0 ) <=> GameTime( 2, 0 ) ) == std::strong_ordering::less );
    CPPUNIT_ASSERT( ( GameTime( 2, 1 ) <=> GameTime( 2, 0 ) ) == std::strong_ordering::greater );
    CPPUNIT_ASSERT( ( GameTime( 2, 1 ) <=> GameTime( 2, 1 ) ) == std::strong_ordering::equal );
}

/*-------------------------------------------------------------------*/
/*!
  \brief the ordered containers, which use operator<, and the compare functions of GameTime
*/
void
GameTimeTest::testContainers()
{
    std::set< GameTime > times = { GameTime( 2, 0 ), GameTime( 1, 5 ), GameTime( 1, 0 ), GameTime( 2, 0 ) };
    CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), times.size() );
    std::vector< GameTime > sorted( times.begin(), times.end() );
    CPPUNIT_ASSERT( sorted[0] == GameTime( 1, 0 ) );
    CPPUNIT_ASSERT( sorted[1] == GameTime( 1, 5 ) );
    CPPUNIT_ASSERT( sorted[2] == GameTime( 2, 0 ) );

    std::map< GameTime, int, GameTime::Greater > later_first;
    later_first[GameTime( 1, 0 )] = 1;
    later_first[GameTime( 3, 0 )] = 3;
    later_first[GameTime( 2, 0 )] = 2;
    CPPUNIT_ASSERT_EQUAL( 3, later_first.begin()->second );
    CPPUNIT_ASSERT( GameTime::Less()( GameTime( 1, 1 ), GameTime( 1, 2 ) ) );
}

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
