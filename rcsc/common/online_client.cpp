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
#include "detail/client_transport.h"

#include <iostream>
#include <cassert>
#include <cctype>

namespace rcsc {

namespace {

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
    : AbstractClient(),
      M_transport_name( "udp" ),
      M_compression_notified( false )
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
    return ( lower == "udp"
             || lower == "tcp" );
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

    // The transport is read in every iteration: a handler may call connectTo().
    while ( M_transport
            && isServerAlive() )
    {
        // 1: a message can be received, 0: timeout, -1: failure
        // (the POSIX implementation prints the error of poll()), or the end
        // of the TCP connection without a message to receive
        const int ret = M_transport->wait( intervalMSec() );
        if ( ret < 0 )
        {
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
bool
OnlineClient::connectTo( const char * hostname,
                         const int port )
{
    if ( ! isSupportedTransport( M_transport_name ) )
    {
        std::cerr << "(OnlineClient::connectTo) ***ERROR*** unknown transport ["
                  << M_transport_name << "]. Set udp or tcp." << std::endl;
        M_transport.reset();
        setServerAlive( false );
        return false;
    }

    // The transport is kept even if open() fails: the later sendMessage()
    // returns -1, as before the transports.
    M_transport = ClientTransport::create( M_transport_name );

    if ( ! M_transport
         || ! M_transport->open( hostname, port ) )
    {
        std::cerr << "(OnlineClinet::connectTo) Failed to create connection."
                  << std::endl;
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
    if ( ! M_transport )
    {
        return 0;
    }

    disableCompressionOnTCP();

    compress( msg );

    if ( ! M_sent_message.empty() )
    {
        const int n = M_transport->send( M_sent_message.data(),
                                         M_sent_message.length() );
        if ( n < 0 )
        {
            checkConnection();
        }
        return n;
    }

    return 0;

    // std::cerr << "send [" << msg << "0]" << endl;
    // if the length of message is the result of only strlen,
    // server will reply "(warning message_not_null_terminated)"
    // return M_socket->send( msg, std::strlen( msg ) + 1 );
}

/*-------------------------------------------------------------------*/
/*!

 */
int
OnlineClient::receiveMessage()
{
    if ( ! M_transport )
    {
        return 0;
    }

    disableCompressionOnTCP();

    // The UDP transport switches the destination to the port dedicated to
    // this client. (ClientTransport in rcsc/common/client_transport_posix.cpp
    // and client_transport_asio.cpp)
    const int n = M_transport->receive( M_receive_buffer );

    if ( 0 < n )
    {
        decompress( M_receive_buffer.data(), n );

        if ( M_offline_out.is_open() )
        {
            M_offline_out << M_received_message << '\n';
        }
    }
    else if ( n < 0 )
    {
        checkConnection();
    }

    return n;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
OnlineClient::checkConnection()
{
    // The TCP connection is closed (e.g. by the server) after all the received
    // messages are given. The server does not tell it beforehand.
    // The line is printed only when the server was regarded as alive: not
    // after the agent ended the game by itself (e.g. after "(bye)"). It does
    // not contain the words "error" and "unsupported", which the scripts that
    // check the games of the teams take as a failure. It is written by one
    // output operation, because all the agents print it at the same time
    // when the server ends.
    // (docs/plan/2026-12-30-00_net-asio.md 4.4, S8, S18)
    if ( M_transport
         && ! M_transport->isOpen() )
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
OnlineClient::disableCompressionOnTCP()
{
    // Compressed data contains null characters, which break the messages
    // terminated by a null character. rcssserver does not accept the
    // compression on any connection now. (S19)
    if ( M_transport_name == "tcp"
         && 0 < compressionLevel() )
    {
        if ( ! M_compression_notified )
        {
            M_compression_notified = true;
            // one output operation, as checkConnection()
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
