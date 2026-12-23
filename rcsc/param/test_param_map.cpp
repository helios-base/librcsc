// -*-c++-*-

/*!
  \file test_param_map.cpp
  \brief the unit test of rcsc::ParamMap and its parsers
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

// An option of std::vector< std::string > accepts more than one value. Each
// value is appended in the order of appearance, and the values already in the
// vector are kept. The values are printed separated by commas.
// (docs/plan/2026-12-21-00_maintenance.md 4.4, S10, D9)

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "param_map.h"
#include "cmd_line_parser.h"
#include "conf_file_parser.h"

#include <cppunit/extensions/HelperMacros.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <list>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

using rcsc::CmdLineParser;
using rcsc::ConfFileParser;
using rcsc::ParamMap;

namespace {

/*!
  \brief a temporary file, removed by the destructor
*/
class TempFile {
private:
    std::string M_path;
public:
    TempFile( const std::string & name,
              const std::string & contents )
        : M_path( ( std::filesystem::temp_directory_path()
                    / ( "rcsc_test_param_map_" + std::to_string( ::getpid() ) + "_" + name ) ).string() )
      {
          std::ofstream fout( M_path );
          fout << contents;
      }

    ~TempFile()
      {
          std::error_code ec;
          std::filesystem::remove( M_path, ec );
      }

    const std::string & path() const
      {
          return M_path;
      }
};

/*!
  \brief the options used by the tests
*/
struct Options {
    std::vector< std::string > files_;
    std::string name_;
    int count_;
    double rate_;
    bool verbose_;
    bool on_;

    Options()
        : files_(),
          name_( "default" ),
          count_( 1 ),
          rate_( 0.5 ),
          verbose_( false ),
          on_( false )
      { }

    void add( ParamMap & param_map )
      {
          param_map.add()
              ( "file", "f", &files_, "the files (more than once)" )
              ( "name", "n", &name_ )
              ( "count", "c", &count_ )
              ( "rate", "", &rate_ )
              ( "verbose", "v", rcsc::BoolSwitch( &verbose_ ) )
              ( "on", "", &on_ );
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class ParamMapTest
*/
class ParamMapTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( ParamMapTest );
    CPPUNIT_TEST( testCommandLine );
    CPPUNIT_TEST( testInitialValues );
    CPPUNIT_TEST( testConfigFileAndCommandLine );
    CPPUNIT_TEST( testPrint );
    CPPUNIT_TEST_SUITE_END();

public:

    // the values of the same option are appended in the order of appearance,
    // and the other options are read as before
    void testCommandLine()
      {
          Options opt;
          ParamMap param_map( "test" );
          opt.add( param_map );
          CPPUNIT_ASSERT( param_map.isValid() );

          // the constructor taking argc and argv splits "--count=3" into the name and the value
          const char * const argv[] = { "program", "--file", "a.rcg", "--name", "x", "-f", "b.rcg",
                                        "--count=3", "--file=c.rcg", "-v", "--rate", "0.25",
                                        "--on", "true", "positional" };
          CmdLineParser parser( static_cast< int >( std::size( argv ) ), argv );
          parser.parse( param_map );

          const std::vector< std::string > expected = { "a.rcg", "b.rcg", "c.rcg" };
          CPPUNIT_ASSERT( expected == opt.files_ );
          CPPUNIT_ASSERT_EQUAL( std::string( "x" ), opt.name_ );
          CPPUNIT_ASSERT_EQUAL( 3, opt.count_ );
          CPPUNIT_ASSERT_DOUBLES_EQUAL( 0.25, opt.rate_, 1.0e-10 );
          CPPUNIT_ASSERT( opt.verbose_ );
          CPPUNIT_ASSERT( opt.on_ );
          CPPUNIT_ASSERT_EQUAL( size_t( 1 ), parser.positionalOptions().size() );
          CPPUNIT_ASSERT_EQUAL( std::string( "positional" ), parser.positionalOptions().front() );

          // the same option of std::string is overwritten as before
          std::list< std::string > args2 = { "--name", "y", "--name", "z" };
          CmdLineParser parser2( args2 );
          parser2.parse( param_map );
          CPPUNIT_ASSERT_EQUAL( std::string( "z" ), opt.name_ );
      }

    // the values already in the vector are kept (D9)
    void testInitialValues()
      {
          Options opt;
          opt.files_ = { "default.rcg" };
          ParamMap param_map( "test" );
          opt.add( param_map );

          std::list< std::string > args = { "--file", "a.rcg" };
          CmdLineParser parser( args );
          parser.parse( param_map );

          const std::vector< std::string > expected = { "default.rcg", "a.rcg" };
          CPPUNIT_ASSERT( expected == opt.files_ );
      }

    // the values from the config file and then from the command line are appended
    void testConfigFileAndCommandLine()
      {
          Options opt;
          ParamMap param_map( "test" );
          opt.add( param_map );

          const TempFile conf( "test.conf",
                               "file : a.rcg\n"
                               "name : x\n"
                               "file : b.rcg\n" );
          ConfFileParser conf_parser( conf.path() );
          CPPUNIT_ASSERT( conf_parser.parse( param_map ) );

          std::list< std::string > args = { "--file", "c.rcg" };
          CmdLineParser cmd_parser( args );
          cmd_parser.parse( param_map );

          const std::vector< std::string > expected = { "a.rcg", "b.rcg", "c.rcg" };
          CPPUNIT_ASSERT( expected == opt.files_ );
          CPPUNIT_ASSERT_EQUAL( std::string( "x" ), opt.name_ );
      }

    // the values are printed separated by commas (D9)
    void testPrint()
      {
          Options opt;
          ParamMap param_map( "test" );
          opt.add( param_map );

          {
              std::ostringstream os;
              param_map.printValues( os );
              CPPUNIT_ASSERT( os.str().find( "file\t\n" ) != std::string::npos );
          }

          opt.files_ = { "a.rcg", "b.rcg", "c.rcg" };
          {
              std::ostringstream os;
              param_map.printValues( os );
              CPPUNIT_ASSERT( os.str().find( "file\ta.rcg,b.rcg,c.rcg\n" ) != std::string::npos );
              CPPUNIT_ASSERT( os.str().find( "name\tdefault\n" ) != std::string::npos );
          }
          {
              std::ostringstream os;
              param_map.printHelp( os );
              CPPUNIT_ASSERT( os.str().find( "--file [ -f ] <Value>" ) != std::string::npos );
              CPPUNIT_ASSERT( os.str().find( "(Default: a.rcg,b.rcg,c.rcg)" ) != std::string::npos );
          }
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( ParamMapTest );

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
