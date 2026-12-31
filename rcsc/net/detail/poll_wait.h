// -*-c++-*-

/*!
  \file poll_wait.h
  \brief the wait for a descriptor by poll(). This header file is not installed.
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

#ifndef RCSC_NET_DETAIL_POLL_WAIT_H
#define RCSC_NET_DETAIL_POLL_WAIT_H

// (docs/plan/2026-12-31-00_tcp-posix.md 4.2, S3)

#include <chrono>

namespace rcsc {
namespace detail {

/*!
  \brief wait for the events of a descriptor until the deadline, by poll()
  \param fd the descriptor. There is no limit of its number, unlike select().
  \param events the events to wait for (POLLIN, POLLOUT)
  \param deadline the time limit
  \retval 1 an event occurred. POLLHUP and POLLERR are included: the next
  operation of the descriptor finds them.
  \retval 0 timeout
  \retval -1 failure, with errno. EINTR if a signal is caught, and EBADF if the
  descriptor is negative or not open.

  The descriptor is checked at least once, even if the deadline has passed.
  This function prints nothing.
*/
int
poll_descriptor( const int fd,
                 const short events,
                 const std::chrono::steady_clock::time_point & deadline );

/*!
  \brief wait until a descriptor can be read, or the deadline. The wait of
  rcsc::OnlineClient::run().
  \param fd the descriptor
  \param deadline the time limit
  \return the result of poll_descriptor(). The failure, including EINTR, is
  printed to the standard error.
*/
int
wait_readable( const int fd,
               const std::chrono::steady_clock::time_point & deadline );

}
}

#endif
