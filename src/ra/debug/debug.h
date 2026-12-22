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
#ifndef CNC_RED_ALERT_RA_DEBUG_DEBUG_H_
#define CNC_RED_ALERT_RA_DEBUG_DEBUG_H_

// File: The developers' debug keys, and the developer text table's TXT_* ids.

#include "engine/window/keyboard.h"

namespace ra {

// Indices into the developer text table, DEBUG.ENG, which holds the text of the
// scenario editor and the special options. TextString() turns one of these into
// its string: numbers from 1000 up mean this table, so that they cannot be
// taken for one of the game's own strings in ra/data/text_ids.h. The table
// exists in English only, and holds more strings than the ones named here. The
// trailing comments are the strings.
//
// TODO(konove): Should be switched to decimal
#define TXT_SPECIAL_OPTIONS 0x3ea      // Select Special Options
#define TXT_TRIGGER_EDITOR 0x3fd       // Trigger Editor
#define TXT_TRIGGER_JUST_EVENT 0x3fe   // Just This Event
#define TXT_TRIGGER_AND 0x3ff          // ... and ...
#define TXT_TRIGGER_OR 0x400           // ... or ...
#define TXT_TRIGGER_LINKED 0x401       // ... linked ...
#define TXT_TRIGGER_JUST_ACTION 0x402  // Just This Action
#define TXT_TEAM_EDIT 0x403            // Team Editor
#define TXT_SELLABLE 0x404             // Sellable
#define TXT_REBUILD 0x405              // Rebuild
#define TXT_SPEED_BUILD 0x406          // Building constructin time
#define TXT_SIZE_MAP 0x411             // Size Map

// Acts on a debug key, or does nothing when `input` is not one. The keys do
// nothing unless developer_mode() is on. `input` carries the modifiers held; a
// mouse button, a gadget's key and a key release match no debug key.
//
// The keys change the game directly rather than through the event queue, so in
// a multiplayer game they put this machine out of step with the others.
void Debug_Key(engine::window::KeyNumber input);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_DEBUG_DEBUG_H_
