// -*-c++-*-

/*!
  \file test_heatmap.cpp
  \brief the unit test of rcsc::Heatmap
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

// The format is described in heatmap.h, and in docs/plan/2026-12-26-00_heatmap.md 4.1.
// librcsc built without zlib writes b8, b16 and b32 instead of z8, z16 and z32, and cannot read them.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "heatmap.h"

#include <cppunit/extensions/HelperMacros.h>

#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <vector>

using rcsc::Heatmap;
using rcsc::Rect2D;
using rcsc::Vector2D;

namespace {

const double NO_VALUE = std::numeric_limits< double >::quiet_NaN();

#ifdef HAVE_LIBZ
const std::string WRITTEN = "z"; // the first character of the written encodings
#else
const std::string WRITTEN = "b";
#endif

/*!
  \brief create a heatmap that has one row and the values
*/
Heatmap
create_row( const std::vector< double > & values )
{
    Heatmap heatmap = Heatmap::from_first_cell( "row", Vector2D( 0.0, 0.0 ), 1.0, 1.0,
                                                static_cast< int >( values.size() ), 1 );
    for ( int i = 0; i < heatmap.cols(); ++i )
    {
        heatmap.setValue( i, 0, values[i] );
    }
    return heatmap;
}

/*!
  \brief read the text, which must not be broken
*/
Heatmap
read_text( const std::string & text )
{
    std::string error;
    const std::optional< Heatmap > result = Heatmap::parse( text, &error );
    CPPUNIT_ASSERT_MESSAGE( text + ": " + error, result.has_value() );
    CPPUNIT_ASSERT_EQUAL( std::string(), error );
    return *result;
}

/*!
  \brief read the header of the text, which must not be broken
*/
Heatmap::Header
read_header( const std::string & text )
{
    std::string error;
    const std::optional< Heatmap::Header > result = Heatmap::parse_header( text, &error );
    CPPUNIT_ASSERT_MESSAGE( text + ": " + error, result.has_value() );
    CPPUNIT_ASSERT_EQUAL( std::string(), error );
    return *result;
}

/*!
  \brief write the heatmap and read it
*/
Heatmap
restore( const Heatmap & heatmap,
         const Heatmap::Precision & precision = Heatmap::Precision() )
{
    return read_text( heatmap.encode( precision ) );
}

/*!
  \brief get the encoding used to write the heatmap (e.g. "z8")
*/
std::string
get_encoding( const Heatmap & heatmap,
              const Heatmap::Precision & precision = Heatmap::Precision() )
{
    return read_header( heatmap.encode( precision ) ).encoding_;
}

/*!
  \brief print the value as the agents do
*/
std::string
print( const double value,
       const int digits )
{
    char buf[512];
    std::snprintf( buf, sizeof( buf ), "%.*f", digits, value );

    // "-0.000" is the same number as "0.000"
    const std::string str = buf;
    return ( str[0] == '-' && str.find_first_of( "123456789" ) == std::string::npos
             ? str.substr( 1 )
             : str );
}

/*!
  \brief check that the text is rejected with a reason
*/
void
assert_broken( const std::string & text )
{
    std::string error;
    CPPUNIT_ASSERT_MESSAGE( text, ! Heatmap::parse( text, &error ) );
    CPPUNIT_ASSERT_MESSAGE( text, ! error.empty() );
    CPPUNIT_ASSERT_MESSAGE( text, ! Heatmap::parse( text ) ); // without the reason
}

}

class HeatmapTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( HeatmapTest );
    CPPUNIT_TEST( testWrittenText );
    CPPUNIT_TEST( testRoundTripBits );
    CPPUNIT_TEST( testNoValue );
    CPPUNIT_TEST( testSameValues );
    CPPUNIT_TEST( testIllegalValues );
    CPPUNIT_TEST( testDigits );
    CPPUNIT_TEST( testDigitsChooseBits );
    CPPUNIT_TEST( testRoundingAsPrintf );
    CPPUNIT_TEST( testHeaderRange );
    CPPUNIT_TEST( testHeaderRangeWidened );
    CPPUNIT_TEST( testHeaderRangeChoosesBits );
    CPPUNIT_TEST( testIllegalHeaderRange );
    CPPUNIT_TEST( testHeaderRangeNoValue );
    CPPUNIT_TEST( testCellAt );
    CPPUNIT_TEST( testRect );
    CPPUNIT_TEST( testFirstCell );
    CPPUNIT_TEST( testIllegalGrid );
    CPPUNIT_TEST( testName );
    CPPUNIT_TEST( testIndex );
    CPPUNIT_TEST( testIndexRange );
    CPPUNIT_TEST( testIndexName );
    CPPUNIT_TEST( testTakeIndex );
    CPPUNIT_TEST( testDataWrittenByPython );
    CPPUNIT_TEST( testBrokenHeader );
    CPPUNIT_TEST( testBrokenData );
    CPPUNIT_TEST( testParseHeader );
    CPPUNIT_TEST_SUITE_END();

