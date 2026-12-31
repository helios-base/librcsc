// -*-c++-*-

/*!
  \file client_transport_posix.cpp
  \brief the connection between a client and rcssserver by the POSIX API Source File.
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

// The POSIX implementations of the connection: UDP by rcsc::UDPSocket (the
// implementation of OnlineClient before the transports), and TCP by the POSIX
// API (rcsc::TCPSocket is not used). Both wait by poll(). This file and
// client_transport_asio.cpp make a pair: each can be replaced or removed in
// its own file. (docs/plan/2026-12-30-00_net-asio.md 4.4, D14, D15, S27, S29)

#include "detail/client_transport.h"
#include "detail/tcp_message_stream.h"

#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>

#include <cerrno>
#include <chrono>
#include <climits>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <fcntl.h> // fcntl()
#include <netdb.h> // getaddrinfo()
#include <netinet/in.h>
#include <netinet/tcp.h> // TCP_NODELAY
#include <poll.h> // poll()
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h> // close()

namespace rcsc {

namespace {

//! the size of the buffer to receive a datagram
constexpr std::size_t RECEIVE_BUFFER_SIZE = 8192;

/*!
  \brief the flags of send(). MSG_NOSIGNAL: a write to a closed connection
  does not raise SIGPIPE. Where it is not defined, SO_NOSIGPIPE is set to the
  socket instead. (S29)
*/
#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#else
constexpr int SEND_FLAGS = 0;
#endif

/*!
  \brief get the milliseconds to the deadline for poll(), rounded up: a
  timeout of 0 for the rest shorter than 1 ms would make poll() spin. (S29)
  \return 0 if the deadline has passed
*/
int
poll_timeout_msec( const std::chrono::steady_clock::time_point & deadline )
{
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if ( ! ( now < deadline ) )
    {
        return 0;
    }

    const long long msec = std::chrono::ceil< std::chrono::milliseconds >( deadline - now ).count();
    return ( msec < INT_MAX ? static_cast< int >( msec ) : INT_MAX );
}

/*!
  \brief wait until the descriptor can be read, by poll(). The wait of the
  POSIX implementations. (D15, S29)

  After the deadline, poll() looks at the descriptor once without waiting
  before a timeout is reported, as select() did. POLLHUP and POLLERR are
  reported as readable: the next read finds them.
  \param fd the descriptor
  \param deadline the time limit
  \return 1: readable, 0: timeout, -1: failure, including EINTR
*/
int
wait_readable( const int fd,
               const std::chrono::steady_clock::time_point & deadline )
{
    while ( true )
    {
        const int timeout_msec = poll_timeout_msec( deadline );

        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = POLLIN;
        pfd.revents = 0;

        const int ret = ::poll( &pfd, 1, timeout_msec );
        if ( ret < 0 )
        {
            // including EINTR: OnlineClient::run() ends its loop, as select()
            // before (the test X2)
            std::perror( "poll" );
            return -1;
        }

        if ( ret == 0 )
        {
            if ( timeout_msec == 0
                 || ! ( std::chrono::steady_clock::now() < deadline ) )
            {
                return 0;
            }
            // returned before the deadline: wait for the rest
            continue;
        }

        if ( ( pfd.revents & POLLNVAL ) != 0 )
        {
            std::cerr << "(poll) the descriptor is not open. [" << fd << "]" << std::endl;
            return -1;
        }

        return 1;
    }
}

