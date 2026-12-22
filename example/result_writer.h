// -*-c++-*-

/*!
  \file result_writer.h
  \brief concrete rcg data handler Header File.
*/

/*
 *Copyright:

 Copyright (C) 2004 Hidehisa Akiyama

 This code is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2, or (at your option)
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

#ifndef RESULT_WRITER_H
#define RESULT_WRITER_H

#include <rcsc/rcg/handler.h>
#include <rcsc/rcg/types.h>

#include <string>
#include <vector>

/*!
  \class ResultWriter
  \brief an example of the rcg data handler.
  It keeps the last team info, and prints the result of the game at the end of the game log.

  A handler implements the pure virtual methods of rcsc::rcg::Handler.
  The methods for the data that are not used only return true.
*/
class ResultWriter
    : public rcsc::rcg::Handler {
private:
    rcsc::rcg::TeamT M_team_l; //!< the last left team info
    rcsc::rcg::TeamT M_team_r; //!< the last right team info

public:

    ResultWriter() = default;

    bool handleEOF() override;

    bool handleShow( const rcsc::rcg::ShowInfoT & ) override
      {
          return true;
      }

    bool handleMsg( const int,
                    const int,
                    const std::string & ) override
      {
          return true;
      }

    bool handleDraw( const int,
                     const rcsc::rcg::drawinfo_t & ) override
      {
          return true;
      }

    bool handlePlayMode( const int,
                         const rcsc::PlayMode ) override
      {
          return true;
      }

    bool handleTeam( const int time,
                     const rcsc::rcg::TeamT & team_l,
                     const rcsc::rcg::TeamT & team_r ) override;

    bool handleServerParam( const rcsc::rcg::ServerParamT & ) override
      {
          return true;
      }

    bool handlePlayerParam( const rcsc::rcg::PlayerParamT & ) override
      {
          return true;
      }

    bool handlePlayerType( const rcsc::rcg::PlayerTypeT & ) override
      {
          return true;
      }

    bool handleTeamGraphic( const char,
                            const int,
                            const int,
                            const std::vector< std::string > & ) override
      {
          return true;
      }
};

#endif
