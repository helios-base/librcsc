// -*-c++-*-

/*!
  \file test_clang_parser.cpp
  \brief test code for rcsc::CLangparser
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

#include "clang_parser.h"

#include "clang_info_message.h"

#include <rcsc/time/timer.h>
#include <rcsc/game_time.h>

#include <cppunit/extensions/HelperMacros.h>

#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <cmath>

namespace {

/*!
  \brief a clang object that counts its destructions, to check that it is deleted once by its owner
 */
template< typename Base >
class Counted
    : public Base {
private:
    int & M_destroyed;

public:

    template< typename... Args >
    explicit
    Counted( int & destroyed,
             Args &&... args )
        : Base( std::forward< Args >( args )... ),
          M_destroyed( destroyed )
      { }

    ~Counted() override
      {
          ++M_destroyed;
      }
};

/*!
  \brief get the string of a clang message
 */
std::string
to_string( const rcsc::CLangMessage & msg )
{
    std::ostringstream os;
    os << msg;
    return os.str();
}

//! the message built by the tests of CLangOwnershipTest
const std::string TEST_MESSAGE = "(info (6000 (true) (do our {1} (mark {2})) (do our {3} (bto {4}))))";

}

/*!
  \class CLangParserTest
 */
class CLangParserTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CLangParserTest );
    CPPUNIT_TEST( testInfoMessage );
    CPPUNIT_TEST_SUITE_END();

public:

    void setUp();
    void tearDown();

protected:

    void testInfoMessage();
};



CPPUNIT_TEST_SUITE_REGISTRATION( CLangParserTest );


/*-------------------------------------------------------------------*/
/*!

 */
