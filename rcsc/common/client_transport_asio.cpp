// -*-c++-*-

/*!
  \file client_transport_asio.cpp
  \brief the connection between a client and rcssserver by Boost.Asio Source File.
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

// This is the only file of the library that uses Boost.Asio. The other files
// use the implementations through ClientTransport, so that Boost.Asio can be
// replaced (e.g. by the standard networking) by rewriting this file.
// (docs/plan/2026-12-30-00_net-asio.md 4.3, S3)
//
// The deprecated names of Boost.Asio (some were removed in Boost 1.87) are not
// used. (S21)
#ifndef BOOST_ASIO_NO_DEPRECATED
#define BOOST_ASIO_NO_DEPRECATED
#endif
//
// librcsc.so does not export the symbols of Boost.Asio, so that they are not
// mixed with another Boost.Asio in the same process. This file is compiled
// with -fvisibility=hidden (rcsc/common/CMakeLists.txt and Makefile.am), and
// this macro stops the headers of Boost.Asio from setting the default
// visibility by themselves. The symbols that the headers of Boost mark as
// visible (e.g. those of Boost.System used by Boost.Asio) are still exported.
// (D12, S22)
#ifndef BOOST_ASIO_DISABLE_VISIBILITY
#define BOOST_ASIO_DISABLE_VISIBILITY
#endif

#include "detail/client_transport.h"
#include "detail/tcp_message_stream.h"

#include <boost/asio/buffer.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/system/error_code.hpp>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <fcntl.h> // fcntl()
#include <unistd.h> // close()

namespace rcsc {

namespace {

//! the size of the buffer to receive a datagram (the same as the POSIX implementation)
constexpr std::size_t RECEIVE_BUFFER_SIZE = 8192;

/*!
  \brief the concurrency hint of io_context: each io_context is run by one
  thread. (docs/plan/2026-12-30-00_net-asio.md 4.3.2)
*/
const int IO_CONCURRENCY_HINT = BOOST_ASIO_CONCURRENCY_HINT_1;

/*!
  \brief set close-on-exec to the descriptor. Boost.Asio does not set it, and
  the POSIX implementations set it.
  \return true if it is set
*/
bool
set_close_on_exec( const int fd )
{
    const int flags = ::fcntl( fd, F_GETFD );
    return ( flags != -1
             && ::fcntl( fd, F_SETFD, flags | FD_CLOEXEC ) != -1 );
}

/*!
  \class BusyMark
  \brief sets the mark while this object is alive, and restores the old value.

  The mark is set while the functions that take the locks of Boost.Asio run:
  the open, the wait and the close of the socket. If a signal handler
  interrupts them and ends the program (e.g. std::exit() in the handler
  destroys the static client), the destructor of the transport (or of the
  socket of TCP) finds the mark. (S11)
*/
class BusyMark {
private:
    volatile std::sig_atomic_t & M_mark;
    const std::sig_atomic_t M_old;

    // nocopyable
    BusyMark( const BusyMark & ) = delete;
    BusyMark & operator=( const BusyMark & ) = delete;

public:
    explicit
    BusyMark( volatile std::sig_atomic_t & mark )
        : M_mark( mark ),
          M_old( mark )
      {
          M_mark = 1;
      }

    ~BusyMark()
      {
          M_mark = M_old;
      }
};

/*!
  \struct WaitState
  \brief the state of an asynchronous operation (a wait or a connect), shared
  with its handler.

  The handler refers only to this object, not to the transport, so that the
  handler is safe even after the transport is destroyed. (S9)
*/
struct WaitState {
    //! true while the operation is registered and not completed
    bool pending_;

    //! the result of the completed operation
    boost::system::error_code error_;

    WaitState()
        : pending_( false ),
          error_()
      { }
};

