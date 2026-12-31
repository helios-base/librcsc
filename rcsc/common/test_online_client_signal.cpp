// -*-c++-*-

/*!
  \file test_online_client_signal.cpp
  \brief the test of rcsc::OnlineClient::run() interrupted by a signal (X1, X2)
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

// The agents of helios-base and helios install the signal handlers of SIGINT,
// SIGTERM and SIGHUP by sigaction() (without SA_RESTART). The handlers call
// finalize() of the agent (sending "(bye)") and std::exit() in the handler,
// while the main thread waits in OnlineClient::run(). The agent and the client
// are static objects, so std::exit() destroys them in the handler.
//
// This program runs each case in a child process made by fork(), because the
// child calls std::exit(). The parent acts as the fake server with a POSIX UDP
// or TCP socket. CppUnit is not used, so that the child does not inherit its
// static objects. (docs/plan/2026-12-31-00_tcp-posix.md 4.1, 4.3, 6.1)
//
// The child sends the init command by the last statement of handleStart(),
// and waits in run() with an interval longer than the time limit of the test.
// The parent receives the init command, waits without sending anything (a
// message arriving with the signal could make poll() return 1 instead of
// failing with EINTR), waits until the child sleeps in the wait (on Linux, by
// the state in /proc/<pid>/stat), and sends SIGINT. On TCP, "(bye)" sent while
// the child is still in send() of the init command would not be sent (S5).
//
//   X1: the handler sends "(bye)" and calls std::exit( 1 ), as the agents of
//       helios-base and helios. "(bye)" must arrive, and the child must exit
//       with the code 1 within the time limit.
//   X2: the handler only sets a flag and returns. The agent remembers the
//       first event handler called after the flag is set, and ends the loop.
//       The child reports it by the exit code. poll() fails with EINTR and
//       run() ends, so handleExit() is the first.
//   X3: X1 over TCP
//   X4: X2 over TCP
//
// The parent stops a child that remains (by SIGKILL) and waits for it on every
// path, by ChildProcess. Each child calls alarm() by itself, because a child
// does not inherit the alarm of the parent.

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "online_client.h"

#include "detail/test_support.h"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

//! the time limit of a child (milliseconds). The parent fails a child that runs longer.
const int CHILD_LIMIT_MSEC = 10000;

//! the alarm of the child (seconds). shorter than CHILD_LIMIT_MSEC.
const unsigned int CHILD_ALARM_SECONDS = 8;

//! the interval of run() in the child. longer than the time limit, so no timeout occurs.
const int CHILD_INTERVAL_MSEC = 60000;

//! the time between the init command and SIGINT, and between the resent SIGINTs (X2, X4)
const int SIGNAL_DELAY_MSEC = 300;

//! the exit codes of the child
enum ChildExit {
    EXIT_IN_SIGNAL_HANDLER = 1, //!< X1, X3: std::exit( 1 ) in the signal handler
    FIRST_EXIT = 10, //!< X2, X4: handleExit() is called first after the signal
    FIRST_MESSAGE = 11, //!< X2, X4: handleMessage() is called first after the signal
    FIRST_TIMEOUT = 12, //!< X2, X4: handleTimeout() is called first after the signal
    CHILD_SETUP_FAILED = 20, //!< the signal handler cannot be installed
    CHILD_NO_SIGNAL = 21, //!< run() ended without the signal (e.g. handleStart() failed)
    CHILD_UNEXPECTED_EVENT = 22, //!< handleMessage() or handleTimeout() is called before the signal
};

//! a case
struct Case {
    const char * name_;
    const char * transport_; //!< "udp" or "tcp"
    bool exit_in_handler_; //!< true: X1 and X3, false: X2 and X4
};

//! the cases
const Case CASES[] = {
    { "X1", "udp", true },
    { "X2", "udp", false },
    { "X3", "tcp", true },
    { "X4", "tcp", false },
};

//
// the child
//

//! the client of the child. a static object, as in helios-base and helios
std::shared_ptr< rcsc::OnlineClient > g_client;

//! the agent of the child. a static object, as in helios-base and helios
rcsc::test::ScriptedAgent g_agent;

//! set by the signal handler of X2 and X4
volatile std::sig_atomic_t g_signaled = 0;

//! the exit code that the child reports, decided by on_event()
int g_child_exit = CHILD_NO_SIGNAL;

//! true after the first event handler that decides g_child_exit
bool g_child_exit_decided = false;

/*!
  \brief the signal handler of X1 and X3: as the agents of helios-base and helios
*/
void
sig_exit_handler( int )
{
    if ( g_client )
    {
        g_client->sendMessage( "(bye)" );
    }
    std::exit( EXIT_IN_SIGNAL_HANDLER );
}

