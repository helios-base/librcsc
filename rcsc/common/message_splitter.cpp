// -*-c++-*-

/*!
  \file message_splitter.cpp
  \brief the splitter of the null-terminated messages of a TCP stream Source File.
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

#include "detail/message_splitter.h"

#include <utility>

namespace rcsc {

namespace {

/*!
  \brief the consumed bytes at the beginning of the buffer are removed when
  they are more than this size and more than the rest
*/
constexpr std::size_t COMPACT_SIZE = 4096;

}

/*-------------------------------------------------------------------*/
/*!

 */
MessageSplitter::MessageSplitter( const std::size_t max_message_size )
    : M_max_message_size( max_message_size ),
      M_start( 0 ),
      M_scanned( 0 ),
      M_overflow( false )
{

}

/*-------------------------------------------------------------------*/
/*!

 */
bool
MessageSplitter::append( const char * data,
                         const std::size_t len )
{
    if ( M_overflow )
    {
        return false;
    }

    M_buffer.append( data, len );

    while ( true )
    {
        const std::string::size_type pos = M_buffer.find( '\0', M_scanned );
        if ( pos == std::string::npos )
        {
            M_scanned = M_buffer.size();
            break;
        }

        const std::size_t size = pos - M_start;
        if ( M_max_message_size < size )
        {
            M_overflow = true;
            return false;
        }

        // an empty message is discarded
        if ( 0 < size )
        {
            M_messages.emplace_back( M_buffer, M_start, size );
        }

        M_start = pos + 1;
        M_scanned = M_start;
    }

    // the incomplete message already exceeds the limit
    if ( M_max_message_size < M_buffer.size() - M_start )
    {
        M_overflow = true;
        return false;
    }

    if ( M_start == M_buffer.size() )
    {
        M_buffer.clear();
        M_start = 0;
        M_scanned = 0;
    }
    else if ( COMPACT_SIZE < M_start
              && M_buffer.size() - M_start < M_start )
    {
        M_buffer.erase( 0, M_start );
        M_scanned -= M_start;
        M_start = 0;
    }

    return true;
}

/*-------------------------------------------------------------------*/
/*!

 */
bool
MessageSplitter::pop( std::string & msg )
{
    if ( M_messages.empty() )
    {
        return false;
    }

    msg = std::move( M_messages.front() );
    M_messages.pop_front();
    return true;
}

/*-------------------------------------------------------------------*/
/*!

 */
void
MessageSplitter::clear()
{
    M_buffer.clear();
    M_start = 0;
    M_scanned = 0;
    M_messages.clear();
    M_overflow = false;
}

}
