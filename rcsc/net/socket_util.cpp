// -*-c++-*-

/*!
  \file socket_util.cpp
  \brief the functions shared by the socket classes Source File.
*/

/*
 *Copyright:

 Copyright (C) Hidehisa AKIYAMA, Hiroki SHIMORA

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

#include "detail/socket_util.h"

#include <cstring> // memset()

#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_SYS_SOCKET_H
#include <sys/socket.h> // AF_INET, SOCK_DGRAM
#endif
#ifdef HAVE_NETDB_H
#include <netdb.h> // getaddrinfo(), freeaddrinfo(), gai_strerror()
#endif
#ifdef HAVE_NETINET_IN_H
#include <netinet/in.h> // struct sockaddr_in, htons()
#endif
#include <fcntl.h> // fcntl()

namespace rcsc {
namespace detail {

/*-------------------------------------------------------------------*/
/*!

*/
bool
resolve_ipv4_address( const char * hostname,
                      const HostAddress::PortNumber port,
                      struct sockaddr_in * addr,
                      std::string * reason )
{
    if ( ! hostname
         || hostname[0] == '\0' )
    {
        *reason = "no host name";
        return false;
    }

    std::memset( addr, 0, sizeof( *addr ) );
    addr->sin_family = AF_INET;
    addr->sin_port = htons( port );

    const std::string failure = std::string( "failed to resolve the host [" ) + hostname + "]: ";

    // The socket type only prevents the same address from being listed for each
    // type. AI_ADDRCONFIG must not be set: with it, the resolution fails on a
    // host that has only the loopback address.
    struct addrinfo hints;
    std::memset( &hints, 0, sizeof( hints ) );
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    struct addrinfo * res = nullptr;
    const int err = ::getaddrinfo( hostname, nullptr, &hints, &res );
    if ( err != 0 )
    {
        *reason = failure + ::gai_strerror( err );
        return false;
    }

    addr->sin_addr = reinterpret_cast< const struct sockaddr_in * >( res->ai_addr )->sin_addr;
    ::freeaddrinfo( res );
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
setup_descriptor( const int fd )
{
    if ( ::fcntl( fd, F_SETFD, FD_CLOEXEC ) == -1 )
    {
        return false;
    }

    const int flags = ::fcntl( fd, F_GETFL, 0 );
    return flags != -1
        && ::fcntl( fd, F_SETFL, flags | O_NONBLOCK ) != -1;
}

}
}