/*!
  \brief the signal handler of X2 and X4: set the flag and return
*/
void
sig_flag_handler( int )
{
    g_signaled = 1;
}

/*!
  \brief called in the event handlers of the agent
  \param code the exit code if the event is the first after the signal
  (FIRST_EXIT, FIRST_MESSAGE or FIRST_TIMEOUT)
*/
void
on_event( const int code )
{
    if ( g_child_exit_decided )
    {
        return;
    }
    g_child_exit_decided = true;

    if ( g_signaled )
    {
        g_child_exit = code;
    }
    else if ( code == FIRST_EXIT )
    {
        g_child_exit = CHILD_NO_SIGNAL;
    }
    else
    {
        g_child_exit = CHILD_UNEXPECTED_EVENT;
    }
    g_client->setServerAlive( false );
}

/*!
  \brief run the agent in the child process
  \return the exit code of the child
*/
int
run_child( const Case & c,
           const int port )
{
    ::alarm( CHILD_ALARM_SECONDS );

    // as helios-base and helios: sigaction() without SA_RESTART.
    // (they do not initialize sa_mask; it is emptied here)
    struct sigaction sa;
    std::memset( &sa, 0, sizeof( sa ) );
    sa.sa_handler = ( c.exit_in_handler_ ? sig_exit_handler : sig_flag_handler );
    sigemptyset( &sa.sa_mask );
    sa.sa_flags = 0;
    if ( ::sigaction( SIGINT, &sa, nullptr ) != 0 )
    {
        return CHILD_SETUP_FAILED;
    }

    g_client = std::make_shared< rcsc::OnlineClient >( c.transport_ );

    g_agent.setStartHandler( [port]() -> bool
                             {
                                 if ( ! g_client->connectTo( "127.0.0.1", port ) )
                                 {
                                     return false;
                                 }
                                 g_client->setIntervalMSec( CHILD_INTERVAL_MSEC );
                                 // the last statement: the parent sends the signal after it
                                 return 0 < g_client->sendMessage( "(init test)" );
                             } );
    g_agent.setMessageHandler( []() -> void
                               {
                                   on_event( FIRST_MESSAGE );
                               } );
    g_agent.setTimeoutHandler( []( const int, const int ) -> void
                               {
                                   on_event( FIRST_TIMEOUT );
                               } );
    g_agent.setExitHandler( []() -> void
                            {
                                on_event( FIRST_EXIT );
                            } );

    g_agent.setClient( g_client );
    g_client->run( &g_agent );

    // X1 and X3 do not reach here if the signal handler is called
    return g_child_exit;
}

//
// the parent
//

/*!
  \class ServerSocket
  \brief the UDP socket of the fake server on 127.0.0.1, by the POSIX API
*/
class ServerSocket {
private:
    int M_fd;
    int M_port;

