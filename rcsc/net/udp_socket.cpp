// -*-c++-*-

/*!
  \file udp_socket.cpp
  \brief UDP connection socket class Source File.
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

#include "udp_socket.h"

#include "detail/socket_util.h"

#include <iostream>
#include <string>

#include <cerrno>
#include <cstdio> // perror()
#include <cstring> // memset(), strerror()

#ifdef HAVE_SYS_TYPES_H
#include <sys/types.h>
#endif
#ifdef HAVE_SYS_SOCKET_H
#include <sys/socket.h> // socket(), bind(), sendto(), recvfrom()
#endif
#ifdef HAVE_NETINET_IN_H
#include <netinet/in.h> // struct sockaddr_in, htons(), htonl()
#endif
#ifdef HAVE_UNISTD_H
#include <unistd.h> // close()
#endif

namespace rcsc {

namespace {

/*!
  \brief print the error of a constructor. The line is written by one operation,
  so that it is not mixed with the output of the other agents.
  \param reason the reason of the failure
*/
void
print_error( const std::string & reason )
{
    std::cerr << "(UDPSocket) ***ERROR*** " + reason + '\n' << std::flush;
}

}

/*-------------------------------------------------------------------*/
/*!

*/
UDPSocket::UDPSocket( const int port )
    : M_fd( -1 )
{
    open( port );
}

/*-------------------------------------------------------------------*/
/*!

*/
UDPSocket::UDPSocket( const char * hostname,
                      const int port )
    : M_fd( -1 )
{
    if ( ! open( 0 ) )
    {
        return;
    }

    HostAddress::AddrType addr;
    std::string reason;
    if ( ! detail::resolve_ipv4_address( hostname, port, &addr, &reason ) )
    {
        print_error( reason );
        this->close();
        return;
    }

    M_peer_address.setAddress( addr );
}

/*-------------------------------------------------------------------*/
/*!

*/
UDPSocket::~UDPSocket()
{
    this->close();
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
UDPSocket::open( const HostAddress::PortNumber port )
{
    M_fd = ::socket( AF_INET, SOCK_DGRAM, 0 );

    if ( M_fd == -1
         || ! detail::setup_descriptor( M_fd ) )
    {
        print_error( std::string( "failed to open a socket: " ) + std::strerror( errno ) );
        this->close();
        return false;
    }

    HostAddress::AddrType addr;
    std::memset( &addr, 0, sizeof( addr ) );
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl( INADDR_ANY );
    addr.sin_port = htons( port );

    if ( ::bind( M_fd,
                 reinterpret_cast< const struct sockaddr * >( &addr ),
                 sizeof( addr ) ) == -1 )
    {
        print_error( "failed to bind the port [" + std::to_string( port ) + "]: " + std::strerror( errno ) );
        this->close();
        return false;
    }

    M_local_address.setAddress( addr );
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
int
UDPSocket::close()
{
    if ( M_fd == -1 )
    {
        return 0;
    }

    // The descriptor is set to -1 before it is closed, so that a signal handler
    // that sends a message (e.g. the bye command) in the middle of this function
    // does not write to a descriptor that is closed, or already reused.
    const int fd = M_fd;
    M_fd = -1;
    M_peer_address.clear();
    return ::close( fd );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
UDPSocket::writeDatagram( const char * data,
                          const size_t len )
{
    return writeDatagram( data, len, M_peer_address );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
UDPSocket::writeDatagram( const char * data,
                          const size_t len,
                          const HostAddress & dest )
{
    int n = ::sendto( fd(), data, len, 0,
                      reinterpret_cast< const sockaddr * >( &(dest.toAddress()) ),
                      sizeof( HostAddress::AddrType ) );
    if ( n != static_cast< int >( len ) )
    {
        std::perror( "sendto" );
        return -1;
    }

    return len;
}

/*-------------------------------------------------------------------*/
/*!

 */
int
UDPSocket::readDatagram( char * buf,
                         const size_t len,
                         HostAddress * from )
{
    HostAddress::AddrType from_addr;
    socklen_t from_size = sizeof( HostAddress::AddrType );
    int n = ::recvfrom( fd(), buf, len, 0,
                        reinterpret_cast< struct sockaddr * >( &from_addr ),
                        &from_size );

    if ( n == -1 )
    {
        if ( errno == EWOULDBLOCK )
        {
            return 0;
        }

        std::perror( "recvfrom" );
        return -1;
    }

    if ( from )
    {
        from->setAddress( from_addr );
    }

    return n;
}

} // end namespace
