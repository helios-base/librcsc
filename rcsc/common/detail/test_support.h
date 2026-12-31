// -*-c++-*-

/*!
  \file test_support.h
  \brief the helpers for the unit tests of the network of rcsc/common (not installed)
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

#ifndef RCSC_COMMON_DETAIL_TEST_SUPPORT_H
#define RCSC_COMMON_DETAIL_TEST_SUPPORT_H

// This header file is used only by the unit tests, and is not installed.
// (docs/plan/2026-12-30-00_net-asio.md 4.1, S20)

#include <rcsc/common/abstract_client.h>
#include <rcsc/common/soccer_agent.h>
#include <rcsc/common/detail/client_transport.h>

#include <chrono>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <stdlib.h> // setenv(), unsetenv()
#include <time.h> // clock_gettime()
#include <unistd.h> // alarm()

namespace rcsc {
namespace test {

/*!
  \brief the seconds after which the watchdog stops the test program.
  The tests have no time limit of their own (e.g. "make check"), so a test that
  hangs is stopped by SIGALRM, whose default action terminates the program.
*/
constexpr unsigned int WATCHDOG_SECONDS = 120;

/*!
  \brief the upper limit of waiting for an event in the tests (milliseconds).
  It is shorter than the watchdog. A test that expects a message before a
  timeout uses it as the interval of OnlineClient::run(), so that a message
  that does not arrive makes a timeout, which the test detects.
*/
constexpr int WAIT_LIMIT_MSEC = 5000;

/*!
  \brief start the watchdog. call it at the beginning of the test program.
  A child process made by fork() does not inherit it.
*/
inline
void
start_watchdog()
{
    ::alarm( WATCHDOG_SECONDS );
}

/*!
  \brief get the CPU time used by this process.
  \return the CPU time in seconds
*/
inline
double
process_cpu_seconds()
{
    struct timespec ts;
    if ( ::clock_gettime( CLOCK_PROCESS_CPUTIME_ID, &ts ) != 0 )
    {
        return 0.0;
    }
    return static_cast< double >( ts.tv_sec ) + static_cast< double >( ts.tv_nsec ) * 1.0e-9;
}

/*!
  \class ScriptedAgent
  \brief an agent that records the calls of its event handlers, and calls the
  functions given by the test in them.

  The client calls the handlers in AbstractClient::run(). The records are kept
  in the area reserved by the constructor, so that recording does not allocate
  memory (a signal may interrupt the handlers in the test of the signals). When
  the area is full, the agent stops the loop of run().

  A handler without a function given by the test also stops the loop: an
  event that a test does not expect ends the test, instead of a long wait.
  handleStart() returns false, and handleMessage() and handleTimeout() call
  setServerAlive( false ). handleExit() only records the event (the loop has
  already ended).
*/
class ScriptedAgent
    : public SoccerAgent {
public:

    //! the kind of the event handler
    enum EventType {
        START,
        MESSAGE,
        TIMEOUT,
        EXIT,
    };

    //! a call of an event handler
    struct Event {
        EventType type_; //!< the kind of the handler
        int timeout_count_; //!< the argument of handleTimeout()
        int waited_msec_; //!< the argument of handleTimeout()
        std::chrono::steady_clock::time_point time_; //!< when the handler is called
    };

    //! the default size of the area of the records
    static constexpr std::size_t DEFAULT_MAX_EVENTS = 256;

private:

    std::function< bool() > M_start;
    std::function< void() > M_message;
    std::function< void( const int, const int ) > M_timeout;
    std::function< void() > M_exit;

    std::vector< Event > M_events;
    bool M_overflow;

public:

    /*!
      \brief reserve the area of the records
      \param max_events the number of the records that can be kept
     */
    explicit
    ScriptedAgent( const std::size_t max_events = DEFAULT_MAX_EVENTS )
        : SoccerAgent(),
          M_overflow( false )
      {
          M_events.reserve( max_events );
      }

    /*!
      \brief set the function called in handleStart(). Its result is returned.
      Without it, handleStart() returns false.
     */
    void setStartHandler( std::function< bool() > func )
      {
          M_start = std::move( func );
      }

    /*!
      \brief set the function called in handleMessage()
     */
    void setMessageHandler( std::function< void() > func )
      {
          M_message = std::move( func );
      }

    /*!
      \brief set the function called in handleTimeout() with its arguments
     */
    void setTimeoutHandler( std::function< void( const int, const int ) > func )
      {
          M_timeout = std::move( func );
      }

    /*!
      \brief set the function called in handleExit()
     */
    void setExitHandler( std::function< void() > func )
      {
          M_exit = std::move( func );
      }

    /*!
      \brief get the records of the calls of the event handlers
     */
    const std::vector< Event > & events() const
      {
          return M_events;
      }

    /*!
      \brief check if a record was not kept because the area was full
     */
    bool overflow() const
      {
          return M_overflow;
      }

    /*!
      \brief get the records as a string, e.g. "S T(1,20) M E".
      S: handleStart(), M: handleMessage(), T(timeout_count,waited_msec):
      handleTimeout(), E: handleExit()
     */
    std::string eventString() const
      {
          std::string str;
          for ( const Event & e : M_events )
          {
              if ( ! str.empty() )
              {
                  str += ' ';
              }

              switch ( e.type_ ) {
              case START:
                  str += 'S';
                  break;
              case MESSAGE:
                  str += 'M';
                  break;
              case TIMEOUT:
                  str += "T(" + std::to_string( e.timeout_count_ )
                      + ',' + std::to_string( e.waited_msec_ ) + ')';
                  break;
              case EXIT:
                  str += 'E';
                  break;
              }
          }
          if ( M_overflow )
          {
              str += " (overflow)";
          }
          return str;
      }

    /*!
      \brief get the time between two records
      \param from the index of the earlier record
      \param to the index of the later record
      \return the time in milliseconds, or -1 if the index is out of the records
     */
    double elapsedMSec( const std::size_t from,
                        const std::size_t to ) const
      {
          if ( M_events.size() <= from
               || M_events.size() <= to )
          {
              return -1.0;
          }
          const std::chrono::duration< double, std::milli > d = M_events[to].time_ - M_events[from].time_;
          return d.count();
      }

    /*!
      \brief not used by the tests. The tests give the client by setClient().
     */
    std::shared_ptr< AbstractClient > createConsoleClient() override
      {
          return std::shared_ptr< AbstractClient >();
      }

protected:

    bool initImpl( CmdLineParser & ) override
      {
          return true;
      }

    bool handleStart() override
      {
          record( START, 0, 0 );
          if ( ! M_start )
          {
              return false;
          }
          return M_start();
      }

    void handleMessage() override
      {
          record( MESSAGE, 0, 0 );
          if ( ! M_message )
          {
              stop();
              return;
          }
          M_message();
      }

    void handleTimeout( const int timeout_count,
                        const int waited_msec ) override
      {
          record( TIMEOUT, timeout_count, waited_msec );
          if ( ! M_timeout )
          {
              stop();
              return;
          }
          M_timeout( timeout_count, waited_msec );
      }

    void handleExit() override
      {
          record( EXIT, 0, 0 );
          if ( M_exit )
          {
              M_exit();
          }
      }

private:

    void record( const EventType type,
                 const int timeout_count,
                 const int waited_msec )
      {
          if ( M_events.capacity() <= M_events.size() )
          {
              M_overflow = true;
              stop();
              return;
          }

          Event e;
          e.type_ = type;
          e.timeout_count_ = timeout_count;
          e.waited_msec_ = waited_msec;
          e.time_ = std::chrono::steady_clock::now();
          M_events.push_back( e );
      }

    void stop()
      {
          if ( M_client )
          {
              M_client->setServerAlive( false );
          }
      }
};

