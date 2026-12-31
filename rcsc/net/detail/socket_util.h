// -*-c++-*-

/*!
  \file socket_util.h
  \brief the functions shared by the socket classes: the resolution of a host
  name and the setup of a descriptor. This header file is not installed.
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

#ifndef RCSC_NET_DETAIL_SOCKET_UTIL_H
#define RCSC_NET_DETAIL_SOCKET_UTIL_H

// These functions print nothing. The callers print the errors.
// (docs/plan/2026-12-31-00_tcp-posix.md 4.2, S15)

#include <rcsc/net/host_address.h>

#include <string>

namespace rcsc {
namespace detail {

/*!
  \brief make the IPv4 address of a remote host
  \param hostname the host name or the address (e.g. "127.0.0.1")
  \param port the port number
  \param addr the address is set to this variable
  \param reason the reason of the failure is set to this variable
  \return true if successful. false if the name is null or empty, or cannot be
  resolved to an IPv4 address

  The first address is used. There is no time limit of the resolution.
*/
bool
resolve_ipv4_address( const char * hostname,
                      const HostAddress::PortNumber port,
                      struct sockaddr_in * addr,
                      std::string * reason );

/*!
  \brief set close-on-exec and non-blocking to a descriptor
  \param fd the descriptor
  \return true if successful. false on failure, with errno
*/
bool
setup_descriptor( const int fd );

}
}

#endif
