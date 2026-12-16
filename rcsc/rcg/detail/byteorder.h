// -*-c++-*-

/*!
  \file byteorder.h
  \brief conversion of the byte order of the binary game log (rcg v1-v3)
  and the monitor protocol, by std::endian. This header file is not installed.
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

#ifndef RCSC_RCG_DETAIL_BYTEORDER_H
#define RCSC_RCG_DETAIL_BYTEORDER_H

// The binary game log (rcg v1-v3) and the monitor protocols v1 and v2 hold the
// integers in the byte order of the network (big endian). These functions
// replace htons, ntohs, htonl and ntohl, which need the headers of the network
// (<arpa/inet.h>, <windows.h>), and have the same types as them.
// The same functions as rcssmonitor (rcss/rcg/detail/byteorder.h).
// (docs/plan/2026-12-16-00_cxx20-migration.md D7, D10, S3)

#include <array>
#include <bit>
#include <cstdint>

namespace rcsc {
namespace rcg {

// A mixed-endian host is not supported, rather than converted wrongly.
static_assert( std::endian::native == std::endian::big
               || std::endian::native == std::endian::little,
               "the host must be big endian or little endian" );

/*!
  \brief reverse the bytes of a 16-bit value
  \param value the value
  \return the value with the reversed bytes
  \note std::byteswap of C++23 can replace this function (docs/todo.md).
*/
constexpr
std::uint16_t
byteswap16( const std::uint16_t value )
{
    return static_cast< std::uint16_t >( ( value << 8 ) | ( value >> 8 ) );
}

/*!
  \brief reverse the bytes of a 32-bit value
  \param value the value
  \return the value with the reversed bytes
  \note std::byteswap of C++23 can replace this function (docs/todo.md).
*/
constexpr
std::uint32_t
byteswap32( const std::uint32_t value )
{
    return ( ( value & 0x000000FFu ) << 24 )
        | ( ( value & 0x0000FF00u ) << 8 )
        | ( ( value & 0x00FF0000u ) >> 8 )
        | ( ( value & 0xFF000000u ) >> 24 );
}

/*!
  \brief convert a 16-bit value from the byte order of the host to the one
  of the network, as htons
  \param value the value in the byte order of the host
  \return the value in the byte order of the network
*/
constexpr
std::uint16_t
host_to_net16( const std::uint16_t value )
{
    if constexpr ( std::endian::native == std::endian::big )
    {
        return value;
    }
    else
    {
        return byteswap16( value );
    }
}

/*!
  \brief convert a 16-bit value from the byte order of the network to the
  one of the host, as ntohs
  \param value the value in the byte order of the network
  \return the value in the byte order of the host
*/
constexpr
std::uint16_t
net_to_host16( const std::uint16_t value )
{
    // the same conversion in both directions
    return host_to_net16( value );
}

/*!
  \brief convert a 32-bit value from the byte order of the host to the one
  of the network, as htonl
  \param value the value in the byte order of the host
  \return the value in the byte order of the network
*/
constexpr
std::uint32_t
host_to_net32( const std::uint32_t value )
{
    if constexpr ( std::endian::native == std::endian::big )
    {
        return value;
    }
    else
    {
        return byteswap32( value );
    }
}

/*!
  \brief convert a 32-bit value from the byte order of the network to the
  one of the host, as ntohl
  \param value the value in the byte order of the network
  \return the value in the byte order of the host
*/
constexpr
std::uint32_t
net_to_host32( const std::uint32_t value )
{
    // the same conversion in both directions
    return host_to_net32( value );
}

// The bytes of the converted values in the memory, in both directions.
// These are checked by every build with every compiler.
static_assert( std::bit_cast< std::array< std::uint8_t, 2 > >( host_to_net16( 0x1234 ) )
               == std::array< std::uint8_t, 2 >{ 0x12, 0x34 } );
static_assert( net_to_host16( std::bit_cast< std::uint16_t >( std::array< std::uint8_t, 2 >{ 0xFF, 0xFE } ) )
               == 0xFFFE );
static_assert( std::bit_cast< std::array< std::uint8_t, 4 > >( host_to_net32( 0x12345678 ) )
               == std::array< std::uint8_t, 4 >{ 0x12, 0x34, 0x56, 0x78 } );
static_assert( net_to_host32( std::bit_cast< std::uint32_t >( std::array< std::uint8_t, 4 >{ 0x80, 0x00, 0x00, 0x01 } ) )
               == 0x80000001u );

}
}

#endif