/*!
  \class PosixUDPTransport
  \brief UDP by rcsc::UDPSocket and poll(): the implementation of OnlineClient
  before the transports (docs/plan/2026-12-30-00_net-asio.md 4.2), waiting by
  poll() instead of select() (4.4, D15)

  The messages are sent to the initial port of the server (the port given to
  open()) until a datagram arrives from another port, the port dedicated to
  this client.
*/
class PosixUDPTransport
    : public ClientTransport {
private:

    //! the socket. kept after open() fails, as OnlineClient did.
    std::unique_ptr< UDPSocket > M_socket;

    //! true if open() succeeded
    bool M_open;

    //! the initial port of the server, given to open()
    HostAddress M_init_address;

    //! the destination of the messages
    HostAddress M_server_address;

    //! the buffer to receive a datagram
    std::vector< char > M_buffer;

public:

    PosixUDPTransport()
        : ClientTransport(),
          M_open( false ),
          M_buffer( RECEIVE_BUFFER_SIZE )
      { }

    const char * name() const override
      {
          return "posix-udp";
      }

    bool open( const char * hostname,
               const int port ) override
      {
          M_socket = std::make_unique< UDPSocket >( hostname, port );
          M_open = ( M_socket->fd() != -1 );

          if ( M_open )
          {
              M_init_address = M_socket->peerAddress();
              M_server_address = M_init_address;
          }

          return M_open;
      }

    bool isOpen() const override
      {
          return M_open;
      }

    int wait( const int msec ) override
      {
          if ( ! M_socket
               || M_socket->fd() == -1 )
          {
              return -1;
          }

          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( msec );
          return wait_readable( M_socket->fd(), deadline );
      }

    int send( const char * data,
              const std::size_t len ) override
      {
          if ( ! M_socket )
          {
              return -1;
          }

          return M_socket->writeDatagram( data, len, M_server_address );
      }

    int receive( std::string & msg ) override
      {
          if ( ! M_socket )
          {
              return -1;
          }

          HostAddress from;
          const int n = M_socket->readDatagram( M_buffer.data(), M_buffer.size(), &from );

          if ( 0 < n )
          {
              // The server replies to an accepted init command from the port
              // dedicated to this client, and accepts the later commands only
              // there: a command sent to the initial port gets
              // "(error only_init_allowed_on_init_port)" from the dedicated
              // port. A datagram from the initial port does not change the
              // destination (the server replies to a rejected init command
              // from the initial port).
              // (docs/plan/2026-12-21-00_maintenance.md 4.1, S2;
              //  docs/plan/2026-12-30-00_net-asio.md 2.7, S7)
              if ( ! from.equals( M_init_address ) )
              {
                  M_server_address = from;
              }

              msg.assign( M_buffer.data(), n );
          }

          return n;
      }
};

/*!
  \class PosixStreamSocket
  \brief the socket of PosixTCPTransport, given to TCPMessageStream: the
  connect, the non-blocking write and read, the wait by poll(), and the close.
  (D14, S27, S29, S32)

  No lock is taken, so a signal handler may call sendMessage() (write() of
  this class) at any time. (S11)
  The functions of TCPMessageStream::Socket are private: only TCPMessageStream
  calls them, through its reference to the base class.
*/
class PosixStreamSocket final
    : public TCPMessageStream::Socket {
private:

    //! the socket, or -1
    volatile std::sig_atomic_t M_fd;

public:

    PosixStreamSocket()
        : TCPMessageStream::Socket(),
          M_fd( -1 )
      { }

    ~PosixStreamSocket()
      {
          closeSocket();
      }

    /*!
      \brief connect to the server: the first IPv4 address of the host, with
      close-on-exec and non-blocking, within TCP_CONNECT_TIMEOUT_MSEC, and
      TCP_NODELAY. The caller closes the socket by closeSocket() before this
      (a socket left open would not be closed), and again if this fails.
      (S15, S29)
      \return true if connected
    */
    bool open( const char * hostname,
               const int port )
      {
          // the same as the implementation by Boost.Asio
          if ( ! hostname
               || *hostname == '\0' )
          {
              std::cerr << "(posix-tcp) no host name" << std::endl;
              return false;
          }

          // not truncated to 16 bits, unlike the UDP implementation
          if ( port < 0
               || 65535 < port )
          {
              std::cerr << "(posix-tcp) the port number is out of range. ["
                        << port << "]" << std::endl;
              return false;
          }

          struct sockaddr_in addr;
          if ( ! resolve( hostname, port, &addr ) )
          {
              return false;
          }

          const int fd = ::socket( AF_INET, SOCK_STREAM, 0 );
          if ( fd == -1 )
          {
              const int err = errno;
              std::cerr << "(posix-tcp) failed to open a socket: " << std::strerror( err ) << std::endl;
              return false;
          }
          M_fd = fd;

          const int fd_flags = ::fcntl( fd, F_GETFD );
          if ( fd_flags == -1
               || ::fcntl( fd, F_SETFD, fd_flags | FD_CLOEXEC ) == -1 )
          {
              const int err = errno;
              std::cerr << "(posix-tcp) failed to set close-on-exec: " << std::strerror( err ) << std::endl;
              return false;
          }

          const int fl_flags = ::fcntl( fd, F_GETFL );
          if ( fl_flags == -1
               || ::fcntl( fd, F_SETFL, fl_flags | O_NONBLOCK ) == -1 )
          {
              const int err = errno;
              std::cerr << "(posix-tcp) failed to set non-blocking: " << std::strerror( err ) << std::endl;
              return false;
          }

#ifndef MSG_NOSIGNAL
#ifdef SO_NOSIGPIPE
          {
              const int on = 1;
              if ( ::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof( on ) ) != 0 )
              {
                  const int err = errno;
                  std::cerr << "(posix-tcp) failed to set SO_NOSIGPIPE: " << std::strerror( err ) << std::endl;
                  return false;
              }
          }
#endif
#endif

          int err = 0;
          if ( ::connect( fd, reinterpret_cast< const struct sockaddr * >( &addr ), sizeof( addr ) ) != 0 )
          {
              err = errno;
              // EINTR: the connection continues asynchronously
              if ( err == EINPROGRESS
                   || err == EINTR )
              {
                  if ( ! waitConnected( fd, hostname, port ) )
                  {
                      return false;
                  }

                  socklen_t len = sizeof( err );
                  if ( ::getsockopt( fd, SOL_SOCKET, SO_ERROR, &err, &len ) != 0 )
                  {
                      err = errno;
                  }
              }
          }

          if ( err != 0 )
          {
              print_tcp_connect_failure( "posix-tcp", hostname, port,
                                         std::strerror( err ),
                                         err == ECONNREFUSED );
              return false;
          }

          const int on = 1;
          if ( ::setsockopt( fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof( on ) ) != 0 )
          {
              err = errno;
              std::cerr << "(posix-tcp) failed to set TCP_NODELAY: " << std::strerror( err ) << std::endl;
              return false;
          }

          return true;
      }

    /*!
      \brief close the socket. The only function that closes the socket.
      The socket is recorded as closed before closing. (S11)
    */
    void closeSocket()
      {
          const int fd = M_fd;
          M_fd = -1;
          if ( fd != -1 )
          {
              ::close( fd );
          }
      }

