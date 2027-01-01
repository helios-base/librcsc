// -*-c++-*-

/*!
  \file test_coach_agent.cpp
  \brief the unit test of the decision timing of rcsc::CoachAgent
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

// Before the reply of the init command, the coach must not decide its action
// or send any command by the timeout. Such commands go to the initial port of
// the server, which rejects them. (docs/plan/2026-12-21-00_maintenance.md 4.1, S1)
//
// A UDP socket on 127.0.0.1 acts as the server. The server replies from the
// same port here, because the destination of rcsc::OnlineClient is not the
// subject of this test (test_online_client.cpp).
//
// CoachAgentTransportTest: the option --transport of the coach (O1-O4 of
// docs/plan/2026-12-31-00_tcp-posix.md 6.1). A fake server of TCP
// (rcsc::test::FakeTCPServer) accepts the connection of the client made by
// createConsoleClient(), as the programs of helios-base and helios.
//
// CoachAgentOwnershipTest: the clang message and the parsers owned by the
// coach, given by std::unique_ptr, and by the deprecated forms taking a raw pointer.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "coach_agent.h"

#include <rcsc/clang/clang_info_message.h>
#include <rcsc/common/online_client.h>
#include <rcsc/common/say_message_parser.h>
#include <rcsc/common/server_param.h>
#include <rcsc/common/detail/test_support.h>
#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>
#include <rcsc/param/cmd_line_parser.h>

#include <cppunit/extensions/HelperMacros.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <list>
#include <memory>
#include <sstream>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

using rcsc::CoachAgent;
using rcsc::HostAddress;
using rcsc::UDPSocket;

namespace {

/*!
  \brief discard std::cout while this object is alive (the copyright notice of init())
*/
class CoutSilencer {
private:
    std::ostringstream M_buf;
    std::streambuf * M_old;

public:
    CoutSilencer()
        : M_buf(),
          M_old( std::cout.rdbuf( M_buf.rdbuf() ) )
      { }

    ~CoutSilencer()
      {
          std::cout.rdbuf( M_old );
      }
};

/*!
  \brief get the port number that the system assigned to the socket bound to the port 0
*/
int
local_port( const UDPSocket & sock )
{
    struct sockaddr_in addr;
    socklen_t len = sizeof( addr );
    if ( ::getsockname( sock.fd(), reinterpret_cast< struct sockaddr * >( &addr ), &len ) != 0 )
    {
        return 0;
    }
    return ntohs( addr.sin_port );
}

/*!
  \brief receive a datagram by the socket of the fake server
  \return true if a datagram is received within timeout_msec
*/
bool
server_receive( UDPSocket & sock,
                std::string * msg,
                HostAddress * from,
                const int timeout_msec = 1000 )
{
    fd_set fds;
    FD_ZERO( &fds );
    FD_SET( sock.fd(), &fds );
    struct timeval tv;
    tv.tv_sec = timeout_msec / 1000;
    tv.tv_usec = ( timeout_msec % 1000 ) * 1000;
    if ( ::select( sock.fd() + 1, &fds, nullptr, nullptr, &tv ) <= 0 )
    {
        return false;
    }

    char buf[8192];
    int n = sock.readDatagram( buf, sizeof( buf ), from );
    if ( n <= 0 )
    {
        return false;
    }
    if ( buf[n - 1] == '\0' )
    {
        --n;
    }
    msg->assign( buf, n );
    return true;
}