/*!
  \brief wait until the socket can be read, or the deadline.
  The wait of the implementations by Boost.Asio, for UDP and TCP.
  (docs/plan/2026-12-30-00_net-asio.md 4.3.1, S9, S10)

  The timeout is decided only by the deadline, and the arrival only by the
  flag that the handler clears. The return value of run_one_for() is not used:
  it may return without calling the handler. A timeout is reported only after
  poll() has looked at the socket once after the deadline. The wait that
  remains after a timeout is used by the next call.
  \param io the io_context of the socket
  \param socket the socket
  \param state the state of the wait, shared with the handler
  \param deadline the time limit
  \param stop_reported true after the stop of io_context during a wait is reported
  \param name the name used in the printed lines
  \return 1: readable, 0: timeout, -1: the wait completed with an error
*/
template < typename SocketType >
int
wait_readable( boost::asio::io_context & io,
               SocketType & socket,
               const std::shared_ptr< WaitState > & state,
               const std::chrono::steady_clock::time_point & deadline,
               bool & stop_reported,
               const char * name )
{
    if ( ! state->pending_ )
    {
        if ( io.stopped() )
        {
            // normal: io_context stops when the previous wait completes,
            // because it has no more work
            io.restart();
        }

        state->pending_ = true;
        state->error_ = boost::system::error_code();
        const std::shared_ptr< WaitState > handler_state = state;
        socket.async_wait( SocketType::wait_read,
                           [handler_state]( const boost::system::error_code & ec )
                           {
                               handler_state->error_ = ec;
                               handler_state->pending_ = false;
                           } );
    }

    while ( state->pending_ )
    {
        if ( io.stopped() )
        {
            // not expected: io_context has the registered wait as its work
            if ( ! stop_reported )
            {
                stop_reported = true;
                std::cerr << "(" << name << ") io_context stopped during a wait,"
                          << " and is restarted. RCSC_NET_BACKEND=posix selects"
                          << " the POSIX implementation." << std::endl;
            }
            io.restart();
        }

        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        if ( ! ( now < deadline ) )
        {
            // The deadline has passed. Look once without blocking before
            // reporting a timeout, so that a message that has already
            // arrived is not reported as a timeout when this thread was
            // delayed. select() and poll() also look at the socket before
            // their timeout applies. run_one_for() with no time left does not.
            io.poll();
            if ( state->pending_ )
            {
                // timeout. The wait stays registered, and the next call uses it.
                return 0;
            }
            break;
        }

        io.run_one_for( deadline - now );
    }

    if ( state->error_ )
    {
        std::cerr << "(" << name << ") " << state->error_.message() << std::endl;
        return -1;
    }

    return 1;
}

/*!
  \struct UDPObjects
  \brief the objects of Boost.Asio of a UDP connection. They are kept on the
  heap, so that the destructor of the transport can leave them. (S11)
*/
struct UDPObjects {
    //! one io_context for each connection, not shared in the process
    boost::asio::io_context io_;

    //! declared after io_, so that it is destroyed before io_
    boost::asio::ip::udp::socket socket_;

    UDPObjects()
        : io_( IO_CONCURRENCY_HINT ),
          socket_( io_ )
      { }
};