    // nocopyable
    ServerSocket( const ServerSocket & ) = delete;
    ServerSocket & operator=( const ServerSocket & ) = delete;

public:
    ServerSocket()
        : M_fd( -1 ),
          M_port( 0 )
      {
          M_fd = ::socket( AF_INET, SOCK_DGRAM, 0 );
          if ( M_fd == -1 )
          {
              return;
          }

          struct sockaddr_in addr;
          std::memset( &addr, 0, sizeof( addr ) );
          addr.sin_family = AF_INET;
          addr.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
          addr.sin_port = 0;
          socklen_t len = sizeof( addr );
          if ( ::bind( M_fd, reinterpret_cast< struct sockaddr * >( &addr ), sizeof( addr ) ) != 0
               || ::getsockname( M_fd, reinterpret_cast< struct sockaddr * >( &addr ), &len ) != 0 )
          {
              close();
              return;
          }
          M_port = ntohs( addr.sin_port );
      }

    ~ServerSocket()
      {
          close();
      }

    void close()
      {
          if ( M_fd != -1 )
          {
              ::close( M_fd );
              M_fd = -1;
          }
      }

    bool isOpen() const
      {
          return M_fd != -1;
      }

    int port() const
      {
          return M_port;
      }

    /*!
      \brief receive a datagram until the deadline
      \param msg the received message without the null character
      \param deadline the time to give up
      \return true if a datagram is received
    */
    bool receive( std::string * msg,
                  const std::chrono::steady_clock::time_point & deadline )
      {
          while ( true )
          {
              const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
              if ( deadline <= now )
              {
                  return false;
              }
              const long long rest_usec
                  = std::chrono::duration_cast< std::chrono::microseconds >( deadline - now ).count();

              fd_set fds;
              FD_ZERO( &fds );
              FD_SET( M_fd, &fds );
              struct timeval tv;
              tv.tv_sec = static_cast< time_t >( rest_usec / 1000000 );
              tv.tv_usec = static_cast< suseconds_t >( rest_usec % 1000000 );
              const int ret = ::select( M_fd + 1, &fds, nullptr, nullptr, &tv );
              if ( ret < 0 )
              {
                  if ( errno == EINTR )
                  {
                      continue;
                  }
                  std::perror( "select" );
                  return false;
              }
              if ( ret == 0 )
              {
                  continue; // check the deadline
              }

              char buf[8192];
              ssize_t n = ::recv( M_fd, buf, sizeof( buf ), 0 );
              if ( n <= 0 )
              {
                  continue; // an empty datagram, or an error
              }
              if ( buf[n - 1] == '\0' )
              {
                  --n;
              }
              msg->assign( buf, n );
              return true;
          }
      }
};

/*!
  \class ChildProcess
  \brief the child process. The destructor stops it (by SIGKILL) and waits for
  it, if it remains, so that no child remains on any path of the parent.
*/
class ChildProcess {
private:
    pid_t M_pid;
    bool M_reaped; //!< true if the child is no longer waited for
    bool M_status_known; //!< true if M_status is given by waitpid()
    int M_status;

    // nocopyable
    ChildProcess( const ChildProcess & ) = delete;
    ChildProcess & operator=( const ChildProcess & ) = delete;

public:
    explicit
    ChildProcess( const pid_t pid )
        : M_pid( pid ),
          M_reaped( false ),
          M_status_known( false ),
          M_status( 0 )
      { }

    ~ChildProcess()
      {
          stop();
      }

    /*!
      \brief stop the child by SIGKILL, and wait for it, if it remains
    */
    void stop()
      {
          if ( M_reaped )
          {
              return;
          }
          ::kill( M_pid, SIGKILL );
          pid_t ret = ::waitpid( M_pid, &M_status, 0 );
          while ( ret == -1
                  && errno == EINTR )
          {
              ret = ::waitpid( M_pid, &M_status, 0 );
          }
          M_reaped = true;
          M_status_known = ( ret == M_pid );
      }

    /*!
      \brief send a signal to the child, if it remains
    */
    void signal( const int sig )
      {
          if ( ! M_reaped )
          {
              ::kill( M_pid, sig );
          }
      }

