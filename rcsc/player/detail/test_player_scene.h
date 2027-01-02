// -*-c++-*-

/*!
  \file test_player_scene.h
  \brief the scenes of the players written in strings, for the unit tests of WorldModel (not installed)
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

#ifndef RCSC_PLAYER_DETAIL_TEST_PLAYER_SCENE_H
#define RCSC_PLAYER_DETAIL_TEST_PLAYER_SCENE_H

// This header file is used only by the unit tests, and is not installed.
// (docs/plan/2027-01-01-00_player-matcher.md 4.1)

#include <rcsc/common/audio_memory.h>
#include <rcsc/player/action_effector.h>
#include <rcsc/player/body_sensor.h>
#include <rcsc/player/fullstate_sensor.h>
#include <rcsc/player/localization.h>
#include <rcsc/player/player_agent.h>
#include <rcsc/player/visual_sensor.h>
#include <rcsc/player/world_model.h>
#include <rcsc/game_mode.h>
#include <rcsc/game_time.h>

#include <cstdio>
#include <iostream>
#include <memory>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>

namespace rcsc {
namespace test {

/*!
  \brief ActionEffector needs a PlayerAgent, which is an abstract class
*/
class EmptyAgent
    : public PlayerAgent {
protected:
    void actionImpl() override
      { }
};

/*!
  \brief captures std::cerr while this object exists
*/
class CerrCapture {
private:
    std::ostringstream M_os;
    std::streambuf * M_old;

    // not used
    CerrCapture( const CerrCapture & ) = delete;
    CerrCapture & operator=( const CerrCapture & ) = delete;

public:
    CerrCapture()
        : M_old( std::cerr.rdbuf( M_os.rdbuf() ) )
      { }

    ~CerrCapture()
      {
          std::cerr.rdbuf( M_old );
      }

    std::string str() const
      {
          return M_os.str();
      }
};

/*!
  \brief gives the exact positions: DIST - 100 and DIR of the see message are the relative x and y

  The players of a see message are sorted by DIST. In the scenes, this is the order of x,
  which is the order of the distance from self only for the players with the same y at the positive x.
*/
class SceneLocalization
    : public Localization {
public:
    Vector2D self_pos_ = Vector2D( 0.0, 0.0 );
    double face_ = 180.0; //!< the players at the positive x are out of the view cone (in it if our side is RIGHT)
    bool self_pos_valid_ = true;
    bool face_valid_ = true;
    bool ball_valid_ = true;
    int guess_unum_ = Unum_Unknown; //!< given to the players seen without the number at guess_x_ or more
    double guess_x_ = 1000.0;
    bool guess_goalie_ = false; //!< true if the same players are the goalie

    bool updateBySenseBody( const BodySensor & ) override
      {
          return true;
      }

    bool estimateSelfFace( const WorldModel &, const VisualSensor &,
                           double * face, double * err ) override
      {
          *face = face_;
          *err = 0.5;
          return face_valid_;
      }

    bool localizeSelf( const WorldModel &, const VisualSensor &, const ActionEffector &,
                       const double, const double,
                       Vector2D * pos, Vector2D * err ) override
      {
          *pos = self_pos_;
          err->assign( 0.1, 0.1 );
          return self_pos_valid_;
      }

    // The ball is always at 5 m from self, in the direction of the negative x.
    // Without the ball, the lists of the players are not made in the decision.
    bool localizeBallRelative( const WorldModel &, const VisualSensor &, const double, const double,
                               Vector2D * rpos, Vector2D * rpos_err, Vector2D *, Vector2D * ) const override
      {
          rpos->assign( -5.0, 0.0 );
          rpos_err->assign( 0.1, 0.1 );
          return ball_valid_;
      }

    bool localizePlayer( const WorldModel &, const VisualSensor::PlayerT & from,
                         const double, const double, const Vector2D & self_pos, const Vector2D &,
                         PlayerT * to ) const override
      {
          to->unum_ = from.unum_;
          to->goalie_ = from.goalie_;
          to->rpos_.assign( from.dist_ - 100.0, from.dir_ );
          to->pos_ = self_pos + to->rpos_;
          to->dist_error_ = 0.25;
          if ( to->unum_ == Unum_Unknown
               && guess_x_ <= to->pos_.x )
          {
              to->unum_ = guess_unum_;
              to->goalie_ = ( to->goalie_ || guess_goalie_ );
          }
          return from.dir_ < 99.0; // y = 99 is a failure
      }
};

