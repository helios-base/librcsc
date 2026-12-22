// -*-c++-*-

/*!
  \file player_evaluator.h
  \brief player evaluator classes

  Deprecated: the classes in this file will be removed in a later version
  (docs/plan/2026-12-21-00_maintenance.md 4.3, D7). They were used nowhere in
  librcsc. Compute the values by a lambda instead, e.g. the minimum distance
  (players must not be empty):
  std::ranges::min( players | std::views::transform( [&]( const AbstractPlayerObject * p ) { return p->pos().dist( point ); } ) ),
  or the players sorted by the distance:
  std::ranges::sort( players, {}, [&]( const AbstractPlayerObject * p ) { return p->pos().dist( point ); } ).
*/

/*
 *Copyright:

 Copyright (C) Hiroki SHIMORA

 This code is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 3, or (at your option)
 any later version.

 This code is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this code; see the file COPYING.  If not, write to
 the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.

 *EndCopyright:
 */

/////////////////////////////////////////////////////////////////////


#ifndef RCSC_PLAYER_PLAYER_EVALUATOR_H
#define RCSC_PLAYER_PLAYER_EVALUATOR_H

#include <rcsc/player/abstract_player_object.h>
#include <rcsc/player/world_model.h>
#include <rcsc/geom/vector_2d.h>
#include <rcsc/common/server_param.h>

#include <memory>
#include <cmath>

// The classes below use each other. Only the uses out of this file are warned.
#if defined( __GNUC__ )
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

//! the message of [[deprecated]] for the classes in this file
#define RCSC_PLAYER_EVALUATOR_DEPRECATED \
    [[deprecated( "rcsc::PlayerEvaluator will be removed. Use a lambda instead, " \
                  "e.g. as the projection of std::ranges::min or std::ranges::sort (see rcsc/player/player_evaluator.h)" )]]

namespace rcsc {

/*!
  \class PlayerEvaluator
  \brief abstract player evaluator function object class
  Deprecated: it will be removed in a later version.
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED PlayerEvaluator {
public:
    using Ptr = std::shared_ptr< PlayerEvaluator >;
    using ConstPtr = std::shared_ptr< const PlayerEvaluator >;

protected:
    /*!
      \brief protected constructor
     */
    PlayerEvaluator()
      { }
public:
    /*!
      \brief virtual destructor
     */
    virtual
    ~PlayerEvaluator()
      { }

    /*!
      \brief evaluation function
      \param p const reference to the target player object
      \return the evaluated value
     */
    virtual
    double operator()( const AbstractPlayerObject & p ) const = 0;
};

/*!
  \class AbsYDiffPlayerEvaluator
  \brief evaluation by y-coodinate difference
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED AbsYDiffPlayerEvaluator
    : public PlayerEvaluator {
private:
    //! base point
    const Vector2D M_point;

    // not used
    AbsYDiffPlayerEvaluator() = delete;
public:
    /*!
      \brief construct with base point
      \param point base point
     */
    AbsYDiffPlayerEvaluator( const Vector2D & point )
        : M_point( point )
      { }

    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (absolute y-coodinate difference)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          return std::fabs( p.pos().y - M_point.y );
      }
};

/*!
  \class AbsAngleDiffPlayerEvaluator
  \brief evaluation by absolute angle difference
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED AbsAngleDiffPlayerEvaluator
    : public PlayerEvaluator {
private:
    //! base point
    const Vector2D M_base_point;
    //! compared angle
    const AngleDeg M_base_angle;

    // not used
    AbsAngleDiffPlayerEvaluator() = delete;
public:
    /*!
      \brief construct with base point & angle
      \param base_point base point
      \param base_angle compared angle
     */
    AbsAngleDiffPlayerEvaluator( const Vector2D & base_point,
                                 const AngleDeg & base_angle )
        : M_base_point( base_point ),
          M_base_angle( base_angle )
      { }

    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (absolute angle difference)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          return ( ( p.pos() - M_base_point ).th() - M_base_angle ).abs();
      }
};