/*!
  \struct UDPBackendCase
  \brief an implementation of the UDP connection, selected by the environment
  variable RCSC_NET_BACKEND (docs/plan/2026-12-30-00_net-asio.md 4.3, S8, S20)
*/
struct UDPBackendCase {
    const char * value; //!< the value of RCSC_NET_BACKEND
    const char * transport_name; //!< the name of the implementation (ClientTransport::name())
};

//! the implementations of the UDP connection, in the order of the runs
constexpr UDPBackendCase UDP_BACKEND_CASES[] = {
    { "legacy", "legacy-udp" },
    { "asio", "asio-udp" },
};

/*!
  \brief the name of the implementation that the current run expects.
  set by run_for_each_udp_backend(). empty out of it.
*/
inline
std::string &
expected_udp_transport_name()
{
    static std::string s_name;
    return s_name;
}

/*!
  \brief get the name of the implementation that ClientTransport::create( "udp" ) makes now
  \return the name, or an empty string if it is not made
*/
inline
std::string
created_udp_transport_name()
{
    const std::shared_ptr< ClientTransport > transport = ClientTransport::create( "udp" );
    return ( transport ? std::string( transport->name() ) : std::string() );
}

/*!
  \brief run the tests for each implementation of the UDP connection.
  RCSC_NET_BACKEND is set before each run, and unset at the end. The tests
  check that the expected implementation is made, by expected_udp_transport_name()
  and created_udp_transport_name(), so that a broken selection does not test
  the same implementation twice.
  \param run_tests the function that runs the tests, and returns true if they pass
  \return true if all the runs pass
*/
inline
bool
run_for_each_udp_backend( const std::function< bool() > & run_tests )
{
    bool result = true;
    for ( const UDPBackendCase & c : UDP_BACKEND_CASES )
    {
        ::setenv( "RCSC_NET_BACKEND", c.value, 1 );
        expected_udp_transport_name() = c.transport_name;

        std::cout << "\n*** RCSC_NET_BACKEND=" << c.value << " ***" << std::endl;
        if ( ! run_tests() )
        {
            result = false;
        }
    }

    ::unsetenv( "RCSC_NET_BACKEND" );
    expected_udp_transport_name().clear();
    return result;
}

}
}

#endif
