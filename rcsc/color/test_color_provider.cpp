// -*-c++-*-

/*!
  \file test_color_provider.cpp
  \brief the unit test of rcsc::GradationColorProvider and rcsc::RGBColor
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

// GradationColorProvider::convertToColor() returns the last color for a value
// greater than or equal to 1.0 (including +inf), and the first color for a
// value less than or equal to 0.0 (including -inf) and NaN. RGBColor treats NaN
// as 0.0.
//
// The sources of rcsc/color are compiled into this program with
// _GLIBCXX_ASSERTIONS (not linked with librcsc), so that reading out of the
// colors (e.g. at 1.0 before the fix) stops the test, whatever the build
// settings of the library are.
// (Issue #158, docs/plan/2026-12-28-00_maintenance.md 4.2, S4, S5, S6)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "gray_scale_provider.h"
#include "thermo_color_provider.h"
#include "rgb_color.h"

#include <cppunit/extensions/HelperMacros.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

using rcsc::GradationColorProvider;
using rcsc::GrayScaleProvider;
using rcsc::RGBColor;
using rcsc::ThermoColorProvider;

namespace {

//! the tolerance of the components
constexpr double EPS = 1.0e-9;

constexpr double INF = std::numeric_limits< double >::infinity();
constexpr double NaN = std::numeric_limits< double >::quiet_NaN();

/*!
  \brief the colors of ThermoColorProvider (thermo_color_provider.cpp)
*/
std::vector< RGBColor >
thermo_colors()
{
    return { RGBColor( 0.0, 0.0, 0.0 ),   // black
             RGBColor( 0.0, 0.0, 1.0 ),   // blue
             RGBColor( 0.0, 1.0, 1.0 ),   // light blue
             RGBColor( 0.0, 1.0, 0.0 ),   // green
             RGBColor( 1.0, 1.0, 0.0 ),   // yellow
             RGBColor( 1.0, 0.0, 0.0 ) }; // red
}

/*!
  \brief the colors of GrayScaleProvider (gray_scale_provider.cpp)
*/
std::vector< RGBColor >
gray_colors()
{
    return { RGBColor( 0.0, 0.0, 0.0 ),   // black
             RGBColor( 1.0, 1.0, 1.0 ) }; // white
}

/*!
  \brief check the components of the color
*/
void
assert_color( const std::string & message,
              const RGBColor & expected,
              const RGBColor & actual )
{
    CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message + ": red", expected.red(), actual.red(), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message + ": green", expected.green(), actual.green(), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message + ": blue", expected.blue(), actual.blue(), EPS );
    CPPUNIT_ASSERT_DOUBLES_EQUAL_MESSAGE( message + ": alpha", expected.alpha(), actual.alpha(), EPS );
}

/*!
  \brief the values greater than or equal to 1.0
*/
std::vector< double >
values_of_last_color()
{
    return { 1.0, std::nextafter( 1.0, 2.0 ), 1.5, 2.0, 1.0e10, INF };
}

/*!
  \brief the values less than or equal to 0.0, and NaN
*/
std::vector< double >
values_of_first_color()
{
    return { 0.0, -0.0, std::nextafter( 0.0, -1.0 ), -0.5, -2.0, -1.0e10, -INF, NaN };
}

}

/*-------------------------------------------------------------------*/
/*!
  \class ColorProviderTest
*/
class ColorProviderTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( ColorProviderTest );
    CPPUNIT_TEST( testBoundaries );
    CPPUNIT_TEST( testMiddle );
    CPPUNIT_TEST( testGreaterThanOne );
    CPPUNIT_TEST( testLessThanZeroAndNaN );
    CPPUNIT_TEST( testAlpha );
    CPPUNIT_TEST( testRGBColor );
    CPPUNIT_TEST_SUITE_END();

private:

    // at k / ( number of colors - 1 ), the k-th color (1.0 is the last color)
    static
    void checkBoundaries( const std::string & name,
                          const GradationColorProvider & provider,
                          const std::vector< RGBColor > & colors )
      {
          const int n_range = static_cast< int >( colors.size() ) - 1;
          for ( int k = 0; k <= n_range; ++k )
          {
              const double value = static_cast< double >( k ) / n_range;
              assert_color( name + " at " + std::to_string( value ),
                            colors[k], provider.convertToColor( value ) );
          }
      }

    // in the middle of the k-th range, the mean of the colors at both ends
    static
    void checkMiddle( const std::string & name,
                      const GradationColorProvider & provider,
                      const std::vector< RGBColor > & colors )
      {
          const int n_range = static_cast< int >( colors.size() ) - 1;
          for ( int k = 0; k < n_range; ++k )
          {
              const double value = ( k + 0.5 ) / n_range;
              const RGBColor & c1 = colors[k];
              const RGBColor & c2 = colors[k + 1];
              const RGBColor expected( ( c1.red() + c2.red() ) * 0.5,
                                       ( c1.green() + c2.green() ) * 0.5,
                                       ( c1.blue() + c2.blue() ) * 0.5 );
              assert_color( name + " at " + std::to_string( value ),
                            expected, provider.convertToColor( value ) );
          }
      }

