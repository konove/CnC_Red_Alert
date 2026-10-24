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

// The modal message box: a captioned dialog with a word-wrapped message and up
// to three buttons, which holds the caller until the player picks one.

#ifndef CNC_RED_ALERT_RA_UI_MSGBOX_H_
#define CNC_RED_ALERT_RA_UI_MSGBOX_H_

#include "ra/data/text_ids.h"

namespace ra {

// A message box, drawn centred on the visible screen in the dialog style.
//
// The buttons sit along the bottom: the first on the left (centred when it is
// alone), the second on the right and the third between them. Enter picks the
// highlighted button, which starts as the first and moves with the Left and
// Right keys in screen order; Esc picks the rightmost one (the second, or the
// first when it is alone). GameState::cancel_msgbox() works like Esc, so that
// WOL can take a box down when the server answers before the player does; the
// box clears the flag when it acts on it.
//
// Example:
//   if (WWMessageBox().Process(TXT_CONFIRM_EXIT, TXT_YES, TXT_NO) == 0) {...}
class WWMessageBox {
  // Text number of the caption drawn across the top; TXT_NONE for none.
  int Caption;

 public:
  explicit WWMessageBox(int caption = TXT_NONE) : Caption(caption) {}

  // Shows `msg` with buttons labelled `b1txt`, `b2txt` and `b3txt` and waits
  // for the player to pick one. A null or empty label means no such button,
  // and a label is only looked at when the ones before it are present.
  // `msg` is wrapped to lines of at most 510 pixels and cut at 510 characters;
  // a message of one line is centred. When `preserve` is true, the screen
  // under the box is saved first and put back before returning.
  //
  // Returns which button was picked as its argument position: 0 for `b1txt`,
  // 1 for `b2txt`, 2 for `b3txt`. With no buttons at all the box is drawn, the
  // keyboard buffer is cleared and -1 is returned at once, leaving the box on
  // screen unless `preserve` takes it down again.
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

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_MSGBOX_H_
