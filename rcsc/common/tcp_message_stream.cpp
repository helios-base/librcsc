// -*-c++-*-

/*!
  \file tcp_message_stream.cpp
  \brief the rules of the TCP connection shared by its implementations Source File.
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

#include "detail/tcp_message_stream.h"

#include <cstring>
#include <iostream>
#include <string>

namespace rcsc {

/*!
  \brief 5 seconds, the same as server_wait_seconds of the agents by default.
  (docs/plan/2026-12-30-00_net-asio.md S15)
*/
const int TCP_CONNECT_TIMEOUT_MSEC = 5000;

/*!
  \brief 1 MiB, the same as soccerwindow2. (S17)
*/
const std::size_t TCP_MAX_MESSAGE_SIZE = 1024 * 1024;

namespace {

//! the size of the buffer of a read
constexpr std::size_t READ_BUFFER_SIZE = 8192;

//! the number of the reads in a call of fill(). The rest is read by the next call.
constexpr int READ_COUNT_LIMIT = 16;

/*!
  \brief print a line to the standard error by one output operation, so that
  it is not mixed with the output of the other agents written into the same
  file at the same time (e.g. when the server ends)
  \param name the name of the implementation
  \param text the line without the name and the newline
*/
void
print_line( const char * name,
            const std::string & text )
{
    std::cerr << ( std::string( "(" ) + name + ") " + text + '\n' ) << std::flush;
}

/*!
  \class SendingMark
  \brief sets a mark during a scope, and clears it at every exit
*/
class SendingMark {
private:
    volatile std::sig_atomic_t & M_mark;

public:
    explicit SendingMark( volatile std::sig_atomic_t & mark )
        : M_mark( mark )
      {
          M_mark = 1;
      }

    ~SendingMark()
      {
          M_mark = 0;
      }

    // nocopyable
    SendingMark( const SendingMark & ) = delete;
    SendingMark & operator=( const SendingMark & ) = delete;
};

}

/*-------------------------------------------------------------------*/
/*!

 */
void
print_tcp_connect_failure( const char * name,
                           const char * hostname,
                           const int port,
                           const std::string & reason,
                           const bool refused )
{
    // one output operation for one line, so that it is not mixed with the
    // output of the other agents
    std::string line = std::string( "(" ) + name + ") failed to connect to the server ["
        + ( hostname ? hostname : "" ) + ":" + std::to_string( port ) + "]: " + reason + ".";
    if ( refused )
    {
        line += " The TCP ports of rcssserver are disabled by default."
            " Set server::tcp_port (players), server::tcp_olcoach_port (coach)"
            " or server::tcp_coach_port (trainer) of rcssserver, and give the port by --port.";
    }
    line += '\n';
    std::cerr << line << std::flush;
}

/*-------------------------------------------------------------------*/
/*!

 */
TCPMessageStream::TCPMessageStream( const char * name,
                                    Socket & socket )
    : M_name( name ),
      M_socket( socket ),
      M_splitter( TCP_MAX_MESSAGE_SIZE ),
      M_read_buffer( READ_BUFFER_SIZE ),
      M_started( 0 ),
      M_closed( 0 ),
      M_send_failed( 0 ),
      M_sending( 0 ),
      M_newline_notified( false )
{

}

/*-------------------------------------------------------------------*/
/*!

 */
