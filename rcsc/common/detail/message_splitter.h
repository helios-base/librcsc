// -*-c++-*-

/*!
  \file message_splitter.h
  \brief the splitter of the null-terminated messages of a TCP stream (not installed)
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

#ifndef RCSC_COMMON_DETAIL_MESSAGE_SPLITTER_H
#define RCSC_COMMON_DETAIL_MESSAGE_SPLITTER_H

// This header file is not installed. It does not use Boost.
// (docs/plan/2026-12-30-00_net-asio.md 4.4, S17)

#include <cstddef>
#include <deque>
#include <string>

namespace rcsc {

/*!
  \class MessageSplitter
  \brief splits the bytes of a TCP stream into the messages terminated by a
  null character.

  rcssserver ends each message by one null character on TCP. A newline is a
  part of a message. Empty messages are discarded. A message longer than the
  limit (the bytes before its terminator) is an error, whether it is complete
  or not, so the result does not depend on where the bytes are split.
  The bytes are searched only once.
*/
class MessageSplitter {
private:

    //! the limit of the length of a message, without the terminator
    const std::size_t M_max_message_size;

    //! the received bytes that are not split yet
    std::string M_buffer;

    //! the beginning of the incomplete message in M_buffer
    std::size_t M_start;

    //! the bytes before this position in M_buffer have been searched
    std::size_t M_scanned;

    //! the complete messages, without the terminators
    std::deque< std::string > M_messages;

    //! true after a message exceeds the limit
    bool M_overflow;

    // nocopyable
    MessageSplitter( const MessageSplitter & ) = delete;
    MessageSplitter & operator=( const MessageSplitter & ) = delete;

public:

    /*!
      \brief construct with the limit
      \param max_message_size the limit of the length of a message, without the terminator
     */
    explicit
    MessageSplitter( const std::size_t max_message_size );

    /*!
      \brief append the received bytes, and split the complete messages
      \param data the received bytes
      \param len the length of the data
      \return false if a message exceeds the limit (also in the later calls).
      The messages completed before it are kept.
     */
    bool append( const char * data,
                 const std::size_t len );

    /*!
      \brief check if a complete message is held
     */
    bool hasMessage() const
      {
          return ! M_messages.empty();
      }

    /*!
      \brief move the first complete message, without the terminator, to msg
      \param msg the message is set to this variable, if any
      \return false if there is no complete message
     */
    bool pop( std::string & msg );

    /*!
      \brief discard all the bytes and the messages, and clear the error
     */
    void clear();
};

}

#endif