private:

    /*!
      \brief resolve the host name in IPv4, and get its first address.
      Only AI_NUMERICSERV is given: AI_ADDRCONFIG makes the resolution fail on
      a host that has only the loopback address. (S29)
      \return true if resolved
    */
    static
    bool resolve( const char * hostname,
                  const int port,
                  struct sockaddr_in * addr )
      {
          struct addrinfo hints;
          std::memset( &hints, 0, sizeof( hints ) );
          hints.ai_family = AF_INET;
          hints.ai_socktype = SOCK_STREAM;
          hints.ai_protocol = 0;
          hints.ai_flags = AI_NUMERICSERV;

          struct addrinfo * res = nullptr;
          const std::string service = std::to_string( port );
          const int ret = ::getaddrinfo( hostname, service.c_str(), &hints, &res );
          if ( ret != 0 )
          {
              std::cerr << "(posix-tcp) failed to resolve the host [" << hostname << "]: "
                        << ::gai_strerror( ret ) << std::endl;
              return false;
          }

          bool found = false;
          for ( const struct addrinfo * p = res; p; p = p->ai_next )
          {
              if ( p->ai_family == AF_INET
                   && sizeof( struct sockaddr_in ) <= p->ai_addrlen )
              {
                  std::memcpy( addr, p->ai_addr, sizeof( struct sockaddr_in ) );
                  found = true;
                  break;
              }
          }
          ::freeaddrinfo( res );

          if ( ! found )
          {
              std::cerr << "(posix-tcp) no address of the host [" << hostname << "]" << std::endl;
          }
          return found;
      }

    /*!
      \brief wait for the end of the connect, up to TCP_CONNECT_TIMEOUT_MSEC.
      EINTR is retried, as the connect by Boost.Asio. (S29)
      \return true if the connect has ended (successfully or not)
    */
    static
    bool waitConnected( const int fd,
                        const char * hostname,
                        const int port )
      {
          const std::chrono::steady_clock::time_point deadline
              = std::chrono::steady_clock::now() + std::chrono::milliseconds( TCP_CONNECT_TIMEOUT_MSEC );

          while ( true )
          {
              const int timeout_msec = poll_timeout_msec( deadline );

              struct pollfd pfd;
              pfd.fd = fd;
              pfd.events = POLLOUT;
              pfd.revents = 0;

              const int ret = ::poll( &pfd, 1, timeout_msec );
              if ( ret < 0 )
              {
                  const int err = errno;
                  if ( err == EINTR )
                  {
                      continue;
                  }
                  print_tcp_connect_failure( "posix-tcp", hostname, port,
                                             std::string( "poll: " ) + std::strerror( err ),
                                             false );
                  return false;
              }

              if ( 0 < ret )
              {
                  return true;
              }

              if ( timeout_msec == 0
                   || ! ( std::chrono::steady_clock::now() < deadline ) )
              {
                  print_tcp_connect_failure( "posix-tcp", hostname, port,
                                             "no answer within " + std::to_string( TCP_CONNECT_TIMEOUT_MSEC )
                                             + " milliseconds",
                                             false );
                  return false;
              }
          }
      }

    //
    // TCPMessageStream::Socket
    //

    TCPMessageStream::IOStatus write( const char * data,
                                      const std::size_t len,
                                      std::size_t & written,
                                      std::string & reason ) override
      {
          const int fd = M_fd;
          if ( fd == -1 )
          {
              reason = "the socket is closed";
              return TCPMessageStream::IOStatus::FAILURE;
          }

          while ( true )
          {
              const ssize_t n = ::send( fd, data, len, SEND_FLAGS );
              if ( 0 <= n )
              {
                  written = static_cast< std::size_t >( n );
                  return TCPMessageStream::IOStatus::OK;
              }

              const int err = errno;
              if ( err == EINTR )
              {
                  continue;
              }
              if ( err == EAGAIN
                   || err == EWOULDBLOCK )
              {
                  return TCPMessageStream::IOStatus::WOULD_BLOCK;
              }
              reason = std::strerror( err );
              return TCPMessageStream::IOStatus::FAILURE;
          }
      }

    TCPMessageStream::IOStatus read( char * buf,
                                     const std::size_t len,
                                     std::size_t & n,
                                     std::string & reason ) override
      {
          const int fd = M_fd;
          if ( fd == -1 )
          {
              reason = "the socket is closed";
              return TCPMessageStream::IOStatus::FAILURE;
          }

          while ( true )
          {
              const ssize_t ret = ::recv( fd, buf, len, 0 );
              if ( 0 < ret )
              {
                  n = static_cast< std::size_t >( ret );
                  return TCPMessageStream::IOStatus::OK;
              }

              if ( ret == 0 )
              {
                  return TCPMessageStream::IOStatus::END_OF_STREAM;
              }

              const int err = errno;
              if ( err == EINTR )
              {
                  continue;
              }
              if ( err == EAGAIN
                   || err == EWOULDBLOCK )
              {
                  return TCPMessageStream::IOStatus::WOULD_BLOCK;
              }
              reason = std::strerror( err );
              return TCPMessageStream::IOStatus::FAILURE;
          }
      }

    int waitReadable( const std::chrono::steady_clock::time_point & deadline ) override
      {
          const int fd = M_fd;
          if ( fd == -1 )
          {
              return -1;
          }
          return wait_readable( fd, deadline );
      }

    void close() override
      {
          closeSocket();
      }
};

