// -*-c++-*-

/*!
  \file soccer_action.cpp
  \brief abstract player action Source File
*/

/*
 *Copyright:

 Copyright (C) Hiroki SHIMORA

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

#include "soccer_action.h"

namespace rcsc {

long AbstractAction::S_action_object_counter = 0;

// copy() and the deprecated clone() call each other by default, so that a derived
// class needs to override only one of them. copy() will be pure virtual when
// clone() is removed.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

/*-------------------------------------------------------------------*/
std::unique_ptr< NeckAction >
NeckAction::copy() const
{
    return std::unique_ptr< NeckAction >( clone() );
}

/*-------------------------------------------------------------------*/
NeckAction *
NeckAction::clone() const
{
    return copy().release();
}

/*-------------------------------------------------------------------*/
std::unique_ptr< ViewAction >
ViewAction::copy() const
{
    return std::unique_ptr< ViewAction >( clone() );
}

/*-------------------------------------------------------------------*/
ViewAction *
ViewAction::clone() const
{
    return copy().release();
}

/*-------------------------------------------------------------------*/
std::unique_ptr< FocusAction >
FocusAction::copy() const
{
    return std::unique_ptr< FocusAction >( clone() );
}

/*-------------------------------------------------------------------*/
FocusAction *
FocusAction::clone() const
{
    return copy().release();
}

/*-------------------------------------------------------------------*/
std::unique_ptr< ArmAction >
ArmAction::copy() const
{
    return std::unique_ptr< ArmAction >( clone() );
}

/*-------------------------------------------------------------------*/
ArmAction *
ArmAction::clone() const
{
    return copy().release();
}

#pragma GCC diagnostic pop

}
