// -*-c++-*-

/*!
  \file getline.h
  \brief reading a line of the text formation files, with LF or CRLF line endings.
  This header file is not installed.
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

#ifndef RCSC_FORMATION_DETAIL_GETLINE_H
#define RCSC_FORMATION_DETAIL_GETLINE_H

// The parsers of the text formation files (v1, v2, v3, static and CSV) compare
// the lines with the tags (e.g. "End Roles"), and skip the empty lines. A file
// with CRLF line endings leaves '\r' at the end of each line read by
// std::getline(), so these parsers read the lines by this function.
// (docs/plan/2026-12-16-00_cxx20-migration.md 4.3.2, D13)

#include <istream>
#include <string>

namespace rcsc {
namespace detail {

/*!
  \brief read a line as std::getline() does, and remove '\\r' at its end
  \param is the input stream
  \param line the variable to store the line, without '\\n' and '\\r' at its end
  \return true if a line is read. false at the end of the stream or on an error
*/
inline
bool
getline( std::istream & is,
         std::string & line )
{
    if ( ! std::getline( is, line ) )
    {
        return false;
    }

    if ( line.ends_with( '\r' ) )
    {
        line.pop_back();
    }

    return true;
}

}
}

#endif
