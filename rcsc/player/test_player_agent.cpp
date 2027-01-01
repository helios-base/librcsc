// -*-c++-*-

/*!
  \file test_player_agent.cpp
  \brief the unit test of the functions of rcsc::PlayerAgent that own the given objects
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

// The actions, the intention, the say messages and the parsers are given to
// PlayerAgent by std::unique_ptr. The test objects count their destructions, to
// check that each of them is deleted once, and when it is deleted.
// The deprecated forms taking a raw pointer must do the same.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "player_agent.h"

#include "say_message_builder.h"
#include "soccer_action.h"
#include "soccer_intention.h"

#include <rcsc/common/detail/test_support.h>
#include <rcsc/common/freeform_message_parser.h>
#include <rcsc/common/say_message_parser.h>
#include <rcsc/param/cmd_line_parser.h>

#include <cppunit/extensions/HelperMacros.h>

#include <iostream>
#include <list>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

using rcsc::ArmAction;
using rcsc::FocusAction;
using rcsc::FreeformMessageParser;
using rcsc::NeckAction;
using rcsc::PlayerAgent;
using rcsc::SayMessage;
using rcsc::SayMessageParser;
using rcsc::SoccerIntention;
using rcsc::ViewAction;

namespace {

/*!
  \brief an action of each kind (ArmAction, NeckAction, ViewAction, or FocusAction)
*/
template< typename Action >
class TestAction
    : public Action {
private:
    int & M_destroyed;

public:
    explicit
    TestAction( int & destroyed )
        : M_destroyed( destroyed )
      { }

    ~TestAction() override
      {
          ++M_destroyed;
      }

    bool execute( PlayerAgent * ) override
      {
          return true;
      }

    std::unique_ptr< Action > copy() const override
      {
          return std::make_unique< TestAction >( M_destroyed );
      }
};

/*!
  \brief an action written for the older versions, which overrides only the deprecated clone()
*/
template< typename Action >
class OldAction
    : public Action {
private:
    int & M_destroyed;

public:
    explicit
    OldAction( int & destroyed )
        : M_destroyed( destroyed )
      { }

    ~OldAction() override
      {
          ++M_destroyed;
      }

    bool execute( PlayerAgent * ) override
      {
          return true;
      }

    Action * clone() const override
      {
          return new OldAction( M_destroyed );
      }
};

/*!
  \brief an intention that is finished after the given number of executions
*/
class TestIntention
    : public SoccerIntention {
private:
    int M_count;
    int & M_executed;
    int & M_destroyed;

public:
    TestIntention( const int count,
                   int & executed,
                   int & destroyed )
        : M_count( count ),
          M_executed( executed ),
          M_destroyed( destroyed )
      { }

    ~TestIntention() override
      {
          ++M_destroyed;
      }

    bool finished( const PlayerAgent * ) override
      {
          return M_count <= 0;
      }

    bool execute( PlayerAgent * ) override
      {
          --M_count;
          ++M_executed;
          return true;
      }
};

/*!
  \brief a say message of the given header
*/
class TestMessage
    : public SayMessage {
private:
    const char M_header;
    int & M_destroyed;

public:
    TestMessage( const char header,
                 int & destroyed )
        : M_header( header ),
          M_destroyed( destroyed )
      { }

    ~TestMessage() override
      {
          ++M_destroyed;
      }

    char header() const override
      {
          return M_header;
      }

    int length() const override
      {
          return 1;
      }

    bool appendTo( std::string & to ) const override
      {
          to += M_header;
          return true;
      }

    std::ostream & printDebug( std::ostream & os ) const override
      {
          return os << M_header;
      }
};

/*!
  \brief a parser of the say messages of the given header
*/
class TestParser
    : public SayMessageParser {
private:
    const char M_header;
    int & M_destroyed;

public:
    TestParser( const char header,
                int & destroyed )
        : M_header( header ),
          M_destroyed( destroyed )
      { }

    ~TestParser() override
      {
          ++M_destroyed;
      }

    char header() const override
      {
          return M_header;
      }

    int parse( const int,
               const double &,
               const char *,
               const rcsc::GameTime & ) override
      {
          return 0;
      }
};

