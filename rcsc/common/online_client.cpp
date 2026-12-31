// -*-c++-*-

/*!
  \file online_client.cpp
  \brief standard soccer client class Source File.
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

#include "online_client.h"

#include "soccer_agent.h"

#include <rcsc/net/detail/poll_wait.h>
#include <rcsc/net/detail/tcp_connection.h>
#include <rcsc/net/tcp_socket.h>
#include <rcsc/net/udp_socket.h>

#include <chrono>
#include <iostream>
#include <cstring>
#include <cassert>
#include <cctype>

namespace rcsc {

namespace {

/*!
  \brief the time limit of connecting to the server by TCP. 5 seconds, the same
  as server_wait_seconds of the agents by default.
*/
constexpr int TCP_CONNECT_TIMEOUT_MSEC = 5000;

/*!
  \brief get the lower case of the name
*/
std::string
to_lower( const std::string & name )
{
    std::string lower;
    lower.reserve( name.size() );
    for ( const char c : name )
    {
        lower += static_cast< char >( std::tolower( static_cast< unsigned char >( c ) ) );
    }
    return lower;
}

}

/*-------------------------------------------------------------------*/
/*!

 */
OnlineClient::OnlineClient()
    : OnlineClient( "udp" )
{

}

/*-------------------------------------------------------------------*/
/*!

 */
OnlineClient::OnlineClient( const std::string & transport )
    : AbstractClient(),
      M_transport_name( to_lower( transport ) ),
      M_compression_notified( false )
{

}

/*-------------------------------------------------------------------*/
/*!

 */
bool
OnlineClient::isSupportedTransport( const std::string & name )
{
    const std::string lower = to_lower( name );
    return lower == "udp"
        || lower == "tcp";
}

/*-------------------------------------------------------------------*/
/*!

 */
