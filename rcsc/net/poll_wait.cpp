// -*-c++-*-

/*!
  \file poll_wait.cpp
  \brief the wait for a descriptor by poll() Source File.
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

#include "detail/poll_wait.h"

#include <cerrno>
#include <climits>
#include <cstdio> // perror()

#include <poll.h> // poll()

namespace rcsc {
namespace detail {

namespace {

/*!
  \brief get the time to the deadline for poll(). It is rounded up: a rest
  shorter than 1 ms would become 0, and the loop would spin until the deadline.
  \param deadline the time limit
  \return the time in milliseconds. 0 if the deadline has passed
*/
int
rest_msec( const std::chrono::steady_clock::time_point & deadline )
{
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    if ( deadline <= now )
    {
        return 0;
    }

    const std::chrono::milliseconds rest = std::chrono::ceil< std::chrono::milliseconds >( deadline - now );
    return ( rest.count() < INT_MAX
             ? static_cast< int >( rest.count() )
             : INT_MAX );
}

}

/*-------------------------------------------------------------------*/
/*!

*/
int
poll_descriptor( const int fd,
                 const short events,
                 const std::chrono::steady_clock::time_point & deadline )
{
    // poll() ignores a negative descriptor, and returns 0 after the timeout
    if ( fd < 0 )
    {
        errno = EBADF;
        return -1;
    }

    while ( true )
    {
        const int timeout_msec = rest_msec( deadline );

        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = events;
        pfd.revents = 0;

        const int ret = ::poll( &pfd, 1, timeout_msec );
        if ( ret < 0 )
        {
            return -1;
        }

        if ( 0 < ret )
        {
            if ( ( pfd.revents & POLLNVAL ) != 0 )
            {
                errno = EBADF;
                return -1;
            }
            return 1;
        }

        if ( timeout_msec == 0 )
        {
            return 0;
        }
        // The timeout, or a return before the deadline (e.g. a time longer
        // than INT_MAX). Look at the descriptor again.
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
int
wait_readable( const int fd,
               const std::chrono::steady_clock::time_point & deadline )
{
    const int ret = poll_descriptor( fd, POLLIN, deadline );
    if ( ret < 0 )
    {
        std::perror( "poll" );
    }
    return ret;
}

}
}