/*!
  \class AsioUDPTransport
  \brief UDP by Boost.Asio. The same steps and the same return values as the
  POSIX implementation (PosixUDPTransport in client_transport_posix.cpp),
  except the differences listed in docs/plan/2026-12-30-00_net-asio.md 4.3.1.

  The datagrams are sent and received by the synchronous non-blocking calls.
  io_context is used only to wait for a datagram: async_wait( wait_read )
  wakes up the wait, and the datagram is read out of the handler. (S2)
*/
class AsioUDPTransport
    : public ClientTransport {
private:

    //! the objects of Boost.Asio, made by open()
    std::unique_ptr< UDPObjects > M_objects;

    //! the state of the wait, shared with the handler of async_wait()
    std::shared_ptr< WaitState > M_state;

    //! not 0 after open() succeeds, until the socket is closed.
    //! read by a signal handler that calls sendMessage() (S11)
    volatile std::sig_atomic_t M_open;

    //! the initial port of the server, given to open()
    boost::asio::ip::udp::endpoint M_init_endpoint;

    //! the destination of the messages
    boost::asio::ip::udp::endpoint M_server_endpoint;

    //! the buffer to receive a datagram
    std::vector< char > M_buffer;

    //! not 0 while open(), wait() or closeSocket() runs (S11)
    volatile std::sig_atomic_t M_busy;

    //! true after the stop of io_context during a wait is reported
    bool M_stop_reported;

public:

    AsioUDPTransport()
        : ClientTransport(),
          M_open( 0 ),
          M_buffer( RECEIVE_BUFFER_SIZE ),
          M_busy( 0 ),
          M_stop_reported( false )
      { }

    ~AsioUDPTransport() override
      {
          if ( M_busy )
          {
              // A signal handler interrupted open(), wait() or closeSocket(),
              // and the program is ending in the handler. The objects of
              // Boost.Asio may be in the middle of an update, and their locks
              // may be held by the interrupted function: they are left
              // without being destroyed. The kernel closes the descriptors
              // when the process ends. (S11)
              static_cast< void >( M_objects.release() );
              return;
          }

          closeSocket();
      }

    const char * name() const override
      {
          return "asio-udp";
      }

    bool open( const char * hostname,
               const int port ) override
      {
          try
          {
              BusyMark mark( M_busy );
              if ( openImpl( hostname, port ) )
              {
                  return true;
              }
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(AsioUDPTransport::open) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(AsioUDPTransport::open) unknown exception" << std::endl;
          }

          closeSocket();
          return false;
      }

    bool isOpen() const override
      {
          return M_open != 0;
      }

    int wait( const int msec ) override
      {
          try
          {
              BusyMark mark( M_busy );
              if ( ! M_open
                   || ! M_objects )
              {
                  return -1;
              }

              // OnlineClient passes 10 or more (AbstractClient::setIntervalMSec()).
              // 0 or less is treated as 1.
              const int wait_msec = ( 1 <= msec ? msec : 1 );
              const std::chrono::steady_clock::time_point deadline
                  = std::chrono::steady_clock::now() + std::chrono::milliseconds( wait_msec );

              return wait_readable( M_objects->io_, M_objects->socket_, M_state, deadline,
                                    M_stop_reported, "AsioUDPTransport::wait" );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(AsioUDPTransport::wait) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(AsioUDPTransport::wait) unknown exception" << std::endl;
          }
          return -1;
      }

    int send( const char * data,
              const std::size_t len ) override
      {
          try
          {
              if ( ! M_open
                   || ! M_objects )
              {
                  return -1;
              }

              // one system call, without the reactor: safe in a signal handler
              // that interrupted wait() (S11)
              boost::system::error_code ec;
              const std::size_t n = M_objects->socket_.send_to( boost::asio::buffer( data, len ),
                                                                M_server_endpoint, 0, ec );
              if ( ec )
              {
                  std::cerr << "(AsioUDPTransport::send) " << ec.message() << std::endl;
                  return -1;
              }

              if ( n != len )
              {
                  std::cerr << "(AsioUDPTransport::send) sent " << n << " bytes of " << len
                            << std::endl;
                  return -1;
              }

              return static_cast< int >( n );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(AsioUDPTransport::send) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(AsioUDPTransport::send) unknown exception" << std::endl;
          }
          return -1;
      }

    int receive( std::string & msg ) override
      {
          try
          {
              if ( ! M_open
                   || ! M_objects )
              {
                  return -1;
              }

              while ( true )
              {
                  boost::asio::ip::udp::endpoint from;
                  boost::system::error_code ec;
                  const std::size_t n = M_objects->socket_.receive_from( boost::asio::buffer( M_buffer ),
                                                                         from, 0, ec );
                  if ( ec == boost::asio::error::interrupted )
                  {
                      continue;
                  }

                  if ( ec == boost::asio::error::would_block
                       || ec == boost::asio::error::try_again )
                  {
                      return 0;
                  }

                  if ( ec )
                  {
                      std::cerr << "(AsioUDPTransport::receive) " << ec.message() << std::endl;
                      return -1;
                  }

                  if ( n == 0 )
                  {
                      // an empty datagram is read and discarded, as the POSIX implementation
                      return 0;
                  }

                  // the destination rule of the POSIX implementation
                  // (PosixUDPTransport::receive() in client_transport_posix.cpp):
                  // a datagram from another port than the initial port of the
                  // server changes the destination to its sender.
                  // (docs/plan/2026-12-30-00_net-asio.md 2.7, S7)
                  if ( from != M_init_endpoint )
                  {
                      M_server_endpoint = from;
                  }

                  msg.assign( M_buffer.data(), n );
                  return static_cast< int >( n );
              }
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(AsioUDPTransport::receive) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(AsioUDPTransport::receive) unknown exception" << std::endl;
          }
          return -1;
      }

private:

    /*!
      \brief print the reason of the failure of open()
    */
    static
    void print_open_error( const char * what,
                           const boost::system::error_code & ec )
      {
          std::cerr << "(AsioUDPTransport::open) " << what << ": " << ec.message() << std::endl;
      }

    /*!
      \brief open the socket, as UDPSocket( hostname, port ) of the POSIX
      implementation: an IPv4 socket with close-on-exec, bound to the port 0,
      the server address resolved in IPv4, and non-blocking. (S13)
      \return true if the socket is opened
    */
    bool openImpl( const char * hostname,
                   const int port )
      {
          // open() is called again: start again with new objects
          closeSocket();
          M_objects.reset();
          M_state = std::make_shared< WaitState >();

          // the POSIX implementation fails for these names (getaddrinfo()).
          // Boost.Asio would resolve an empty name to the loopback address.
          if ( ! hostname
               || *hostname == '\0' )
          {
              std::cerr << "(AsioUDPTransport::open) no host name" << std::endl;
              return false;
          }

          // the POSIX implementation truncates it to 16 bits
          if ( port < 0
               || 65535 < port )
          {
              std::cerr << "(AsioUDPTransport::open) the port number is out of range. ["
                        << port << "]" << std::endl;
              return false;
          }

          M_objects = std::make_unique< UDPObjects >();
          boost::asio::ip::udp::socket & socket = M_objects->socket_;
          boost::system::error_code ec;

          socket.open( boost::asio::ip::udp::v4(), ec );
          if ( ec )
          {
              print_open_error( "failed to open a socket", ec );
              return false;
          }

          if ( ! set_close_on_exec( socket.native_handle() ) )
          {
              const int err = errno;
              std::cerr << "(AsioUDPTransport::open) failed to set close-on-exec: "
                        << std::strerror( err ) << std::endl;
              return false;
          }

          socket.bind( boost::asio::ip::udp::endpoint( boost::asio::ip::udp::v4(), 0 ), ec );
          if ( ec )
          {
              print_open_error( "failed to bind the socket", ec );
              return false;
          }

          // IPv4 only, as the POSIX implementation. Only numeric_service is
          // given: address_configured (AI_ADDRCONFIG) makes the resolution
          // fail on a host that has only the loopback address. (S13)
          boost::asio::ip::udp::resolver resolver( M_objects->io_ );
          const boost::asio::ip::udp::resolver::results_type results
              = resolver.resolve( boost::asio::ip::udp::v4(),
                                  hostname,
                                  std::to_string( port ),
                                  boost::asio::ip::udp::resolver::numeric_service,
                                  ec );
          if ( ec )
          {
              std::cerr << "(AsioUDPTransport::open) failed to resolve the host ["
                        << hostname << "]: " << ec.message() << std::endl;
              return false;
          }

          if ( results.empty() )
          {
              std::cerr << "(AsioUDPTransport::open) no address of the host ["
                        << hostname << "]" << std::endl;
              return false;
          }

          M_init_endpoint = results.begin()->endpoint();
          M_server_endpoint = M_init_endpoint;

          // by non_blocking(), not by fcntl(): the synchronous calls of
          // Boost.Asio return would_block only when non_blocking() set it.
          // Otherwise, they wait in the call. (S13)
          socket.non_blocking( true, ec );
          if ( ec )
          {
              print_open_error( "failed to set non-blocking", ec );
              return false;
          }

          M_open = 1;
          return true;
      }

    /*!
      \brief close the socket. The only function that closes the socket. (S11)
    */
    void closeSocket()
      {
          BusyMark mark( M_busy );

          // recorded before closing: a signal handler that interrupts this
          // function finds the socket closed (S11)
          M_open = 0;

          if ( M_objects )
          {
              boost::system::error_code ec;
              M_objects->socket_.close( ec );
          }
      }
};

