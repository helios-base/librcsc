// -*-c++-*-

/*!
  \file test_message_splitter.cpp
  \brief unit tests of rcsc::MessageSplitter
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

// MessageSplitter splits the bytes of a TCP stream into the messages
// terminated by a null character (M1-M8 of docs/plan/2026-12-30-00_net-asio.md
// 6.1, S17). The result must not depend on where the bytes are split.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "detail/message_splitter.h"
#include "detail/test_support.h"

#include <cppunit/extensions/HelperMacros.h>

#include <cstddef>
#include <string>
#include <vector>

using rcsc::MessageSplitter;

namespace {

/*!
  \brief the bytes of a string literal that may contain null characters
*/
template < std::size_t N >
std::string
bytes( const char ( &data )[N] )
{
    // without the null character that ends the literal
    return std::string( data, N - 1 );
}

/*!
  \brief append the bytes, and take all the complete messages
  \param splitter the splitter
  \param data the bytes
  \param messages the complete messages are added to this list
  \return the result of append()
*/
bool
append_and_pop( MessageSplitter & splitter,
                const std::string & data,
                std::vector< std::string > & messages )
{
    const bool result = splitter.append( data.data(), data.size() );
    std::string msg;
    while ( splitter.pop( msg ) )
    {
        messages.push_back( msg );
    }
    return result;
}

}

/*-------------------------------------------------------------------*/
/*!
  \class MessageSplitterTest
*/
class MessageSplitterTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( MessageSplitterTest );
    CPPUNIT_TEST( testOneMessage );
    CPPUNIT_TEST( testTwoMessages );
    CPPUNIT_TEST( testAnySplit );
    CPPUNIT_TEST( testEmptyMessage );
    CPPUNIT_TEST( testNewline );
    CPPUNIT_TEST( testIncompleteMessage );
    CPPUNIT_TEST( testLimit );
    CPPUNIT_TEST( testCpuTime );
    CPPUNIT_TEST_SUITE_END();

