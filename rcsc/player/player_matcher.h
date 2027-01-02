// -*-c++-*-

/*!
  \file player_matcher.h
  \brief abstract class of the matching between the seen players and the remembered players Header File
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

#ifndef RCSC_PLAYER_PLAYER_MATCHER_H
#define RCSC_PLAYER_PLAYER_MATCHER_H

#include <rcsc/player/localization.h>
#include <rcsc/player/player_object.h>
#include <rcsc/types.h>

#include <cstddef>
#include <vector>

namespace rcsc {

class WorldModel;

/*!
  \class PlayerMatcher
  \brief abstract class that decides which remembered player each seen player is.

  matchSeen() only decides the pairs. WorldModel localizes the seen players before it, and
  updates, creates, and removes the player objects after it.

  The rules for the matcher:
  - The player of a pair takes the seen team and the seen uniform number. If one of them is not
    seen, that of the remembered player is kept.
  - The seen player that has no pair becomes a new player. The new player can be removed
    soon, because WorldModel limits the number of the players.
  - Do not depend on when or how many times matchSeen() is called in a cycle. A matcher
    that has its own state must use WorldModel::time(), not the number of the calls.
  - PlayerObject::id() does not change while WorldModel has the player, and is never used
    for another player. A matcher that has its own state can identify the players by it.
  - Two remembered players can have the same uniform number.

  The values of WorldModel in matchSeen():
  - These can be used: pos() and vel() of self() and ball(), body(), neck(), and face() of self(),
    time(), gameMode(), ourSide(), theirSide(), ourPlayerType(), theirPlayerType(), and
    getState() of the previous cycles. They are not always valid. Check posValid() etc.
  - audioMemory() can have the information that the players do not have yet. Compare
    playerTime() and goalieTime() with WorldModel::time() to know if it is of this cycle.
  - These are the values of the last decision: the lines (e.g. offsideLineX()), the distances
    and the angles between the players, the ball, and self (e.g. distFromSelf(),
    distFromBall(), and angleFromSelf()), rpos() of ball() if the ball is not seen in this cycle,
    ballReachStep(), and isKickable() and the probabilities of the catch and the tackle of
    self(). Calculate the distances and the relative positions from pos().
  - Do not use the functions that return or search the other players, e.g. teammates(),
    opponentsFromBall(), allPlayers(), ourPlayer(), getTheirGoalie(), getPlayers(),
    getOpponentNearestTo(), and the kickable players. They can find no player, or use the
    players of the last decision. Do not use interceptTable(), which can have the pointers to
    the removed players. Use SeenInput::memory_.
*/
class PlayerMatcher {
public:

    /*!
      \struct MemoryPlayer
      \brief remembered player. self is not included.
    */
    struct MemoryPlayer {
        //! side of the list that has the player. NEUTRAL means that the team is unknown.
        SideID side_;
        //! never null, and playerTypePtr() is never null. valid only during the function call.
        const PlayerObject * player_;
    };

    /*!
      \struct SeenInput
      \brief seen players to be matched
    */
    struct SeenInput {
        SideID our_side_ = NEUTRAL; //!< LEFT or RIGHT
        //! localized seen players. side_ is the seen side, or NEUTRAL.
        //! order: opponents with the uniform number, opponents without it, teammates with it,
        //! teammates without it, and the players of the unknown team. the nearest first in each group.
        std::vector< Localization::PlayerT > seen_;
        //! teammates, opponents, and the players of the unknown team.
        //! can be more than 10 teammates and 11 opponents.
        std::vector< MemoryPlayer > memory_;
    };

    /*!
      \class Assignment
      \brief pairs decided by the matcher. This class always has a valid result.
    */
    class Assignment {
    public:

        //! the value that means no remembered player
        static constexpr std::size_t NOT_ASSIGNED = static_cast< std::size_t >( -1 );

    private:

        std::vector< SideID > M_sides; //!< side of each seen player
        std::vector< SideID > M_memory_sides; //!< side of each remembered player
        std::vector< std::size_t > M_memory_indices; //!< index of the remembered player of each seen player
        std::vector< bool > M_used; //!< true if the remembered player has a pair
        std::size_t M_rejected_count; //!< the number of the pairs rejected by assign()

        // not used
        Assignment( const Assignment & ) = delete;
        Assignment & operator=( const Assignment & ) = delete;

    public:

        /*!
          \brief create the result that has no pair. This object keeps no reference to the input.
          \param input seen players and remembered players
        */
        explicit
        Assignment( const SeenInput & input );

        /*!
          \brief check if the pair can be assigned. The uniform numbers and the distance are not checked.
          \param index index of SeenInput::seen_
          \param memory_index index of SeenInput::memory_
          \return false if an index is out of range, one of the two players already has a pair,
          or the pair is a teammate and an opponent.
        */
        bool canAssign( const std::size_t index,
                        const std::size_t memory_index ) const;

        /*!
          \brief assign the pair
          \param index index of SeenInput::seen_
          \param memory_index index of SeenInput::memory_
          \return false if canAssign() is false. In this case, no pair is changed, and the pair
          is counted. WorldModel reports the number of the rejected pairs to std::cerr.
        */
        bool assign( const std::size_t index,
                     const std::size_t memory_index );

        /*!
          \brief check if the seen player has a pair
          \param index index of SeenInput::seen_
          \return true if the seen player has a pair. false if the index is out of range.
        */
        bool isAssigned( const std::size_t index ) const;

        /*!
          \brief check if the remembered player has a pair
          \param memory_index index of SeenInput::memory_
          \return true if the remembered player has a pair. false if the index is out of range.
        */
        bool isUsed( const std::size_t memory_index ) const;

        /*!
          \brief get the remembered player of the seen player
          \param index index of SeenInput::seen_
          \return index of SeenInput::memory_. NOT_ASSIGNED if the seen player has no pair, or the index is out of range.
        */
        std::size_t memoryIndex( const std::size_t index ) const;

        /*!
          \brief get the number of the pairs rejected by assign()
          \return the number of the pairs
        */
        std::size_t rejectedCount() const
          {
              return M_rejected_count;
          }
    };

private:

    // not used
    PlayerMatcher( const PlayerMatcher & ) = delete;
    PlayerMatcher & operator=( const PlayerMatcher & ) = delete;

protected:

    /*!
      \brief default constructor (protected)
    */
    PlayerMatcher() = default;

public:

    /*!
      \brief destructor
    */
    virtual
    ~PlayerMatcher() = default;

    /*!
      \brief decide the pairs of the seen players and the remembered players.
      \param wm world model. See the description of this class for the values that can be used.
      \param input seen players and remembered players
      \param assignment variable to store the pairs
    */
    virtual
    void matchSeen( const WorldModel & wm,
                    const SeenInput & input,
                    Assignment & assignment ) = 0;
};

}

#endif
