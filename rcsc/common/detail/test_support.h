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
// (docs/plan/2026-12-31-00_tcp-posix.md 4.1)

#include <rcsc/common/abstract_client.h>
#include <rcsc/common/soccer_agent.h>

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdio> // fflush()
#include <cstdlib> // mkstemp()
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h> // fcntl()
#include <sys/socket.h> // MSG_NOSIGNAL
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
  \brief the flag of send() of the tests: a write to a closed connection does
  not raise SIGPIPE
*/
#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#else
constexpr int SEND_FLAGS = 0;
#endif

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
  \brief get the open descriptors of this process.
  The descriptors below 1024 are checked: the tests open only a few.
  \return the numbers of the open descriptors
*/
inline
std::set< int >
open_descriptors()
{
    std::set< int > fds;
    for ( int fd = 0; fd < 1024; ++fd )
    {
        if ( ::fcntl( fd, F_GETFD ) != -1 )
        {
            fds.insert( fd );
        }
    }
    return fds;
}

/*!
  \brief count the lines that contain a string
  \param text the lines
  \param str the string to find
  \return the number of the lines
*/
inline
int
count_lines_containing( const std::string & text,
                        const std::string & str )
{
    int count = 0;
    std::istringstream is( text );
    std::string line;
    while ( std::getline( is, line ) )
    {
        if ( line.find( str ) != std::string::npos )
        {
            ++count;
        }
    }
    return count;
}

/*!
  \brief the bytes of a message terminated by a null character
*/
inline
std::string
null_terminated( const std::string & msg )
{
    std::string data = msg;
    data.push_back( '\0' );
    return data;
}

/*!
  \class StderrCapture
  \brief redirect the standard error (the descriptor 2) to a temporary file
  while this object is alive, so that a test can check the printed lines.
*/
class StderrCapture {
private:
    int M_saved_fd; //!< the original standard error
    int M_file_fd; //!< the temporary file
    std::string M_text; //!< the captured text after stop()

    // nocopyable
    StderrCapture( const StderrCapture & ) = delete;
    StderrCapture & operator=( const StderrCapture & ) = delete;

public:
    StderrCapture()
        : M_saved_fd( -1 ),
          M_file_fd( -1 )
      {
          // the temporary directory of the system, as the other tests
          const std::string templ = ( std::filesystem::temp_directory_path()
                                      / "rcsc_test_stderr_XXXXXX" ).string();
          std::vector< char > buf( templ.begin(), templ.end() );
          buf.push_back( '\0' );
          M_file_fd = ::mkstemp( buf.data() );
          if ( M_file_fd == -1 )
          {
              return;
          }
          // the file is removed now: it is kept while the descriptor is open,
          // and no file remains on any path
          ::unlink( buf.data() );
          ::fcntl( M_file_fd, F_SETFD, FD_CLOEXEC );

          std::cerr.flush();
          std::fflush( stderr );
          M_saved_fd = ::fcntl( 2, F_DUPFD_CLOEXEC, 3 );
          if ( M_saved_fd == -1 )
          {
              ::close( M_file_fd );
              M_file_fd = -1;
              return;
          }
          ::dup2( M_file_fd, 2 );
      }

    ~StderrCapture()
      {
          stop();
      }

    /*!
      \brief restore the standard error, and get the captured text
      \return the text printed to the standard error while capturing
    */
    const std::string & stop()
      {
          if ( M_saved_fd == -1 )
          {
              return M_text;
          }

          std::cerr.flush();
          std::fflush( stderr );
          ::dup2( M_saved_fd, 2 );
          ::close( M_saved_fd );
          M_saved_fd = -1;

          ::lseek( M_file_fd, 0, SEEK_SET );
          char buf[4096];
          while ( true )
          {
              const ssize_t n = ::read( M_file_fd, buf, sizeof( buf ) );
              if ( n < 0 && errno == EINTR )
              {
                  continue;
              }
              if ( n <= 0 )
              {
                  break;
              }
              M_text.append( buf, static_cast< std::size_t >( n ) );
          }
          ::close( M_file_fd );
          M_file_fd = -1;

          return M_text;
      }
};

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

}
}

#endif