OnlineClient::~OnlineClient()
{
    if ( M_offline_out.is_open() )
    {
        M_offline_out.flush();
        M_offline_out.close();
    }
    // std::cerr << "delete OnlineClient" << std::endl;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
OnlineClient::run( SoccerAgent * agent )
{
    assert( agent );

    if ( ! handleStart( agent )
         || ! isServerAlive() )
    {
        handleExit( agent );
        return;
    }

    int timeout_count = 0;
    int waited_msec = 0;

    while ( isServerAlive() )
    {
        const int ret = waitMessage( std::chrono::steady_clock::now()
                                     + std::chrono::milliseconds( intervalMSec() ) );
        if ( ret < 0 )
        {
            // The TCP connection has ended, or the wait failed, or there is no
            // connection. The failure of the wait is already printed. A signal
            // also ends the loop (EINTR).
            checkConnection();
            break;
        }
        else if ( ret == 0 )
        {
            // no meesage. timeout.
            waited_msec += intervalMSec();
            ++timeout_count;
            handleTimeout( agent, timeout_count, waited_msec );
        }
        else
        {
            // received message, reset wait time
            waited_msec = 0;
            timeout_count = 0;
            handleMessage( agent );
        }
    }

    handleExit( agent );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
OnlineClient::waitMessage( const std::chrono::steady_clock::time_point & deadline )
{
    // The connection is read in every call: a handler of run() may call connectTo().
    if ( M_udp_socket )
    {
        return detail::wait_readable( M_udp_socket->fd(), deadline );
    }

    if ( M_tcp_connection )
    {
        return M_tcp_connection->wait( deadline );
    }

    // not connected: the agent called setServerAlive( true ) without connectTo()
    return -1;
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
OnlineClient::connectTo( const char * hostname,
                         const int port )
{
    if ( M_transport_name == "udp" )
    {
        return connectByUDP( hostname, port );
    }

    if ( M_transport_name == "tcp" )
    {
        return connectByTCP( hostname, port );
    }

    // unknown transport
    std::cerr << ( "(OnlineClient::connectTo) ***ERROR*** unknown transport ["
                   + M_transport_name + "]. Set udp or tcp.\n" ) << std::flush;
    setServerAlive( false );
    return false;
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
OnlineClient::connectByUDP( const char * hostname,
                            const int port )
{
    M_udp_socket = std::make_shared< UDPSocket >( hostname, port );

    if ( ! M_udp_socket
         || M_udp_socket->fd() == -1 )
    {
        std::cerr << "(OnlineClinet::connectTo) Failed to create connection."
                  << std::endl;
        setServerAlive( false );
        return false;
    }

    M_udp_init_address = M_udp_socket->peerAddress();
    M_udp_server_address = M_udp_init_address;

    setServerAlive( true );
    return true;
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
OnlineClient::connectByTCP( const char * hostname,
                            const int port )
{
    M_tcp_connection.reset(); // close the previous connection

    // The connection is kept even if it is closed: the later sendMessage() and
    // receiveMessage() return -1, as with a closed UDP socket.
    TCPSocket::ConnectFailure failure;
    M_tcp_connection
        = std::make_shared< TCPConnection >( TCPSocket::connect( hostname, port,
                                                                 TCP_CONNECT_TIMEOUT_MSEC,
                                                                 &failure ) );

    if ( ! M_tcp_connection->isOpen() )
    {
        // printed by one output operation, so that it is not mixed with the
        // output of the other agents
        std::string line = std::string( "(OnlineClient) failed to connect to the server by TCP [" )
            + ( hostname ? hostname : "" ) + ":" + std::to_string( port ) + "]: " + failure.reason_ + ".";
        if ( failure.refused_ )
        {
            line += " The TCP ports of rcssserver are disabled by default."
                " Set server::tcp_port (players), server::tcp_olcoach_port (coach)"
                " or server::tcp_coach_port (trainer) of rcssserver, and give the port by --port.";
        }
        line += '\n';
        std::cerr << line << std::flush;

        setServerAlive( false );
        return false;
    }

    setServerAlive( true );
    return true;
}

/*-------------------------------------------------------------------*/
/*!

 */
int
OnlineClient::sendMessage( const char * msg )
{
    if ( M_udp_socket )
    {
        compress( msg );

        if ( M_sent_message.empty() )
        {
            return 0;
        }

        return M_udp_socket->writeDatagram( M_sent_message.data(),
                                            M_sent_message.length(),
                                            M_udp_server_address );
    }

    if ( M_tcp_connection )
    {
        disableCompression();
        compress( msg );

        const int n = M_tcp_connection->send( M_sent_message.data(),
                                              M_sent_message.length() );
        if ( n < 0 )
        {
            checkConnection();
        }
        return n;
    }

    // not connected
    return 0;
}

/*-------------------------------------------------------------------*/
/*!

 */
int
OnlineClient::receiveMessage()
{
    if ( M_udp_socket )
    {
        static char msg[MAX_MESG];

        HostAddress from;
        const int n = M_udp_socket->readDatagram( msg, MAX_MESG, &from );
        if ( 0 < n )
        {
            // The server replies to an accepted init command from the port dedicated to this
            // client, and accepts the later commands only there. The server sends from the
            // initial port only the replies to the rejected init commands. A message from the
            // initial port must not switch the destination back to it.
            // (docs/plan/2026-12-21-00_maintenance.md 4.1, S2;
            //  docs/plan/2026-12-31-00_tcp-posix.md 2.1)
            if ( ! from.equals( M_udp_init_address ) )
            {
                M_udp_server_address = from;
            }

            decompress( msg, n );

            if ( M_offline_out.is_open() )
            {
                M_offline_out << M_received_message << '\n';
            }
        }
        return n;
    }

    if ( M_tcp_connection )
    {
        disableCompression();

        std::string msg;
        const int n = M_tcp_connection->receive( msg );
        if ( n < 0 )
        {
            checkConnection();
        }
        else if ( 0 < n )
        {
            decompress( msg.data(), n );

            if ( M_offline_out.is_open() )
            {
                M_offline_out << M_received_message << '\n';
            }
        }
        return n;
    }

    // not connected
    return 0;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
OnlineClient::checkConnection()
{
    // The server does not tell that it closes the connection. The line is
    // printed only when the server was regarded as alive: not after the agent
    // ended the game by itself (e.g. after "(bye)"). It does not contain the
    // words "error" and "unsupported", which the scripts that check the games
    // of the teams take as a failure. It is written by one output operation,
    // because all the agents print it at the same time when the server ends.
    // (docs/plan/2026-12-31-00_tcp-posix.md 4.3, S6, S8)
    if ( M_tcp_connection
         && ! M_tcp_connection->isOpen() )
    {
        if ( isServerAlive() )
        {
            std::cerr << "(OnlineClient) the connection to the server has ended.\n" << std::flush;
        }
        setServerAlive( false );
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
void
OnlineClient::disableCompression()
{
    // Compressed data contains null characters, which break the messages
    // terminated by a null character. rcssserver does not accept the
    // compression on any connection now. (S7 of the same plan)
    if ( 0 < compressionLevel() )
    {
        if ( ! M_compression_notified )
        {
            M_compression_notified = true;
            std::cerr << "(OnlineClient) the compression is not used on TCP."
                " The compression level is set to 0.\n" << std::flush;
        }
        setCompressionLevel( 0 );
    }
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
OnlineClient::openOfflineLog( const std::string & filepath )
{
    M_offline_out.close();
    M_offline_out.open( filepath.c_str() );

    if ( ! M_offline_out.is_open() )
    {
        return false;
    }

    if ( ! M_received_message.empty() )
    {
        M_offline_out << M_received_message << std::endl;
    }

    return true;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
OnlineClient::printOfflineThink()
{
    if ( M_offline_out.is_open() )
    {
        M_offline_out << "(think)" << std::endl;
    }
}

}
