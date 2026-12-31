// -*-c++-*-

/*!
  \file tcp_message_stream.h
  \brief the rules of the TCP connection shared by its implementations (not installed)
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

#ifndef RCSC_COMMON_DETAIL_TCP_MESSAGE_STREAM_H
#define RCSC_COMMON_DETAIL_TCP_MESSAGE_STREAM_H

// This header file is not installed. It does not use Boost.
// The two implementations of the TCP connection (client_transport_posix.cpp and
// client_transport_asio.cpp) share these rules, so that they return the same
// values and print the same lines for the same bytes and the same events.
// (docs/plan/2026-12-30-00_net-asio.md 4.4, S16-S18, S28)

#include "message_splitter.h"

#include <chrono>
#include <csignal>
#include <cstddef>
#include <string>
#include <vector>

namespace rcsc {

/*!
  \brief the time limit of connecting to the server by TCP (milliseconds),
  shared by the two implementations. (S15)
*/
extern const int TCP_CONNECT_TIMEOUT_MSEC;

/*!
  \brief the limit of the length of a message from the server on TCP, without
  its terminator. A longer message closes the connection. (S17)
*/
extern const std::size_t TCP_MAX_MESSAGE_SIZE;

/*!
  \brief the limit of the length of a command to the server on TCP, without
  its terminator. rcssserver closes the connection without notice for a longer
  command. (S16)
*/
constexpr std::size_t TCP_MAX_COMMAND_LENGTH = 8191;

/*!
  \brief print the failure of connecting to the server by TCP. When the server
  refused the connection, the line tells that the TCP ports of rcssserver are
  disabled by default. (S15)
  \param name the name of the implementation, e.g. "posix-tcp"
  \param hostname the host name of the server
  \param port the port number of the server
  \param reason the reason of the failure
  \param refused true if the server refused the connection
*/
void print_tcp_connect_failure( const char * name,
                                const char * hostname,
                                const int port,
                                const std::string & reason,
                                const bool refused );

/*!
  \class TCPMessageStream
  \brief the messages on a TCP connection to rcssserver.

  It decides the return values of send(), receive(), wait() and isOpen() of
  ClientTransport for TCP. The implementation gives the socket operations by
  TCPMessageStream::Socket: the non-blocking write and read, the wait, and the
  close.

  - send(): a command must end with one null character, and be 8191 bytes or
    shorter before it. A command with a newline is sent as it is, with a
    notice printed once. The command is written without waiting. If nothing
    is written, the command is dropped, and the connection is kept. If a part
    is written, or the write fails, sending stops ("send failed"). send()
    never closes the socket. A send() called by a signal handler in the
    middle of another send() (e.g. "(bye)" of the agent's finalize()) returns
    -1 without writing, so that the two commands are not mixed. rcssserver
    takes the end of the connection as "(bye)". (This class keeps its own
    states right. OnlineClient::sendMessage() makes every command in the
    buffer of AbstractClient, which a command of the signal handler
    overwrites, so the signal handler must end the program, as the programs
    of helios-base do. S11, S31)
  - The receive (fill()): the bytes are read without waiting, up to a number
    of reads, and split by MessageSplitter. The end of the stream, a failure,
    and a message longer than the limit close the connection, after the bytes
    read before are given to the splitter. In "send failed", the connection is
    closed when all the received bytes are read.
  - receive() gives one complete message in each call. wait() returns 1 only
    when a complete message is held. isOpen() is false after the connection is
    closed and all the complete messages are given.
*/
class TCPMessageStream {
public:

    //! the result of a socket operation
    enum class IOStatus {
        OK, //!< some bytes are written or read
        WOULD_BLOCK, //!< nothing can be written or read now
        END_OF_STREAM, //!< the server closed the connection (read)
        FAILURE, //!< the operation failed
    };

    /*!
      \class Socket
      \brief the socket operations given by the implementation
    */
    class Socket {
    protected:
        Socket() = default;
        ~Socket() = default;

    public:
        // nocopyable
        Socket( const Socket & ) = delete;
        Socket & operator=( const Socket & ) = delete;

        /*!
          \brief write the bytes without waiting. EINTR is retried.
          \param data the bytes
          \param len the length of the bytes
          \param written the number of the written bytes (OK)
          \param reason the reason of the failure (FAILURE)
          \return the result
        */
        virtual
        IOStatus write( const char * data,
                        const std::size_t len,
                        std::size_t & written,
                        std::string & reason ) = 0;

        /*!
          \brief read the bytes without waiting. EINTR is retried.
          \param buf the buffer
          \param len the size of the buffer
          \param n the number of the read bytes (OK)
          \param reason the reason of the failure (FAILURE)
          \return the result
        */
        virtual
        IOStatus read( char * buf,
                       const std::size_t len,
                       std::size_t & n,
                       std::string & reason ) = 0;

        /*!
          \brief wait until the socket can be read, or the deadline
          \param deadline the time limit
          \return 1: readable (including the end of the stream and a failure,
          found by the next read), 0: timeout, -1: the wait failed
        */
        virtual
        int waitReadable( const std::chrono::steady_clock::time_point & deadline ) = 0;

        /*!
          \brief close the socket
        */
        virtual
        void close() = 0;
    };

private:

    //! the name of the implementation, used in the printed lines
    const char * const M_name;

    //! the socket operations
    Socket & M_socket;

    //! the received bytes and the complete messages
    MessageSplitter M_splitter;

    //! the buffer of a read
    std::vector< char > M_read_buffer;

    // The states are read by a signal handler that calls sendMessage()
    // (docs/plan/2026-12-30-00_net-asio.md S11).

    //! not 0 after start(), until reset()
    volatile std::sig_atomic_t M_started;

    //! not 0 after the connection is closed
    volatile std::sig_atomic_t M_closed;

    //! not 0 after sending failed. The connection is closed by the next fill().
    volatile std::sig_atomic_t M_send_failed;

    //! not 0 during send(). A send() called by a signal handler in the
    //! middle of another send() writes nothing.
    volatile std::sig_atomic_t M_sending;

    //! true after the notice of a command with a newline is printed
    bool M_newline_notified;

public:

    /*!
      \brief construct with the socket operations
      \param name the name of the implementation, e.g. "posix-tcp"
      \param socket the socket operations, used after start(). It must outlive
      this object: the owner declares it before this object. (S32)
     */
    TCPMessageStream( const char * name,
                      Socket & socket );

    // nocopyable
    TCPMessageStream( const TCPMessageStream & ) = delete;
    TCPMessageStream & operator=( const TCPMessageStream & ) = delete;

    /*!
      \brief start the stream on a new connection
     */
    void start();

    /*!
      \brief forget the connection: isOpen() returns false, and the other
      functions return -1. The socket is not closed by this function.
     */
    void reset();

    /*!
      \brief check if the connection is open, or a complete message is still held
     */
    bool isOpen() const;

    /*!
      \brief check if the connection is closed (a complete message may still be held)
     */
    bool isClosed() const
      {
          return M_closed != 0;
      }

    /*!
      \brief wait for a complete message
      \param msec the time limit in milliseconds. 0 or less is treated as 1.
      \return 1: a complete message is held, 0: timeout, -1: the connection is
      closed without a complete message, or the wait failed
     */
    int wait( const int msec );

    /*!
      \brief send a command
      \param data the command ending with one null character
      \param len the length of the command, including the null character
      \return len, or -1 (including a call in the middle of another send())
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

    /*!
      \brief record that the connection is closed, and close the socket
     */
    void closeConnection();
};

}

#endif
