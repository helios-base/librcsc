// -*-c++-*-

/*!
  \file player_matcher_default.cpp
  \brief default matching between the seen or heard players and the remembered players Source File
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

#include "player_matcher_default.h"

#include <rcsc/common/logger.h>
#include <rcsc/common/player_type.h>
#include <rcsc/common/server_param.h>
#include <rcsc/geom/vector_2d.h>

// #define DEBUG_PRINT_PLAYER_UPDATE_DETAIL

namespace rcsc {

namespace {

// The rules in this file are those of WorldModel before the matching was separated, including
// its quirks (Q1-Q4). (docs/plan/2027-01-01-00_player-matcher.md 2.2, 2.3)

//! upper limit of the distance [m]. It has no effect in usual games, because the movable distance is shorter. (Q3)
constexpr double MAX_DIST = 100.0;
//! buffer for the error of the self position [m]
constexpr double SELF_ERROR = 1.0;
//! buffer for the error of the heard position [m]
constexpr double HEARD_ERROR = 2.0;
//! rate of the buffer to the error of the seen distance
constexpr double DIST_ERROR_RATE = 2.0;

//! upper limit of the distance from the heard position [m]. It has no effect in usual games.
constexpr double MAX_HEARD_DIST = 1000.0;
//! maximum speed of the players heard with the uniform number [m/cycle]
constexpr double HEARD_PLAYER_SPEED = 1.2;
//! rate of the buffer to the distance from self at the last decision
constexpr double DIST_FROM_SELF_RATE = 0.06;

/*-------------------------------------------------------------------*/
/*!
  \brief find the remembered player of the same team that has the same uniform number, and has no pair.
  \return index of SeenInput::memory_, or Assignment::NOT_ASSIGNED
*/
std::size_t
find_same_unum( const PlayerMatcher::SeenInput & input,
                const PlayerMatcher::Assignment & assignment,
                const std::size_t seen_index )
{
    const Localization::PlayerT & seen = input.seen_[seen_index];

    if ( seen.side_ == NEUTRAL
         || seen.unum_ == Unum_Unknown )
    {
        return PlayerMatcher::Assignment::NOT_ASSIGNED;
    }

    for ( std::size_t i = 0; i < input.memory_.size(); ++i )
    {
        if ( input.memory_[i].side_ == seen.side_
             && input.memory_[i].player_->unum() == seen.unum_
             && assignment.canAssign( seen_index, i ) )
        {
            return i;
        }
    }

    return PlayerMatcher::Assignment::NOT_ASSIGNED;
}

/*-------------------------------------------------------------------*/
/*!
  \brief find the nearest remembered player that has no pair.
  \return index of SeenInput::memory_, or Assignment::NOT_ASSIGNED

  If two players of the same team are at the same distance, the first one is found.
  If two players of the different teams are at the same distance, no one is found. (Q2)
*/
std::size_t
find_nearest( const PlayerMatcher::SeenInput & input,
              const PlayerMatcher::Assignment & assignment,
              const std::size_t seen_index )
{
    std::size_t nearest = PlayerMatcher::Assignment::NOT_ASSIGNED;
    double min_dist = PlayerMatcherDefault::IMPOSSIBLE;
    bool different_team_at_min_dist = false;

    for ( std::size_t i = 0; i < input.memory_.size(); ++i )
    {
        if ( ! assignment.canAssign( seen_index, i ) )
        {
            continue;
        }

        const double dist = PlayerMatcherDefault::movable_distance( input, seen_index, i );

        if ( dist < min_dist )
        {
            nearest = i;
            min_dist = dist;
            different_team_at_min_dist = false;
        }
        else if ( nearest != PlayerMatcher::Assignment::NOT_ASSIGNED
                  && dist == min_dist
                  && input.memory_[i].side_ != input.memory_[nearest].side_ )
        {
            different_team_at_min_dist = true;
        }
    }

    return ( different_team_at_min_dist
             ? PlayerMatcher::Assignment::NOT_ASSIGNED
             : nearest );
}