/*!
  \class XPosPlayerEvaluator
  \brief evaluation by x-coordinate value
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED XPosPlayerEvaluator
    : public PlayerEvaluator {
public:
    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (x-coordinate value)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          return p.pos().x;
      }
};

/*!
  \class DistFromPosPlayerEvaluator
  \brief evaluation by distance from position
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED DistFromPosPlayerEvaluator
    : public PlayerEvaluator {
private:
    //! base point
    const Vector2D M_base_point;
public:
    /*!
      \brief construct with base point
      \param base_point base point
     */
    DistFromPosPlayerEvaluator( const Vector2D & base_point )
        : M_base_point( base_point )
      { }

public:
    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (distance from point)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          return p.pos().dist( M_base_point );
      }
};

/*!
  \class SquaredDistFromPosPlayerEvaluator
  \brief evaluation by squared distance from position
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED SquaredDistFromPosPlayerEvaluator
    : public PlayerEvaluator {
private:
    //! base point
    const Vector2D M_base_point;
public:
    /*!
      \brief construct with base point
      \param base_point base point
    */
    SquaredDistFromPosPlayerEvaluator( const Vector2D & base_point )
        : M_base_point( base_point )
      { }

public:
    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (squared distance from point)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          return p.pos().dist2( M_base_point );
      }
};

/*!
  \class BallControllableDistancePlayerEvaluator
  \brief evaluation by ball controllable area
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED BallControllableDistancePlayerEvaluator
    : public PlayerEvaluator {

private:
    SideID M_our_side;

public:
    BallControllableDistancePlayerEvaluator( const WorldModel & wm )
        : M_our_side( wm.ourSide() )
      { }

    /*!
      \brief evaluation function
      \param p const reference to the target player
      \return evaluation value (controllable dinstance)
     */
    double operator()( const AbstractPlayerObject & p ) const
      {
          const double penalty_area_abs_x
              = ServerParam::i().pitchHalfLength() - ServerParam::i().penaltyAreaLength();

          if ( p.goalie()
               && p.pos().absY() < ServerParam::i().penaltyAreaHalfWidth()
               && ( ( p.side() == M_our_side && p.pos().x <= (- penalty_area_abs_x) )
                    || ( p.side() == NEUTRAL && p.pos().absX() <= penalty_area_abs_x )
                    || ( p.pos().x >= (+ penalty_area_abs_x) ) ) )
          {
              return ServerParam::i().catchableArea();
          }

          return ( p.playerTypePtr()
                   ? p.playerTypePtr()->kickableArea()
                   : ServerParam::i().defaultKickableArea() );
      }
};

/*!
  \class PlayerEvaluatorComparator
  \brief compare evaluated values of two player objects
 */
class RCSC_PLAYER_EVALUATOR_DEPRECATED PlayerEvaluatorComparator {
private:
    //! evaluator to evaluate each player
    PlayerEvaluator::ConstPtr M_evaluator;

    // not used
    PlayerEvaluatorComparator() = delete;
public:
    /*!
      \brief constructor
      \param evaluator dynamically allocated evaluator object
      to evaluate each player
    */
    explicit
    PlayerEvaluatorComparator( const PlayerEvaluator * evaluator )
        : M_evaluator( PlayerEvaluator::ConstPtr( evaluator ) )
      { }

    /*!
      \brief compare two players
      \param lhs a player to check
      \param rhs a player to check
      \return true if evaluation value of lhs is less than rhs
    */
    bool operator()( const AbstractPlayerObject * lhs,
                     const AbstractPlayerObject * rhs ) const
      {
          return (*M_evaluator)( *lhs ) < (*M_evaluator)( *rhs );
      }
};

}

#undef RCSC_PLAYER_EVALUATOR_DEPRECATED

#if defined( __GNUC__ )
#pragma GCC diagnostic pop
#endif

#endif
