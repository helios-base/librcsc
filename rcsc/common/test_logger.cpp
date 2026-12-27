// -*-c++-*-

/*!
  \file test_logger.cpp
  \brief the unit test of the heatmaps written by rcsc::Logger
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

// A heatmap is one line of the type 'h'. The text of the heatmap itself is tested by test_heatmap.cpp.
// (docs/plan/2026-12-26-00_heatmap.md 4.2, S8, S13)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "logger.h"

#include <rcsc/game_time.h>

#include <cppunit/extensions/HelperMacros.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <unistd.h>

using rcsc::GameTime;
using rcsc::Heatmap;
using rcsc::Logger;
using rcsc::Rect2D;

namespace {

/*!
  \brief a temporary file, removed by the destructor
*/
class TempFile {
private:
    std::string M_path;
public:
    TempFile()
        : M_path( ( std::filesystem::temp_directory_path()
                    / ( "rcsc_test_logger_" + std::to_string( ::getpid() ) + ".log" ) ).string() )
      { }

    ~TempFile()
      {
          std::error_code ec;
          std::filesystem::remove( M_path, ec );
      }

    const std::string & path() const
      {
          return M_path;
      }

    std::vector< std::string > readLines() const
      {
          std::vector< std::string > lines;
          std::ifstream fin( M_path );
          std::string line;
          while ( std::getline( fin, line ) )
          {
              lines.push_back( line );
          }
          return lines;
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
  \brief create a heatmap whose cells have different values
*/
Heatmap
create_heatmap( const std::string & name,
                const Rect2D & rect = Rect2D::from_corners( -10.0, -5.0, 10.0, 5.0 ) )
{
    Heatmap heatmap( name, rect, 1.0, 1.0 );
    CPPUNIT_ASSERT( heatmap.isValid() );
    for ( int row = 0; row < heatmap.rows(); ++row )
    {
        for ( int col = 0; col < heatmap.cols(); ++col )
        {
            heatmap.setValue( col, row, ( ( heatmap.cellNumber( col, row ) * 7919 ) % 10007 ) * 0.00123 );
        }
    }
    return heatmap;
}

}

/*-------------------------------------------------------------------*/
/*!
  \class LoggerTest
*/
class LoggerTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( LoggerTest );
    CPPUNIT_TEST( testLine );
    CPPUNIT_TEST( testPrecision );
    CPPUNIT_TEST( testHeaderRange );
    CPPUNIT_TEST( testIndex );
    CPPUNIT_TEST( testNotRecorded );
    CPPUNIT_TEST( testInvalidHeatmap );
    CPPUNIT_TEST( testManyLargeHeatmaps );
    CPPUNIT_TEST_SUITE_END();

private:

    GameTime M_time;
    std::unique_ptr< TempFile > M_file;
    std::unique_ptr< Logger > M_logger;

public:

    void setUp() override
      {
          M_time.assign( 1234, 5 );
          M_file = std::make_unique< TempFile >();
          M_logger = std::make_unique< Logger >();
          M_logger->setLogFlag( &M_time, Logger::ROLE );
          M_logger->open( M_file->path() );
          CPPUNIT_ASSERT( M_logger->isOpen() );
      }

    void tearDown() override
      {
          M_logger.reset();
          M_file.reset();
      }

    std::vector< std::string > closeAndRead()
      {
          M_logger->close();
          return M_file->readLines();
      }

