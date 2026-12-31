// -*-c++-*-

/*!
  \file client_transport.cpp
  \brief the connection between a client and rcssserver Source File.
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

#include "detail/client_transport.h"

#include <rcsc/net/udp_socket.h>
#include <rcsc/net/host_address.h>

#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include <sys/select.h> // select()
#include <sys/time.h> // select()
#include <sys/types.h> // select()
#include <unistd.h> // select()

namespace rcsc {

namespace {

//! the size of the buffer to receive a datagram
constexpr std::size_t RECEIVE_BUFFER_SIZE = 8192;

/*!
  \brief the implementation of "udp" used when the environment variable
  RCSC_NET_BACKEND is not set or empty: "legacy" or "asio".
  (docs/plan/2026-12-30-00_net-asio.md 4.3, S8, D9)
*/
const char * const DEFAULT_UDP_BACKEND = "legacy";

//! the environment variable that selects the implementation of "udp"
const char * const BACKEND_VARIABLE = "RCSC_NET_BACKEND";

//! the implementations of "udp"
enum class UDPBackend {
    LEGACY,
    ASIO,
    UNKNOWN,
};

/*!
  \brief get the implementation of "udp" from its name, case-insensitive
*/
UDPBackend
to_udp_backend( const char * name )
{
    std::string lower;
    for ( const char * p = name; *p != '\0'; ++p )
    {
        lower += static_cast< char >( std::tolower( static_cast< unsigned char >( *p ) ) );
    }

    if ( lower == "legacy" )
    {
        return UDPBackend::LEGACY;
    }

    if ( lower == "asio" )
    {
        return UDPBackend::ASIO;
    }

    return UDPBackend::UNKNOWN;
}

/*!
  \brief select the implementation of "udp" by the environment variable.
  If the variable is set, a notice is printed once in each process for each
  implementation. The notices do not contain the words "error" and
  "unsupported", because the scripts that check the games of the teams fail a
  game by them. (docs/plan/2026-12-30-00_net-asio.md 4.3, S8)
  A notice is written by one output operation, so that it is not mixed with
  the output of the other agents started at the same time into one file.
*/
UDPBackend
select_udp_backend()
{
    const char * value = std::getenv( BACKEND_VARIABLE );
    if ( ! value
         || *value == '\0' )
    {
        return to_udp_backend( DEFAULT_UDP_BACKEND );
    }

    static std::atomic< bool > s_legacy_notified( false );
    static std::atomic< bool > s_asio_notified( false );

    const UDPBackend backend = to_udp_backend( value );
    switch ( backend ) {
    case UDPBackend::LEGACY:
        if ( ! s_legacy_notified.exchange( true ) )
        {
            const std::string notice = std::string( "rcsc: " ) + BACKEND_VARIABLE + "=" + value
                + ": the UDP connections use the legacy implementation (rcsc/net).\n";
            std::cerr << notice << std::flush;
        }
        break;
    case UDPBackend::ASIO:
        if ( ! s_asio_notified.exchange( true ) )
        {
            const std::string notice = std::string( "rcsc: " ) + BACKEND_VARIABLE + "=" + value
                + ": the UDP connections use the Boost.Asio implementation.\n";
            std::cerr << notice << std::flush;
        }
        break;
    default:
        std::cerr << "(ClientTransport::create) ***ERROR*** unknown value of "
                  << BACKEND_VARIABLE << " [" << value << "]."
                  << " Set asio or legacy, or unset it." << std::endl;
        break;
    }

    return backend;
}

/*!
  \class LegacyUDPTransport
  \brief UDP by rcsc::UDPSocket and select(): the implementation of
  OnlineClient before the transports (docs/plan/2026-12-30-00_net-asio.md 4.2)

  The messages are sent to the initial port of the server (the port given to
  open()) until a datagram arrives from another port, the port dedicated to
  this client.
*/
class LegacyUDPTransport
    : public ClientTransport {
private:

    //! the socket. kept after open() fails, as OnlineClient did.
    std::unique_ptr< UDPSocket > M_socket;

    //! true if open() succeeded
    bool M_open;

    //! the initial port of the server, given to open()
    HostAddress M_init_address;

    //! the destination of the messages
    HostAddress M_server_address;

    //! the buffer to receive a datagram
    std::vector< char > M_buffer;

public:

    LegacyUDPTransport()
        : ClientTransport(),
          M_open( false ),
          M_buffer( RECEIVE_BUFFER_SIZE )
      { }

    const char * name() const override
      {
          return "legacy-udp";
      }

    bool open( const char * hostname,
               const int port ) override
      {
          M_socket = std::make_unique< UDPSocket >( hostname, port );
          M_open = ( M_socket->fd() != -1 );

          if ( M_open )
          {
              M_init_address = M_socket->peerAddress();
              M_server_address = M_init_address;
          }

          return M_open;
      }

    bool isOpen() const override
      {
          return M_open;
      }

    int wait( const int msec ) override
      {
          if ( ! M_socket
               || M_socket->fd() == -1 )
          {
              return -1;
          }

          fd_set read_fds;
          FD_ZERO( &read_fds );
          FD_SET( M_socket->fd(), &read_fds );

          struct timeval interval;
          interval.tv_sec = msec / 1000;
          interval.tv_usec = ( msec % 1000 ) * 1000;

          const int ret = ::select( M_socket->fd() + 1, &read_fds,
                                    static_cast< fd_set * >( 0 ),
                                    static_cast< fd_set * >( 0 ),
                                    &interval );
          if ( ret < 0 )
          {
              // including EINTR: OnlineClient::run() ends its loop
              std::perror( "select" );
              return -1;
          }

          return ( ret == 0 ? 0 : 1 );
      }

    int send( const char * data,
              const std::size_t len ) override
      {
          if ( ! M_socket )
          {
              return -1;
          }

          return M_socket->writeDatagram( data, len, M_server_address );
      }

    int receive( std::string & msg ) override
      {
          if ( ! M_socket )
          {
              return -1;
          }

          HostAddress from;
          const int n = M_socket->readDatagram( M_buffer.data(), M_buffer.size(), &from );

          if ( 0 < n )
          {
              // The server replies to an accepted init command from the port
              // dedicated to this client, and accepts the later commands only
              // there: a command sent to the initial port gets
              // "(error only_init_allowed_on_init_port)" from the dedicated
              // port. A datagram from the initial port does not change the
              // destination (the server replies to a rejected init command
              // from the initial port).
              // (docs/plan/2026-12-21-00_maintenance.md 4.1, S2;
              //  docs/plan/2026-12-30-00_net-asio.md 2.7, S7)
              if ( ! from.equals( M_init_address ) )
              {
                  M_server_address = from;
              }

              msg.assign( M_buffer.data(), n );
          }

          return n;
      }
};

}

/*-------------------------------------------------------------------*/
/*!

 */
ClientTransport::~ClientTransport()
{

}

/*-------------------------------------------------------------------*/
/*!

 */
std::shared_ptr< ClientTransport >
ClientTransport::create( const std::string & transport )
{
    if ( transport == "udp" )
    {
        switch ( select_udp_backend() ) {
        case UDPBackend::LEGACY:
            return std::make_shared< LegacyUDPTransport >();
        case UDPBackend::ASIO:
            return create_asio_client_transport( transport );
        default:
            break;
        }
    }

    return std::shared_ptr< ClientTransport >();
}

}