public:

    void testBoundaries()
      {
          checkBoundaries( "thermo", ThermoColorProvider(), thermo_colors() );
          checkBoundaries( "gray", GrayScaleProvider(), gray_colors() );
      }

    void testMiddle()
      {
          checkMiddle( "thermo", ThermoColorProvider(), thermo_colors() );
          checkMiddle( "gray", GrayScaleProvider(), gray_colors() );
      }

    // 1.0 or greater, including +inf: the last color
    void testGreaterThanOne()
      {
          const ThermoColorProvider thermo;
          const GrayScaleProvider gray;
          for ( const double value : values_of_last_color() )
          {
              const std::string at = " at " + std::to_string( value );
              assert_color( "thermo" + at, thermo_colors().back(), thermo.convertToColor( value ) );
              assert_color( "gray" + at, gray_colors().back(), gray.convertToColor( value ) );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( "thermo" + at, std::string( "#FF0000" ),
                                            thermo.convertToColor( value ).name() );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( "gray" + at, std::string( "#FFFFFF" ),
                                            gray.convertToColor( value ).name() );
          }
      }

    // 0.0 or less, including -inf, and NaN: the first color
    void testLessThanZeroAndNaN()
      {
          const ThermoColorProvider thermo;
          const GrayScaleProvider gray;
          for ( const double value : values_of_first_color() )
          {
              const std::string at = " at " + std::to_string( value );
              assert_color( "thermo" + at, thermo_colors().front(), thermo.convertToColor( value ) );
              assert_color( "gray" + at, gray_colors().front(), gray.convertToColor( value ) );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( "thermo" + at, std::string( "#000000" ),
                                            thermo.convertToColor( value ).name() );
              CPPUNIT_ASSERT_EQUAL_MESSAGE( "gray" + at, std::string( "#000000" ),
                                            gray.convertToColor( value ).name() );
          }
      }

    // the alpha value given to the constructor and setAlpha() is that of the
    // color, also for the values out of [0.0, 1.0]
    void testAlpha()
      {
          ThermoColorProvider thermo( 0.5 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.5, thermo.convertToColor( 0.3 ).alpha(), EPS );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.5, thermo.convertToColor( 2.0 ).alpha(), EPS );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.5, thermo.convertToColor( NaN ).alpha(), EPS );
          // alpha 0.5 is 128 (0x80), "#AARRGGBB"
          CPPUNIT_ASSERT_EQUAL( std::string( "#80FF0000" ), thermo.convertToColor( 1.0 ).name() );

          thermo.setAlpha( 0.25 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.25, thermo.convertToColor( 0.7 ).alpha(), EPS );

          thermo.setAlpha( 2.0 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 1.0, thermo.convertToColor( 0.7 ).alpha(), EPS );

          // NaN is 0.0 in RGBColor
          thermo.setAlpha( NaN );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.0, thermo.convertToColor( 0.7 ).alpha(), EPS );
      }

    // the components are clamped to [0.0, 1.0], and NaN is 0.0
    void testRGBColor()
      {
          assert_color( "in range",
                        RGBColor( 0.25, 0.5, 0.75, 1.0 ), RGBColor( 0.25, 0.5, 0.75 ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "#4080C0" ), RGBColor( 0.25, 0.5, 0.75 ).name() );

          const RGBColor out_of_range( -1.0, 2.0, INF, -INF );
          CPPUNIT_ASSERT_EQUAL( 0.0, out_of_range.red() );
          CPPUNIT_ASSERT_EQUAL( 1.0, out_of_range.green() );
          CPPUNIT_ASSERT_EQUAL( 1.0, out_of_range.blue() );
          CPPUNIT_ASSERT_EQUAL( 0.0, out_of_range.alpha() );

          const RGBColor nan_red( NaN, 0.5, 1.0 );
          CPPUNIT_ASSERT_EQUAL( 0.0, nan_red.red() );
          CPPUNIT_ASSERT_EQUAL( 0.5, nan_red.green() );
          CPPUNIT_ASSERT_EQUAL( 1.0, nan_red.blue() );
          CPPUNIT_ASSERT_EQUAL( 1.0, nan_red.alpha() );
          CPPUNIT_ASSERT_EQUAL( std::string( "#0080FF" ), nan_red.name() );

          const RGBColor all_nan( NaN, NaN, NaN, NaN );
          CPPUNIT_ASSERT_EQUAL( 0.0, all_nan.red() );
          CPPUNIT_ASSERT_EQUAL( 0.0, all_nan.green() );
          CPPUNIT_ASSERT_EQUAL( 0.0, all_nan.blue() );
          CPPUNIT_ASSERT_EQUAL( 0.0, all_nan.alpha() );
          CPPUNIT_ASSERT_EQUAL( std::string( "#00000000" ), all_nan.name() );

          // blend() with NaN in the rate
          const RGBColor blended = RGBColor::blend( RGBColor( 1.0, 1.0, 1.0 ), RGBColor(), NaN );
          CPPUNIT_ASSERT_EQUAL( std::string( "#00000000" ), blended.name() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( ColorProviderTest );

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
