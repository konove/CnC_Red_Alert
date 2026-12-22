/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#ifndef CNC_RED_ALERT_RA_DEBUG_DEBUG_KEYS_H_
#define CNC_RED_ALERT_RA_DEBUG_DEBUG_KEYS_H_

// File: The developers' debug keys.

#include "engine/window/keyboard.h"

namespace ra {

// Acts on a debug key, or does nothing when `key` is not one. The caller has
// checked developer_mode(). `key` carries the modifiers held; a mouse button, a
// gadget's key and a key release match no debug key.
//
// The keys change the game directly rather than through the event queue, so in
// a multiplayer game they put this machine out of step with the others.
void HandleDebugKey(engine::window::KeyNumber key);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_DEBUG_DEBUG_KEYS_H_