void
CLangParserTest::setUp()
{
    //std::cerr << "CLangParserTest setUp" << std::endl;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
CLangParserTest::tearDown()
{
    //std::cerr << "CLangParserTest tearDown" << std::endl;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
CLangParserTest::testInfoMessage()
{
    rcsc::CLangParser parser;

    //std::string msg = "(info (6000 (true) (do our {1} (mark {2 3}))))";
    //std::string msg = "(info (6000 (true) (do opp {1} (htype 1)))(0 (true) (do opp {2} (htype 2))))";
    // const std::string msg
    //     = "(info (6000 (true) "
    //     "(do opp {1} (htype 1))"
    //     "(do opp {2} (htype 2))"
    //     "(do our {1} (mark {2 3}))"
    //     "))";

    // const std::string msg = "(info (6000 (true) (do opp {1} (htype -1)) (do opp {2} (htype -1)) (do opp {3} (htype -1)) (do opp {4} (htype -1)) (do opp {5} (htype -1)) (do opp {6} (htype -1)) (do opp {7} (htype -1)) (do opp {8} (htype -1)) (do opp {9} (htype 10)) (do opp {10} (htype -1)) (do opp {11} (htype -1))))";

    const std::string msg = "(info (6000 (true) (dont our {1} (mark {0})) (dont our {2} (mark {0})) (dont our {3} (mark {0})) (dont our {4} (mark {0})) (dont our {5} (mark {0})) (dont our {6} (mark {0})) (dont our {7} (mark {0})) (dont our {8} (mark {0})) (dont our {9} (mark {0})) (dont our {10} (mark {0})) (dont our {11} (mark {0}))))";

    std::cout << '\n';
    std::cout << msg << '\n';

    rcsc::Timer timer;
    CPPUNIT_ASSERT( parser.parse( msg ) );
    std::cout << "elapsed " << timer.elapsedReal() << " [ms]" << std::endl;


    std::shared_ptr< const rcsc::CLangInfoMessage > info;

    try
    {
        info = std::dynamic_pointer_cast< const rcsc::CLangInfoMessage >( parser.message() );
        if ( ! info )
        {
            std::cerr << "Failed dynamic_pointer_cast " << std::endl;
        }

        std::cout << "parsed tokens:\n";
        for ( const rcsc::CLangToken::ConstPtr & tok : info->tokens() )
        {
            std::cout << "    " << *tok << std::endl;
        }
    }
    catch ( std::exception & e )
    {
        std::cerr << e.what() << " CLangInfoMessage" << std::endl;
    }
}

/*-------------------------------------------------------------------*/
/*!
  \class CLangOwnershipTest
  \brief the clang objects given to the functions that own them, by std::unique_ptr,
  and by the deprecated forms taking a raw pointer
 */
class CLangOwnershipTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CLangOwnershipTest );
    CPPUNIT_TEST( testParser );
    CPPUNIT_TEST( testUniquePtr );
    CPPUNIT_TEST( testOverwrite );
    CPPUNIT_TEST( testDeprecated );
    CPPUNIT_TEST_SUITE_END();

public:

    // the parser gives its objects to the same functions.
    // it takes the directives from its stack, so they are in the reverse order.
    void testParser()
      {
          rcsc::CLangParser parser;
          CPPUNIT_ASSERT( parser.parse( "(info (6000 (true) (do our {3} (bto {4})) (do our {1} (mark {2}))))" ) );
          CPPUNIT_ASSERT( parser.message() );
          CPPUNIT_ASSERT_EQUAL( TEST_MESSAGE, to_string( *parser.message() ) );
      }

    void testUniquePtr()
      {
          int destroyed = 0;
          {
              rcsc::CLangInfoMessage info;
              {
                  std::unique_ptr< Counted< rcsc::CLangTokenRule > > rule
                      = std::make_unique< Counted< rcsc::CLangTokenRule > >( destroyed, 6000 );
                  rule->setCondition( std::make_unique< Counted< rcsc::CLangConditionBool > >( destroyed, true ) );

                  std::unique_ptr< Counted< rcsc::CLangDirectiveCommon > > mark
                      = std::make_unique< Counted< rcsc::CLangDirectiveCommon > >( destroyed );
                  mark->setPositive( true );
                  mark->setOur( true );
                  mark->setPlayers( std::make_unique< rcsc::CLangUnumSet >( 1 ) );
                  mark->addAction( std::make_unique< Counted< rcsc::CLangActionMark > >( destroyed,
                                                                                         std::make_unique< rcsc::CLangUnumSet >( 2 ) ) );
                  rule->addDirective( std::move( mark ) );

                  std::unique_ptr< Counted< rcsc::CLangDirectiveCommon > > ball_to
                      = std::make_unique< Counted< rcsc::CLangDirectiveCommon > >( destroyed );
                  ball_to->setPositive( true );
                  ball_to->setOur( true );
                  ball_to->setPlayers( std::make_unique< rcsc::CLangUnumSet >( 3 ) );
                  ball_to->addAction( std::make_unique< Counted< rcsc::CLangActionBallTo > >( destroyed,
                                                                                              std::make_unique< rcsc::CLangUnumSet >( 4 ) ) );
                  rule->addDirective( std::move( ball_to ) );

                  info.addToken( std::move( rule ) );
              }

              CPPUNIT_ASSERT_EQUAL( 0, destroyed );
              CPPUNIT_ASSERT_EQUAL( TEST_MESSAGE, to_string( info ) );
          }
          // the rule, the condition, 2 directives, and 2 actions
          CPPUNIT_ASSERT_EQUAL( 6, destroyed );
      }

    void testOverwrite()
      {
          int first = 0;
          int second = 0;
          {
              rcsc::CLangTokenRule rule;
              rule.setCondition( std::make_unique< Counted< rcsc::CLangConditionBool > >( first, true ) );
              rule.setCondition( std::make_unique< Counted< rcsc::CLangConditionBool > >( second, false ) );
              CPPUNIT_ASSERT_EQUAL( 1, first );
              CPPUNIT_ASSERT_EQUAL( 0, second );
              rule.setCondition( std::unique_ptr< rcsc::CLangCondition >() );
              CPPUNIT_ASSERT_EQUAL( 1, second );
              CPPUNIT_ASSERT( ! rule.condition() );
          }

          // null is the same as no players
          rcsc::CLangDirectiveCommon dir;
          dir.setPlayers( std::make_unique< rcsc::CLangUnumSet >( 1 ) );
          dir.setPlayers( std::unique_ptr< rcsc::CLangUnumSet >() );
          CPPUNIT_ASSERT( ! dir.players() );
          dir.addPlayer( 2 );
          CPPUNIT_ASSERT( dir.players()->contains( 2 ) );
      }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

    void testDeprecated()
      {
          int destroyed = 0;
          {
              rcsc::CLangInfoMessage info;

              rcsc::CLangTokenRule * rule = new Counted< rcsc::CLangTokenRule >( destroyed, 6000 );
              info.addToken( rule );
              rule->setCondition( new Counted< rcsc::CLangConditionBool >( destroyed, true ) );

              rcsc::CLangDirectiveCommon * mark = new Counted< rcsc::CLangDirectiveCommon >( destroyed );
              rule->addDirective( mark );
              mark->setPositive( true );
              mark->setOur( true );
              mark->setPlayers( new rcsc::CLangUnumSet( 1 ) );
              mark->addAction( new rcsc::CLangActionMark( new rcsc::CLangUnumSet( 2 ) ) );

              rcsc::CLangDirectiveCommon * ball_to = new Counted< rcsc::CLangDirectiveCommon >( destroyed );
              rule->addDirective( ball_to );
              ball_to->setPositive( true );
              ball_to->setOur( true );
              ball_to->setPlayers( new rcsc::CLangUnumSet( 3 ) );
              ball_to->addAction( new rcsc::CLangActionBallTo( new rcsc::CLangUnumSet( 4 ) ) );
              ball_to->addAction( new Counted< rcsc::CLangActionHold >( destroyed ) );

              CPPUNIT_ASSERT_EQUAL( 0, destroyed );
              CPPUNIT_ASSERT_EQUAL( std::string( "(info (6000 (true) (do our {1} (mark {2})) (do our {3} (bto {4}) (hold))))" ),
                                    to_string( info ) );
          }
          // the rule, the condition, 2 directives, and the last action
          CPPUNIT_ASSERT_EQUAL( 5, destroyed );
      }

#pragma GCC diagnostic pop
};

CPPUNIT_TEST_SUITE_REGISTRATION( CLangOwnershipTest );


/*-------------------------------------------------------------------*/
/*-------------------------------------------------------------------*/
/*-------------------------------------------------------------------*/

#include <cppunit/BriefTestProgressListener.h>
//#include <cppunit/TextTestProgressListener.h>
#include <cppunit/CompilerOutputter.h>
//#include <cppunit/TextOutputter.h>
//#include <cppunit/XmlOutputter.h>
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

    //CPPUNIT_NS::TextTestProgressListener textprog;
    //controller.addListener( &textprog );

    // add the top suite to the test runner.
    CPPUNIT_NS::TestRunner runner;
    runner.addTest( CPPUNIT_NS::TestFactoryRegistry::getRegistry().makeTest() );
    runner.run( controller );

    // output results in a compiler compatible format
    CPPUNIT_NS::CompilerOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    //CPPUNIT_NS::TextOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    //CPPUNIT_NS::XmlOutputter outputter( &result, CPPUNIT_NS::stdCOut() );
    outputter.write();

    return result.wasSuccessful() ? 0 : 1;
}