/*-------------------------------------------------------------------*/
/*!
  \brief find the remembered player that is the heard player regardless of the distance, and has no pair:
  the goalie of the opponents if the player was reported as the goalie, or the player of the same team
  that has the same uniform number.
  \return index of HeardInput::memory_, or Assignment::NOT_ASSIGNED
*/
std::size_t
find_heard_player( const PlayerMatcher::HeardInput & input,
                   const PlayerMatcher::Assignment & assignment,
                   const std::size_t heard_index )
{
    const PlayerMatcher::HeardPlayer & heard = input.heard_[heard_index];

    for ( std::size_t i = 0; i < input.memory_.size(); ++i )
    {
        const PlayerObject & player = *input.memory_[i].player_;

        if ( input.memory_[i].side_ == heard.side_
             && ( heard.goalie_
                  ? player.goalie()
                  : player.unum() == heard.unum_ )
             && assignment.canAssign( heard_index, i ) )
        {
            return i;
        }
    }

    return PlayerMatcher::Assignment::NOT_ASSIGNED;
}

/*-------------------------------------------------------------------*/
/*!
  \brief find the remembered player that is the nearest to the heard position, and has no pair.
  The players of the same team that have the uniform number are excluded.
  \return index of HeardInput::memory_, or Assignment::NOT_ASSIGNED

  If two players are at the same distance, the first one is found, unlike find_nearest().
*/
std::size_t
find_nearest_to_heard( const PlayerMatcher::HeardInput & input,
                       const PlayerMatcher::Assignment & assignment,
                       const std::size_t heard_index )
{
    const ServerParam & SP = ServerParam::i();
    const PlayerMatcher::HeardPlayer & heard = input.heard_[heard_index];
    const double speed_max = ( heard.goalie_
                               ? SP.defaultPlayerSpeedMax()
                               : HEARD_PLAYER_SPEED );

    std::size_t nearest = PlayerMatcher::Assignment::NOT_ASSIGNED;
    double min_dist = MAX_HEARD_DIST;

    for ( std::size_t i = 0; i < input.memory_.size(); ++i )
    {
        if ( ! assignment.canAssign( heard_index, i ) )
        {
            continue;
        }

        const PlayerObject & player = *input.memory_[i].player_;

        // The uniform number is not checked for the remembered players of the unknown team.
        if ( input.memory_[i].side_ != NEUTRAL
             && player.unum() != Unum_Unknown )
        {
            continue;
        }

        if ( heard.goalie_
             && ( player.pos().x < SP.theirPenaltyAreaLineX()
                  || SP.penaltyAreaHalfWidth() < player.pos().absY() ) )
        {
            // out of penalty area
            continue;
        }

        const double dist = player.pos().dist( heard.pos_ );
        const double movable_dist = player.posCount() * speed_max + player.distFromSelf() * DIST_FROM_SELF_RATE;

#ifdef DEBUG_PRINT_PLAYER_UPDATE_DETAIL
        dlog.addText( Logger::WORLD,
                      "(PlayerMatcherDefault) heard %s %d%s (%.1f %.1f)"
                      " memory %s %d (%.1f %.1f) dist=%.2f movable_dist=%.2f",
                      side_str( heard.side_ ), heard.unum_, ( heard.goalie_ ? " goalie" : "" ),
                      heard.pos_.x, heard.pos_.y,
                      side_str( input.memory_[i].side_ ), player.unum(), player.pos().x, player.pos().y,
                      dist, movable_dist );
#endif

        if ( dist < min_dist
             && dist < movable_dist )
        {
            nearest = i;
            min_dist = dist;
        }
    }

    return nearest;
}

}