/*!
  \brief gives the messages written in a script to WorldModel, and writes the players to a string.

  Script: the messages in the order of arrival, separated by spaces. "|" is the end of the cycle.
  The positions are the coordinates of the field.

  o5(20,0)    seen player. t: our team, o: their team, u: the team is not seen. 5: the number. o5g: goalie.
              The seen players written in a row are in one see message.
  see         see message without players. The players written just after it are added to it. It is necessary
              for the second see message of a cycle, so that the players are not divided by mistake.
  h16(20,8)   heard player. 1-11: our team, 12-22: their team. h16(20,8,30): with the body angle
  hg(40,0)    heard goalie of their team. The body angle is 10, or hg(40,0,30)
  hb3(20,8)   ball heard from our 3
  ft3(20,0)   player in the fullstate message. The players written in a row are in one message.
              Only for the scenes in which our side is LEFT.
  card:o5     yellow card
  type:o5=3   player type
  sense       sense_body. If it is not written, it is the first message of the cycle.
  decide      decision. If it is not written, it is made at the end of the cycle.
  skip        no decision is made at the end of the cycle
  x3          three cycles with only sense_body

  Result: the teammates, the opponents, and the unknown players, in the order of the lists.

  o5#1(20,0)  id() is 1. o5g: goalie
  !           side() differs from the side of the list
  s2 h1 g1    seenPosCount(), heardPosCount(), ghostCount(). s is not written if the player is seen now,
              h if it was never heard, and g if it is not a ghost.
  ?           playerTypePtr() is null
*/
class PlayerScene {
public:
    WorldModel wm_;
    std::shared_ptr< SceneLocalization > localization_;
    std::shared_ptr< AudioMemory > audio_;
    std::string view_width_ = "normal";
    std::string speed_ = "0 0"; //!< speed of self in sense_body
    std::string neck_ = "0"; //!< neck angle in sense_body

private:
    EmptyAgent M_agent;
    BodySensor M_sense_body;
    int M_cycle;

public:

    explicit
    PlayerScene( const Vector2D & self_pos = Vector2D( 0.0, 0.0 ),
                 const SideID our_side = LEFT )
        : localization_( std::make_shared< SceneLocalization >() ),
          audio_( std::make_shared< AudioMemory >() ),
          M_cycle( 0 )
      {
          localization_->self_pos_ = self_pos;
          wm_.setLocalization( localization_ );
          wm_.setAudioMemory( audio_ );
          wm_.init( "our", our_side, 7, false, 18.0 );
          // the players are cleared in BeforeKickOff
          wm_.updateGameMode( GameMode( GameMode::PlayOn, NEUTRAL, now(), 0, 0 ), now() );
          PlayerObject::reset_player_count();
      }

    GameTime now() const
      {
          return GameTime( M_cycle, 0 );
      }

    const ActionEffector & effector() const
      {
          return M_agent.effector();
      }

    /*!
      \brief play the script after the cycles already played
      \return the players at the end of the script
    */
    std::string play( const std::string & script )
      {
          std::istringstream cycles( script );
          std::string cycle;
          while ( std::getline( cycles, cycle, '|' ) )
          {
              playCycle( cycle );
          }
          return players();
      }

    std::string players() const
      {
          std::string result;
          append( 't', wm_.ourSide(), wm_.teammateObjects(), result );
          append( 'o', wm_.theirSide(), wm_.opponentObjects(), result );
          append( 'u', NEUTRAL, wm_.unknownPlayerObjects(), result );
          return result;
      }

    /*!
      \brief the values of id(): the teammates / the opponents / the unknown players
    */
    std::string ids() const
      {
          std::string result;
          for ( const PlayerObject::List * players : { &wm_.teammateObjects(), &wm_.opponentObjects(), &wm_.unknownPlayerObjects() } )
          {
              if ( players != &wm_.teammateObjects() ) result += "/ ";
              for ( const PlayerObject & p : *players )
              {
                  result += std::to_string( p.id() ) + ' ';
              }
          }
          return result;
      }

private:

    /*!
      \brief a mistake in the script must not change the scene silently
    */
    static
    void checkWord( const std::string & word )
      {
          static const std::string N = "-?[0-9]+(\\.[0-9]+)?";
          static const std::string POS = "\\(" + N + "," + N;
          static const std::regex WORD( "([to]([0-9]{1,2}g?)?|u)" + POS + "\\)"
                                        "|h(-?[0-9]+|g)" + POS + "(," + N + ")?\\)"
                                        "|(hb[0-9]+|f[to][0-9]{1,2})" + POS + "\\)"
                                        "|see|sense|decide|skip|x[1-9][0-9]*"
                                        "|card:[to][0-9]{1,2}|type:[to][0-9]{1,2}=[0-9]+" );
          if ( ! std::regex_match( word, WORD ) )
          {
              throw std::runtime_error( "illegal word in the script: " + word );
          }
      }

    void playCycle( const std::string & cycle )
      {
          ++M_cycle;

          std::istringstream words( cycle );
          std::string word;
          std::string see; // the players of the message that is not complete yet
          std::string fullstate;
          bool decided = false;

          if ( cycle.find( "sense" ) == std::string::npos )
          {
              senseBody();
          }

          while ( words >> word )
          {
              char type = '\0';
              int unum = 0;
              int value = 0;
              double x = 0.0;
              double y = 0.0;
              double body = 0.0;

              checkWord( word );

              const bool seen = ( word[0] == 't' || word[0] == 'o' || word[0] == 'u' )
                  && word.find( '(' ) != std::string::npos;
              const bool full = ( word[0] == 'f' );

              if ( ! seen ) sendSee( see );
              if ( ! full ) sendFullstate( fullstate );

              if ( seen )
              {
                  if ( see.empty()
                       && wm_.seeTime() == now() )
                  {
                      throw std::runtime_error( "the second see message must begin with 'see': " + cycle );
                  }
                  see += seenPlayer( word );
              }
              else if ( full )
              {
                  fullstate += fullstatePlayer( word );
              }
              else if ( word == "see" )
              {
                  see = " ";
              }
              else if ( word == "sense" )
              {
                  senseBody();
              }
              else if ( word == "decide" )
              {
                  decide();
                  decided = true;
              }
              else if ( word == "skip" )
              {
                  decided = true;
              }
              else if ( std::sscanf( word.c_str(), "hg(%lf,%lf,%lf)", &x, &y, &body ) == 3 )
              {
                  audio_->setOpponentGoalie( 2, Vector2D( x, y ), body, now() );
              }
              else if ( std::sscanf( word.c_str(), "hg(%lf,%lf)", &x, &y ) == 2 )
              {
                  audio_->setOpponentGoalie( 2, Vector2D( x, y ), 10.0, now() );
              }
              else if ( std::sscanf( word.c_str(), "hb%d(%lf,%lf)", &unum, &x, &y ) == 3 )
              {
                  audio_->setBall( unum, Vector2D( x, y ), Vector2D( 0.0, 0.0 ), now() );
              }
              else if ( std::sscanf( word.c_str(), "h%d(%lf,%lf,%lf)", &unum, &x, &y, &body ) == 4 )
              {
                  audio_->setPlayer( 2, unum, Vector2D( x, y ), body, -1.0, now() );
              }
              else if ( std::sscanf( word.c_str(), "h%d(%lf,%lf)", &unum, &x, &y ) == 3 )
              {
                  audio_->setPlayer( 2, unum, Vector2D( x, y ), now() );
              }
              else if ( std::sscanf( word.c_str(), "card:%c%d", &type, &unum ) == 2 )
              {
                  wm_.setCard( type == 't' ? wm_.ourSide() : wm_.theirSide(), unum, YELLOW );
              }
              else if ( std::sscanf( word.c_str(), "type:t%d=%d", &unum, &value ) == 2 )
              {
                  wm_.setOurPlayerType( unum, value );
              }
              else if ( std::sscanf( word.c_str(), "type:o%d=%d", &unum, &value ) == 2 )
              {
                  wm_.setTheirPlayerType( unum, value );
              }
              else if ( std::sscanf( word.c_str(), "x%d", &value ) == 1 )
              {
                  for ( int i = 1; i < value; ++i )
                  {
                      decide();
                      ++M_cycle;
                      senseBody();
                  }
              }
          }

          sendSee( see );
          sendFullstate( fullstate );
          if ( ! decided ) decide();
      }

    void decide()
      {
          wm_.updateJustBeforeDecision( M_agent.effector(), now() );
          wm_.updateJustAfterDecision( M_agent.effector() );
      }