    void testLine()
      {
          const Heatmap heatmap = create_heatmap( "value" );
          M_logger->addText( Logger::ROLE, "before %d", 1 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          M_logger->addPoint( Logger::ROLE, 1.0, 2.0, "red" );

          const std::vector< std::string > lines = closeAndRead();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), lines.size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "1234,5 32768 M before 1" ), lines[0] );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encode(), lines[1] );
          CPPUNIT_ASSERT_EQUAL( std::string( "1234,5 32768 p 1.0000 2.0000 red" ), lines[2] );

          // the text after the type can be read
          const std::optional< Heatmap > result
              = Heatmap::parse( std::string_view( lines[1] ).substr( std::string( "1234,5 32768 h " ).length() ) );
          CPPUNIT_ASSERT( result.has_value() );
          CPPUNIT_ASSERT_EQUAL( std::string( "value" ), result->name() );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( heatmap.value( 3, 4 ), result->value( 3, 4 ), 0.0005001 );
      }

    void testPrecision()
      {
          const Heatmap heatmap = create_heatmap( "value" );
          M_logger->addHeatmap( Logger::ROLE, heatmap, 1 );
          M_logger->addHeatmap( Logger::ROLE, heatmap, Heatmap::Precision::bits8() );
          M_logger->addHeatmap( Logger::ROLE, heatmap, Heatmap::Precision::bits32() );

          const std::vector< std::string > lines = closeAndRead();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), lines.size() );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encode( 1 ), lines[0] );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encode( Heatmap::Precision::bits8() ), lines[1] );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encode( Heatmap::Precision::bits32() ), lines[2] );
          CPPUNIT_ASSERT( lines[0] != lines[1] );
          CPPUNIT_ASSERT( lines[1] != lines[2] );
      }

    void testHeaderRange()
      {
          Heatmap heatmap = create_heatmap( "value" );
          CPPUNIT_ASSERT( heatmap.setHeaderRange( -10.0, 20.0 ) );
          heatmap.setIndex( 2, 3, 1 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );

          const std::vector< std::string > lines = closeAndRead();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 2 ), lines.size() );
          CPPUNIT_ASSERT( lines[0].starts_with( "1234,5 32768 h value 20 10 -10 -5 1 1 -10 20 " ) );
          CPPUNIT_ASSERT( lines[1].starts_with( "1234,5 32768 h value#index 20 10 -10 -5 1 1 1 1 " ) );
      }

    void testIndex()
      {
          Heatmap heatmap = create_heatmap( "value" );
          heatmap.setIndex( 2, 3, 1 );
          heatmap.setIndex( 4, 5, 2 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          M_logger->addHeatmap( Logger::ROLE, create_heatmap( "other" ) );

          // the index numbers are just after the values
          const std::vector< std::string > lines = closeAndRead();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 3 ), lines.size() );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encode(), lines[0] );
          CPPUNIT_ASSERT_EQUAL( "1234,5 32768 h " + heatmap.encodeIndex(), lines[1] );
          CPPUNIT_ASSERT( lines[1].starts_with( "1234,5 32768 h value#index " ) );
          CPPUNIT_ASSERT( lines[2].starts_with( "1234,5 32768 h other " ) );
      }

    void testNotRecorded()
      {
          const Heatmap heatmap = create_heatmap( "value" );

          // another level
          M_logger->addHeatmap( Logger::PASS, heatmap );

          // out of the range of the time
          M_logger->setTimeRange( 1235, 2000 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          M_logger->setTimeRange( 1000, 1233 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );

          // both ends of the range are recorded
          M_logger->setTimeRange( 1234, 1234 );
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), closeAndRead().size() );

          // the heatmap added while no file is opened is not written to the next file
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          M_logger->open( M_file->path() );
          CPPUNIT_ASSERT( closeAndRead().empty() );

          // no time
          M_logger->open( M_file->path() );
          M_logger->setLogFlag( nullptr, Logger::ROLE );
          M_logger->addHeatmap( Logger::ROLE, heatmap );
          CPPUNIT_ASSERT( closeAndRead().empty() );
      }

    void testInvalidHeatmap()
      {
          const Heatmap invalid( "illegal name", Rect2D::from_corners( 0.0, 0.0, 1.0, 1.0 ), 1.0, 1.0 );
          CPPUNIT_ASSERT( ! invalid.isValid() );

          {
              // no warning if the level is not enabled
              CerrCapture cerr_capture;
              M_logger->addHeatmap( Logger::PASS, invalid );
              CPPUNIT_ASSERT_EQUAL( std::string(), cerr_capture.str() );
          }
          {
              CerrCapture cerr_capture;
              M_logger->addHeatmap( Logger::ROLE, invalid );
              const std::string first = cerr_capture.str();
              CPPUNIT_ASSERT( first.find( "illegal" ) != std::string::npos );
              CPPUNIT_ASSERT( first.find( "time=1234,5 level=32768" ) != std::string::npos );

              // only once
              M_logger->addHeatmap( Logger::ROLE, invalid );
              M_logger->addHeatmap( Logger::ROLE, Heatmap() );
              CPPUNIT_ASSERT_EQUAL( first, cerr_capture.str() );
          }

          CPPUNIT_ASSERT( closeAndRead().empty() );
      }

    void testManyLargeHeatmaps()
      {
          // larger than the buffer, which is flushed
          const Heatmap heatmap = create_heatmap( "large", Rect2D::from_corners( -110.0, -73.0, 110.0, 73.0 ) );
          const std::string expected = "1234,5 32768 h " + heatmap.encode();
          CPPUNIT_ASSERT( 24576 < expected.length() );

          M_logger->addText( Logger::ROLE, "first" );
          for ( int i = 0; i < 10; ++i )
          {
              M_logger->addHeatmap( Logger::ROLE, heatmap );
          }
          CPPUNIT_ASSERT_EQUAL( std::size_t( 11 ), M_file->readLines().size() ); // already flushed
          M_logger->addText( Logger::ROLE, "last" );

          const std::vector< std::string > lines = closeAndRead();
          CPPUNIT_ASSERT_EQUAL( std::size_t( 12 ), lines.size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "1234,5 32768 M first" ), lines.front() );
          CPPUNIT_ASSERT_EQUAL( std::string( "1234,5 32768 M last" ), lines.back() );
          for ( int i = 1; i <= 10; ++i )
          {
              CPPUNIT_ASSERT_EQUAL( expected, lines[i] );
          }
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( LoggerTest );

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