/*!
  \brief a parser of the freeform messages of the given type
*/
class TestFreeformParser
    : public FreeformMessageParser {
private:
    int & M_destroyed;

public:
    TestFreeformParser( const std::string & type,
                        int & destroyed )
        : FreeformMessageParser( type ),
          M_destroyed( destroyed )
      { }

    ~TestFreeformParser() override
      {
          ++M_destroyed;
      }

    int parse( const char * ) override
      {
          return 0;
      }
};

/*!
  \brief a player that lets the test register the parsers
*/
class TestPlayer
    : public PlayerAgent {
public:
    using PlayerAgent::addSayMessageParser;
    using PlayerAgent::removeSayMessageParser;
    using PlayerAgent::addFreeformMessageParser;
    using PlayerAgent::removeFreeformMessageParser;

protected:
    void actionImpl() override
      { }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class PlayerAgentTest
*/
class PlayerAgentTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( PlayerAgentTest );
    CPPUNIT_TEST( testAction );
    CPPUNIT_TEST( testCopyAction );
    CPPUNIT_TEST( testIntention );
    CPPUNIT_TEST( testSayMessage );
    CPPUNIT_TEST( testSayMessageWithoutCommunication );
    CPPUNIT_TEST( testSayMessageParser );
    CPPUNIT_TEST( testFreeformMessageParser );
    CPPUNIT_TEST( testDeprecatedAction );
    CPPUNIT_TEST( testDeprecatedClone );
    CPPUNIT_TEST( testDeprecatedIntention );
    CPPUNIT_TEST( testDeprecatedSayMessage );
    CPPUNIT_TEST( testDeprecatedParser );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< TestPlayer > M_player;

public:

    void setUp() override
      {
          M_player = std::make_unique< TestPlayer >();
      }

    void tearDown() override
      {
          M_player.reset();
      }

    /*!
      \brief initialize the player with --use_communication false
    */
    void disableCommunication()
      {
          std::list< std::string > args = { "--use_communication", "false" };
          rcsc::CmdLineParser cmd_parser( args );

          // discard the copyright notice
          std::ostringstream buf;
          std::streambuf * old = std::cout.rdbuf( buf.rdbuf() );
          const bool result = M_player->init( cmd_parser );
          std::cout.rdbuf( old );

          CPPUNIT_ASSERT( result );
          CPPUNIT_ASSERT( ! M_player->config().useCommunication() );
      }

    /*!
      \brief check a function that reserves an action
      \param set the member function
    */
    template< typename Action >
    void checkAction( void ( PlayerAgent::*set )( std::unique_ptr< Action > ) )
      {
          int first = 0;
          int second = 0;
          int third = 0;

          // the action is kept until it is overwritten
          ( M_player.get()->*set )( std::make_unique< TestAction< Action > >( first ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          ( M_player.get()->*set )( std::make_unique< TestAction< Action > >( second ) );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, second );

          // canceled by null
          ( M_player.get()->*set )( std::unique_ptr< Action >() );
          CPPUNIT_ASSERT_EQUAL( 1, second );
          ( M_player.get()->*set )( std::unique_ptr< Action >() );

          // deleted with the agent
          ( M_player.get()->*set )( std::make_unique< TestAction< Action > >( third ) );
          CPPUNIT_ASSERT_EQUAL( 0, third );
          M_player = std::make_unique< TestPlayer >();
          CPPUNIT_ASSERT_EQUAL( 1, third );

          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 1, second );
      }

    void testAction()
      {
          checkAction< ArmAction >( &PlayerAgent::setArmAction );
          checkAction< NeckAction >( &PlayerAgent::setNeckAction );
          checkAction< ViewAction >( &PlayerAgent::setViewAction );
          checkAction< FocusAction >( &PlayerAgent::setFocusAction );

          // the kinds are reserved independently
          int arm = 0;
          int neck = 0;
          int view = 0;
          int focus = 0;
          M_player->setArmAction( std::make_unique< TestAction< ArmAction > >( arm ) );
          M_player->setNeckAction( std::make_unique< TestAction< NeckAction > >( neck ) );
          M_player->setViewAction( std::make_unique< TestAction< ViewAction > >( view ) );
          M_player->setFocusAction( std::make_unique< TestAction< FocusAction > >( focus ) );
          CPPUNIT_ASSERT_EQUAL( 0, arm + neck + view + focus );
          M_player.reset();
          CPPUNIT_ASSERT_EQUAL( 1, arm );
          CPPUNIT_ASSERT_EQUAL( 1, neck );
          CPPUNIT_ASSERT_EQUAL( 1, view );
          CPPUNIT_ASSERT_EQUAL( 1, focus );
      }

    /*!
      \brief check that the result of copy() is given to the agent as it is
      \tparam Derived the class of the action
      \param set the member function
    */
    template< typename Derived, typename Action >
    void checkCopyAction( void ( PlayerAgent::*set )( std::unique_ptr< Action > ) )
      {
          int destroyed = 0;
          {
              const Derived derived( destroyed );
              const Action & action = derived;

              ( M_player.get()->*set )( action.copy() );
              CPPUNIT_ASSERT_EQUAL( 0, destroyed );
              ( M_player.get()->*set )( action.copy() );
              CPPUNIT_ASSERT_EQUAL( 1, destroyed );

              // kept by the shared pointer type of the action
              const typename Action::Ptr shared = action.copy();
              CPPUNIT_ASSERT( dynamic_cast< const Derived * >( shared.get() ) );
              CPPUNIT_ASSERT( shared->actionObjectID() != action.actionObjectID() );
              CPPUNIT_ASSERT_EQUAL( 1, destroyed );
          }
          // the shared one and the original one
          CPPUNIT_ASSERT_EQUAL( 3, destroyed );

          // the copy owned by the agent is independent of the original one
          ( M_player.get()->*set )( std::unique_ptr< Action >() );
          CPPUNIT_ASSERT_EQUAL( 4, destroyed );
      }

    void testCopyAction()
      {
          checkCopyAction< TestAction< ArmAction > >( &PlayerAgent::setArmAction );
          checkCopyAction< TestAction< NeckAction > >( &PlayerAgent::setNeckAction );
          checkCopyAction< TestAction< ViewAction > >( &PlayerAgent::setViewAction );
          checkCopyAction< TestAction< FocusAction > >( &PlayerAgent::setFocusAction );

          // the classes that override only clone()
          checkCopyAction< OldAction< ArmAction > >( &PlayerAgent::setArmAction );
          checkCopyAction< OldAction< NeckAction > >( &PlayerAgent::setNeckAction );
          checkCopyAction< OldAction< ViewAction > >( &PlayerAgent::setViewAction );
          checkCopyAction< OldAction< FocusAction > >( &PlayerAgent::setFocusAction );
      }

    void testIntention()
      {
          int executed = 0;
          int first = 0;
          int second = 0;

          CPPUNIT_ASSERT( ! M_player->doIntention() );

          // deleted when it is finished
          M_player->setIntention( std::make_unique< TestIntention >( 2, executed, first ) );
          CPPUNIT_ASSERT( M_player->doIntention() );
          CPPUNIT_ASSERT( M_player->doIntention() );
          CPPUNIT_ASSERT_EQUAL( 2, executed );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          CPPUNIT_ASSERT( ! M_player->doIntention() );
          CPPUNIT_ASSERT_EQUAL( 2, executed );
          CPPUNIT_ASSERT_EQUAL( 1, first );

          // overwritten, and canceled by null
          first = 0;
          M_player->setIntention( std::make_unique< TestIntention >( 2, executed, first ) );
          M_player->setIntention( std::make_unique< TestIntention >( 2, executed, second ) );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, second );
          M_player->setIntention( std::unique_ptr< SoccerIntention >() );
          CPPUNIT_ASSERT_EQUAL( 1, second );
          CPPUNIT_ASSERT( ! M_player->doIntention() );
          CPPUNIT_ASSERT_EQUAL( 2, executed );
      }

    void testSayMessage()
      {
          int a = 0;
          int b = 0;
          CPPUNIT_ASSERT( M_player->config().useCommunication() );

          M_player->addSayMessage( std::make_unique< TestMessage >( 'a', a ) );
          M_player->addSayMessage( std::make_unique< TestMessage >( 'b', b ) );
          CPPUNIT_ASSERT_EQUAL( size_t( 2 ), M_player->effector().sayMessageCont().size() );
          CPPUNIT_ASSERT_EQUAL( 'a', M_player->effector().sayMessageCont().front()->header() );
          CPPUNIT_ASSERT_EQUAL( 'b', M_player->effector().sayMessageCont().back()->header() );

          CPPUNIT_ASSERT( M_player->removeSayMessage( 'a' ) );
          CPPUNIT_ASSERT_EQUAL( 1, a );
          CPPUNIT_ASSERT_EQUAL( 0, b );
          M_player->clearSayMessage();
          CPPUNIT_ASSERT_EQUAL( 1, b );

          // null is an error, and is not added
          rcsc::test::StderrCapture capture;
          M_player->addSayMessage( std::unique_ptr< SayMessage >() );
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "NULL message" ) );
          CPPUNIT_ASSERT( M_player->effector().sayMessageCont().empty() );
      }

    // the message was not deleted if the communication is not allowed
    void testSayMessageWithoutCommunication()
      {
          disableCommunication();

          int destroyed = 0;
          M_player->addSayMessage( std::make_unique< TestMessage >( 'a', destroyed ) );
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );
          CPPUNIT_ASSERT( M_player->effector().sayMessageCont().empty() );
      }

    void testSayMessageParser()
      {
          int first = 0;
          int second = 0;
          int other = 0;

          M_player->addSayMessageParser( std::make_unique< TestParser >( 'a', first ) );
          M_player->addSayMessageParser( std::make_unique< TestParser >( 'b', other ) );

          // the second one of the same header is not registered. null is an error.
          rcsc::test::StderrCapture capture;
          M_player->addSayMessageParser( std::make_unique< TestParser >( 'a', second ) );
          M_player->addSayMessageParser( std::unique_ptr< SayMessageParser >() );
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "already registered" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "NULL SayMessageParser" ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          CPPUNIT_ASSERT_EQUAL( 1, second );

          M_player->removeSayMessageParser( 'a' );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, other );
          M_player.reset();
          CPPUNIT_ASSERT_EQUAL( 1, other );
      }

    void testFreeformMessageParser()
      {
          int first = 0;
          int second = 0;
          int other = 0;

          M_player->addFreeformMessageParser( std::make_unique< TestFreeformParser >( "a", first ) );
          M_player->addFreeformMessageParser( std::make_unique< TestFreeformParser >( "b", other ) );

          // the second one of the same type is not registered. null is an error.
          rcsc::test::StderrCapture capture;
          M_player->addFreeformMessageParser( std::make_unique< TestFreeformParser >( "a", second ) );
          M_player->addFreeformMessageParser( std::unique_ptr< FreeformMessageParser >() );
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "already registered" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "NULL FreeformMessageParser" ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          CPPUNIT_ASSERT_EQUAL( 1, second );

          M_player->removeFreeformMessageParser( "a" );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, other );
          M_player.reset();
          CPPUNIT_ASSERT_EQUAL( 1, other );
      }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

    /*!
      \brief check the deprecated form of a function that reserves an action
      \param set the member function
    */
    template< typename Action >
    void checkDeprecatedAction( void ( PlayerAgent::*set )( Action * ) )
      {
          int first = 0;
          int second = 0;

          ( M_player.get()->*set )( new TestAction< Action >( first ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          ( M_player.get()->*set )( new TestAction< Action >( second ) );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, second );
          ( M_player.get()->*set )( nullptr );
          CPPUNIT_ASSERT_EQUAL( 1, second );
      }

    void testDeprecatedAction()
      {
          checkDeprecatedAction< ArmAction >( &PlayerAgent::setArmAction );
          checkDeprecatedAction< NeckAction >( &PlayerAgent::setNeckAction );
          checkDeprecatedAction< ViewAction >( &PlayerAgent::setViewAction );
          checkDeprecatedAction< FocusAction >( &PlayerAgent::setFocusAction );
      }

    /*!
      \brief check the deprecated clone(), which returns a raw pointer
      \tparam Derived the class of the action
      \param set the deprecated member function
      \param set_unique the member function
    */
    template< typename Derived, typename Action >
    void checkDeprecatedClone( void ( PlayerAgent::*set )( Action * ),
                               void ( PlayerAgent::*set_unique )( std::unique_ptr< Action > ) )
      {
          int destroyed = 0;
          {
              const Derived derived( destroyed );
              const Action & action = derived;

              const std::unique_ptr< Action > clone( action.clone() );
              CPPUNIT_ASSERT( dynamic_cast< const Derived * >( clone.get() ) );
              CPPUNIT_ASSERT( clone->actionObjectID() != action.actionObjectID() );

              ( M_player.get()->*set )( action.clone() );
              CPPUNIT_ASSERT_EQUAL( 0, destroyed );
              ( M_player.get()->*set_unique )( std::unique_ptr< Action >( action.clone() ) );
              CPPUNIT_ASSERT_EQUAL( 1, destroyed );
          }
          CPPUNIT_ASSERT_EQUAL( 3, destroyed );
          ( M_player.get()->*set_unique )( std::unique_ptr< Action >() );
          CPPUNIT_ASSERT_EQUAL( 4, destroyed );
      }

    void testDeprecatedClone()
      {
          // the classes that override only copy()
          checkDeprecatedClone< TestAction< ArmAction >, ArmAction >( &PlayerAgent::setArmAction, &PlayerAgent::setArmAction );
          checkDeprecatedClone< TestAction< NeckAction >, NeckAction >( &PlayerAgent::setNeckAction, &PlayerAgent::setNeckAction );
          checkDeprecatedClone< TestAction< ViewAction >, ViewAction >( &PlayerAgent::setViewAction, &PlayerAgent::setViewAction );
          checkDeprecatedClone< TestAction< FocusAction >, FocusAction >( &PlayerAgent::setFocusAction, &PlayerAgent::setFocusAction );

          // the classes that override only clone()
          checkDeprecatedClone< OldAction< ArmAction >, ArmAction >( &PlayerAgent::setArmAction, &PlayerAgent::setArmAction );
          checkDeprecatedClone< OldAction< NeckAction >, NeckAction >( &PlayerAgent::setNeckAction, &PlayerAgent::setNeckAction );
          checkDeprecatedClone< OldAction< ViewAction >, ViewAction >( &PlayerAgent::setViewAction, &PlayerAgent::setViewAction );
          checkDeprecatedClone< OldAction< FocusAction >, FocusAction >( &PlayerAgent::setFocusAction, &PlayerAgent::setFocusAction );
      }

    void testDeprecatedIntention()
      {
          int executed = 0;
          int destroyed = 0;

          M_player->setIntention( new TestIntention( 1, executed, destroyed ) );
          CPPUNIT_ASSERT( M_player->doIntention() );
          CPPUNIT_ASSERT_EQUAL( 1, executed );
          CPPUNIT_ASSERT_EQUAL( 0, destroyed );
          M_player->setIntention( nullptr );
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );
          CPPUNIT_ASSERT( ! M_player->doIntention() );
      }

    void testDeprecatedSayMessage()
      {
          int destroyed = 0;

          M_player->addSayMessage( new TestMessage( 'a', destroyed ) );
          CPPUNIT_ASSERT_EQUAL( size_t( 1 ), M_player->effector().sayMessageCont().size() );
          CPPUNIT_ASSERT_EQUAL( 0, destroyed );
          M_player->clearSayMessage();
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );

          disableCommunication();
          M_player->addSayMessage( new TestMessage( 'a', destroyed ) );
          CPPUNIT_ASSERT_EQUAL( 2, destroyed );
      }

    void testDeprecatedParser()
      {
          int destroyed = 0;

          M_player->addSayMessageParser( new TestParser( 'a', destroyed ) );
          M_player->addFreeformMessageParser( new TestFreeformParser( "a", destroyed ) );
          CPPUNIT_ASSERT_EQUAL( 0, destroyed );
          M_player->removeSayMessageParser( 'a' );
          CPPUNIT_ASSERT_EQUAL( 1, destroyed );
          M_player->removeFreeformMessageParser( "a" );
          CPPUNIT_ASSERT_EQUAL( 2, destroyed );
      }

#pragma GCC diagnostic pop
};

CPPUNIT_TEST_SUITE_REGISTRATION( PlayerAgentTest );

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
