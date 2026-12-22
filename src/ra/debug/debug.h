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

// File: The developers' debug keys, and the developer text table's string
// numbers.

#include "engine/window/keyboard.h"

namespace ra {

// Numbers of strings in the developer text table, DEBUG.ENG, which holds the
// text of the scenario editor and the special options. TextString() turns one
// of these into its string: numbers from 1000 up mean this table, so that they
// cannot be taken for one of the game's own strings in ra/data/text_ids.h. The
// table exists in English only, and holds more strings than the ones named
// here.
//
// "Select Special Options"
inline constexpr int kDebugTextSpecialOptions = 1002;
// "Trigger Editor"
inline constexpr int kDebugTextTriggerEditor = 1021;
// "Just This Event"
inline constexpr int kDebugTextTriggerJustEvent = 1022;
// "... and ..."
inline constexpr int kDebugTextTriggerAnd = 1023;
// "... or ..."
inline constexpr int kDebugTextTriggerOr = 1024;
// "... linked ..."
inline constexpr int kDebugTextTriggerLinked = 1025;
// "Just This Action"
inline constexpr int kDebugTextTriggerJustAction = 1026;
// "Team Editor"
inline constexpr int kDebugTextTeamEditor = 1027;
// "Sellable"
inline constexpr int kDebugTextSellable = 1028;
// "Rebuild"
inline constexpr int kDebugTextRebuild = 1029;
// "Building constructin time accelerated?"
inline constexpr int kDebugTextSpeedBuild = 1030;
// "Size Map"
inline constexpr int kDebugTextSizeMap = 1041;

// Acts on a debug key, or does nothing when `key` is not one. The keys do
// nothing unless developer_mode() is on. `key` carries the modifiers held; a
// mouse button, a gadget's key and a key release match no debug key.
//
// The keys change the game directly rather than through the event queue, so in
// a multiplayer game they put this machine out of step with the others.
void HandleDebugKey(engine::window::KeyNumber key);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_DEBUG_DEBUG_H_
