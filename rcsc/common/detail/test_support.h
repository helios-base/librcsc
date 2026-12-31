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

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <arpa/inet.h> // htonl(), ntohs()
#include <fcntl.h> // fcntl()
#include <netinet/in.h>
#include <poll.h> // poll()
#include <stdlib.h> // setenv(), unsetenv(), mkstemp()
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h> // clock_gettime()
#include <unistd.h> // alarm(), close(), dup2(), unlink()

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
  \struct BackendCase
  \brief an implementation of the connections, selected by the environment
  variable RCSC_NET_BACKEND (docs/plan/2026-12-30-00_net-asio.md 4.3, 4.4, S8, S20, D14, D16)
*/
struct BackendCase {
    const char * value; //!< the value of RCSC_NET_BACKEND
    const char * udp_name; //!< the name of the UDP implementation (ClientTransport::name())
    const char * tcp_name; //!< the name of the TCP implementation (ClientTransport::name())
};

//! the implementations of the connections, in the order of the runs
constexpr BackendCase BACKEND_CASES[] = {
    { "posix", "posix-udp", "posix-tcp" },
    { "asio", "asio-udp", "asio-tcp" },
};

/*!
  \brief the name of the UDP implementation that the current run expects.
  set by run_for_each_backend(). empty out of it.
*/
inline
std::string &
expected_udp_transport_name()
{
    static std::string s_name;
    return s_name;
}

/*!
  \brief the name of the TCP implementation that the current run expects.
  set by run_for_each_backend(). empty out of it.
*/
inline
std::string &
expected_tcp_transport_name()
{
    static std::string s_name;
    return s_name;
}

/*!
  \brief get the name of the implementation that ClientTransport::create() makes now
  \param transport "udp" or "tcp"
  \return the name, or an empty string if it is not made
*/
inline
std::string
created_transport_name( const std::string & transport )
{
    const std::shared_ptr< ClientTransport > ptr = ClientTransport::create( transport );
    return ( ptr ? std::string( ptr->name() ) : std::string() );
}

/*!
  \brief get the name of the implementation that ClientTransport::create( "udp" ) makes now
  \return the name, or an empty string if it is not made
*/
inline
std::string
created_udp_transport_name()
{
    return created_transport_name( "udp" );
}

/*!
  \brief get the name of the implementation that ClientTransport::create( "tcp" ) makes now
  \return the name, or an empty string if it is not made
*/
inline
std::string
created_tcp_transport_name()
{
    return created_transport_name( "tcp" );
}

/*!
  \brief run the tests for each implementation of the connections.
  RCSC_NET_BACKEND is set before each run, and unset at the end. The tests
  check that the expected implementation is made, by expected_udp_transport_name()
  (or expected_tcp_transport_name()) and created_udp_transport_name() (or
  created_tcp_transport_name()), so that a broken selection does not test the
  same implementation twice.
  \param run_tests the function that runs the tests, and returns true if they pass
  \return true if all the runs pass
*/
inline
bool
run_for_each_backend( const std::function< bool() > & run_tests )
{
    bool result = true;
    for ( const BackendCase & c : BACKEND_CASES )
    {
        ::setenv( "RCSC_NET_BACKEND", c.value, 1 );
        expected_udp_transport_name() = c.udp_name;
        expected_tcp_transport_name() = c.tcp_name;

        std::cout << "\n*** RCSC_NET_BACKEND=" << c.value << " ***" << std::endl;
        if ( ! run_tests() )
        {
            result = false;
        }
    }

    ::unsetenv( "RCSC_NET_BACKEND" );
    expected_udp_transport_name().clear();
    expected_tcp_transport_name().clear();
    return result;
}

/*!
  \class BackendVariable
  \brief keeps the value of RCSC_NET_BACKEND, and restores it by the destructor
*/
class BackendVariable {
private:
    bool M_set;
    std::string M_value;

    // nocopyable
    BackendVariable( const BackendVariable & ) = delete;
    BackendVariable & operator=( const BackendVariable & ) = delete;

public:
    BackendVariable()
        : M_set( false )
      {
          const char * value = std::getenv( "RCSC_NET_BACKEND" );
          if ( value )
          {
              M_set = true;
              M_value = value;
          }
      }

    ~BackendVariable()
      {
          if ( M_set )
          {
              ::setenv( "RCSC_NET_BACKEND", M_value.c_str(), 1 );
          }
          else
          {
              ::unsetenv( "RCSC_NET_BACKEND" );
          }
      }

    void set( const char * value )
      {
          ::setenv( "RCSC_NET_BACKEND", value, 1 );
      }

    void unset()
      {
          ::unsetenv( "RCSC_NET_BACKEND" );
      }
};

