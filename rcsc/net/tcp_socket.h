// -*-c++-*-

/*!
  \file tcp_socket.h
  \brief TCP connection socket class Header File.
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

#ifndef RCSC_NET_TCP_SOCKET_H
#define RCSC_NET_TCP_SOCKET_H

#include <csignal>
#include <cstddef>
#include <string>

namespace rcsc {

/*!
  \class TCPSocket
  \brief TCP/IP connection socket class

  The socket is closed on exec, and non-blocking. write() and read() never
  wait, and a write to a closed connection does not raise SIGPIPE. The
  functions print nothing: the caller prints the errors.
  (docs/plan/2026-12-31-00_tcp-posix.md 4.3, S4, S14)
*/
class TCPSocket final {
public:

    /*!
      \enum Result
      \brief the result of write() and read()
    */
    enum class Result {
        OK, //!< some bytes are written or read
        WOULD_BLOCK, //!< nothing can be written or read now
        END_OF_STREAM, //!< the peer closed the connection (only read())
        FAILURE, //!< the operation failed. The reason is in errno.
    };

    /*!
      \struct ConnectFailure
      \brief why connect() failed
    */
    struct ConnectFailure {
        bool refused_; //!< true if the peer refused the connection
        std::string reason_; //!< the reason as a text, without a period and a newline
    };

private:

    //! socket file descriptor. -1 if the socket is closed. A signal handler may read it.
    volatile std::sig_atomic_t M_fd;

    // nocopyable
    TCPSocket( const TCPSocket & ) = delete;
    TCPSocket & operator=( const TCPSocket & ) = delete;
    TCPSocket & operator=( TCPSocket && ) = delete;

public:

    /*!
      \brief connect to the first IPv4 address of a host, within a time limit
      \param hostname remote host name (or IP address)
      \param port port number of the remote host, in [0, 65535]
      \param timeout_msec the time limit in milliseconds. The time to resolve
      the host name is not included.
      \param failure the reason is set to this variable if the connection
      fails. It must not be null.
      \return the connected socket, or a closed socket on failure
    */
    static
    TCPSocket connect( const char * hostname,
                       const int port,
                       const int timeout_msec,
                       ConnectFailure * failure );

    /*!
      \brief make a closed socket
    */
    TCPSocket();

    /*!
      \brief take the ownership of a stream socket, and set close-on-exec and
      non-blocking to it. If they cannot be set, the descriptor is closed, and
      errno has the reason.
      \param fd the descriptor of the socket
    */
    explicit
    TCPSocket( const int fd );

    /*!
      \brief move the descriptor
      \param other the moved socket. It becomes a closed socket.
    */
    TCPSocket( TCPSocket && other ) noexcept;

    /*!
      \brief destructor. close socket automatically
    */
    ~TCPSocket();

    /*!
      \brief returns socket file descriptor
      \return socket file descriptor, or -1 if the socket is closed
    */
    int fd() const
      {
          return M_fd;
      }

    /*!
      \brief check if socket is opened or not.
      \return true if socket has the valid file descripter.
    */
    bool isOpen() const
      {
          return M_fd != -1;
      }

    /*!
      \brief close socket. Nothing is done if it is already closed.
    */
    void close();

    /*!
      \brief write the bytes as many as possible, without waiting
      \param data the pointer to the data to be sent
      \param len the length of data
      \param written the number of the written bytes is set to this variable. 0
      unless the result is OK. It may be less than len.
      \return OK, WOULD_BLOCK, or FAILURE
    */
    Result write( const char * data,
                  const std::size_t len,
                  std::size_t * written );

    /*!
      \brief read the bytes that have arrived, without waiting
      \param buf buffer to receive data
      \param len the size of the buffer. It must be 1 or more.
      \param n the number of the read bytes is set to this variable. 0 unless
      the result is OK.
      \return OK, WOULD_BLOCK, END_OF_STREAM, or FAILURE
    */
    Result read( char * buf,
                 const std::size_t len,
                 std::size_t * n );

};

} // end namespace

#endif
