// -*-c++-*-

/*!
  \file tcp_connection.cpp
  \brief the messages on a TCP connection to rcssserver Source File.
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

#include "detail/tcp_connection.h"

#include "detail/poll_wait.h"

#include <cerrno>
#include <cstring> // memchr(), strerror()
#include <iostream>
#include <utility>

namespace rcsc {

namespace {

/*!
  \brief the limit of the length of a message from the server, without its
  terminator. 1 MiB, the same as soccerwindow2. rcssserver has no limit.
*/
constexpr std::size_t MAX_MESSAGE_SIZE = 1024 * 1024;

/*!
  \brief the limit of the length of a command, without its terminator.
  rcssserver closes the connection without notice for a longer command.
*/
constexpr std::size_t MAX_COMMAND_LENGTH = 8191;

//! the size of the buffer of a read
constexpr std::size_t READ_BUFFER_SIZE = 8192;

//! the number of the reads in a call of fill(). The rest is read by the next call.
constexpr int READ_COUNT_LIMIT = 16;

/*!
  \brief print a line to the standard error by one output operation, so that
  it is not mixed with the output of the other agents written into the same
  file at the same time (e.g. when the server ends)
  \param text the line without the name of the class and the newline
*/
void
print_line( const std::string & text )
{
    std::cerr << ( "(TCPConnection) " + text + '\n' ) << std::flush;
}

/*!
  \class SendingMark
  \brief sets a mark during a scope, and clears it at every exit
*/
class SendingMark {
private:
    volatile std::sig_atomic_t & M_mark;

    // nocopyable
    SendingMark( const SendingMark & ) = delete;
    SendingMark & operator=( const SendingMark & ) = delete;

public:
    explicit
    SendingMark( volatile std::sig_atomic_t & mark )
        : M_mark( mark )
      {
          M_mark = 1;
      }

    ~SendingMark()
      {
          M_mark = 0;
      }
};

}

/*-------------------------------------------------------------------*/
/*!

 */
TCPConnection::TCPConnection( TCPSocket && socket )
    : M_socket( std::move( socket ) ),
      M_splitter( MAX_MESSAGE_SIZE ),
      M_read_buffer( READ_BUFFER_SIZE ),
      M_send_failed( 0 ),
      M_sending( 0 ),
      M_newline_notified( false )
{

}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPConnection::wait( const std::chrono::steady_clock::time_point & deadline )
{
    if ( M_send_failed
         && ! M_splitter.hasMessage() )
    {
        // read the bytes that have arrived, and close the connection
        fill();
    }

    while ( true )
    {
        if ( M_splitter.hasMessage() )
        {
            return 1;
        }

        if ( ! M_socket.isOpen() )
        {
            return -1;
        }

        const int ret = detail::wait_readable( M_socket.fd(), deadline );
        if ( ret <= 0 )
        {
            // Timeout, or the wait itself failed. The connection is kept.
            return ret;
        }

        // If only a part of a message has arrived, wait until the same deadline.
        fill();
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPConnection::send( const char * data,
                     const std::size_t len )
{
    if ( M_sending )
    {
        // called by a signal handler in the middle of another send().
        // Writing now would put this command inside the other.
        return -1;
    }

    // set before the states are checked: a send() by a signal handler that
    // ran before this line has finished, and its result is seen below
    const SendingMark mark( M_sending );

    if ( M_send_failed
         || ! M_socket.isOpen() )
    {
        return -1;
    }

    // one null character at the end, and none before it
    if ( len == 0
         || data[len - 1] != '\0'
         || std::memchr( data, '\0', len - 1 ) )
    {
        print_line( "a command is not sent: it must end with one"
                    " null character, and must not contain another (e.g. compressed data)." );
        return -1;
    }

    if ( MAX_COMMAND_LENGTH < len - 1 )
    {
        print_line( "a command longer than " + std::to_string( MAX_COMMAND_LENGTH )
                    + " bytes is not sent. length=" + std::to_string( len - 1 ) );
        return -1;
    }

    if ( ! M_newline_notified
         && std::memchr( data, '\n', len - 1 ) )
    {
        M_newline_notified = true;
        print_line( "a command contains a newline, which rcssserver"
                    " takes as the end of a command on TCP. It is sent as it is."
                    " (printed once)" );
    }

    std::size_t total = 0;
    while ( total < len )
    {
        std::size_t written = 0;
        const TCPSocket::Result result = M_socket.write( data + total, len - total, &written );

        if ( result == TCPSocket::Result::OK )
        {
            total += written;
            continue;
        }

        if ( result == TCPSocket::Result::WOULD_BLOCK )
        {
            if ( total == 0 )
            {
                // the command is dropped, as a UDP datagram that cannot be sent.
                // The connection is kept.
                return -1;
            }

            // the rest of the command cannot follow: the terminators of the
            // later commands would be broken
            M_send_failed = 1;
            print_line( "a part of a command is sent, and the rest cannot be."
                        " No more commands are sent on this connection." );
            return -1;
        }

        // e.g. a write after the server closed the connection. The socket is
        // closed by the next fill(), after the received messages are read.
        const int err = errno;
        M_send_failed = 1;
        print_line( std::string( "failed to send a command: " ) + std::strerror( err ) + "."
                    " No more commands are sent on this connection." );
        return -1;
    }

    return static_cast< int >( len );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPConnection::receive( std::string & msg )
{
    if ( ! M_splitter.hasMessage() )
    {
        fill();
    }

    if ( M_splitter.pop( msg ) )
    {
        return static_cast< int >( msg.size() );
    }

    return ( M_socket.isOpen() ? 0 : -1 );
}

/*-------------------------------------------------------------------*/
/*!

 */
void
TCPConnection::fill()
{
    if ( ! M_socket.isOpen() )
    {
        return;
    }

    for ( int i = 0; i < READ_COUNT_LIMIT; ++i )
    {
        std::size_t n = 0;
        const TCPSocket::Result result = M_socket.read( M_read_buffer.data(), M_read_buffer.size(), &n );
        const int err = errno;

        switch ( result ) {
        case TCPSocket::Result::OK:
            if ( ! M_splitter.append( M_read_buffer.data(), n ) )
            {
                print_line( "a message from the server is longer than "
                            + std::to_string( MAX_MESSAGE_SIZE ) + " bytes. The connection is closed." );
                M_socket.close();
                return;
            }
            break;
        case TCPSocket::Result::WOULD_BLOCK:
            if ( M_send_failed )
            {
                // all the received bytes are read
                M_socket.close();
            }
            return;
        case TCPSocket::Result::END_OF_STREAM:
            M_socket.close();
            return;
        case TCPSocket::Result::FAILURE:
        default:
            // The system of the server resets the connection if the server
            // closed it before reading all the commands. This occurs at the end
            // of a usual game, so it is taken as END_OF_STREAM.
            if ( err != ECONNRESET )
            {
                print_line( std::string( "failed to receive: " ) + std::strerror( err ) + "."
                            " The connection is closed." );
            }
            M_socket.close();
            return;
        }
    }

    // the limit of the reads: the rest is read by the next call
}

}