/*!
  \brief get the open descriptors of this process (B4, T20).
  The descriptors below 1024 are checked: the tests open only a few.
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
  \class StderrCapture
  \brief redirect the standard error (the descriptor 2) to a temporary file
  while this object is alive, so that a test can check the printed lines.
  (docs/plan/2026-12-30-00_net-asio.md 4.4: T8, T11, T17, T18)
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
  \brief get the milliseconds to the deadline for poll()
  \return the milliseconds (rounded up), or 0 after the deadline
*/
inline
int
msec_until( const std::chrono::steady_clock::time_point & deadline )
{
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if ( deadline <= now )
    {
        return 0;
    }
    return static_cast< int >( std::chrono::ceil< std::chrono::milliseconds >( deadline - now ).count() );
}

/*!
  \brief wait for an event of a descriptor by poll(), retrying on EINTR
  \param fd the descriptor
  \param events the events to wait for (POLLIN or POLLOUT)
  \param deadline the time to give up
  \return true if the descriptor is ready (or has an error or a hang up)
*/
inline
bool
poll_until( const int fd,
            const short events,
            const std::chrono::steady_clock::time_point & deadline )
{
    while ( true )
    {
        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = events;
        pfd.revents = 0;
        const int ret = ::poll( &pfd, 1, msec_until( deadline ) );
        if ( 0 < ret )
        {
            return true;
        }
        if ( ret < 0 && errno == EINTR )
        {
            continue;
        }
        if ( ret == 0
             && std::chrono::steady_clock::now() < deadline )
        {
            continue; // rounded down by the system
        }
        return false;
    }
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

#ifndef MSG_NOSIGNAL
#define RCSC_TEST_SEND_FLAGS 0
#else
#define RCSC_TEST_SEND_FLAGS MSG_NOSIGNAL
#endif

/*!
  \class FakeTCPServer
  \brief a fake server of TCP on 127.0.0.1 with a port chosen by the system,
  written with the POSIX sockets (neither with Boost.Asio nor with rcsc/net),
  so that the test and the implementations do not share the same mistakes.
  It accepts one connection. (docs/plan/2026-12-30-00_net-asio.md 4.4, S20 (4))

  It sends with MSG_NOSIGNAL, and does not change how the process handles
  SIGPIPE (T9 checks that the client does not raise SIGPIPE). The accepted
  socket is non-blocking: the bytes that cannot be written now are kept, and
  written by flush(), which the test calls in the event handlers of the client
  (the client runs in the same thread).
*/
class FakeTCPServer {
private:
    int M_listen_fd;
    int M_fd;
    int M_port;
    std::string M_input; //!< the received bytes not taken yet
    std::string M_output; //!< the bytes not written yet
    bool M_input_end; //!< the client closed the connection, or an error

    // nocopyable
    FakeTCPServer( const FakeTCPServer & ) = delete;
    FakeTCPServer & operator=( const FakeTCPServer & ) = delete;

public:

    /*!
      \brief open the listening socket
      \param backlog the argument of listen()
     */
    explicit
    FakeTCPServer( const int backlog = 8 )
        : M_listen_fd( -1 ),
          M_fd( -1 ),
          M_port( 0 ),
          M_input_end( false )
      {
          M_listen_fd = ::socket( AF_INET, SOCK_STREAM, 0 );
          if ( M_listen_fd == -1 )
          {
              return;
          }
          ::fcntl( M_listen_fd, F_SETFD, FD_CLOEXEC );

          struct sockaddr_in addr;
          std::memset( &addr, 0, sizeof( addr ) );
          addr.sin_family = AF_INET;
          addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
          addr.sin_port = 0;
          socklen_t len = sizeof( addr );
          if ( ::bind( M_listen_fd, reinterpret_cast< struct sockaddr * >( &addr ), sizeof( addr ) ) != 0
               || ::listen( M_listen_fd, backlog ) != 0
               || ::getsockname( M_listen_fd, reinterpret_cast< struct sockaddr * >( &addr ), &len ) != 0 )
          {
              closeListener();
              return;
          }
          M_port = ntohs( addr.sin_port );
      }

    ~FakeTCPServer()
      {
          closeConnection();
          closeListener();
      }

    //! \return true if the listening socket is open
    bool isListening() const
      {
          return M_listen_fd != -1;
      }

    //! \return the port number of the listening socket
    int port() const
      {
          return M_port;
      }

    //! \return the descriptor of the accepted connection, or -1
    int connectionFD() const
      {
          return M_fd;
      }

    //! \return true if the client closed the connection (or an error) was found
    bool inputEnded() const
      {
          return M_input_end;
      }

    /*!
      \brief accept a connection
      \param timeout_msec how long to wait for the connection
      \return true if a connection is accepted
    */
    bool accept( const int timeout_msec = 1000 )
      {
          if ( M_listen_fd == -1
               || M_fd != -1 )
          {
              return false;
          }

          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msec );
          if ( ! poll_until( M_listen_fd, POLLIN, deadline ) )
          {
              return false;
          }

          int fd = ::accept( M_listen_fd, nullptr, nullptr );
          while ( fd == -1 && errno == EINTR )
          {
              fd = ::accept( M_listen_fd, nullptr, nullptr );
          }
          if ( fd == -1 )
          {
              return false;
          }
          ::fcntl( fd, F_SETFD, FD_CLOEXEC );
          const int flags = ::fcntl( fd, F_GETFL, 0 );
          ::fcntl( fd, F_SETFL, flags | O_NONBLOCK );

          M_fd = fd;
          M_input.clear();
          M_output.clear();
          M_input_end = false;
          return true;
      }

    /*!
      \brief read the bytes that have arrived, without waiting
      \return the number of the bytes read
    */
    std::size_t readAvailable()
      {
          std::size_t total = 0;
          if ( M_fd == -1 )
          {
              return total;
          }

          char buf[65536];
          while ( ! M_input_end )
          {
              const ssize_t n = ::recv( M_fd, buf, sizeof( buf ), 0 );
              if ( 0 < n )
              {
                  M_input.append( buf, static_cast< std::size_t >( n ) );
                  total += static_cast< std::size_t >( n );
                  continue;
              }
              if ( n < 0 && errno == EINTR )
              {
                  continue;
              }
              if ( n < 0
                   && ( errno == EAGAIN || errno == EWOULDBLOCK ) )
              {
                  break;
              }
              // 0: the client closed the connection. or an error
              M_input_end = true;
          }
          return total;
      }

    /*!
      \brief receive the bytes until the given size has arrived
      \param bytes the received bytes (the first len bytes)
      \param len the number of the bytes
      \param timeout_msec how long to wait for the bytes
      \return true if the bytes are received
    */
    bool receiveBytes( std::string * bytes,
                       const std::size_t len,
                       const int timeout_msec = 1000 )
      {
          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msec );
          while ( M_input.size() < len )
          {
              if ( M_fd == -1
                   || M_input_end
                   || ! poll_until( M_fd, POLLIN, deadline ) )
              {
                  return false;
              }
              readAvailable();
          }
          bytes->assign( M_input, 0, len );
          M_input.erase( 0, len );
          return true;
      }

    /*!
      \brief receive a message terminated by a null character
      \param msg the message without the null character
      \param timeout_msec how long to wait for the message
      \return true if a message is received
    */
    bool receiveMessage( std::string * msg,
                         const int timeout_msec = 1000 )
      {
          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msec );
          while ( true )
          {
              const std::string::size_type pos = M_input.find( '\0' );
              if ( pos != std::string::npos )
              {
                  msg->assign( M_input, 0, pos );
                  M_input.erase( 0, pos + 1 );
                  return true;
              }
              if ( M_fd == -1
                   || M_input_end
                   || ! poll_until( M_fd, POLLIN, deadline ) )
              {
                  return false;
              }
              readAvailable();
          }
      }

    /*!
      \brief get the received bytes not taken yet, and clear them
    */
    std::string takeInput()
      {
          std::string bytes;
          bytes.swap( M_input );
          return bytes;
      }

    /*!
      \brief keep the bytes to send. They are written by flush().
    */
    void queue( const std::string & data )
      {
          M_output += data;
      }

    /*!
      \brief write the kept bytes as many as possible, without waiting
      \return the number of the bytes not written yet
    */
    std::size_t flush()
      {
          while ( M_fd != -1
                  && ! M_output.empty() )
          {
              const ssize_t n = ::send( M_fd, M_output.data(), M_output.size(), RCSC_TEST_SEND_FLAGS );
              if ( 0 < n )
              {
                  M_output.erase( 0, static_cast< std::size_t >( n ) );
                  continue;
              }
              if ( n < 0 && errno == EINTR )
              {
                  continue;
              }
              // EAGAIN: the rest is written later. or an error (e.g. the
              // client closed the connection): the rest is not written.
              break;
          }
          return M_output.size();
      }

    /*!
      \brief send the bytes, waiting until all of them are written
      \param data the bytes
      \param timeout_msec how long to wait
      \return true if all the bytes are written
    */
    bool send( const std::string & data,
               const int timeout_msec = 1000 )
      {
          queue( data );
          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msec );
          while ( flush() != 0 )
          {
              if ( M_fd == -1
                   || ! poll_until( M_fd, POLLOUT, deadline ) )
              {
                  return false;
              }
          }
          return true;
      }

    /*!
      \brief close the connection normally (FIN). The bytes that have arrived
      are read before, so that the system does not reset the connection.
    */
    void closeConnection()
      {
          if ( M_fd != -1 )
          {
              readAvailable();
              ::close( M_fd );
              M_fd = -1;
          }
          M_output.clear();
      }

    /*!
      \brief reset the connection (RST), by SO_LINGER with the zero time
    */
    void resetConnection()
      {
          if ( M_fd != -1 )
          {
              struct linger lg;
              lg.l_onoff = 1;
              lg.l_linger = 0;
              ::setsockopt( M_fd, SOL_SOCKET, SO_LINGER, &lg, sizeof( lg ) );
              ::close( M_fd );
              M_fd = -1;
          }
          M_output.clear();
      }

    /*!
      \brief close the listening socket
    */
    void closeListener()
      {
          if ( M_listen_fd != -1 )
          {
              ::close( M_listen_fd );
              M_listen_fd = -1;
          }
      }
};

#undef RCSC_TEST_SEND_FLAGS

}
}

#endif
