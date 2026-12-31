// -*-c++-*-

/*!
  \file tcp_connection.h
  \brief the messages on a TCP connection to rcssserver (not installed)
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

#ifndef RCSC_NET_DETAIL_TCP_CONNECTION_H
#define RCSC_NET_DETAIL_TCP_CONNECTION_H

// This header file is not installed.
// (docs/plan/2026-12-31-00_tcp-posix.md 4.3, D11, S2, S5, S6)

#include "message_splitter.h"

#include <rcsc/net/tcp_socket.h>

#include <chrono>
#include <csignal>
#include <cstddef>
#include <string>
#include <vector>

namespace rcsc {

/*!
  \class TCPConnection
  \brief the messages on a TCP connection to rcssserver.

  - send(): a command must end with one null character, and be 8191 bytes or
    shorter before it. A command with a newline is sent as it is, with a
    notice printed once. The command is written without waiting. If nothing
    is written, the command is dropped, and the connection is kept. If a part
    is written, or the write fails, sending stops ("send failed"). send()
    never closes the socket: the messages that are not read yet would be lost.
  - The receive (fill()): the bytes are read without waiting, up to a number
    of reads, and split by MessageSplitter. The end of the stream, a failure,
    and a message longer than the limit close the connection, after the bytes
    read before are given to the splitter. In "send failed", the connection is
    closed when all the received bytes are read.
  - receive() gives one complete message in each call. wait() returns 1 only
    when a complete message is held. isOpen() is false after the connection is
    closed and all the complete messages are given.

  A signal handler may call send() (e.g. "(bye)" of the agent's finalize())
  and end the program. A send() called in the middle of another send() returns
  -1 without writing, so that the two commands are not mixed: rcssserver takes
  the end of the connection as "(bye)". A signal handler must not call wait()
  and receive(). A handler that sends a command and returns is not supposed
  either: OnlineClient makes every command in the buffer of AbstractClient,
  which the command of the handler overwrites.
*/
class TCPConnection {
private:

    //! the socket. It is closed at the end of the connection.
    TCPSocket M_socket;

    //! the received bytes and the complete messages
    MessageSplitter M_splitter;

    //! the buffer of a read
    std::vector< char > M_read_buffer;

    //! not 0 after sending failed. The connection is closed by fill().
    volatile std::sig_atomic_t M_send_failed;

    //! not 0 during send()
    volatile std::sig_atomic_t M_sending;

    //! true after the notice of a command with a newline is printed
    bool M_newline_notified;

    // nocopyable
    TCPConnection( const TCPConnection & ) = delete;
    TCPConnection & operator=( const TCPConnection & ) = delete;

public:

    /*!
      \brief take a connected socket
      \param socket the socket. With a closed socket, isOpen() returns false,
      and the other functions return -1.
     */
    explicit
    TCPConnection( TCPSocket && socket );

    /*!
      \brief check if the connection is open, or a complete message is still held
     */
    bool isOpen() const
      {
          return M_socket.isOpen()
              || M_splitter.hasMessage();
      }

    /*!
      \brief wait for a complete message
      \param deadline the time limit
      \return 1: a complete message is held, 0: timeout, -1: the connection is
      closed without a complete message, or the wait failed (isOpen() is true)
     */
    int wait( const std::chrono::steady_clock::time_point & deadline );

    /*!
      \brief send a command without waiting
      \param data the command ending with one null character
      \param len the length of the command, including the null character
      \return len, or -1 if the command is not sent, or only a part of it is sent
     */
    int send( const char * data,
              const std::size_t len );

    /*!
      \brief receive a complete message without waiting
      \param msg the message without the terminator is set to this variable
      \return the length of the message, 0 if there is no complete message, or
      -1 if the connection is closed and there is no complete message
     */
    int receive( std::string & msg );

private:

    /*!
      \brief read the received bytes, and close the connection at its end
     */
    void fill();
};

}

#endif