/*!
  \class PosixTCPTransport
  \brief TCP by the POSIX API and poll(). (D14, S27, S29)

  The rules of the messages are given by TCPMessageStream, shared with the
  implementation by Boost.Asio, and the socket operations by
  PosixStreamSocket. (S28, S32)
  A send() in the middle of another send() writes nothing (TCPMessageStream).
  A read by a signal handler that interrupted another read is not safe.
  (S11, S31)
*/
class PosixTCPTransport
    : public ClientTransport {
private:

    //! the socket. Declared before M_stream, which refers to it, so that it
    //! is constructed before the stream and destroyed after it. Its
    //! destructor closes the socket. (S32)
    PosixStreamSocket M_socket;

    //! the messages on the connection
    TCPMessageStream M_stream;

public:

    PosixTCPTransport()
        : ClientTransport(),
          M_socket(),
          M_stream( "posix-tcp", M_socket )
      { }

    const char * name() const override
      {
          return "posix-tcp";
      }

    bool open( const char * hostname,
               const int port ) override
      {
          // open() is called again: start again
          M_socket.closeSocket();
          M_stream.reset();

          if ( M_socket.open( hostname, port ) )
          {
              M_stream.start();
              return true;
          }

          M_socket.closeSocket();
          return false;
      }

    bool isOpen() const override
      {
          return M_stream.isOpen();
      }

    int wait( const int msec ) override
      {
          return M_stream.wait( msec );
      }

    int send( const char * data,
              const std::size_t len ) override
      {
          return M_stream.send( data, len );
      }

    int receive( std::string & msg ) override
      {
          return M_stream.receive( msg );
      }
};

}

/*-------------------------------------------------------------------*/
/*!

 */
std::shared_ptr< ClientTransport >
create_posix_client_transport( const std::string & transport )
{
    if ( transport == "udp" )
    {
        return std::make_shared< PosixUDPTransport >();
    }

    if ( transport == "tcp" )
    {
        return std::make_shared< PosixTCPTransport >();
    }

    return std::shared_ptr< ClientTransport >();
}

}