/*!
  \brief a coach that counts its decisions and lets the test drive its event handlers
*/
class TestCoach
    : public CoachAgent {
private:
    int M_action_count;

public:
    using CoachAgent::addSayMessageParser;
    using CoachAgent::removeSayMessageParser;

    TestCoach()
        : CoachAgent(),
          M_action_count( 0 )
      { }

    int actionCount() const
      {
          return M_action_count;
      }

    bool start()
      {
          return handleStart();
      }

    void receive()
      {
          handleMessage();
      }

    void timeout( const int timeout_count,
                  const int waited_msec )
      {
          handleTimeout( timeout_count, waited_msec );
      }

protected:

    void actionImpl() override
      {
          ++M_action_count;
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class CoachAgentTest
*/
class CoachAgentTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CoachAgentTest );
    CPPUNIT_TEST( testNoActionBeforeInit );
    CPPUNIT_TEST( testNoCheckBallBeforeInit );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< UDPSocket > M_server;
    std::shared_ptr< rcsc::OnlineClient > M_client;
    std::unique_ptr< TestCoach > M_coach;
    HostAddress M_coach_address;

public:

    void setUp() override
      {
          M_server = std::make_unique< UDPSocket >( 0 );
          M_client = std::make_shared< rcsc::OnlineClient >();
          M_coach = std::make_unique< TestCoach >();
      }

    void tearDown() override
      {
          M_coach.reset();
          M_client.reset();
          M_server.reset();
      }

    /*!
      \brief initialize the coach with the options, connect it, and receive its init command
    */
    void start( const bool use_eye )
      {
          CPPUNIT_ASSERT( M_server->fd() != -1 );

          std::list< std::string > args = { "--host", "127.0.0.1",
                                            "--port", std::to_string( local_port( *M_server ) ),
                                            "--use_eye", ( use_eye ? "true" : "false" ) };
          rcsc::CmdLineParser cmd_parser( args );
          {
              CoutSilencer silencer;
              CPPUNIT_ASSERT( M_coach->init( cmd_parser ) );
          }
          M_coach->setClient( M_client );
          CPPUNIT_ASSERT( M_coach->start() );

          std::string msg;
          CPPUNIT_ASSERT( server_receive( *M_server, &msg, &M_coach_address ) );
          CPPUNIT_ASSERT( msg.starts_with( "(init " ) );
      }

    /*!
      \brief reply to the init command, and wait until the coach reads the reply
    */
    void replyInit()
      {
          const char reply[] = "(init l ok)";
          CPPUNIT_ASSERT_EQUAL( static_cast< int >( sizeof( reply ) ),
                                M_server->writeDatagram( reply, sizeof( reply ), M_coach_address ) );
          for ( int i = 0; i < 1000; ++i )
          {
              M_coach->receive();
              if ( M_coach->world().ourSide() != rcsc::NEUTRAL )
              {
                  return;
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
          }
          CPPUNIT_FAIL( "the coach did not read the reply to the init command" );
      }

    void testNoActionBeforeInit()
      {
          start( true );

          // the first timeouts before the reply to the init command
          std::string msg;
          HostAddress from;
          for ( int count = 1; count <= 3; ++count )
          {
              M_coach->timeout( count, 20 * count );
          }
          CPPUNIT_ASSERT_EQUAL_MESSAGE( "no decision before the reply to the init command",
                                        0, M_coach->actionCount() );
          CPPUNIT_ASSERT_MESSAGE( "no command before the reply to the init command",
                                  ! server_receive( *M_server, &msg, &from, 100 ) );

          // after the reply, the coach sends (eye on) and decides by the timeout
          replyInit();
          CPPUNIT_ASSERT( server_receive( *M_server, &msg, &from ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "(eye on)" ), msg );

          M_coach->timeout( 1, 20 );
          CPPUNIT_ASSERT_EQUAL( 1, M_coach->actionCount() );
      }

    void testNoCheckBallBeforeInit()
      {
          // without (eye on), the coach requests the server response by check_ball
          // after server_wait_seconds (5 seconds by default)
          start( false );

          std::string msg;
          HostAddress from;
          M_coach->timeout( 300, 5001 );
          CPPUNIT_ASSERT_MESSAGE( "no check_ball before the reply to the init command",
                                  ! server_receive( *M_server, &msg, &from, 100 ) );
          CPPUNIT_ASSERT_EQUAL( 0, M_coach->actionCount() );
          CPPUNIT_ASSERT( M_client->isServerAlive() );

          // after twice of server_wait_seconds, the coach still gives up the server
          {
              CoutSilencer silencer;
              M_coach->timeout( 600, 10001 );
          }
          CPPUNIT_ASSERT( ! M_client->isServerAlive() );
          CPPUNIT_ASSERT_EQUAL( 0, M_coach->actionCount() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachAgentTest );

/*-------------------------------------------------------------------*/
/*!
  \class CoachAgentTransportTest
  \brief the option --transport of the coach (O1-O4)
*/
class CoachAgentTransportTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CoachAgentTransportTest );
    CPPUNIT_TEST( testDefaultTransport );
    CPPUNIT_TEST( testTCP );
    CPPUNIT_TEST( testTransportValues );
    CPPUNIT_TEST( testLongMessage );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< rcsc::test::FakeTCPServer > M_server;
    std::unique_ptr< TestCoach > M_coach;
    std::shared_ptr< rcsc::AbstractClient > M_client;

public:

    void setUp() override
      {
          M_server = std::make_unique< rcsc::test::FakeTCPServer >();
          CPPUNIT_ASSERT( M_server->isListening() );
          M_coach = std::make_unique< TestCoach >();
      }

    void tearDown() override
      {
          M_coach.reset();
          M_client.reset();
          M_server.reset();
      }

    /*!
      \brief initialize the coach with the options
      \param transport the value of --transport, or nullptr to omit the option
      \return the result of init()
    */
    bool initCoach( const char * transport )
      {
          std::list< std::string > args = { "--host", "127.0.0.1",
                                            "--port", std::to_string( M_server->port() ) };
          if ( transport )
          {
              args.push_back( "--transport" );
              args.push_back( transport );
          }
          rcsc::CmdLineParser cmd_parser( args );
          CoutSilencer silencer;
          return M_coach->init( cmd_parser );
      }

    /*!
      \brief create the client as the programs of helios-base and helios, connect
      the coach, and receive its init command by the fake server
    */
    void start()
      {
          M_client = M_coach->createConsoleClient();
          CPPUNIT_ASSERT( M_client );
          M_coach->setClient( M_client );
          CPPUNIT_ASSERT( M_coach->start() );

          CPPUNIT_ASSERT( M_server->accept() );
          std::string msg;
          CPPUNIT_ASSERT( M_server->receiveMessage( &msg ) );
          CPPUNIT_ASSERT( msg.starts_with( "(init " ) );
      }

    // O1
    void testDefaultTransport()
      {
          CPPUNIT_ASSERT( initCoach( nullptr ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "udp" ), M_coach->config().transport() );
      }

    // O2
    void testTCP()
      {
          CPPUNIT_ASSERT( initCoach( "tcp" ) );
          CPPUNIT_ASSERT_EQUAL( std::string( "tcp" ), M_coach->config().transport() );
          start();
      }

    // O3
    void testTransportValues()
      {
          // case-insensitive
          CPPUNIT_ASSERT( initCoach( "TCP" ) );
          start();

          // an unknown value
          M_coach = std::make_unique< TestCoach >();
          rcsc::test::StderrCapture capture;
          CPPUNIT_ASSERT( ! initCoach( "sctp" ) );
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "Unsupported transport: sctp" ) );
      }

    // O4: a message longer than 8192 bytes through the parser of the agent
    void testLongMessage()
      {
          rcsc::ServerParam & param = rcsc::ServerParam::instance();
          const std::string old_text_log_dir = param.textLogDir();
          const std::string old_game_log_dir = param.gameLogDir();

          CPPUNIT_ASSERT( initCoach( "tcp" ) );
          start();

          // the value of game_log_dir is after the 8192nd byte
          const std::string text_log_dir = "/" + std::string( 9000, 't' );
          const std::string game_log_dir = "/rcsc/test/after/8192";
          const std::string msg = "(server_param (text_log_dir \"" + text_log_dir + "\")"
              + "(game_log_dir \"" + game_log_dir + "\"))";
          CPPUNIT_ASSERT( 8192 < msg.find( game_log_dir ) );
          CPPUNIT_ASSERT( M_server->send( rcsc::test::null_terminated( msg ) ) );

          bool parsed = false;
          {
              rcsc::test::StderrCapture capture; // the lines of the parser
              for ( int i = 0; i < 1000 && ! parsed; ++i )
              {
                  M_coach->receive();
                  parsed = ( param.gameLogDir() == game_log_dir );
                  if ( ! parsed )
                  {
                      std::this_thread::sleep_for( std::chrono::milliseconds( 1 ) );
                  }
              }
          }
          const std::string parsed_text_log_dir = param.textLogDir();

          // restore the parameters for the other tests
          const std::string restore = "(server_param (text_log_dir \"" + old_text_log_dir + "\")"
              + "(game_log_dir \"" + old_game_log_dir + "\"))";
          {
              rcsc::test::StderrCapture capture;
              param.parse( restore.c_str(), M_coach->config().version() );
          }

          CPPUNIT_ASSERT( parsed );
          CPPUNIT_ASSERT( text_log_dir == parsed_text_log_dir );
          CPPUNIT_ASSERT( old_game_log_dir == param.gameLogDir() );
          CPPUNIT_ASSERT( old_text_log_dir == param.textLogDir() );
      }
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachAgentTransportTest );

namespace {

/*!
  \brief a clang message that counts its destructions
*/
class CountedMessage
    : public rcsc::CLangInfoMessage {
private:
    int & M_destroyed;

public:
    explicit
    CountedMessage( int & destroyed )
        : M_destroyed( destroyed )
      { }

    ~CountedMessage() override
      {
          ++M_destroyed;
      }
};

/*!
  \brief a parser of the say messages that counts its destructions
*/
class CountedParser
    : public rcsc::SayMessageParser {
private:
    int & M_destroyed;

public:
    explicit
    CountedParser( int & destroyed )
        : M_destroyed( destroyed )
      { }

    ~CountedParser() override
      {
          ++M_destroyed;
      }

    char header() const override
      {
          return 'a';
      }

    int parse( const int,
               const double &,
               const char *,
               const rcsc::GameTime & ) override
      {
          return 0;
      }
};

}

/*-------------------------------------------------------------------*/
/*!
  \class CoachAgentOwnershipTest
  \brief the objects owned by the coach
*/
class CoachAgentOwnershipTest
    : public CPPUNIT_NS::TestFixture {

    CPPUNIT_TEST_SUITE( CoachAgentOwnershipTest );
    CPPUNIT_TEST( testCLang );
    CPPUNIT_TEST( testSayMessageParser );
    CPPUNIT_TEST( testDeprecated );
    CPPUNIT_TEST_SUITE_END();

private:
    std::unique_ptr< TestCoach > M_coach;

public:

    void setUp() override
      {
          M_coach = std::make_unique< TestCoach >();
      }

    void tearDown() override
      {
          M_coach.reset();
      }

    void testCLang()
      {
          int first = 0;
          int second = 0;
          int third = 0;

          // overwritten
          M_coach->doSendCLang( std::make_unique< CountedMessage >( first ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          M_coach->doSendCLang( std::make_unique< const CountedMessage >( second ) );
          CPPUNIT_ASSERT_EQUAL( 1, first );
          CPPUNIT_ASSERT_EQUAL( 0, second );

          // canceled by null
          M_coach->doSendCLang( std::unique_ptr< rcsc::CLangMessage >() );
          CPPUNIT_ASSERT_EQUAL( 1, second );

          // deleted with the agent
          M_coach->doSendCLang( std::make_unique< CountedMessage >( third ) );
          CPPUNIT_ASSERT_EQUAL( 0, third );
          M_coach.reset();
          CPPUNIT_ASSERT_EQUAL( 1, third );
      }

    void testSayMessageParser()
      {
          int first = 0;
          int second = 0;

          // the second one of the same header is not registered. null is an error.
          M_coach->addSayMessageParser( std::make_unique< CountedParser >( first ) );
          rcsc::test::StderrCapture capture;
          M_coach->addSayMessageParser( std::make_unique< CountedParser >( second ) );
          M_coach->addSayMessageParser( std::unique_ptr< rcsc::SayMessageParser >() );
          const std::string text = capture.stop();
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "already registered" ) );
          CPPUNIT_ASSERT_EQUAL_MESSAGE( text, 1, rcsc::test::count_lines_containing( text, "NULL SayMessageParser" ) );
          CPPUNIT_ASSERT_EQUAL( 0, first );
          CPPUNIT_ASSERT_EQUAL( 1, second );

          M_coach->removeSayMessageParser( 'a' );
          CPPUNIT_ASSERT_EQUAL( 1, first );
      }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

    void testDeprecated()
      {
          int message = 0;
          int parser = 0;

          M_coach->doSendCLang( new CountedMessage( message ) );
          CPPUNIT_ASSERT_EQUAL( 0, message );
          M_coach->doSendCLang( nullptr );
          CPPUNIT_ASSERT_EQUAL( 1, message );

          M_coach->addSayMessageParser( new CountedParser( parser ) );
          CPPUNIT_ASSERT_EQUAL( 0, parser );
          M_coach->removeSayMessageParser( 'a' );
          CPPUNIT_ASSERT_EQUAL( 1, parser );
      }

#pragma GCC diagnostic pop
};

CPPUNIT_TEST_SUITE_REGISTRATION( CoachAgentOwnershipTest );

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
