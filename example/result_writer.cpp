// -*-c++-*-

/*!
  \file result_writer.cpp
  \brief concrete rcg data handler Source File.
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

#include "result_writer.h"

#include <iostream>

/*-------------------------------------------------------------------*/
/*!

*/
bool
ResultWriter::handleTeam( const int,
                          const rcsc::rcg::TeamT & team_l,
                          const rcsc::rcg::TeamT & team_r )
{
    M_team_l = team_l;
    M_team_r = team_r;
    return true;
}

/*-------------------------------------------------------------------*/
/*!

*/
bool
ResultWriter::handleEOF()
{
    std::cout << M_team_l.name() << ' ' << M_team_l.score()
              << " - "
              << M_team_r.score() << ' ' << M_team_r.name()
              << std::endl;
    return true;
}
