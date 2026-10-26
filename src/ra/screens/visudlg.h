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

/* $Header: /CounterStrike/VISUDLG.H 1     3/03/97 10:26a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : VISUDLG.H *
 *                                                                                             *
 *                   Programmer : Maria del Mar McCready Legg
 ** Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : Jan 8, 1995 *
 *                                                                                             *
 *                  Last Update : Jan 18, 1995   [MML] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 *---------------------------------------------------------------------------------------------*/

#ifndef CNC_RED_ALERT_RA_SCREENS_VISUDLG_H_
#define CNC_RED_ALERT_RA_SCREENS_VISUDLG_H_

#include "base/rect.h"
#include "ra/assets/screen.h"

namespace ra {

class VisualControlsClass {
 private:
  static constexpr int kButtonBrightness = 1;
  static constexpr int kButtonBase =
      kButtonBrightness;  // Base for zero-indexed button offsets.
  static constexpr int kButtonColor = 2;
  static constexpr int kButtonContrast = 3;
  static constexpr int kButtonTint = 4;
  static constexpr int kButtonReset = 5;
  static constexpr int kButtonOptions = 6;

  // Layout constants.
  // The dialog, centred on the 320x200 screen the layout was made for;
  // Process() doubles it, like every constant below.
  static constexpr base::Rect kOption =
      base::Rect::CenteredIn(216, 122, Screen::kWidth / 2, Screen::kHeight / 2);
  static constexpr int kTextX = kOption.x() + 28;
  static constexpr int kTextY = kOption.y() + 30;
  static constexpr int kSliderX = kOption.x() + 105;
  static constexpr int kSliderY = kOption.y() + 30;
  static constexpr int kSliderWidth = 70;
  static constexpr int kSliderHeight = 5;
  static constexpr int kSliderYSpacing = 11;
  static constexpr int kButtonX = kOption.x() + 63;
  static constexpr int kButtonY = kOption.y() + 102;

 public:
  VisualControlsClass() = default;
  static void Process();
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_SCREENS_VISUDLG_H_