/*-------------------------------------------------------------------*/
/*!

*/
void
PlayerMatcherDefault::matchSeen( const WorldModel &,
                                 const SeenInput & input,
                                 Assignment & assignment )
{
    // The order is very important: the remembered player is taken by the first seen player.

    // Do not call assign_same_unum() before this loop. If Localization gives the uniform number to a
    // player seen without it, a former seen player can take the remembered player that has the number.

    for ( std::size_t i = 0; i < input.seen_.size(); ++i )
    {
        if ( assignment.isAssigned( i ) )
        {
            continue;
        }

        std::size_t memory_index = find_same_unum( input, assignment, i );
        if ( memory_index == Assignment::NOT_ASSIGNED )
        {
            memory_index = find_nearest( input, assignment, i );
        }

        if ( memory_index != Assignment::NOT_ASSIGNED )
        {
            assignment.assign( i, memory_index );
        }
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
void
PlayerMatcherDefault::matchHeard( const WorldModel &,
                                  const HeardInput & input,
                                  Assignment & assignment )
{
    // The order is important, as in matchSeen().

    for ( std::size_t i = 0; i < input.heard_.size(); ++i )
    {
        if ( assignment.isAssigned( i ) )
        {
            continue;
        }

        std::size_t memory_index = find_heard_player( input, assignment, i );
        if ( memory_index == Assignment::NOT_ASSIGNED )
        {
            memory_index = find_nearest_to_heard( input, assignment, i );
        }

        if ( memory_index != Assignment::NOT_ASSIGNED )
        {
            assignment.assign( i, memory_index );
        }
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
void
PlayerMatcherDefault::assign_same_unum(const SeenInput & input,
                                        Assignment & assignment )
{
    for ( std::size_t i = 0; i < input.seen_.size(); ++i )
    {
        const std::size_t memory_index = find_same_unum( input, assignment, i );
        if ( memory_index != Assignment::NOT_ASSIGNED )
        {
            assignment.assign( i, memory_index );
        }
    }
}

/*-------------------------------------------------------------------*/
/*!

*/
double
PlayerMatcherDefault::movable_distance( const SeenInput & input,
                                        const std::size_t seen_index,
                                        const std::size_t memory_index )
{
    const Localization::PlayerT & seen = input.seen_[seen_index];
    const MemoryPlayer & memory = input.memory_[memory_index];
    const PlayerObject & player = *memory.player_;

    if ( seen.side_ != NEUTRAL
         && memory.side_ != NEUTRAL
         && seen.side_ != memory.side_ )
    {
        return IMPOSSIBLE;
    }

    // The uniform number is not checked for the remembered players of the unknown team. (Q4)
    if ( seen.side_ != NEUTRAL
         && seen.side_ == memory.side_
         && seen.unum_ != Unum_Unknown
         && player.unum() != Unum_Unknown
         && player.unum() != seen.unum_ )
    {
        return IMPOSSIBLE;
    }

    // The newer position is used. If the seen position and the heard position are equally old,
    // the heard one is used only for the pair of a seen player of the unknown team and a teammate. (Q1)
    const bool use_heard = ( seen.side_ == NEUTRAL
                             && memory.side_ == input.our_side_
                             ? player.heardPosCount() <= player.seenPosCount()
                             : player.heardPosCount() < player.seenPosCount() );
    const Vector2D & old_pos = ( use_heard ? player.heardPos() : player.seenPos() );
    const int count = ( use_heard ? player.heardPosCount() : player.seenPosCount() );
    const double heard_error = ( use_heard ? HEARD_ERROR : 0.0 );

    const double dash_noise = 1.0 + ServerParam::i().playerRand();

    // TODO: inertia movement should be considered.
    const double dist = seen.pos_.dist( old_pos );
    const double movable_dist = ( player.playerTypePtr()->realSpeedMax() * dash_noise * count
                                  + heard_error
                                  + SELF_ERROR
                                  + seen.dist_error_ * DIST_ERROR_RATE );

#ifdef DEBUG_PRINT_PLAYER_UPDATE_DETAIL
    dlog.addText( Logger::WORLD,
                  "(PlayerMatcherDefault) seen %s %d (%.1f %.1f)"
                  " memory %s %d %s(%.1f %.1f) dist=%.2f movable_dist=%.2f",
                  side_str( seen.side_ ), seen.unum_, seen.pos_.x, seen.pos_.y,
                  side_str( memory.side_ ), player.unum(),
                  ( use_heard ? "heard" : "seen" ), old_pos.x, old_pos.y,
                  dist, movable_dist );
#endif

    if ( movable_dist < dist
         || ! ( dist < MAX_DIST ) ) // also if dist is NaN
    {
        return IMPOSSIBLE;
    }

    return dist;
}

}
