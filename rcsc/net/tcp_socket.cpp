// -*-c++-*-

/*!
  \file tcp_socket.cpp
  \brief TCP connection socket class Source File.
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

#include "tcp_socket.h"

#include "host_address.h"
#include "detail/poll_wait.h"
#include "detail/socket_util.h"

#include <cerrno>
#include <chrono>
#include <cstring> // strerror()

#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_SYS_SOCKET_H
#include <sys/socket.h> // socket(), connect(), send(), recv()
#endif
#ifdef HAVE_NETINET_IN_H
#include <netinet/in.h> // struct sockaddr_in, IPPROTO_TCP
#endif
#include <netinet/tcp.h> // TCP_NODELAY
#include <poll.h> // POLLOUT
#ifdef HAVE_UNISTD_H
#include <unistd.h> // close()
#endif

namespace rcsc {

namespace {

/*!
  \brief the flags of send(). With MSG_NOSIGNAL, a write to a closed connection
  does not raise SIGPIPE. Where it is not defined, SO_NOSIGPIPE is set to the
  descriptor instead.
*/
#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL;
#else
constexpr int SEND_FLAGS = 0;
#endif

/*!
  \brief make the text of a failed system call
  \param what what failed
  \param err the value of errno after the call
  \return the text
*/
std::string
failure_text( const char * what,
              const int err )
{
    return std::string( what ) + ": " + std::strerror( err );
}

/*!
  \brief set SO_NOSIGPIPE to the descriptor where MSG_NOSIGNAL is not defined
  \param fd the descriptor
  \return true if successful, or nothing is needed. false on failure, with errno
*/
bool
disable_sigpipe( [[maybe_unused]] const int fd )
{
#if ! defined( MSG_NOSIGNAL ) && defined( SO_NOSIGPIPE )
    const int on = 1;
    return ::setsockopt( fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof( on ) ) == 0;
#else
    return true;
#endif
}

/*!
  \brief wait for the end of connect(), successful or not
  \param fd the descriptor
  \param deadline the time limit
  \retval 1 connect() has ended
  \retval 0 timeout
  \retval -1 failure, with errno. It is not EINTR, unlike the wait of the
  messages: the wait continues after a signal.
*/
int
wait_connected( const int fd,
                const std::chrono::steady_clock::time_point & deadline )
{
    while ( true )
    {
        const int ret = detail::poll_descriptor( fd, POLLOUT, deadline );
        if ( ret < 0
             && errno == EINTR )
        {
            continue;
        }
        return ret;
    }
}

}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket
TCPSocket::connect( const char * hostname,
                    const int port,
                    const int timeout_msec,
                    ConnectFailure * failure )
{
    failure->refused_ = false;
    failure->reason_.clear();

    // checked here: resolve_ipv4_address() takes a port number of 16 bits
    if ( port < 0
         || 65535 < port )
    {
        failure->reason_ = "the port number is out of range";
        return TCPSocket();
    }

    HostAddress::AddrType addr;
    if ( ! detail::resolve_ipv4_address( hostname, static_cast< HostAddress::PortNumber >( port ),
                                         &addr, &failure->reason_ ) )
    {
        return TCPSocket();
    }

    const int fd = ::socket( AF_INET, SOCK_STREAM, 0 );
    if ( fd == -1 )
    {
        failure->reason_ = failure_text( "failed to open a socket", errno );
        return TCPSocket();
    }

    TCPSocket sock( fd );
    if ( ! sock.isOpen() )
    {
        failure->reason_ = failure_text( "failed to set up a socket", errno );
        return TCPSocket();
    }

    const std::chrono::steady_clock::time_point deadline
        = std::chrono::steady_clock::now() + std::chrono::milliseconds( timeout_msec );

    int err = 0;
    if ( ::connect( fd, reinterpret_cast< const struct sockaddr * >( &addr ), sizeof( addr ) ) == -1 )
    {
        err = errno;
        if ( err == EINPROGRESS
             || err == EINTR )
        {
            // The connection continues in the system, also after a signal.
            // connect() must not be called again.
            const int ret = wait_connected( fd, deadline );
            if ( ret == 0 )
            {
                failure->reason_ = "no answer within " + std::to_string( timeout_msec ) + " milliseconds";
                return TCPSocket();
            }

            socklen_t len = sizeof( err );
            if ( ret < 0
                 || ::getsockopt( fd, SOL_SOCKET, SO_ERROR, &err, &len ) == -1 )
            {
                err = errno;
            }
        }
    }

    if ( err != 0 )
    {
        failure->refused_ = ( err == ECONNREFUSED );
        failure->reason_ = std::strerror( err );
        return TCPSocket();
    }

    // Without this, the second and later messages in a short time may be
    // delayed until the peer acknowledges the first.
    const int on = 1;
    if ( ::setsockopt( fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof( on ) ) == -1 )
    {
        failure->reason_ = failure_text( "failed to set TCP_NODELAY", errno );
        return TCPSocket();
    }

    return sock;
}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::TCPSocket()
    : M_fd( -1 )
{

}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::TCPSocket( const int fd )
    : M_fd( fd )
{
    if ( ! detail::setup_descriptor( fd )
         || ! disable_sigpipe( fd ) )
    {
        const int err = errno;
        this->close();
        errno = err;
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::TCPSocket( TCPSocket && other ) noexcept
    : M_fd( other.M_fd )
{
    other.M_fd = -1;
}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::~TCPSocket()
{
    this->close();
}

/*-------------------------------------------------------------------*/
/*!

*/
void
TCPSocket::close()
{
    if ( M_fd == -1 )
    {
        return;
    }

    // The descriptor is set to -1 before it is closed, so that a signal handler
    // that sends a message (e.g. the bye command) in the middle of this function
    // does not write to a descriptor that is closed, or already reused.
    const int fd = M_fd;
    M_fd = -1;
    ::close( fd );
}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::Result
TCPSocket::write( const char * data,
                  const std::size_t len,
                  std::size_t * written )
{
    *written = 0;

    while ( true )
    {
        const ssize_t ret = ::send( M_fd, data, len, SEND_FLAGS );
        if ( 0 <= ret )
        {
            *written = static_cast< std::size_t >( ret );
            return Result::OK;
        }

        if ( errno == EINTR )
        {
            continue;
        }

        return ( errno == EAGAIN || errno == EWOULDBLOCK
                 ? Result::WOULD_BLOCK
                 : Result::FAILURE );
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
TCPSocket::Result
TCPSocket::read( char * buf,
                 const std::size_t len,
                 std::size_t * n )
{
    *n = 0;

    while ( true )
    {
        const ssize_t ret = ::recv( M_fd, buf, len, 0 );
        if ( 0 < ret )
        {
            *n = static_cast< std::size_t >( ret );
            return Result::OK;
        }

        if ( ret == 0 )
        {
            return Result::END_OF_STREAM;
        }

        if ( errno == EINTR )
        {
            continue;
        }

        return ( errno == EAGAIN || errno == EWOULDBLOCK
                 ? Result::WOULD_BLOCK
                 : Result::FAILURE );
    }
}

} // end namespace