public:

    void testWrittenText()
      {
          Heatmap heatmap( "pass", Rect2D::from_corners( -10.5, -4.0, -7.5, -2.0 ), 1.5, 1.0 );
          heatmap.setValue( 0, 0, 0.1 );
          heatmap.setValue( 1, 1, -2.0 );

          const std::string text = heatmap.encode();
          const std::string expected = "pass 2 2 -10.5 -4 1.5 1 -2 0.1 " + WRITTEN + "16 ";
          CPPUNIT_ASSERT_EQUAL( expected, text.substr( 0, expected.length() ) );
          CPPUNIT_ASSERT( expected.length() < text.length() );
          CPPUNIT_ASSERT( text.find_first_of( "\r\n\"'()", 0 ) == std::string::npos );

          // an invalid heatmap is not written
          CPPUNIT_ASSERT_EQUAL( std::string(), Heatmap().encode() );
          CPPUNIT_ASSERT_EQUAL( std::string(), Heatmap().encodeIndex() );
      }

    void testRoundTripBits()
      {
          Heatmap heatmap( "value", Rect2D::from_corners( -20.0, -10.0, 20.0, 10.0 ), 0.5, 0.25 );
          CPPUNIT_ASSERT_EQUAL( 80, heatmap.cols() );
          CPPUNIT_ASSERT_EQUAL( 80, heatmap.rows() );

          std::mt19937 engine( 1 );
          std::normal_distribution< double > dist( 3.0, 100.0 );
          for ( int row = 0; row < heatmap.rows(); ++row )
          {
              for ( int col = 0; col < heatmap.cols(); ++col )
              {
                  if ( ( row + col ) % 7 != 0 )
                  {
                      heatmap.setValue( col, row, dist( engine ) );
                  }
              }
          }

          const std::optional< Heatmap::Range > range = heatmap.valueRange();
          CPPUNIT_ASSERT( range.has_value() );
          const double width = range->max_ - range->min_;

          assertRoundTrip( heatmap, Heatmap::Precision::bits8(), "8", width / 508.0 );
          assertRoundTrip( heatmap, Heatmap::Precision::bits16(), "16", width / 131068.0 );
          assertRoundTrip( heatmap, Heatmap::Precision::bits32(), "32", 1000.0 / 16777216.0 );
      }

    void assertRoundTrip( const Heatmap & heatmap,
                          const Heatmap::Precision & precision,
                          const std::string & bits,
                          const double max_error )
      {
          CPPUNIT_ASSERT_EQUAL( WRITTEN + bits, get_encoding( heatmap, precision ) );

          const Heatmap result = restore( heatmap, precision );
          CPPUNIT_ASSERT( result.isValid() );
          CPPUNIT_ASSERT_EQUAL( heatmap.name(), result.name() );
          CPPUNIT_ASSERT_EQUAL( heatmap.cols(), result.cols() );
          CPPUNIT_ASSERT_EQUAL( heatmap.rows(), result.rows() );
          CPPUNIT_ASSERT_EQUAL( heatmap.left(), result.left() );
          CPPUNIT_ASSERT_EQUAL( heatmap.top(), result.top() );
          CPPUNIT_ASSERT_EQUAL( heatmap.cellWidth(), result.cellWidth() );
          CPPUNIT_ASSERT_EQUAL( heatmap.cellHeight(), result.cellHeight() );

          for ( int row = 0; row < heatmap.rows(); ++row )
          {
              for ( int col = 0; col < heatmap.cols(); ++col )
              {
                  const double expected = heatmap.value( col, row );
                  const double actual = result.value( col, row );
                  if ( std::isnan( expected ) )
                  {
                      CPPUNIT_ASSERT( std::isnan( actual ) );
                  }
                  else
                  {
                      CPPUNIT_ASSERT_DOUBLES_EQUAL( expected, actual, max_error * 1.000001 );
                  }
              }
          }

          // the minimum and the maximum are restored exactly by 8 and 16 bits
          if ( bits != "32" )
          {
              const std::optional< Heatmap::Range > range = heatmap.valueRange();
              const std::optional< Heatmap::Range > result_range = result.valueRange();
              CPPUNIT_ASSERT( range.has_value() );
              CPPUNIT_ASSERT( result_range.has_value() );
              CPPUNIT_ASSERT_EQUAL( range->min_, result_range->min_ );
              CPPUNIT_ASSERT_EQUAL( range->max_, result_range->max_ );
          }
      }

    void testNoValue()
      {
          Heatmap heatmap( "empty", Rect2D::from_corners( 0.0, 0.0, 2.0, 2.0 ), 1.0, 1.0 );
          CPPUNIT_ASSERT( ! heatmap.valueRange() );

          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              const std::string text = heatmap.encode( precision );
              CPPUNIT_ASSERT_EQUAL( std::string( "empty 2 2 0 0 1 1 nan nan " ), text.substr( 0, 26 ) );

              const Heatmap result = read_text( text );
              CPPUNIT_ASSERT( ! result.valueRange() );
              CPPUNIT_ASSERT( std::isnan( result.value( 1, 1 ) ) );
          }
      }

    void testSameValues()
      {
          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              const Heatmap result = restore( create_row( { 0.5, NO_VALUE, 0.5 } ), precision );
              CPPUNIT_ASSERT_EQUAL( 0.5, result.value( 0, 0 ) );
              CPPUNIT_ASSERT( std::isnan( result.value( 1, 0 ) ) );
              CPPUNIT_ASSERT_EQUAL( 0.5, result.value( 2, 0 ) );
          }
      }

    void testIllegalValues()
      {
          // the values often used for "illegal" remove the value, and do not widen the range
          Heatmap heatmap = create_row( { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 } );
          CPPUNIT_ASSERT( heatmap.setValue( 0, 0, NO_VALUE ) );
          CPPUNIT_ASSERT( heatmap.setValue( 1, 0, std::numeric_limits< double >::infinity() ) );
          CPPUNIT_ASSERT( heatmap.setValue( 2, 0, -std::numeric_limits< double >::infinity() ) );
          CPPUNIT_ASSERT( heatmap.setValue( 3, 0, -std::numeric_limits< double >::max() ) );
          for ( int i = 0; i < 4; ++i )
          {
              CPPUNIT_ASSERT( std::isnan( heatmap.value( i, 0 ) ) );
          }

          const std::optional< Heatmap::Range > range = heatmap.valueRange();
          CPPUNIT_ASSERT( range.has_value() );
          CPPUNIT_ASSERT_EQUAL( 5.0, range->min_ );
          CPPUNIT_ASSERT_EQUAL( 6.0, range->max_ );

          // the largest legal values
          const double largest = std::numeric_limits< float >::max();
          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              const Heatmap result = restore( create_row( { -largest, 0.0, largest } ), precision );
              CPPUNIT_ASSERT_EQUAL( -largest, result.value( 0, 0 ) );
              CPPUNIT_ASSERT_EQUAL( largest, result.value( 2, 0 ) );
          }
      }

    // The restored values are printed as the original values are (S12)
    void testDigits()
      {
          std::mt19937 engine( 2 );
          for ( int digits = 0; digits <= 4; ++digits )
          {
              for ( const double width : { 0.01, 0.2, 1.0, 12.0, 60.0, 900.0, 3000.0 } )
              {
                  const double max_abs = width * 1.5;
                  if ( 1.0e7 < max_abs * std::pow( 10.0, digits ) )
                  {
                      continue; // more than the digits of the single precision
                  }

                  std::uniform_real_distribution< double > dist( -width * 0.5, width * 0.5 );
                  std::vector< double > values( 2000 );
                  for ( double & v : values )
                  {
                      v = dist( engine );
                  }

                  const Heatmap result = restore( create_row( values ), digits );
                  for ( int i = 0; i < result.cols(); ++i )
                  {
                      CPPUNIT_ASSERT_EQUAL( print( values[i], digits ), print( result.value( i, 0 ), digits ) );
                  }
              }
          }

          // 3 decimal places by default
          const Heatmap result = restore( create_row( { 0.0, 0.12345, 100.0 } ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "0.123" ), print( result.value( 1, 0 ), 3 ) );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.123, result.value( 1, 0 ), 1.0e-6 );
      }

    void testDigitsChooseBits()
      {
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( create_row( { 0.0, 0.253 } ) ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( create_row( { 0.0, 0.254 } ) ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( create_row( { -65.0, 0.533 } ) ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "32", get_encoding( create_row( { -65.0, 0.534 } ) ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( create_row( { 0.0, 2.53 } ), 2 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( create_row( { 0.0, 2.54 } ), 2 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( create_row( { 0.0, 253.0 } ), 0 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( create_row( { 0.0, 254.0 } ), 0 ) );

          // every step can be restored at the largest width of each number of the bits
          assertAllSteps( 253, WRITTEN + "8" );
          assertAllSteps( 65533, WRITTEN + "16" );

          // the number of the decimal places is limited
          CPPUNIT_ASSERT_EQUAL( 0, Heatmap::Precision( -1 ).digits() );
          CPPUNIT_ASSERT_EQUAL( 9, Heatmap::Precision( 100 ).digits() );
          CPPUNIT_ASSERT_EQUAL( 3, Heatmap::Precision().digits() );
          CPPUNIT_ASSERT_EQUAL( 0, Heatmap::Precision().bits() );
          CPPUNIT_ASSERT_EQUAL( -1, Heatmap::Precision::bits8().digits() );
          CPPUNIT_ASSERT_EQUAL( 8, Heatmap::Precision::bits8().bits() );
      }

    void assertAllSteps( const int steps,
                         const std::string & encoding )
      {
          std::vector< double > values;
          for ( int i = 0; i <= steps; ++i )
          {
              values.push_back( ( i - steps / 3 ) / 1000.0 );
          }

          const Heatmap heatmap = create_row( values );
          CPPUNIT_ASSERT_EQUAL( encoding, get_encoding( heatmap ) );
          const Heatmap result = restore( heatmap );
          for ( int i = 0; i <= steps; ++i )
          {
              CPPUNIT_ASSERT_EQUAL( print( values[i], 3 ), print( result.value( i, 0 ), 3 ) );
          }
      }

    void testRoundingAsPrintf()
      {
          // the middle of two numbers in decimal, which is not exact in binary
          std::vector< double > values = { 0.0005, 1.0005, 2.0005, 1.0015, 0.0625, 0.1875, -0.0005, -1.0005,
                                           2.6745, 1234.5675, 1.0e6 + 0.0005, 1.0e12 + 0.0005, 1.0e20, 1.0e30 };
          for ( int i = -5000; i <= 5000; ++i )
          {
              values.push_back( i / 1000.0 + 0.0005 );
          }

          for ( const double v : values )
          {
              // the minimum is written with all digits
              const Heatmap::Header header = read_header( create_row( { v } ).encode() );
              CPPUNIT_ASSERT_EQUAL( print( v, 3 ), print( header.min_value_, 3 ) );
              CPPUNIT_ASSERT_EQUAL( std::strtod( print( v, 3 ).c_str(), nullptr ), header.min_value_ );
          }
      }

    void assertHeaderRange( const double expected_min,
                            const double expected_max,
                            const Heatmap & heatmap,
                            const Heatmap::Precision & precision = Heatmap::Precision() )
      {
          const Heatmap::Header header = read_header( heatmap.encode( precision ) );
          CPPUNIT_ASSERT_EQUAL( expected_min, header.min_value_ );
          CPPUNIT_ASSERT_EQUAL( expected_max, header.max_value_ );
      }

    void testHeaderRange()
      {
          std::vector< double > values;
          for ( int i = 0; i <= 500; ++i )
          {
              values.push_back( i % 7 == 4 ? NO_VALUE : i / 1000.0 );
          }
          Heatmap heatmap = create_row( values );
          const std::string text_without_range = heatmap.encode();
          assertHeaderRange( 0.0, 0.5, heatmap );

          CPPUNIT_ASSERT( heatmap.setHeaderRange( -1.0, 2.0 ) );
          CPPUNIT_ASSERT( heatmap.encode().starts_with( "row 501 1 -0.5 -0.5 1 1 -1 2 " ) );
          assertHeaderRange( -1.0, 2.0, heatmap );
          assertHeaderRange( -1.0, 2.0, heatmap, Heatmap::Precision::bits8() );
          assertHeaderRange( -1.0, 2.0, heatmap, Heatmap::Precision::bits16() );
          assertHeaderRange( -1.0, 2.0, heatmap, Heatmap::Precision::bits32() );

          // the values are restored, though the error depends on the width of the range
          assertRestored( heatmap, Heatmap::Precision(), 3.0 / 131068.0 );
          assertRestored( heatmap, Heatmap::Precision::bits8(), 3.0 / 508.0 );
          assertRestored( heatmap, Heatmap::Precision::bits16(), 3.0 / 131068.0 );
          assertRestored( heatmap, Heatmap::Precision::bits32(), 1.0 / 16777216.0 );

          // this is not the range of the values
          const std::optional< Heatmap::Range > range = heatmap.valueRange();
          CPPUNIT_ASSERT( range.has_value() );
          CPPUNIT_ASSERT_EQUAL( 0.0, range->min_ );
          CPPUNIT_ASSERT_EQUAL( 0.5, range->max_ );

          // the last one is used
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 1.0 ) );
          assertHeaderRange( 0.0, 1.0, heatmap );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -0.0, 0.5 ) );
          CPPUNIT_ASSERT_EQUAL( text_without_range, heatmap.encode() );

          // "-0" is not written
          Heatmap positive = create_row( { 0.25, 0.5 } );
          CPPUNIT_ASSERT( positive.setHeaderRange( -0.0, 1.0 ) );
          CPPUNIT_ASSERT( positive.encode().starts_with( "row 2 1 -0.5 -0.5 1 1 0 1 " ) );

          // the range is not kept by the reader
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -1.0, 2.0 ) );
          assertHeaderRange( 0.0, 0.5, restore( heatmap, Heatmap::Precision::bits32() ) );
      }

    void assertRestored( const Heatmap & heatmap,
                         const Heatmap::Precision & precision,
                         const double max_error )
      {
          const Heatmap result = restore( heatmap, precision );
          CPPUNIT_ASSERT_EQUAL( heatmap.cols(), result.cols() );
          for ( int i = 0; i < heatmap.cols(); ++i )
          {
              if ( std::isnan( heatmap.value( i, 0 ) ) )
              {
                  CPPUNIT_ASSERT( std::isnan( result.value( i, 0 ) ) );
              }
              else
              {
                  CPPUNIT_ASSERT_DOUBLES_EQUAL( heatmap.value( i, 0 ), result.value( i, 0 ), max_error * 1.000001 );
              }
          }
      }

    void testHeaderRangeWidened()
      {
          // no value is lost
          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              Heatmap heatmap = create_row( { -0.25, 0.5, NO_VALUE, 1.5 } );
              CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 2.0 ) );
              assertHeaderRange( -0.25, 2.0, heatmap, precision );
              CPPUNIT_ASSERT_EQUAL( -0.25, restore( heatmap, precision ).value( 0, 0 ) );

              CPPUNIT_ASSERT( heatmap.setHeaderRange( -1.0, 1.0 ) );
              assertHeaderRange( -1.0, 1.5, heatmap, precision );
              CPPUNIT_ASSERT_EQUAL( 1.5, restore( heatmap, precision ).value( 3, 0 ) );

              CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 1.0 ) );
              assertHeaderRange( -0.25, 1.5, heatmap, precision );

              // no value is in the range
              CPPUNIT_ASSERT( heatmap.setHeaderRange( 10.0, 20.0 ) );
              assertHeaderRange( -0.25, 20.0, heatmap, precision );
              CPPUNIT_ASSERT( heatmap.setHeaderRange( -20.0, -10.0 ) );
              assertHeaderRange( -20.0, 1.5, heatmap, precision );

              // the values set after the range
              CPPUNIT_ASSERT( heatmap.setValue( 2, 0, 3.0 ) );
              assertHeaderRange( -20.0, 3.0, heatmap, precision );
          }

          // The rounded values are compared with the range, which is not rounded.
          Heatmap heatmap = create_row( { 0.0004, 0.9996 } );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0002, 0.9998 ) );
          assertHeaderRange( 0.0, 1.0, heatmap );
          assertHeaderRange( 0.0002, 0.9998, heatmap, 4 );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -0.12345, 1.98765 ) );
          assertHeaderRange( -0.12345, 1.98765, heatmap );
          assertHeaderRange( -0.12345, 1.98765, heatmap, 0 );
      }

    void testHeaderRangeChoosesBits()
      {
          Heatmap heatmap = create_row( { 0.0, 0.1 } );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( heatmap ) );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 0.253 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( heatmap ) );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 0.254 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( heatmap ) );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -65.0, 0.533 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( heatmap ) );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -65.0, 0.534 ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "32", get_encoding( heatmap ) );

          // the specified number of the bits is not changed
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "8", get_encoding( heatmap, Heatmap::Precision::bits8() ) );
          CPPUNIT_ASSERT_EQUAL( WRITTEN + "16", get_encoding( heatmap, Heatmap::Precision::bits16() ) );

          // The same numbers can be printed, even if the range is not a multiple of the step,
          // and is nearly half a step wider than the largest width of each number of the bits.
          assertAllStepsInRange( 253, WRITTEN + "8" );
          assertAllStepsInRange( 65533, WRITTEN + "16" );
      }

    void assertAllStepsInRange( const int steps,
                                const std::string & encoding )
      {
          for ( const double offset : { 0.01, 0.1, 0.25, 0.4, 0.49 } )
          {
              std::vector< double > values;
              for ( int i = 1; i < steps; ++i )
              {
                  values.push_back( ( i - steps / 3 ) / 1000.0 );
              }

              Heatmap heatmap = create_row( values );
              const double min_value = ( -steps / 3 + offset ) / 1000.0;
              CPPUNIT_ASSERT( heatmap.setHeaderRange( min_value, min_value + ( steps + 0.49 ) / 1000.0 ) );
              CPPUNIT_ASSERT_EQUAL( encoding, get_encoding( heatmap ) );
              const Heatmap result = restore( heatmap );
              for ( int i = 0; i < result.cols(); ++i )
              {
                  CPPUNIT_ASSERT_EQUAL( print( values[i], 3 ), print( result.value( i, 0 ), 3 ) );
              }
          }
      }

    void testIllegalHeaderRange()
      {
          const double infinity = std::numeric_limits< double >::infinity();
          const double largest = std::numeric_limits< float >::max();

          Heatmap heatmap = create_row( { 0.25, 0.5 } );
          const std::string text_without_range = heatmap.encode();
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( 1.0, 0.0 ) );
          CPPUNIT_ASSERT_EQUAL( text_without_range, heatmap.encode() );

          // the previous range is kept
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( 1.0, 0.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( NO_VALUE, 2.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( -2.0, NO_VALUE ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( NO_VALUE, NO_VALUE ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( -infinity, 2.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( -2.0, infinity ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( -largest * 1.001, 2.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setHeaderRange( -2.0, std::numeric_limits< double >::max() ) );
          assertHeaderRange( 0.0, 1.0, heatmap );

          // the largest range
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -largest, largest ) );
          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              assertHeaderRange( -largest, largest, heatmap, precision );
              CPPUNIT_ASSERT( ! std::isnan( restore( heatmap, precision ).value( 0, 0 ) ) );
          }
          CPPUNIT_ASSERT_EQUAL( 0.25, restore( heatmap ).value( 0, 0 ) );

          // both ends can be the same
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 0.0 ) );
          assertHeaderRange( 0.0, 0.5, heatmap );
          heatmap = create_row( { 0.5, 0.5 } );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.5, 0.5 ) );
          assertHeaderRange( 0.5, 0.5, heatmap );
          CPPUNIT_ASSERT_EQUAL( 0.5, restore( heatmap ).value( 1, 0 ) );
      }

    void testHeaderRangeNoValue()
      {
          for ( const Heatmap::Precision & precision : { Heatmap::Precision(),
                                                       Heatmap::Precision::bits8(),
                                                       Heatmap::Precision::bits16(),
                                                       Heatmap::Precision::bits32() } )
          {
              Heatmap heatmap = create_row( { NO_VALUE, NO_VALUE } );
              const std::string text_without_range = heatmap.encode( precision );
              CPPUNIT_ASSERT( heatmap.setHeaderRange( 0.0, 1.0 ) );
              CPPUNIT_ASSERT_EQUAL( text_without_range, heatmap.encode( precision ) );
              CPPUNIT_ASSERT( ! restore( heatmap, precision ).valueRange() );
          }

          // the index numbers have their own range
          Heatmap heatmap = create_row( { 0.25, 0.5 } );
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, 3 ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 1, 0, 4 ) );
          const std::string index_text = heatmap.encodeIndex();
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -1000.0, 1000.0 ) );
          CPPUNIT_ASSERT_EQUAL( index_text, heatmap.encodeIndex() );
      }

    void testCellAt()
      {
          Heatmap heatmap( "cell", Rect2D::from_corners( -2.0, -3.0, 2.0, 3.0 ), 2.0, 1.5 );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.cols() );
          CPPUNIT_ASSERT_EQUAL( 4, heatmap.rows() );

          assertCell( heatmap, -2.0, -3.0, 0, 0 ); // the left top corner is in the grid
          assertCell( heatmap, -0.001, -1.501, 0, 0 );
          assertCell( heatmap, 0.0, -3.0, 1, 0 ); // the left side of the next cell
          assertCell( heatmap, -2.0, -1.5, 0, 1 ); // the top side of the next cell
          assertCell( heatmap, 1.999, 2.999, 1, 3 );

          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D( 2.0, 0.0 ) ) ); // the right side
          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D( 0.0, 3.0 ) ) ); // the bottom side
          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D( -2.001, 0.0 ) ) );
          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D( 0.0, -3.001 ) ) );
          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D::INVALIDATED ) );
          CPPUNIT_ASSERT( ! heatmap.cellAt( Vector2D( NO_VALUE, NO_VALUE ) ) );
          CPPUNIT_ASSERT( ! Heatmap().cellAt( Vector2D( 0.0, 0.0 ) ) );

          // the points and the cells out of the grid
          CPPUNIT_ASSERT( ! heatmap.setValue( Vector2D( 2.0, 0.0 ), 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setValue( 2, 0, 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setValue( 0, 4, 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setValue( -1, 0, 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.setValue( 0, -1, 1.0 ) );
          CPPUNIT_ASSERT( ! heatmap.valueRange() );
          CPPUNIT_ASSERT( std::isnan( heatmap.value( 2, 0 ) ) );
          CPPUNIT_ASSERT( std::isnan( heatmap.value( Vector2D( 2.0, 0.0 ) ) ) );

          CPPUNIT_ASSERT( heatmap.setValue( Vector2D( 1.0, -1.0 ), 7.0 ) );
          CPPUNIT_ASSERT_EQUAL( 7.0, heatmap.value( 1, 1 ) );
          CPPUNIT_ASSERT_EQUAL( 7.0, heatmap.value( Vector2D( 0.5, -0.5 ) ) );

          // the number of the cell
          CPPUNIT_ASSERT_EQUAL( 0, heatmap.cellNumber( 0, 0 ) );
          CPPUNIT_ASSERT_EQUAL( 1, heatmap.cellNumber( 1, 0 ) );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.cellNumber( 0, 1 ) );
          CPPUNIT_ASSERT_EQUAL( 7, heatmap.cellNumber( 1, 3 ) );
          CPPUNIT_ASSERT_EQUAL( -1, heatmap.cellNumber( 2, 0 ) );
          CPPUNIT_ASSERT_EQUAL( -1, heatmap.cellNumber( 0, 4 ) );
      }

    void assertCell( const Heatmap & heatmap,
                     const double x,
                     const double y,
                     const int expected_col,
                     const int expected_row )
      {
          const std::optional< Heatmap::Cell > cell = heatmap.cellAt( Vector2D( x, y ) );
          CPPUNIT_ASSERT( cell.has_value() );
          CPPUNIT_ASSERT_EQUAL( expected_col, cell->col_ );
          CPPUNIT_ASSERT_EQUAL( expected_row, cell->row_ );
      }

    void testRect()
      {
          // the whole field and the area around a player, which is partly out of the pitch
          assertRect( Rect2D::from_corners( -55.0, -36.5, 55.0, 36.5 ), 0.5, 0.5, 220, 146 );
          assertRect( Rect2D::from_center( 50.25, -30.125, 20.0, 10.0 ), 0.25, 0.5, 80, 20 );

          // the rounding error does not add a cell
          assertRect( Rect2D::from_corners( 0.0, 0.0, 0.3, 0.7 ), 0.1, 0.1, 3, 7 );
          for ( int i = 1; i <= 500; ++i )
          {
              Heatmap heatmap( "area", Rect2D::from_center( i * 0.017, i * -0.013, i * 0.1, 0.1 ), 0.1, 0.1 );
              CPPUNIT_ASSERT_EQUAL( i, heatmap.cols() );
              CPPUNIT_ASSERT_EQUAL( 1, heatmap.rows() );
          }

          // the grid is extended to the right and the bottom
          const Heatmap heatmap( "area", Rect2D::from_corners( -1.0, -1.0, 1.0, 2.0 ), 1.5, 4.0 );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.cols() );
          CPPUNIT_ASSERT_EQUAL( 1, heatmap.rows() );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.0, heatmap.rect().left(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( -1.0, heatmap.rect().top(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 2.0, heatmap.rect().right(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 3.0, heatmap.rect().bottom(), 1.0e-9 );
      }

    void assertRect( const Rect2D & rect,
                     const double cell_width,
                     const double cell_height,
                     const int cols,
                     const int rows )
      {
          const Heatmap heatmap( "area", rect, cell_width, cell_height );
          CPPUNIT_ASSERT( heatmap.isValid() );
          CPPUNIT_ASSERT_EQUAL( cols, heatmap.cols() );
          CPPUNIT_ASSERT_EQUAL( rows, heatmap.rows() );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( rect.left(), heatmap.rect().left(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( rect.top(), heatmap.rect().top(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( rect.right(), heatmap.rect().right(), 1.0e-9 );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( rect.bottom(), heatmap.rect().bottom(), 1.0e-9 );

          // the center of each cell is in the cell
          for ( int row = 0; row < rows; ++row )
          {
              for ( int col = 0; col < cols; ++col )
              {
                  const Vector2D center = heatmap.cellCenter( col, row );
                  assertCell( heatmap, center.x, center.y, col, row );
              }
          }
      }

    void testFirstCell()
      {
          // the points made by adding the interval, as the agents do, are in the right cells (S14)
          const double home_x = 12.3456;
          const double home_y = -7.891;
          Heatmap heatmap = Heatmap::from_first_cell( "points", Vector2D( home_x - 1.5, home_y - 0.7 ), 0.1, 0.1, 31, 15 );
          CPPUNIT_ASSERT( heatmap.isValid() );

          int count = 0;
          int col = 0;
          for ( double x = home_x - 1.5; x < home_x + 1.55; x += 0.1 )
          {
              int row = 0;
              for ( double y = home_y - 0.7; y < home_y + 0.75; y += 0.1 )
              {
                  assertCell( heatmap, x, y, col, row );
                  CPPUNIT_ASSERT( heatmap.setValue( Vector2D( x, y ), ++count ) );
                  ++row;
              }
              CPPUNIT_ASSERT_EQUAL( 15, row );
              ++col;
          }
          CPPUNIT_ASSERT_EQUAL( 31, col );
          CPPUNIT_ASSERT_EQUAL( 1.0, heatmap.value( 0, 0 ) );
          CPPUNIT_ASSERT_EQUAL( 16.0, heatmap.value( 1, 0 ) );
          CPPUNIT_ASSERT_EQUAL( 465.0, heatmap.value( 30, 14 ) );
      }

    void testIllegalGrid()
      {
          const Rect2D rect = Rect2D::from_corners( 0.0, 0.0, 1000.0, 1000.0 );
          CPPUNIT_ASSERT( Heatmap( "a", rect, 1.0, 1.0 ).isValid() ); // 1000000 cells
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, 1.0, 0.999 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, 1.0e-300, 1.0 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, 0.0, 1.0 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, 1.0, -1.0 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, NO_VALUE, 1.0 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", rect, 1.0, std::numeric_limits< double >::infinity() ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", Rect2D(), 1.0, 1.0 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap( "a", Rect2D::from_center( Vector2D::INVALIDATED, 10.0, 10.0 ), 1.0, 1.0 ).isValid() );

          const Vector2D center( 0.0, 0.0 );
          CPPUNIT_ASSERT( Heatmap::from_first_cell( "a", center, 1.0, 1.0, 1000000, 1 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", center, 1.0, 1.0, 1000001, 1 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", center, 1.0, 1.0, 65536, 65536 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", center, 1.0, 1.0, 0, 1 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", center, 1.0, 1.0, 1, -1 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", center, 0.0, 1.0, 1, 1 ).isValid() );
          CPPUNIT_ASSERT( ! Heatmap::from_first_cell( "a", Vector2D::INVALIDATED, 1.0, 1.0, 1, 1 ).isValid() );

          Heatmap invalid;
          CPPUNIT_ASSERT( ! invalid.isValid() );
          CPPUNIT_ASSERT( ! invalid.setValue( 0, 0, 1.0 ) );
          CPPUNIT_ASSERT( ! invalid.setIndex( 0, 0, 1 ) );
          CPPUNIT_ASSERT( std::isnan( invalid.value( 0, 0 ) ) );
      }

    void testName()
      {
          const Rect2D rect = Rect2D::from_corners( 0.0, 0.0, 1.0, 1.0 );
          for ( const std::string & name : { std::string( "a" ), std::string( 64, 'x' ),
                                             std::string( "評価値" ), std::string( "pass/2026.score#1" ) } )
          {
              const Heatmap heatmap( name, rect, 1.0, 1.0 );
              CPPUNIT_ASSERT_MESSAGE( name, heatmap.isValid() );
              CPPUNIT_ASSERT_EQUAL( name, restore( heatmap ).name() );
          }

          for ( const std::string & name : { std::string(), std::string( 65, 'x' ),
                                             std::string( "a b" ), std::string( "a\tb" ), std::string( "a\n" ),
                                             std::string( "a\"" ), std::string( "a'" ),
                                             std::string( "(a" ), std::string( "a)" ), std::string( "a\x7f" ),
                                             std::string( "a\0b", 3 ),
                                             std::string( "a#index" ), std::string( "#index" ) } )
          {
              CPPUNIT_ASSERT_MESSAGE( name, ! Heatmap( name, rect, 1.0, 1.0 ).isValid() );
              CPPUNIT_ASSERT_MESSAGE( name, ! Heatmap::from_first_cell( name, Vector2D( 0.0, 0.0 ),
                                                                        1.0, 1.0, 1, 1 ).isValid() );
          }
      }

    void testIndex()
      {
          Heatmap heatmap( "pass", Rect2D::from_corners( 0.0, 0.0, 3.0, 2.0 ), 1.0, 1.0 );
          CPPUNIT_ASSERT( ! heatmap.hasIndex() );
          CPPUNIT_ASSERT_EQUAL( std::string(), heatmap.encodeIndex() );
          CPPUNIT_ASSERT_EQUAL( int( Heatmap::NO_INDEX ), heatmap.index( 0, 0 ) );

          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, 1 ) );
          CPPUNIT_ASSERT( heatmap.setIndex( Vector2D( 0.5, 1.5 ), 2 ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 1, 0, 3 ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 2, 0, -4 ) );
          CPPUNIT_ASSERT( heatmap.setValue( 0, 0, 0.5 ) );
          CPPUNIT_ASSERT( ! heatmap.setIndex( 3, 0, 5 ) );
          CPPUNIT_ASSERT( ! heatmap.setIndex( Vector2D( 0.0, 2.0 ), 5 ) );
          CPPUNIT_ASSERT( heatmap.hasIndex() );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.index( 0, 1 ) );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.index( Vector2D( 0.5, 1.5 ) ) );
          CPPUNIT_ASSERT_EQUAL( int( Heatmap::NO_INDEX ), heatmap.index( 2, 1 ) );
          CPPUNIT_ASSERT_EQUAL( int( Heatmap::NO_INDEX ), heatmap.index( 3, 0 ) );
          CPPUNIT_ASSERT_EQUAL( int( Heatmap::NO_INDEX ), heatmap.index( Vector2D( -1.0, 0.0 ) ) );

          // the text of the values is the same as that without the index numbers
          const std::string text = heatmap.encode();
          CPPUNIT_ASSERT( text.find( "#index" ) == std::string::npos );
          Heatmap result = read_text( text );
          CPPUNIT_ASSERT( ! result.hasIndex() );

          const std::string index_text = heatmap.encodeIndex();
          const std::string expected = "pass#index 3 2 0 0 1 1 -4 3 " + WRITTEN + "8 ";
          CPPUNIT_ASSERT_EQUAL( expected, index_text.substr( 0, expected.length() ) );

          const Heatmap index_map = read_text( index_text );
          CPPUNIT_ASSERT( Heatmap::is_index_name( index_map.name() ) );
          CPPUNIT_ASSERT( result.takeIndex( index_map ) );
          for ( int row = 0; row < 2; ++row )
          {
              for ( int col = 0; col < 3; ++col )
              {
                  CPPUNIT_ASSERT_EQUAL( heatmap.index( col, row ), result.index( col, row ) );
              }
          }
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.5, result.value( 0, 0 ), 1.0e-9 ); // the values are kept

          // remove all
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, Heatmap::NO_INDEX ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 1, Heatmap::NO_INDEX ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 1, 0, Heatmap::NO_INDEX ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 2, 0, Heatmap::NO_INDEX ) );
          CPPUNIT_ASSERT( ! heatmap.hasIndex() );
          CPPUNIT_ASSERT_EQUAL( std::string(), heatmap.encodeIndex() );
      }

    void testIndexRange()
      {
          // the numbers are restored exactly with any number of the bits
          for ( const int step : { 1, 300, 66000, Heatmap::MAX_INDEX / 150 } )
          {
              Heatmap heatmap = create_row( std::vector< double >( 301, 0.0 ) );
              for ( int i = 0; i < heatmap.cols(); ++i )
              {
                  if ( i % 10 != 3 )
                  {
                      CPPUNIT_ASSERT( heatmap.setIndex( i, 0, ( i - 150 ) * step + ( 0 < i && i < 300 ? i % 2 : 0 ) ) );
                  }
              }

              Heatmap result = restore( heatmap );
              CPPUNIT_ASSERT( result.takeIndex( read_text( heatmap.encodeIndex() ) ) );
              for ( int i = 0; i < heatmap.cols(); ++i )
              {
                  CPPUNIT_ASSERT_EQUAL( heatmap.index( i, 0 ), result.index( i, 0 ) );
              }
          }

          Heatmap heatmap = create_row( { 0.0 } );
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, Heatmap::MAX_INDEX ) );
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, -Heatmap::MAX_INDEX ) );
          CPPUNIT_ASSERT( ! heatmap.setIndex( 0, 0, Heatmap::MAX_INDEX + 1 ) );
          CPPUNIT_ASSERT( ! heatmap.setIndex( 0, 0, -Heatmap::MAX_INDEX - 1 ) );
          CPPUNIT_ASSERT_EQUAL( -Heatmap::MAX_INDEX, heatmap.index( 0, 0 ) );
      }

    void testIndexName()
      {
          const Rect2D rect = Rect2D::from_corners( 0.0, 0.0, 1.0, 1.0 );
          Heatmap heatmap( std::string( 58, 'x' ), rect, 1.0, 1.0 );
          CPPUNIT_ASSERT( heatmap.setIndex( 0, 0, 1 ) );
          CPPUNIT_ASSERT_EQUAL( std::string( 58, 'x' ) + "#index", read_text( heatmap.encodeIndex() ).name() );

          Heatmap long_name( std::string( 59, 'x' ), rect, 1.0, 1.0 );
          CPPUNIT_ASSERT( long_name.isValid() );
          CPPUNIT_ASSERT( ! long_name.setIndex( 0, 0, 1 ) );
          CPPUNIT_ASSERT( ! long_name.hasIndex() );

          CPPUNIT_ASSERT( Heatmap::is_index_name( "a#index" ) );
          CPPUNIT_ASSERT( ! Heatmap::is_index_name( "a#index2" ) );
          CPPUNIT_ASSERT( ! Heatmap::is_index_name( "index" ) );
          CPPUNIT_ASSERT( ! Heatmap::is_index_name( "" ) );
      }

    void testTakeIndex()
      {
          Heatmap heatmap = read_text( "a 2 1 0 0 1 1 1 2 v 1 2" );
          heatmap.setIndex( 0, 0, 9 );

          // for another heatmap or another grid
          for ( const char * text : { "b#index 2 1 0 0 1 1 1 2 v 1 2",
                                      "a 2 1 0 0 1 1 1 2 v 1 2",
                                      "a#index 1 2 0 0 1 1 1 2 v 1 2",
                                      "a#index 2 1 0.5 0 1 1 1 2 v 1 2",
                                      "a#index 2 1 0 0.5 1 1 1 2 v 1 2",
                                      "a#index 2 1 0 0 2 1 1 2 v 1 2",
                                      "a#index 2 1 0 0 1 2 1 2 v 1 2" } )
          {
              CPPUNIT_ASSERT_MESSAGE( text, ! heatmap.takeIndex( read_text( text ) ) );
          }
          CPPUNIT_ASSERT( ! Heatmap().takeIndex( Heatmap() ) );
          CPPUNIT_ASSERT_EQUAL( 9, heatmap.index( 0, 0 ) );

          // a number that is too large is ignored
          CPPUNIT_ASSERT( heatmap.takeIndex( read_text( "a#index 2 1 0 0 1 1 5 1e30 v 5 1e30" ) ) );
          CPPUNIT_ASSERT_EQUAL( 5, heatmap.index( 0, 0 ) );
          CPPUNIT_ASSERT_EQUAL( int( Heatmap::NO_INDEX ), heatmap.index( 1, 0 ) );
      }

    /*
      The text was made only with the standard library of Python:

        import base64, struct, zlib

        NAN = float("nan")
        VALUES = [-1.5, 0.0, 0.25, NAN, 2.0, 1.0]  # 3 columns, 2 rows
        LO, HI = -1.5, 2.0

        def codes(top):
            return [top + 1 if v != v else round((v - LO) / (HI - LO) * top) for v in VALUES]

        RAW = {"8": struct.pack("<6B", *codes(254)),
               "16": struct.pack("<6H", *codes(65534)),
               "32": struct.pack("<6f", *VALUES)}

        for bits, raw in RAW.items():
            for encoding, data in (("z", zlib.compress(raw)), ("b", raw)):
                print(f"test 3 2 -10.5 -4.0 1.5 2 {LO} {HI} {encoding}{bits} {base64.b64encode(data).decode()}")
        print(f"test 3 2 -10.5 -4.0 1.5 2 {LO} {HI} v {' '.join(map(str, VALUES))}")
    */
    void testDataWrittenByPython()
      {
#ifdef HAVE_LIBZ
          assertPythonData( "z8 eJxjyK3//28rAAnRA58=", 3.5 / 508.0 );
          assertPythonData( "z16 eJxjYNiW+7/+//9//29tAwAqwggt", 3.5 / 131068.0 );
          assertPythonData( "z32 eJxjYDiwnwEMGuwYGA7UAxkOQLY9ADjfBHw=", 0.0 );
#else
          std::string error;
          CPPUNIT_ASSERT( ! Heatmap::parse( "test 3 2 -10.5 -4.0 1.5 2 -1.5 2.0 z8 eJxjyK3//28rAAnRA58=", &error ) );
          CPPUNIT_ASSERT( error.find( "zlib" ) != std::string::npos );
#endif
          assertPythonData( "b8 AG1///61", 3.5 / 508.0 );
          assertPythonData( "b16 AAC2bf9////+/9q2", 3.5 / 131068.0 );
          assertPythonData( "b32 AADAvwAAAAAAAIA+AADAfwAAAEAAAIA/", 0.0 );
          assertPythonData( "v -1.5 0.0 0.25 nan 2.0 1.0", 0.0 );
          assertPythonData( "v  -1.5 0.0\t0.25 nan 2.0 1.0 \r\n", 0.0 );
          assertPythonData( "b8 AG1///61\n", 3.5 / 508.0 );
      }

    void assertPythonData( const std::string & data,
                           const double max_error )
      {
          const Heatmap heatmap = read_text( "test 3 2 -10.5 -4.0 1.5 2 -1.5 2.0 " + data );
          CPPUNIT_ASSERT_EQUAL( std::string( "test" ), heatmap.name() );
          CPPUNIT_ASSERT_EQUAL( 3, heatmap.cols() );
          CPPUNIT_ASSERT_EQUAL( 2, heatmap.rows() );
          CPPUNIT_ASSERT_EQUAL( -10.5, heatmap.left() );
          CPPUNIT_ASSERT_EQUAL( -4.0, heatmap.top() );
          CPPUNIT_ASSERT_EQUAL( 1.5, heatmap.cellWidth() );
          CPPUNIT_ASSERT_EQUAL( 2.0, heatmap.cellHeight() );

          CPPUNIT_ASSERT_EQUAL( -1.5, heatmap.value( 0, 0 ) );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.0, heatmap.value( 1, 0 ), max_error );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.25, heatmap.value( 2, 0 ), max_error );
          CPPUNIT_ASSERT( std::isnan( heatmap.value( 0, 1 ) ) );
          CPPUNIT_ASSERT_EQUAL( 2.0, heatmap.value( 1, 1 ) );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 1.0, heatmap.value( 2, 1 ), max_error );
      }

    void testBrokenHeader()
      {
          read_text( "a 2 1 0 0 1 1 0 1 v 0 1" ); // the others are made from this

          for ( const char * text : { "",
                                      " ",
                                      "a",
                                      "a 2 1 0 0 1 1 0",
                                      "a 2 1 0 0 1 1 0 1",
                                      "a( 2 1 0 0 1 1 0 1 v 0 1",
                                      "a x 1 0 0 1 1 0 1 v 0 1",
                                      "a 2.0 1 0 0 1 1 0 1 v 0 1",
                                      "a 2 1x 0 0 1 1 0 1 v 0 1",
                                      "a 0 1 0 0 1 1 0 1 v 0 1",
                                      "a -2 -1 0 0 1 1 0 1 v 0 1",
                                      "a 1000001 1 0 0 1 1 0 1 v 0 1",
                                      "a 65536 65536 0 0 1 1 0 1 v 0 1",
                                      "a 2147483647 2147483647 0 0 1 1 0 1 v 0 1",
                                      "a 99999999999 1 0 0 1 1 0 1 v 0 1",
                                      "a 2 1 nan 0 1 1 0 1 v 0 1",
                                      "a 2 1 0 inf 1 1 0 1 v 0 1",
                                      "a 2 1 0 0 0 1 0 1 v 0 1",
                                      "a 2 1 0 0 1 -1 0 1 v 0 1",
                                      "a 2 1 0 0 1 1 nan 1 v 0 1",
                                      "a 2 1 0 0 1 1 0 nan v 0 1",
                                      "a 2 1 0 0 1 1 1 0 v 0 1",
                                      "a 2 1 0 0 1 1 0 inf v 0 1",
                                      "a 2 1 0 0 1 1 0 1e300 v 0 1",
                                      "a 2 1 0 0 1 1 0 1 z9 0 1",
                                      "a 2 1 0 0 1 1 0 1 Z8 0 1" } )
          {
              assert_broken( text );

              std::string error;
              CPPUNIT_ASSERT_MESSAGE( text, ! Heatmap::parse_header( text, &error ) );
              CPPUNIT_ASSERT_MESSAGE( text, ! error.empty() );
          }
      }

    void testBrokenData()
      {
          const std::string header = "test 3 2 -10.5 -4.0 1.5 2 -1.5 2.0 ";
          for ( const char * data : { "b8",
                                      "b8 ",
                                      "b8 AG1//", // not a multiple of 4
                                      "b8 AG1/", // too short
                                      "b8 AG1///61AAAA", // too long
                                      "b8 AG1///6=", // 5 bytes
                                      "b8 AG1//===",
                                      "b8 AG1=//61",
                                      "b8 AG1*//61",
                                      "b8 AG1-__61", // the characters for URLs
                                      "b8 AG1///61 AG1/",
                                      "b16 AG1///61",
                                      "b32 AADAvwAAAAAAAIA+AADAfwAAAEAAAIB/", // infinity
                                      "v 1 2 3 4 5",
                                      "v 1 2 3 4 5 6 7",
                                      "v 1 2 3 4 5 x",
                                      "v 1 2 3 4 5 inf",
                                      "v 1 2 3 4 5 1e300",
                                      "z8",
                                      "z8 !!!!",
                                      "z8 AG1///61", // not a zlib stream
                                      "z8 eJxjyK3//28r", // cut in the middle
                                      "z8 eJxjyK3//28rAAnRA5w=", // the checksum does not match
                                      "z16 eJxjyK3//28rAAnRA58=", // 6 bytes for 12
                                      "z8 eJxjYNiW+7/+//9//29tAwAqwggt" } ) // 12 bytes for 6
          {
              assert_broken( header + data );
          }

          // a cell has a value, but the range is "nan"
          assert_broken( "test 3 2 0 0 1 1 nan nan b8 AG1///61" );
          assert_broken( "test 3 2 0 0 1 1 nan nan b32 AADAvwAAAAAAAIA+AADAfwAAAEAAAIA/" );

          // every text cut in the middle is rejected
          Heatmap heatmap( "cut", Rect2D::from_corners( 0.0, 0.0, 5.0, 4.0 ), 1.0, 1.0 );
          for ( int i = 0; i < 20; ++i )
          {
              heatmap.setValue( i % 5, i / 5, i * 0.7 );
          }
          const std::string text = heatmap.encode();
          read_text( text );
          for ( std::size_t length = 0; length < text.length(); ++length )
          {
              CPPUNIT_ASSERT( ! Heatmap::parse( std::string_view( text ).substr( 0, length ) ) );
          }

          // no text with a changed byte crashes or makes an illegal value
          std::mt19937 engine( 3 );
          for ( int i = 0; i < 20000; ++i )
          {
              std::string changed = text;
              for ( int n = 0; n <= i % 3; ++n )
              {
                  changed[engine() % changed.length()] = static_cast< char >( engine() % 256 );
              }
              const std::optional< Heatmap > result = Heatmap::parse( changed );
              if ( result )
              {
                  CPPUNIT_ASSERT( result->isValid() );
                  CPPUNIT_ASSERT( result->cols() * result->rows() <= Heatmap::MAX_CELLS );
                  CPPUNIT_ASSERT( ! std::isinf( result->value( 0, 0 ) ) );
              }
          }
      }

    void testParseHeader()
      {
          // the data are not checked
          for ( const char * data : { "z8 eJxjyK3//28rAAnRA58=", "z8 broken", "z8", "b16 !", "z32", "v x" } )
          {
              const Heatmap::Header header
                  = read_header( "test 3 2 -10.5 -4.0 1.5 2 -1.5 2.0 " + std::string( data ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "test" ), header.name_ );
              CPPUNIT_ASSERT_EQUAL( 3, header.cols_ );
              CPPUNIT_ASSERT_EQUAL( 2, header.rows_ );
              CPPUNIT_ASSERT_EQUAL( -10.5, header.left_ );
              CPPUNIT_ASSERT_EQUAL( -4.0, header.top_ );
              CPPUNIT_ASSERT_EQUAL( 1.5, header.cell_width_ );
              CPPUNIT_ASSERT_EQUAL( 2.0, header.cell_height_ );
              CPPUNIT_ASSERT_EQUAL( -1.5, header.min_value_ );
              CPPUNIT_ASSERT_EQUAL( 2.0, header.max_value_ );
              CPPUNIT_ASSERT_EQUAL( std::string( data ).substr( 0, header.encoding_.length() ), header.encoding_ );
          }

          const Heatmap::Header header = read_header( "a 1 1 0 0 1 1 nan nan z8 x" );
          CPPUNIT_ASSERT( std::isnan( header.min_value_ ) );
          CPPUNIT_ASSERT( std::isnan( header.max_value_ ) );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( HeatmapTest );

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
