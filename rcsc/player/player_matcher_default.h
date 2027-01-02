// -*-c++-*-

/*!
  \file player_matcher_default.h
  \brief default matching between the seen or heard players and the remembered players Header File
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

#ifndef RCSC_PLAYER_PLAYER_MATCHER_DEFAULT_H
#define RCSC_PLAYER_PLAYER_MATCHER_DEFAULT_H

#include <rcsc/player/player_matcher.h>

#include <cstddef>
#include <limits>

namespace rcsc {

/*!
  \class PlayerMatcherDefault
  \brief default matching algorithm used by WorldModel. This class has no state.

  The seen players are processed one by one in the order of the input. Each of them takes
  the remembered player of the same team that has the same uniform number, or the nearest
  one that can have moved to the seen position. A remembered player is taken only once.

  The heard players are processed in the same way, but the limit of the distance is different.
  The opponent reported as the goalie takes the remembered goalie, or the nearest player in
  their penalty area that has no uniform number.
*/
class PlayerMatcherDefault
    : public PlayerMatcher {
public:

    //! the distance of the pair that cannot be the same player
    static constexpr double IMPOSSIBLE = std::numeric_limits< double >::infinity();

    /*!
      \brief default constructor
    */
    PlayerMatcherDefault() = default;

    /*!
      \brief decide the pairs of the seen players and the remembered players. The pairs already in assignment are kept.
      \param wm world model (not used)
      \param input seen players and remembered players
      \param assignment variable to store the pairs
    */
    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) override;

    /*!
      \brief decide the pairs of the heard players and the remembered players. The pairs already in assignment are kept.
      \param wm world model (not used)
      \param input heard players and remembered players
      \param assignment variable to store the pairs
    */
    void matchHeard( const WorldModel & wm,
                     const HeardInput & input,
                     Assignment & assignment ) override;

    /*!
      \brief assign all the pairs of the same team and the same uniform number.
      The distance is not checked. The pairs already in assignment are kept.
      \param input seen players and remembered players
      \param assignment variable to store the pairs
    */
    static
    void assign_same_unum( const SeenInput & input,
                           Assignment & assignment );

    /*!
      \brief get the distance from the last seen or heard position of the remembered player to the seen player
      \param input seen players and remembered players
      \param seen_index index of SeenInput::seen_. must be in the range.
      \param memory_index index of SeenInput::memory_. must be in the range.
      \return distance [m], or IMPOSSIBLE if
      - the remembered player cannot have moved to the seen position, or the distance is 100 m or more,
      - the pair is a teammate and an opponent, or
      - the two players are in the same team, and both uniform numbers are known and different.
        (The uniform number is not compared with that of a remembered player of the unknown team.)

      It does not check if the players already have a pair. Use Assignment::canAssign().
      Localization::PlayerT::dist_error_ is used. If Localization is also replaced, set its value.
    */
    static
    double movable_distance( const SeenInput & input,
                             const std::size_t seen_index,
                             const std::size_t memory_index );
};

}

#endif