void
TCPMessageStream::start()
{
    M_splitter.clear();
    M_started = 1;
    M_closed = 0;
    M_send_failed = 0;
    M_newline_notified = false;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
TCPMessageStream::reset()
{
    M_splitter.clear();
    M_started = 0;
    M_closed = 0;
    M_send_failed = 0;
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
TCPMessageStream::isOpen() const
{
    return M_started
        && ( ! M_closed
             || M_splitter.hasMessage() );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPMessageStream::wait( const int msec )
{
    if ( M_splitter.hasMessage() )
    {
        return 1;
    }

    if ( ! M_started
         || M_closed )
    {
        return -1;
    }

    if ( M_send_failed )
    {
        // read the bytes that have arrived, and close the connection
        fill();
        if ( M_splitter.hasMessage() )
        {
            return 1;
        }
        if ( M_closed )
        {
            return -1;
        }
    }

    // OnlineClient passes 10 or more (AbstractClient::setIntervalMSec()).
    const int wait_msec = ( 1 <= msec ? msec : 1 );
    const std::chrono::steady_clock::time_point deadline
        = std::chrono::steady_clock::now() + std::chrono::milliseconds( wait_msec );

    while ( true )
    {
        const int ret = M_socket.waitReadable( deadline );
        if ( ret < 0 )
        {
            // the wait itself failed: the connection is kept (S18)
            return -1;
        }

        if ( ret == 0 )
        {
            return 0;
        }

        fill();
        if ( M_splitter.hasMessage() )
        {
            return 1;
        }
        if ( M_closed )
        {
            return -1;
        }
        // a part of a message: wait until the same deadline (S17)
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPMessageStream::send( const char * data,
                        const std::size_t len )
{
    if ( M_sending )
    {
        // called by a signal handler in the middle of another send().
        // Writing now would put this command inside the other. (S11, S31)
        return -1;
    }

    // set before the states are checked: a send() by a signal handler that
    // ran before this line has finished, and its result is seen below
    const SendingMark mark( M_sending );

    if ( ! M_started
         || M_closed
         || M_send_failed )
    {
        return -1;
    }

    // one null character at the end, and none before it
    if ( len == 0
         || data[len - 1] != '\0'
         || std::memchr( data, '\0', len - 1 ) )
    {
        print_line( M_name,
                    "a command is not sent: it must end with one"
                    " null character, and must not contain another (e.g. compressed data)." );
        return -1;
    }

    if ( TCP_MAX_COMMAND_LENGTH < len - 1 )
    {
        print_line( M_name,
                    "a command longer than " + std::to_string( TCP_MAX_COMMAND_LENGTH )
                    + " bytes is not sent. length=" + std::to_string( len - 1 ) );
        return -1;
    }

    if ( ! M_newline_notified
         && std::memchr( data, '\n', len - 1 ) )
    {
        M_newline_notified = true;
        print_line( M_name,
                    "a command contains a newline, which rcssserver"
                    " takes as the end of a command on TCP. It is sent as it is."
                    " (printed once)" );
    }

    std::size_t written = 0;
    while ( written < len )
    {
        std::size_t n = 0;
        std::string reason;
        const IOStatus status = M_socket.write( data + written, len - written, n, reason );

        if ( status == IOStatus::OK )
        {
            written += n;
            continue;
        }

        if ( status == IOStatus::WOULD_BLOCK )
        {
            if ( written == 0 )
            {
                // the command is dropped, as a UDP datagram that cannot be sent.
                // The connection is kept.
                return -1;
            }

            // the rest of the command cannot follow: the terminators of the
            // later commands would be broken
            M_send_failed = 1;
            print_line( M_name,
                        "a part of a command is sent, and the rest cannot be."
                        " No more commands are sent on this connection." );
            return -1;
        }

        // e.g. a write after the server closed the connection. The socket is
        // closed by the next fill(), after the received messages are read. (S16, S18)
        M_send_failed = 1;
        print_line( M_name,
                    "failed to send a command: " + reason + "."
                    + " No more commands are sent on this connection." );
        return -1;
    }

    return static_cast< int >( len );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
TCPMessageStream::receive( std::string & msg )
{
    if ( ! M_started )
    {
        return -1;
    }

    if ( ! M_splitter.hasMessage() )
    {
        fill();
    }

    if ( M_splitter.pop( msg ) )
    {
        return static_cast< int >( msg.size() );
    }

    return ( M_closed ? -1 : 0 );
}

/*-------------------------------------------------------------------*/
/*!

 */
void
TCPMessageStream::fill()
{
    if ( ! M_started
         || M_closed )
    {
        return;
    }

    for ( int i = 0; i < READ_COUNT_LIMIT; ++i )
    {
        std::size_t n = 0;
        std::string reason;
        const IOStatus status = M_socket.read( M_read_buffer.data(), M_read_buffer.size(), n, reason );

        switch ( status ) {
        case IOStatus::OK:
            if ( ! M_splitter.append( M_read_buffer.data(), n ) )
            {
                print_line( M_name,
                            "a message from the server is longer than "
                            + std::to_string( TCP_MAX_MESSAGE_SIZE ) + " bytes. The connection is closed." );
                closeConnection();
                return;
            }
            break;
        case IOStatus::WOULD_BLOCK:
            if ( M_send_failed )
            {
                // all the received bytes are read (S16, S18)
                closeConnection();
            }
            return;
        case IOStatus::END_OF_STREAM:
            closeConnection();
            return;
        case IOStatus::FAILURE:
        default:
            print_line( M_name,
                        "failed to receive: " + reason + "."
                        + " The connection is closed." );
            closeConnection();
            return;
        }
    }

    // the limit of the reads: the rest is read by the next call
}

/*-------------------------------------------------------------------*/
/*!

 */
void
TCPMessageStream::closeConnection()
{
    // recorded before closing: a signal handler that interrupts the close
    // finds the connection closed (S11)
    M_closed = 1;
    M_socket.close();
}

}
