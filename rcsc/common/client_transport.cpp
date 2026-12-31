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

// The selection of the implementations of the connection. The implementations
// are in client_transport_posix.cpp (the POSIX API) and client_transport_asio.cpp
// (Boost.Asio). (docs/plan/2026-12-30-00_net-asio.md 4.4, S8, S27, D16, D18)

#include "detail/client_transport.h"

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <string>

namespace rcsc {

namespace {

/*!
  \brief the implementation used when the environment variable
  RCSC_NET_BACKEND is not set or empty: "posix" or "asio". The same for UDP
  and TCP. (docs/plan/2026-12-30-00_net-asio.md 4.4, S8, D9, D18)
*/
const char * const DEFAULT_BACKEND = "posix";

//! the environment variable that selects the implementation
const char * const BACKEND_VARIABLE = "RCSC_NET_BACKEND";

//! the implementations
enum class Backend {
    POSIX,
    ASIO,
    UNKNOWN,
};

/*!
  \brief get the implementation from its name, case-insensitive
*/
Backend
to_backend( const char * name )
{
    std::string lower;
    for ( const char * p = name; *p != '\0'; ++p )
    {
        lower += static_cast< char >( std::tolower( static_cast< unsigned char >( *p ) ) );
    }

    if ( lower == "posix" )
    {
        return Backend::POSIX;
    }

    if ( lower == "asio" )
    {
        return Backend::ASIO;
    }

    return Backend::UNKNOWN;
}

/*!
  \brief select the implementation by the environment variable.
  If the variable is set, a notice is printed once in each process for each
  implementation. The notices do not contain the words "error" and
  "unsupported", because the scripts that check the games of the teams fail a
  game by them. (docs/plan/2026-12-30-00_net-asio.md 4.3, S8)
  A notice is written by one output operation, so that it is not mixed with
  the output of the other agents started at the same time into one file.
*/
Backend
select_backend()
{
    const char * value = std::getenv( BACKEND_VARIABLE );
    if ( ! value
         || *value == '\0' )
    {
        return to_backend( DEFAULT_BACKEND );
    }

    static std::atomic< bool > s_posix_notified( false );
    static std::atomic< bool > s_asio_notified( false );

    const Backend backend = to_backend( value );
    switch ( backend ) {
    case Backend::POSIX:
        if ( ! s_posix_notified.exchange( true ) )
        {
            const std::string notice = std::string( "rcsc: " ) + BACKEND_VARIABLE + "=" + value
                + ": the connections use the POSIX implementation.\n";
            std::cerr << notice << std::flush;
        }
        break;
    case Backend::ASIO:
        if ( ! s_asio_notified.exchange( true ) )
        {
            const std::string notice = std::string( "rcsc: " ) + BACKEND_VARIABLE + "=" + value
                + ": the connections use the Boost.Asio implementation.\n";
            std::cerr << notice << std::flush;
        }
        break;
    default:
        std::cerr << "(ClientTransport::create) ***ERROR*** unknown value of "
                  << BACKEND_VARIABLE << " [" << value << "]."
                  << " Set posix or asio, or unset it." << std::endl;
        break;
    }

    return backend;
}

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
    if ( transport == "udp"
         || transport == "tcp" )
    {
        switch ( select_backend() ) {
        case Backend::POSIX:
            return create_posix_client_transport( transport );
        case Backend::ASIO:
            return create_asio_client_transport( transport );
        default:
            break;
        }
    }

    return std::shared_ptr< ClientTransport >();
}

}
