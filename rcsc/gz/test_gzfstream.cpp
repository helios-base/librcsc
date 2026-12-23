// -*-c++-*-

/*!
  \file test_gzfstream.cpp
  \brief test code for rcsc::gzfilebuf, rcsc::gzifstream and rcsc::gzofstream
*/

/*
 *Copyright:

 Copyright (C) Hidehisa Akiyama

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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "gzfstream.h"
#include "gzread_file.h"

#include <cppunit/extensions/HelperMacros.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include <unistd.h>

// See docs/plan/2026-12-21-00_maintenance.md 4.5.2 and D12.

namespace {

/*!
  \brief a temporary file, removed by the destructor
*/
class TempFile {
private:
    std::string M_path;
public:
    explicit
    TempFile( const std::string & name )
        : M_path( ( std::filesystem::temp_directory_path()
                    / ( "rcsc_test_gzfstream_" + std::to_string( ::getpid() ) + "_" + name ) ).string() )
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
};

#ifdef HAVE_LIBZ
/*!
  \brief lines of text, more than the buffer of gzfilebuf
*/
std::string
make_text()
{
    std::string text;
    for ( int i = 0; i < 8000; ++i )
    {
        text += std::to_string( i ) + ": 0123456789abcdefghijklmnopqrstuvwxyz\n";
    }
    return text;
}
#endif

}

/*-------------------------------------------------------------------*/
class GZFStreamTest
    : public CppUnit::TestFixture {

    CPPUNIT_TEST_SUITE( GZFStreamTest );
    CPPUNIT_TEST( testCloseNotOpened );
#ifdef HAVE_LIBZ
    CPPUNIT_TEST( testFileBufClose );
    CPPUNIT_TEST( testWriteAndRead );
    CPPUNIT_TEST( testCloseEmpty );
#endif
    CPPUNIT_TEST_SUITE_END();

public:
    void setUp() override { }
    void tearDown() override { }

protected:
    void testCloseNotOpened();
#ifdef HAVE_LIBZ
    void testFileBufClose();
    void testWriteAndRead();
    void testCloseEmpty();
#endif
};

CPPUNIT_TEST_SUITE_REGISTRATION( GZFStreamTest );

/*-------------------------------------------------------------------*/
// closing a stream that is not opened fails, as std::ofstream and std::ifstream
void
GZFStreamTest::testCloseNotOpened()
{
    rcsc::gzfilebuf buf;
    CPPUNIT_ASSERT( buf.close() == nullptr );

    rcsc::gzofstream zout;
    zout.close();
    CPPUNIT_ASSERT( zout.fail() );

    rcsc::gzifstream zin;
    zin.close();
    CPPUNIT_ASSERT( zin.fail() );
}

#ifdef HAVE_LIBZ

/*-------------------------------------------------------------------*/
// gzfilebuf::close() returns this on success, and nullptr if already closed (D12)
void
GZFStreamTest::testFileBufClose()
{
    const TempFile file( "filebuf.gz" );

    rcsc::gzfilebuf buf;
    CPPUNIT_ASSERT( buf.open( file.path().c_str(), std::ios_base::out ) == &buf );
    CPPUNIT_ASSERT( buf.sputn( "abc\n", 4 ) == 4 );
    CPPUNIT_ASSERT( buf.close() == &buf );
    CPPUNIT_ASSERT( ! buf.is_open() );
    CPPUNIT_ASSERT( buf.close() == nullptr );

    CPPUNIT_ASSERT( buf.open( file.path().c_str(), std::ios_base::in ) == &buf );
    CPPUNIT_ASSERT( buf.close() == &buf );
}

/*-------------------------------------------------------------------*/
// the streams are not failed after close() on success (D12), and the data are kept
void
GZFStreamTest::testWriteAndRead()
{
    const TempFile file( "write_and_read.gz" );
    const std::string text = make_text();

    rcsc::gzofstream zout( file.path().c_str() );
    CPPUNIT_ASSERT( zout.is_open() );
    zout << text;
    zout.close();
    CPPUNIT_ASSERT( ! zout.fail() );
    CPPUNIT_ASSERT( ! zout.is_open() );

    // a gzip file
    {
        std::ifstream fin( file.path(), std::ios_base::in | std::ios_base::binary );
        const int c0 = fin.get();
        const int c1 = fin.get();
        CPPUNIT_ASSERT_EQUAL( 0x1f, c0 );
        CPPUNIT_ASSERT_EQUAL( 0x8b, c1 );
    }

    // read by gzifstream
    rcsc::gzifstream zin( file.path().c_str() );
    CPPUNIT_ASSERT( zin.is_open() );
    const std::string data( ( std::istreambuf_iterator< char >( zin ) ),
                            std::istreambuf_iterator< char >() );
    CPPUNIT_ASSERT_EQUAL( text.size(), data.size() );
    CPPUNIT_ASSERT( text == data );
    zin.close();
    CPPUNIT_ASSERT( ! zin.fail() );

    // read by gzread_file()
    std::string data2;
    CPPUNIT_ASSERT( rcsc::gzread_file( file.path(), &data2 ) );
    CPPUNIT_ASSERT( text == data2 );
}

/*-------------------------------------------------------------------*/
// closing a stream with no data written succeeds, and the file is an empty gzip file
void
GZFStreamTest::testCloseEmpty()
{
    const TempFile file( "empty.gz" );

    rcsc::gzofstream zout( file.path().c_str() );
    CPPUNIT_ASSERT( zout.is_open() );
    zout.close();
    CPPUNIT_ASSERT( ! zout.fail() );

    std::string data = "unchanged";
    CPPUNIT_ASSERT( rcsc::gzread_file( file.path(), &data ) );
    CPPUNIT_ASSERT( data.empty() );
}

#endif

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