    void senseBody()
      {
          M_sense_body.parse( ( "(sense_body " + std::to_string( M_cycle )
                                + " (view_mode high " + view_width_ + ") (stamina 8000 1 130600)"
                                " (speed " + speed_ + ") (head_angle " + neck_ + ")"
                                " (kick 0) (dash 0) (turn 0) (say 0) (turn_neck 0) (catch 0) (move 0) (change_view 0) (change_focus 0)"
                                " (arm (movable 0) (expires 0) (target 0 0) (count 0)) (focus (target none) (count 0))"
                                " (tackle (expires 0) (count 0)) (collision none) (foul (charged 0) (card none)) (focus_point 0 0))" ).c_str(),
                              18.0, now() );
          wm_.updateAfterSenseBody( M_sense_body, M_agent.effector(), now() );
      }

    void sendSee( std::string & players )
      {
          if ( players.empty() ) return;

          VisualSensor see;
          see.parse( ( "(see " + std::to_string( M_cycle ) + " ((b) 5 0)" + players + ")" ).c_str(),
                     "our", 18.0, now() );
          wm_.updateAfterSee( see, M_sense_body, M_agent.effector(), now() );
          players.clear();
      }

    void sendFullstate( std::string & players )
      {
          if ( players.empty() ) return;
          if ( wm_.ourSide() != LEFT ) throw std::runtime_error( "fullstate is only for the scenes of the left side" );

          FullstateSensor fullstate;
          fullstate.parse( ( "(fullstate " + std::to_string( M_cycle )
                             + " (pmode play_on) (vmode high normal) (count 0 0 0 0 0 0 0 0)"
                             " (arm (movable 0) (expires 0) (target 0 0) (count 0)) (score 0 0) ((b) -5 0 0 0)"
                             + players + ")" ).c_str(),
                           LEFT, 18.0, now() );
          wm_.updateAfterFullstate( fullstate, M_agent.effector(), now() );
          players.clear();
      }

    std::string seenPlayer( const std::string & word ) const
      {
          const std::string name = word.substr( 1, word.find( '(' ) - 1 ); // number and goalie
          double x = 0.0;
          double y = 0.0;
          std::sscanf( word.c_str() + word.find( '(' ), "(%lf,%lf)", &x, &y );

          std::string result = ( word[0] == 't' ? " ((p \"our\"" : word[0] == 'o' ? " ((p \"opp\"" : " ((p" );
          if ( ! name.empty() ) result += " " + std::to_string( std::stoi( name ) );
          if ( name.find( 'g' ) != std::string::npos ) result += " goalie";

          char buf[64];
          std::snprintf( buf, sizeof( buf ), ") %.10g %.10g)",
                         x - localization_->self_pos_.x + 100.0, y - localization_->self_pos_.y );
          return result + buf;
      }

    std::string fullstatePlayer( const std::string & word ) const
      {
          char side = '\0';
          int unum = 0;
          double x = 0.0;
          double y = 0.0;
          std::sscanf( word.c_str(), "f%c%d(%lf,%lf)", &side, &unum, &x, &y );

          char buf[160];
          std::snprintf( buf, sizeof( buf ),
                         " ((p %c %d 0) %.10g %.10g 0 0 0 0 (focus_point 0 0) (stamina 8000 1 1 130600))",
                         side == 't' ? 'l' : 'r', unum, x, y );
          return buf;
      }

    void append( const char type,
                 const SideID side,
                 const PlayerObject::List & players,
                 std::string & result ) const
      {
          for ( const PlayerObject & p : players )
          {
              char buf[80];
              if ( ! result.empty() ) result += ' ';
              result += type;
              if ( p.unum() != Unum_Unknown ) result += std::to_string( p.unum() );
              if ( p.goalie() ) result += 'g';
              std::snprintf( buf, sizeof( buf ), "#%d(%g,%g)", p.id(), p.pos().x, p.pos().y );
              result += buf;
              if ( p.side() != side ) result += '!';
              if ( 0 < p.seenPosCount() ) result += 's' + std::to_string( p.seenPosCount() );
              if ( p.heardPosCount() < 1000 ) result += 'h' + std::to_string( p.heardPosCount() );
              if ( 0 < p.ghostCount() ) result += 'g' + std::to_string( p.ghostCount() );
              if ( ! p.playerTypePtr() ) result += '?';
          }
      }
};

}
}

#endif