public:

    // M1
    void testOneMessage()
      {
          MessageSplitter splitter( 1024 );
          CPPUNIT_ASSERT( ! splitter.hasMessage() );

          const std::string data = bytes( "(see 0)\0" );
          CPPUNIT_ASSERT( splitter.append( data.data(), data.size() ) );
          CPPUNIT_ASSERT( splitter.hasMessage() );

          std::string msg;
          CPPUNIT_ASSERT( splitter.pop( msg ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(see 0)" ), msg );
          CPPUNIT_ASSERT( ! splitter.hasMessage() );
          CPPUNIT_ASSERT( ! splitter.pop( msg ) );
      }

    // M2
    void testTwoMessages()
      {
          MessageSplitter splitter( 1024 );
          std::vector< std::string > messages;
          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "(a)\0(bc)\0" ), messages ) );

          const std::vector< std::string > expected = { "(a)", "(bc)" };
          CPPUNIT_ASSERT( expected == messages );
      }

    // M3: the same result for any split of the bytes, and for one byte at a time
    void testAnySplit()
      {
          const std::string data = bytes( "(a)\0\0(b\nc)\0(defg)\0\0(h)\0(i" );
          const std::vector< std::string > expected = { "(a)", "(b\nc)", "(defg)", "(h)" };

          // split at one position
          for ( std::size_t i = 0; i <= data.size(); ++i )
          {
              MessageSplitter splitter( 1024 );
              std::vector< std::string > messages;
              CPPUNIT_ASSERT( append_and_pop( splitter, data.substr( 0, i ), messages ) );
              CPPUNIT_ASSERT( append_and_pop( splitter, data.substr( i ), messages ) );
              CPPUNIT_ASSERT_MESSAGE( "split at " + std::to_string( i ), expected == messages );
          }

          // split at two positions
          for ( std::size_t i = 0; i <= data.size(); ++i )
          {
              for ( std::size_t j = i; j <= data.size(); ++j )
              {
                  MessageSplitter splitter( 1024 );
                  std::vector< std::string > messages;
                  CPPUNIT_ASSERT( append_and_pop( splitter, data.substr( 0, i ), messages ) );
                  CPPUNIT_ASSERT( append_and_pop( splitter, data.substr( i, j - i ), messages ) );
                  CPPUNIT_ASSERT( append_and_pop( splitter, data.substr( j ), messages ) );
                  CPPUNIT_ASSERT_MESSAGE( "split at " + std::to_string( i ) + " and " + std::to_string( j ),
                                          expected == messages );
              }
          }

          // one byte at a time
          {
              MessageSplitter splitter( 1024 );
              std::vector< std::string > messages;
              for ( const char c : data )
              {
                  CPPUNIT_ASSERT( append_and_pop( splitter, std::string( 1, c ), messages ) );
              }
              CPPUNIT_ASSERT( expected == messages );
          }

          // the bytes appended after the messages are taken, and before
          {
              MessageSplitter splitter( 1024 );
              const std::string first = bytes( "(a)\0(b" );
              const std::string second = bytes( "c)\0" );
              CPPUNIT_ASSERT( splitter.append( first.data(), first.size() ) );
              CPPUNIT_ASSERT( splitter.append( second.data(), second.size() ) );

              std::string msg;
              CPPUNIT_ASSERT( splitter.pop( msg ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "(a)" ), msg );
              CPPUNIT_ASSERT( splitter.pop( msg ) );
              CPPUNIT_ASSERT_EQUAL( std::string( "(bc)" ), msg );
              CPPUNIT_ASSERT( ! splitter.pop( msg ) );
          }
      }

    // M4
    void testEmptyMessage()
      {
          MessageSplitter splitter( 1024 );
          std::vector< std::string > messages;
          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "\0" ), messages ) );
          CPPUNIT_ASSERT( ! splitter.hasMessage() );
          CPPUNIT_ASSERT( messages.empty() );

          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "\0\0(a)\0\0" ), messages ) );
          const std::vector< std::string > expected = { "(a)" };
          CPPUNIT_ASSERT( expected == messages );
      }

    // M5
    void testNewline()
      {
          MessageSplitter splitter( 1024 );
          std::vector< std::string > messages;
          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "(a\nb)\n\0\n\0" ), messages ) );

          const std::vector< std::string > expected = { "(a\nb)\n", "\n" };
          CPPUNIT_ASSERT( expected == messages );
      }

    // M6
    void testIncompleteMessage()
      {
          MessageSplitter splitter( 1024 );
          std::vector< std::string > messages;
          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "(see 0 ((b) 1 2" ), messages ) );
          CPPUNIT_ASSERT( ! splitter.hasMessage() );
          CPPUNIT_ASSERT( messages.empty() );

          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "))\0(next" ), messages ) );
          const std::vector< std::string > expected = { "(see 0 ((b) 1 2))" };
          CPPUNIT_ASSERT( expected == messages );
          CPPUNIT_ASSERT( ! splitter.hasMessage() );

          // clear() discards the incomplete message
          splitter.clear();
          messages.clear();
          CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "(a)\0" ), messages ) );
          const std::vector< std::string > expected2 = { "(a)" };
          CPPUNIT_ASSERT( expected2 == messages );
      }

    // M7
    void testLimit()
      {
          const std::size_t limit = 8;
          const std::string just( limit, 'a' );
          const std::string over( limit + 1, 'b' );

          // just the limit
          {
              MessageSplitter splitter( limit );
              std::vector< std::string > messages;
              CPPUNIT_ASSERT( append_and_pop( splitter, rcsc::test::null_terminated( just ), messages ) );
              const std::vector< std::string > expected = { just };
              CPPUNIT_ASSERT( expected == messages );

              // the incomplete message of the limit
              CPPUNIT_ASSERT( append_and_pop( splitter, just, messages ) );
              CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "\0" ), messages ) );
              const std::vector< std::string > expected2 = { just, just };
              CPPUNIT_ASSERT( expected2 == messages );
          }

          // over the limit, with the terminator in the same call.
          // The message before it is kept.
          {
              MessageSplitter splitter( limit );
              std::vector< std::string > messages;
              const std::string data = bytes( "(ok)\0" ) + rcsc::test::null_terminated( over )
                  + bytes( "(after)\0" );
              CPPUNIT_ASSERT( ! append_and_pop( splitter, data, messages ) );
              const std::vector< std::string > expected = { "(ok)" };
              CPPUNIT_ASSERT( expected == messages );

              // also in the later calls
              CPPUNIT_ASSERT( ! append_and_pop( splitter, bytes( "(a)\0" ), messages ) );
              CPPUNIT_ASSERT( expected == messages );

              // clear() clears the error
              splitter.clear();
              CPPUNIT_ASSERT( append_and_pop( splitter, bytes( "(a)\0" ), messages ) );
              const std::vector< std::string > expected2 = { "(ok)", "(a)" };
              CPPUNIT_ASSERT( expected2 == messages );
          }

          // over the limit, with the terminator in a later call
          for ( std::size_t i = 0; i <= over.size(); ++i )
          {
              MessageSplitter splitter( limit );
              std::vector< std::string > messages;
              const bool first = append_and_pop( splitter, over.substr( 0, i ), messages );
              const bool second = append_and_pop( splitter, over.substr( i ), messages );
              const bool third = append_and_pop( splitter, bytes( "\0" ), messages );
              CPPUNIT_ASSERT_MESSAGE( "split at " + std::to_string( i ),
                                      ! ( first && second && third ) );
              CPPUNIT_ASSERT_MESSAGE( "split at " + std::to_string( i ), messages.empty() );
          }

          // the limit of TCP: 1 MiB
          {
              const std::size_t mib = 1024 * 1024;
              MessageSplitter splitter( mib );
              std::vector< std::string > messages;
              CPPUNIT_ASSERT( append_and_pop( splitter, rcsc::test::null_terminated( std::string( mib, 'c' ) ),
                                              messages ) );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), messages.size() );
              CPPUNIT_ASSERT_EQUAL( mib, messages.front().size() );

              CPPUNIT_ASSERT( ! append_and_pop( splitter, std::string( mib + 1, 'd' ), messages ) );
              CPPUNIT_ASSERT_EQUAL( std::size_t( 1 ), messages.size() );
          }
      }

    // M8: the bytes are searched only once
    void testCpuTime()
      {
          const std::size_t mib = 1024 * 1024;
          MessageSplitter splitter( mib );

          const double start = rcsc::test::process_cpu_seconds();
          const char c = 'e';
          for ( std::size_t i = 0; i < mib; ++i )
          {
              CPPUNIT_ASSERT( splitter.append( &c, 1 ) );
          }
          const char terminator = '\0';
          CPPUNIT_ASSERT( splitter.append( &terminator, 1 ) );
          const double cpu_seconds = rcsc::test::process_cpu_seconds() - start;

          std::string msg;
          CPPUNIT_ASSERT( splitter.pop( msg ) );
          CPPUNIT_ASSERT_EQUAL( mib, msg.size() );

          // a loose limit: searching all the bytes again for each byte takes
          // about 10^12 steps
          CPPUNIT_ASSERT_MESSAGE( "CPU time " + std::to_string( cpu_seconds ) + " seconds",
                                  cpu_seconds < 2.0 );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( MessageSplitterTest );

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