/*!
  \struct TCPObjects
  \brief the objects of Boost.Asio of a TCP connection. They are kept on the
  heap, so that the destructor of AsioStreamSocket can leave them. (S11)
*/
struct TCPObjects {
    //! one io_context for each connection, not shared in the process
    boost::asio::io_context io_;

    //! declared after io_, so that it is destroyed before io_
    boost::asio::ip::tcp::socket socket_;

    TCPObjects()
        : io_( IO_CONCURRENCY_HINT ),
          socket_( io_ )
      { }
};

/*!
  \class AsioStreamSocket
  \brief the socket of AsioTCPTransport, given to TCPMessageStream: the
  connect, the non-blocking write and read (the synchronous calls of
  Boost.Asio), the wait (wait_readable(), the same as UDP), and the close.
  (docs/plan/2026-12-30-00_net-asio.md 4.4, S15, D14, S32)

  The mark of S11 is set while the reactor of Boost.Asio runs (the connect and
  the wait) and while the socket is closed. A signal handler is expected to
  call only sendMessage() ("(bye)" of finalize()), which is one system call.
  If a signal handler that interrupted them reads (receiveMessage()) and the
  connection ends, the close is only recorded by TCPMessageStream, and the
  socket is left open. If the destructor runs while the mark is set (the
  signal handler ended the program), the objects of Boost.Asio are left.
  The functions of TCPMessageStream::Socket are private: only TCPMessageStream
  calls them, through its reference to the base class. The owner closes the
  socket by closeSocket(), which does not see the mark. waitReadable() catches
  the exceptions of the wait itself, so that a failure of the wait is -1 of
  TCPMessageStream::wait(). The other exceptions are caught by
  AsioTCPTransport. (S12)
*/
class AsioStreamSocket final
    : public TCPMessageStream::Socket {
private:

    //! the objects of Boost.Asio, made by open(). On the heap, so that the
    //! destructor can leave them. (S11)
    std::unique_ptr< TCPObjects > M_objects;

    //! the state of the wait, shared with the handler of async_wait()
    std::shared_ptr< WaitState > M_state;

    //! not 0 while the reactor runs, or the socket is closed (S11)
    volatile std::sig_atomic_t M_busy;

    //! true after the stop of io_context during a wait is reported
    bool M_stop_reported;

public:

    AsioStreamSocket()
        : TCPMessageStream::Socket(),
          M_busy( 0 ),
          M_stop_reported( false )
      { }

    ~AsioStreamSocket()
      {
          if ( M_busy )
          {
              // the same as AsioUDPTransport (S11)
              static_cast< void >( M_objects.release() );
              return;
          }

          closeSocket();
      }

    /*!
      \brief connect to the server, with the mark of S11 set. A previous
      socket is closed first. The caller closes the socket if this fails.
      Boost.Asio may throw: call this only in the try block of
      AsioTCPTransport::open(). (S12)
      \return true if connected
    */
    bool open( const char * hostname,
               const int port )
      {
          BusyMark mark( M_busy );
          return openImpl( hostname, port );
      }

    /*!
      \brief close the socket. The only function that closes the socket. (S11)
    */
    void closeSocket()
      {
          BusyMark mark( M_busy );

          if ( M_objects )
          {
              boost::system::error_code ec;
              M_objects->socket_.close( ec );
          }
      }

private:

    /*!
      \brief print the reason of the failure of open()
    */
    static
    void print_open_error( const char * what,
                           const boost::system::error_code & ec )
      {
          std::cerr << "(asio-tcp) " << what << ": " << ec.message() << std::endl;
      }

    /*!
      \brief connect to the server: the first IPv4 address of the host, with
      close-on-exec, within TCP_CONNECT_TIMEOUT_MSEC, and then the socket is
      registered again (D19), with TCP_NODELAY and non-blocking. (S15)
      \return true if connected
    */
    bool openImpl( const char * hostname,
                   const int port )
      {
          // open() is called again: start again with new objects
          closeSocket();
          M_objects.reset();
          M_state = std::make_shared< WaitState >();

          // Boost.Asio would resolve an empty name to the loopback address.
          if ( ! hostname
               || *hostname == '\0' )
          {
              std::cerr << "(asio-tcp) no host name" << std::endl;
              return false;
          }

          if ( port < 0
               || 65535 < port )
          {
              std::cerr << "(asio-tcp) the port number is out of range. ["
                        << port << "]" << std::endl;
              return false;
          }

          M_objects = std::make_unique< TCPObjects >();
          boost::asio::ip::tcp::socket & socket = M_objects->socket_;
          boost::system::error_code ec;

          // the same as UDP (S13)
          boost::asio::ip::tcp::resolver resolver( M_objects->io_ );
          const boost::asio::ip::tcp::resolver::results_type results
              = resolver.resolve( boost::asio::ip::tcp::v4(),
                                  hostname,
                                  std::to_string( port ),
                                  boost::asio::ip::tcp::resolver::numeric_service,
                                  ec );
          if ( ec )
          {
              std::cerr << "(asio-tcp) failed to resolve the host ["
                        << hostname << "]: " << ec.message() << std::endl;
              return false;
          }

          if ( results.empty() )
          {
              std::cerr << "(asio-tcp) no address of the host [" << hostname << "]" << std::endl;
              return false;
          }

          socket.open( boost::asio::ip::tcp::v4(), ec );
          if ( ec )
          {
              print_open_error( "failed to open a socket", ec );
              return false;
          }

          if ( ! set_close_on_exec( socket.native_handle() ) )
          {
              const int err = errno;
              std::cerr << "(asio-tcp) failed to set close-on-exec: "
                        << std::strerror( err ) << std::endl;
              return false;
          }

          if ( ! connect( results.begin()->endpoint(), hostname, port )
               || ! registerAgain() )
          {
              return false;
          }

          socket.set_option( boost::asio::ip::tcp::no_delay( true ), ec );
          if ( ec )
          {
              print_open_error( "failed to set TCP_NODELAY", ec );
              return false;
          }

          // by non_blocking(), not by fcntl() (S13). After registerAgain():
          // assign() does not keep the setting of non_blocking().
          socket.non_blocking( true, ec );
          if ( ec )
          {
              print_open_error( "failed to set non-blocking", ec );
              return false;
          }

          return true;
      }

    /*!
      \brief register the connected socket to the reactor again.
      async_connect() leaves the wait for writing in the registration (epoll
      on Linux), and then every wait for reading returns once more without
      calling the handler. release() removes the registration with the
      descriptor kept open, and assign() registers it again without that.
      (docs/plan/2026-12-30-00_net-asio.md 3.3, D19)
      \return true if registered again
    */
    bool registerAgain()
      {
          boost::asio::ip::tcp::socket & socket = M_objects->socket_;
          boost::system::error_code ec;

          const boost::asio::ip::tcp::socket::native_handle_type fd = socket.release( ec );
          if ( ec )
          {
              print_open_error( "failed to release the socket", ec );
              return false;
          }

          socket.assign( boost::asio::ip::tcp::v4(), fd, ec );
          if ( ec )
          {
              // the socket does not own the descriptor
              ::close( fd );
              print_open_error( "failed to assign the socket", ec );
              return false;
          }

          return true;
      }

    /*!
      \brief connect the socket by async_connect(), up to
      TCP_CONNECT_TIMEOUT_MSEC, by the same loop as wait_readable() (S9, S15)
      \return true if connected
    */
    bool connect( const boost::asio::ip::tcp::endpoint & endpoint,
                  const char * hostname,
                  const int port )
      {
          boost::asio::io_context & io = M_objects->io_;
          boost::asio::ip::tcp::socket & socket = M_objects->socket_;

          const std::shared_ptr< WaitState > state = std::make_shared< WaitState >();

          if ( io.stopped() )
          {
              io.restart();
          }

          state->pending_ = true;
          socket.async_connect( endpoint,
                                [state]( const boost::system::error_code & ec )
                                {
                                    state->error_ = ec;
                                    state->pending_ = false;
                                } );

          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( TCP_CONNECT_TIMEOUT_MSEC );

          while ( state->pending_ )
          {
              if ( io.stopped() )
              {
                  io.restart();
              }

              const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
              if ( ! ( now < deadline ) )
              {
                  io.poll();
                  if ( state->pending_ )
                  {
                      // the handler gets operation_aborted. It refers only to state.
                      boost::system::error_code ignored;
                      socket.close( ignored );
                      print_tcp_connect_failure( "asio-tcp", hostname, port,
                                                 "no answer within " + std::to_string( TCP_CONNECT_TIMEOUT_MSEC )
                                                 + " milliseconds",
                                                 false );
                      return false;
                  }
                  break;
              }

              io.run_one_for( deadline - now );
          }

          if ( state->error_ )
          {
              print_tcp_connect_failure( "asio-tcp", hostname, port,
                                         state->error_.message(),
                                         state->error_ == boost::asio::error::connection_refused );
              return false;
          }

          return true;
      }

    //
    // TCPMessageStream::Socket
    //

    TCPMessageStream::IOStatus write( const char * data,
                                      const std::size_t len,
                                      std::size_t & written,
                                      std::string & reason ) override
      {
          if ( ! M_objects
               || ! M_objects->socket_.is_open() )
          {
              reason = "the socket is closed";
              return TCPMessageStream::IOStatus::FAILURE;
          }

          while ( true )
          {
              // one system call, without the reactor: safe in a signal handler
              // that interrupted the wait (S11). It does not raise SIGPIPE.
              boost::system::error_code ec;
              const std::size_t n = M_objects->socket_.write_some( boost::asio::buffer( data, len ), ec );
              if ( ec == boost::asio::error::interrupted )
              {
                  continue;
              }

              if ( ec == boost::asio::error::would_block
                   || ec == boost::asio::error::try_again )
              {
                  return TCPMessageStream::IOStatus::WOULD_BLOCK;
              }

              if ( ec )
              {
                  reason = ec.message();
                  return TCPMessageStream::IOStatus::FAILURE;
              }

              written = n;
              return TCPMessageStream::IOStatus::OK;
          }
      }

    TCPMessageStream::IOStatus read( char * buf,
                                     const std::size_t len,
                                     std::size_t & n,
                                     std::string & reason ) override
      {
          if ( ! M_objects
               || ! M_objects->socket_.is_open() )
          {
              reason = "the socket is closed";
              return TCPMessageStream::IOStatus::FAILURE;
          }

          while ( true )
          {
              boost::system::error_code ec;
              const std::size_t ret = M_objects->socket_.read_some( boost::asio::buffer( buf, len ), ec );
              if ( ec == boost::asio::error::eof )
              {
                  return TCPMessageStream::IOStatus::END_OF_STREAM;
              }

              if ( ec == boost::asio::error::interrupted )
              {
                  continue;
              }

              if ( ec == boost::asio::error::would_block
                   || ec == boost::asio::error::try_again )
              {
                  return TCPMessageStream::IOStatus::WOULD_BLOCK;
              }

              if ( ec )
              {
                  reason = ec.message();
                  return TCPMessageStream::IOStatus::FAILURE;
              }

              n = ret;
              return TCPMessageStream::IOStatus::OK;
          }
      }

    int waitReadable( const std::chrono::steady_clock::time_point & deadline ) override
      {
          try
          {
              BusyMark mark( M_busy );
              if ( ! M_objects
                   || ! M_objects->socket_.is_open() )
              {
                  return -1;
              }

              return wait_readable( M_objects->io_, M_objects->socket_, M_state, deadline,
                                    M_stop_reported, "asio-tcp" );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(asio-tcp) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(asio-tcp) unknown exception" << std::endl;
          }
          return -1;
      }

    void close() override
      {
          if ( M_busy )
          {
              // A signal handler interrupted the reactor or the close, and
              // closes the connection (e.g. in receiveMessage()). The close
              // is only recorded by TCPMessageStream. (S11)
              return;
          }

          closeSocket();
      }
};