    /*!
      \brief wait until the child sleeps (in the wait of run()), up to the
      deadline. On Linux, the state in /proc/<pid>/stat is read. Elsewhere,
      it returns at once.
      \param deadline the time to give up
      \return false if the child has not slept until the deadline (Linux)
    */
    bool waitUntilSleeping( const std::chrono::steady_clock::time_point & deadline ) const
      {
#ifdef __linux__
          const std::string path = "/proc/" + std::to_string( M_pid ) + "/stat";
          while ( true )
          {
              // "pid (comm) state ...": comm can contain spaces and parentheses
              std::ifstream in( path.c_str() );
              std::string line;
              if ( in
                   && std::getline( in, line ) )
              {
                  const std::string::size_type pos = line.rfind( ')' );
                  if ( pos != std::string::npos
                       && pos + 2 < line.size()
                       && line[pos + 2] == 'S' )
                  {
                      return true;
                  }
              }

              if ( deadline <= std::chrono::steady_clock::now() )
              {
                  return false;
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
          }
#else
          (void)deadline;
          return true;
#endif
      }

    /*!
      \brief check if the child has exited, without waiting
      \return true if the child has exited
    */
    bool poll()
      {
          if ( M_reaped )
          {
              return true;
          }
          const pid_t ret = ::waitpid( M_pid, &M_status, WNOHANG );
          if ( ret == M_pid )
          {
              M_reaped = true;
              M_status_known = true;
          }
          else if ( ret == -1
                    && errno != EINTR )
          {
              // e.g. ECHILD: the child cannot be waited for. The status is unknown.
              M_reaped = true;
          }
          return M_reaped;
      }

    /*!
      \brief wait for the child until the deadline
      \param deadline the time to give up
      \param resend_signal if not 0, the signal sent again every SIGNAL_DELAY_MSEC
      \return true if the child has exited
    */
    bool wait( const std::chrono::steady_clock::time_point & deadline,
               const int resend_signal )
      {
          std::chrono::steady_clock::time_point next_signal
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( SIGNAL_DELAY_MSEC );
          while ( ! poll() )
          {
              const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
              if ( deadline <= now )
              {
                  return false;
              }
              if ( resend_signal != 0
                   && next_signal <= now )
              {
                  signal( resend_signal );
                  next_signal = now + std::chrono::milliseconds( SIGNAL_DELAY_MSEC );
              }
              std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
          }
          return true;
      }

    /*!
      \brief get the exit code of the child
      \return the exit code, or -1 if the child did not exit normally (e.g. killed by a signal)
      or the status is unknown
    */
    int exitCode() const
      {
          if ( M_reaped
               && M_status_known
               && WIFEXITED( M_status ) )
          {
              return WEXITSTATUS( M_status );
          }
          return -1;
      }

    /*!
      \brief describe how the child has ended
    */
    std::string describe() const
      {
          if ( ! M_reaped )
          {
              return "still running";
          }
          if ( ! M_status_known )
          {
              return "ended with an unknown status (waitpid() failed)";
          }
          if ( WIFEXITED( M_status ) )
          {
              return "exited with " + std::to_string( WEXITSTATUS( M_status ) );
          }
          if ( WIFSIGNALED( M_status ) )
          {
              return "killed by the signal " + std::to_string( WTERMSIG( M_status ) );
          }
          return "unknown status " + std::to_string( M_status );
      }
};

/*!
  \brief run a case
  \return true if the case passes
*/
bool
run_case( const Case & c )
{
    const std::string name = std::string( c.name_ ) + " (" + c.transport_ + ")";
    const bool tcp = ( std::strcmp( c.transport_, "tcp" ) == 0 );

    // the socket of the other transport is not used
    ServerSocket udp_server;
    rcsc::test::FakeTCPServer tcp_server;
    if ( ! udp_server.isOpen()
         || ! tcp_server.isListening() )
    {
        std::cout << name << ": FAILED (cannot open the socket of the fake server)" << std::endl;
        return false;
    }

    // the child must not output what the parent has buffered
    std::cout.flush();
    std::cerr.flush();
    std::fflush( nullptr );

    const pid_t pid = ::fork();
    if ( pid < 0 )
    {
        std::perror( "fork" );
        std::cout << name << ": FAILED (fork)" << std::endl;
        return false;
    }

    if ( pid == 0 )
    {
        // the child
        udp_server.close();
        tcp_server.closeListener();
        std::exit( run_child( c, ( tcp ? tcp_server.port() : udp_server.port() ) ) );
    }

    // the parent
    ChildProcess child( pid );
    const std::chrono::steady_clock::time_point deadline
        = std::chrono::steady_clock::now() + std::chrono::milliseconds( CHILD_LIMIT_MSEC );

    // receive a message from the child until the deadline
    const std::function< bool( std::string * ) > receive
        = [tcp, deadline, &udp_server, &tcp_server]( std::string * msg ) -> bool
          {
              if ( ! tcp )
              {
                  return udp_server.receive( msg, deadline );
              }
              return ( tcp_server.connectionFD() != -1
                       || tcp_server.accept( rcsc::test::msec_until( deadline ) ) )
                  && tcp_server.receiveMessage( msg, rcsc::test::msec_until( deadline ) );
          };

    std::string msg;
    if ( ! receive( &msg )
         || msg != "(init test)" )
    {
        child.stop();
        std::cout << name << ": FAILED (no init command. the child " << child.describe() << ")" << std::endl;
        return false;
    }

    // no reply. send the signal while the child waits.
    std::this_thread::sleep_for( std::chrono::milliseconds( SIGNAL_DELAY_MSEC ) );
    if ( ! child.waitUntilSleeping( deadline ) )
    {
        child.stop();
        std::cout << name << ": FAILED (the child does not sleep in the wait)" << std::endl;
        return false;
    }
    child.signal( SIGINT );

    if ( c.exit_in_handler_ )
    {
        if ( ! receive( &msg )
             || msg != "(bye)" )
        {
            child.stop();
            std::cout << name << ": FAILED (no \"(bye)\". the child " << child.describe() << ")" << std::endl;
            return false;
        }

        if ( ! child.wait( deadline, 0 ) )
        {
            child.stop();
            std::cout << name << ": FAILED (the child did not exit within the limit)" << std::endl;
            return false;
        }

        if ( child.exitCode() != EXIT_IN_SIGNAL_HANDLER )
        {
            std::cout << name << ": FAILED (the child " << child.describe()
                      << ", expected " << EXIT_IN_SIGNAL_HANDLER << ")" << std::endl;
            return false;
        }
    }
    else
    {
        // The signal is sent again, in case the first one arrived before the
        // child entered poll() under a heavy load.
        if ( ! child.wait( deadline, SIGINT ) )
        {
            child.stop();
            std::cout << name << ": FAILED (the child did not exit within the limit)" << std::endl;
            return false;
        }

        const int expected = FIRST_EXIT;
        if ( child.exitCode() != expected )
        {
            std::cout << name << ": FAILED (the child " << child.describe()
                      << ", expected " << expected << ")" << std::endl;
            return false;
        }
    }

    std::cout << name << ": OK (the child " << child.describe() << ")" << std::endl;
    return true;
}

}

/*-------------------------------------------------------------------*/

int
main()
{
    rcsc::test::start_watchdog();

    // The children are waited for by waitpid(). If the program that runs this
    // test ignores SIGCHLD, the children are not kept to be waited for.
    struct sigaction sa;
    std::memset( &sa, 0, sizeof( sa ) );
    sa.sa_handler = SIG_DFL;
    sigemptyset( &sa.sa_mask );
    sa.sa_flags = 0;
    if ( ::sigaction( SIGCHLD, &sa, nullptr ) != 0 )
    {
        std::perror( "sigaction" );
        std::cout << "FAILED (cannot set SIGCHLD to the default)" << std::endl;
        return 1;
    }

    bool result = true;
    for ( const Case & c : CASES )
    {
        if ( ! run_case( c ) )
        {
            result = false;
        }
    }

    std::cout << ( result ? "OK" : "FAILED" ) << std::endl;
    return result ? 0 : 1;
}
