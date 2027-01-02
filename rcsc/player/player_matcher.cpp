// -*-c++-*-

/*!
  \file player_matcher.cpp
  \brief abstract class of the matching between the seen or heard players and the remembered players Source File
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

#include "player_matcher.h"

namespace rcsc {

/*-------------------------------------------------------------------*/
/*!

*/
PlayerMatcher::Assignment::Assignment( const SeenInput & input )
    : M_memory_indices( input.seen_.size(), NOT_ASSIGNED ),
      M_used( input.memory_.size(), false ),
      M_rejected_count( 0 )
{
    M_sides.reserve( input.seen_.size() );
    for ( const Localization::PlayerT & p : input.seen_ )
    {
        M_sides.push_back( p.side_ );
    }

    M_memory_sides.reserve( input.memory_.size() );
    for ( const MemoryPlayer & m : input.memory_ )
    {
        M_memory_sides.push_back( m.side_ );
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
PlayerMatcher::Assignment::Assignment( const HeardInput & input )
    : M_memory_indices( input.heard_.size(), NOT_ASSIGNED ),
      M_used( input.memory_.size(), false ),
      M_rejected_count( 0 )
{
    M_sides.reserve( input.heard_.size() );
    for ( const HeardPlayer & p : input.heard_ )
    {
        M_sides.push_back( p.side_ );
    }

    M_memory_sides.reserve( input.memory_.size() );
    for ( const MemoryPlayer & m : input.memory_ )
    {
        M_memory_sides.push_back( m.side_ );
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
PlayerMatcher::Assignment::canAssign( const std::size_t index,
                                      const std::size_t memory_index ) const
{
    if ( M_memory_indices.size() <= index
         || M_used.size() <= memory_index )
    {
        return false;
    }

    if ( M_memory_indices[index] != NOT_ASSIGNED
         || M_used[memory_index] )
    {
        return false;
    }

    return ( M_sides[index] == NEUTRAL
             || M_memory_sides[memory_index] == NEUTRAL
             || M_sides[index] == M_memory_sides[memory_index] );
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
PlayerMatcher::Assignment::assign( const std::size_t index,
                                   const std::size_t memory_index )
{
    if ( ! canAssign( index, memory_index ) )
    {
        ++M_rejected_count;
        return false;
    }

    M_memory_indices[index] = memory_index;
    M_used[memory_index] = true;
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
PlayerMatcher::Assignment::isAssigned( const std::size_t index ) const
{
    return memoryIndex( index ) != NOT_ASSIGNED;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
PlayerMatcher::Assignment::isUsed( const std::size_t memory_index ) const
{
    return ( memory_index < M_used.size()
             && M_used[memory_index] );
}

/*-------------------------------------------------------------------*/
/*!

*/
std::size_t
PlayerMatcher::Assignment::memoryIndex( const std::size_t index ) const
{
    return ( index < M_memory_indices.size()
             ? M_memory_indices[index]
             : NOT_ASSIGNED );
}

}