/*!
  \class AsioTCPTransport
  \brief TCP by Boost.Asio. (docs/plan/2026-12-30-00_net-asio.md 4.4, S15, D14)

  The rules of the messages are given by TCPMessageStream, shared with the
  POSIX implementation, and the socket operations by AsioStreamSocket.
  (S28, S32) No exception goes out of the functions. (S12)
  A read by a signal handler that interrupted another read is not safe: the
  received bytes are kept without a lock. (S11, S31)
*/
class AsioTCPTransport
    : public ClientTransport {
private:

    //! the socket. Declared before M_stream, which refers to it, so that it
    //! is constructed before the stream and destroyed after it. Its
    //! destructor closes or leaves the socket. (S11, S32)
    AsioStreamSocket M_socket;

    //! the messages on the connection
    TCPMessageStream M_stream;

public:

    AsioTCPTransport()
        : ClientTransport(),
          M_socket(),
          M_stream( "asio-tcp", M_socket )
      { }

    const char * name() const override
      {
          return "asio-tcp";
      }

    bool open( const char * hostname,
               const int port ) override
      {
          try
          {
              M_stream.reset();

              if ( M_socket.open( hostname, port ) )
              {
                  M_stream.start();
                  return true;
              }
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(asio-tcp) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(asio-tcp) unknown exception" << std::endl;
          }

          M_stream.reset();
          M_socket.closeSocket();
          return false;
      }

    bool isOpen() const override
      {
          return M_stream.isOpen();
      }

    int wait( const int msec ) override
      {
          try
          {
              return M_stream.wait( msec );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(asio-tcp) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(asio-tcp) unknown exception" << std::endl;
          }
          return -1;
      }

    int send( const char * data,
              const std::size_t len ) override
      {
          try
          {
              return M_stream.send( data, len );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(asio-tcp) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(asio-tcp) unknown exception" << std::endl;
          }
          return -1;
      }

    int receive( std::string & msg ) override
      {
          try
          {
              return M_stream.receive( msg );
          }
          catch ( const std::exception & e )
          {
              std::cerr << "(asio-tcp) " << e.what() << std::endl;
          }
          catch ( ... )
          {
              std::cerr << "(asio-tcp) unknown exception" << std::endl;
          }
          return -1;
      }
};

}

/*-------------------------------------------------------------------*/
/*!

 */
std::shared_ptr< ClientTransport >
create_asio_client_transport( const std::string & transport )
{
    try
    {
        if ( transport == "udp" )
        {
            return std::make_shared< AsioUDPTransport >();
        }

        if ( transport == "tcp" )
        {
            return std::make_shared< AsioTCPTransport >();
        }
    }
    catch ( const std::exception & e )
    {
        std::cerr << "(create_asio_client_transport) " << e.what() << std::endl;
    }
    catch ( ... )
    {
        std::cerr << "(create_asio_client_transport) unknown exception" << std::endl;
    }

    return std::shared_ptr< ClientTransport >();
}

}
