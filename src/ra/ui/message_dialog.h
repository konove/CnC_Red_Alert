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

#ifndef CNC_RED_ALERT_RA_UI_MESSAGE_DIALOG_H_
#define CNC_RED_ALERT_RA_UI_MESSAGE_DIALOG_H_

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
//   if (MessageDialog().Show(TXT_CONFIRM_EXIT, TXT_YES, TXT_NO) == 0) {...}
class MessageDialog {
 public:
  explicit MessageDialog(const int caption = TXT_NONE) : caption_(caption) {}

  // Shows `message` with buttons labelled `label1`, `label2` and `label3` and
  // waits for the player to pick one. A null or empty label means no such
  // button, and a label is only looked at when the ones before it are present.
  // `message` is wrapped to lines of at most 510 pixels, and a message of one
  // line is centred. When `restore_screen` is true, the screen under the box is
  // saved first and put back before returning.
  //
  // Returns which button was picked as its argument position: 0 for `label1`,
  // 1 for `label2`, 2 for `label3`. With no buttons at all the box is drawn,
  // the keyboard buffer is cleared and -1 is returned at once, leaving the box
  // on screen unless `restore_screen` takes it down again.
  int Show(const char* message, const char* label1,
           const char* label2 = nullptr, const char* label3 = nullptr,
           bool restore_screen = false) const;
  // The same, with the message and the labels given as text numbers; TXT_NONE
  // means no such button.
  // Informational boxes ignore which button was pressed.
  // NOLINTNEXTLINE(modernize-use-nodiscard)
  int Show(int message, int label1 = TXT_OK, int label2 = TXT_NONE,
           int label3 = TXT_NONE, bool restore_screen = false) const;
  // The same, with the message as text and the labels as text numbers.
  int Show(const char* message, int label1 = TXT_OK, int label2 = TXT_NONE,
           int label3 = TXT_NONE, bool restore_screen = false) const;

 private:
  // Text number of the caption drawn across the top; TXT_NONE for none.
  int caption_;
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_MESSAGE_DIALOG_H_
