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

// The modal message box: a captioned dialog with a word-wrapped message and up
// to three buttons, which holds the caller until the player picks one.

#ifndef CNC_RED_ALERT_TD_UI_MSGBOX_H_
#define CNC_RED_ALERT_TD_UI_MSGBOX_H_

#include "td/startup/conquer.h"

namespace td {

// A message box, drawn centred on the visible screen in the dialog style.
//
// The buttons sit along the bottom: the first on the left (centred when it is
// alone), the second on the right and the third between them. Enter picks the
// highlighted button, which starts as the first of two or three and moves with
// the Left and Right keys; Esc picks the rightmost one.
//
// Unlike Red Alert's MessageDialog, the box reports a pick by where the button
// sits on the screen, not by which argument labelled it: with three buttons
// the third (the middle one) is 1 and the second (the right one) is 2. The
// options menu's quit box (td/screens/goptions.cc) is written for this.
//
// Example:
//   if (CCMessageBox().Process(TXT_CONFIRM_EXIT, TXT_YES, TXT_NO) == 0) {...}
class CCMessageBox {
  // Text number of the caption drawn across the top; TXT_NONE for none.
  int Caption;

 public:
  explicit CCMessageBox(int caption = TXT_NONE) : Caption(caption) {}

  // Shows `msg` with buttons labelled `b1txt`, `b2txt` and `b3txt` and waits
  // for the player to pick one. A null or empty label means no such button,
  // and a label is only looked at when the ones before it are present. `msg`
  // is wrapped to lines of at most 255 pixels (510 on a 640-wide screen), and
  // at most 510 characters of it are shown. When `preserve` is true, the screen
  // under the box is saved first and put back before returning.
  //
  // Returns the picked button's place from the left: 0 for the left one, then
  // 1 and 2 (see the class comment). With no buttons at all the box stays up
  // for four seconds, the keyboard buffer is cleared and -1 is returned,
  // leaving the box on screen unless `preserve` takes it down again.
  int Process(const char* msg, const char* b1txt, const char* b2txt = nullptr,
              const char* b3txt = nullptr, bool preserve = false) const;
  // The same, with the message and the labels given as text numbers; TXT_NONE
  // means no such button.
  // Informational boxes ignore which button was pressed.
  // NOLINTNEXTLINE(modernize-use-nodiscard)
  int Process(int msg, int b1txt = TXT_OK, int b2txt = TXT_NONE,
              int b3txt = TXT_NONE, bool preserve = false) const;
  // The same, with the message as text and the labels as text numbers.
  int Process(const char* msg, int b1txt = TXT_OK, int b2txt = TXT_NONE,
              int b3txt = TXT_NONE, bool preserve = false) const;
};

}  // namespace td

#endif  // CNC_RED_ALERT_TD_UI_MSGBOX_H_
