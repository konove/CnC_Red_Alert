/*
**	Command & Conquer(tm)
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

/* $Header:   F:\projects\c&c\vcs\code\goptions.h_v   2.19   16 Oct 1995
 * 16:46:26   JOE_BOSTIC  $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : OPTIONS.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : June 8, 1994 *
 *                                                                                             *
 *                  Last Update : June 8, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_TD_SCREENS_GOPTIONS_H_
#define CNC_RED_ALERT_TD_SCREENS_GOPTIONS_H_

#include "base/installed.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "td/data/options.h"

namespace td {

class GameOptionsClass : public OptionsClass {
  static constexpr int kButtonLoad = 1;
  static constexpr int kButtonSave = 2;
  static constexpr int kButtonDelete = 3;
  static constexpr int kButtonGame = 4;
  static constexpr int kButtonQuit = 5;
  static constexpr int kButtonResume = 6;
  static constexpr int kButtonRestate = 7;

  static constexpr int kButtonCount = 8;

 public:
  GameOptionsClass() = default;
  void Adjust_Variables_For_Resolution();
  void Process();

 private:
  base::Rect option_box_;  // The dialog, centred on the screen.
  int ButtonWidth = 0;
  int OButtonHeight = 0;
  int CaptionYPos = 0;
  int ButtonY = 0;
  int Border1Len = 0;
  int Border2Len = 0;
  int ButtonResumeY = 0;
};

void Draw_Caption(PixelView& view, int text, int x, int y, int w);

// Returns the game options that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline GameOptionsClass& TheOptions() {
  return base::Installed<GameOptionsClass>::Get();
}

}  // namespace td

#endif  // CNC_RED_ALERT_TD_SCREENS_GOPTIONS_H_
