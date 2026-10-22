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

/* $Header: /CounterStrike/MSGLIST.CPP 2     3/04/97 2:52p Joe_bostic $ */
/***************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : MSGLIST.CPP                              *
 *                                                                         *
 *                   Programmer : Bill R. Randolph                         *
 *                                                                         *
 *                   Start Date : 05/22/95                                 *
 *                                                                         *
 *                  Last Update : March 4, 1997 [JLB]                      *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   MessageListClass::MessageListClass -- constructor                     *
 *   MessageListClass::~MessageListClass -- destructor                     *
 *   MessageListClass::Init -- Inits message system, sets options          *
 *   MessageListClass::Add_Message -- displays the given message           *
 *   MessageListClass::Get_Message -- retrieves given message              *
 *   MessageListClass::Get_Label -- retrieves given text label
 ** MessageListClass::Concat_Message -- concats the given message         *
 *   MessageListClass::Add_Edit -- Adds editable string to message list    *
 *   MessageListClass::Remove_Edit -- removes the edit field               *
 *   MessageListClass::Get_Edit_Buf -- gets edit buffer                    *
 *   MessageListClass::Set_Edit_Color -- sets color of edit gizmo          *
 *   MessageListClass::Manage -- Manages multiplayer messages              *
 *   MessageListClass::Input -- Handles input for sending messages         *
 *   MessageListClass::Draw -- Draws the messages                          *
 *   MessageListClass::Num_Messages -- returns # messages in the list      *
 *   MessageListClass::Set_Width -- sets allowable width of messages       *
 *   MessageListClass::Trim_Message -- trims chars off start of message    *
 *   MessageListClass::Compute_Y -- recomputes y-coord for all messages    *
 *   MessageListClass::Reset -- Reset so no messages are visible.          *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "ra/ui/msglist.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_color.h"
#include "game/ui/text_label.h"
#include "game/ui/widget_skin.h"
#include "ra/assets/audio.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"

namespace ra {

MessageLabel::MessageLabel(const game::WidgetSkin& skin, const char* text,
                           const int x, const int y,
                           const RemapControlType* const color,
                           const FontType font, const TextPrintType print_flags)
    : game::TextLabel(skin, text, x, y, color, font, print_flags) {}

MessageLabel::~MessageLabel() = default;

using enum engine::window::KeyNumber;

/**************************** Globals **************************************/

/***************************************************************************
 * MessageListClass::MessageListClass -- constructor                       *
 *                                                                         *
 * INPUT:                                                                  *
 *    x,y			coord of upper-left of top message * max_msg
 *max messages allowed, including edit message          	*
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageListClass::MessageListClass() {

  //------------------------------------------------------------------------
  // Init all data members
  //------------------------------------------------------------------------

  EditBuf[0] = 0;
  OverflowBuf[0] = 0;

  for (char& i : BufferAvail) {
    i = 1;
  }

}  // end of MessageListClass

/***************************************************************************
 * MessageListClass::~MessageListClass -- destructor                       *
 *                                                                         *
 * INPUT:                                                                  *
 *    x,y			coord of upper-left of top message * max_msg
 *max messages allowed, including edit message          	*
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageListClass::~MessageListClass() {
  Init(0, 0, 0, 0, 0, 0, 0, 0, 0, 0);

}  // end of ~MessageListClass

void MessageListClass::Delete_Label(const MessageLabel* label) {
  std::erase_if(Labels,
                [label](const auto& owned) { return owned.get() == label; });
}

/***************************************************************************
 * MessageListClass::Init -- Inits message system, sets options            *
 *                                                                         *
 * INPUT:                                                                  *
 *    x,y				coord of upper-left of top message *
 *    max_msg			max messages allowed, NOT including edit message
 ** maxchars			max # characters allowed per message * height
 *pixel height of a line of text
 ** edit_x			x-coord of edit field; -1 = put at the top of
 *the		* other messages
 ** edit_y			y-coord of edit field; -1 = put at the top of
 *the		* other messages
 ** overflow_on		true = enable the overflow typing feature
 ** over_start		start index for overflow processing
 ** over_end			end index for overflow processing
 ** width          pixel width of message buffer                         *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Init(int x, int y, int max_msg, int maxchars, int height,
                            int edit_x, int edit_y, int overflow_on,
                            int over_start, int over_end, int width) {

  Width = width;

  //------------------------------------------------------------------------
  //	Remove every entry in the list
  //------------------------------------------------------------------------
  while (!MessageList.empty()) {
    auto& txtlabel =
        dynamic_cast<MessageLabel&>(*MessageList.gadgets().front());
    MessageList.Remove(txtlabel);
    Delete_Label(&txtlabel);
  }

  //------------------------------------------------------------------------
  //	Mark all buffers as available
  //------------------------------------------------------------------------
  for (char& i : BufferAvail) {
    i = 1;
  }

  //------------------------------------------------------------------------
  //	Remove the editable message
  //------------------------------------------------------------------------
  if (IsEdit) {
    EditLabel.reset();
  }

  //------------------------------------------------------------------------
  //	Init variables
  //------------------------------------------------------------------------
  MessageX = x;
  MessageY = y;

  MaxMessages = std::min(max_msg, MAX_NUM_MESSAGES);
  MaxChars = std::min(maxchars, MAX_MESSAGE_LENGTH);

  Height = height;

  //------------------------------------------------------------------------
  // Init the edit field variables.  If edit_x or edit_y is -1, place the
  // edit field above the other messages; otherwise, place it at the desired
  // coords.
  //------------------------------------------------------------------------
  EnableOverflow = overflow_on != 0;
  IsEdit = false;
  if (edit_x == -1 || edit_y == -1) {
    AdjustEdit = true;
    EditX = x;
    EditY = y;
  } else {
    AdjustEdit = false;
    EditX = edit_x;
    EditY = edit_y;
  }
  EditLabel.reset();
  EditBuf[0] = 0;
  OverflowBuf[0] = 0;
  EditCurPos = 0;
  EditInitPos = 0;
  CursorChar = 0;

  //------------------------------------------------------------------------
  // Init the overflow processing indices
  //------------------------------------------------------------------------
  OverflowStart = over_start;
  OverflowEnd = over_end;
  if (OverflowEnd >= MaxChars) {
    OverflowEnd = MaxChars - 1;
  }
  if (OverflowStart >= OverflowEnd) {
    OverflowStart = OverflowEnd - 1;
  }

}  // end of Init

/***********************************************************************************************
 * MessageListClass::Reset -- Reset so no messages are visible. *
 *                                                                                             *
 *    This routine will reset the message list tracker so that any displayed
 *messages are      * cleared. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/04/1997 JLB : Created. *
 *=============================================================================================*/
void MessageListClass::Reset() {
  //------------------------------------------------------------------------
  //	Remove every entry in the list
  //------------------------------------------------------------------------
  while (!MessageList.empty()) {
    auto& txtlabel =
        dynamic_cast<MessageLabel&>(*MessageList.gadgets().front());
    MessageList.Remove(txtlabel);
    Delete_Label(&txtlabel);
  }

  //------------------------------------------------------------------------
  //	Mark all buffers as available
  //------------------------------------------------------------------------
  for (char& index : BufferAvail) {
    index = 1;
  }

  //------------------------------------------------------------------------
  //	Remove the editable message
  //------------------------------------------------------------------------
  if (IsEdit) {
    EditLabel.reset();
  }

  //------------------------------------------------------------------------
  //	Init variables
  //------------------------------------------------------------------------
  EditLabel.reset();
  IsEdit = false;
}

/***************************************************************************
 * MessageListClass::Add_Message -- displays the given message             *
 *                                                                         *
 * INPUT:                                                                  *
 *		name			name of sender, NULL = none
 ** id				numerical ID for this message
 ** txt         text to display                                        	* color
 *color to draw text in                                		* style style to
 *use                                         		* timeout     # of ticks
 *the thing is supposed to last (-1 = forever)	*
 *                                                                         *
 * OUTPUT:                                                                 *
 *    ptr to new MessageLabel object. *
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *   10/16/1996 JLB : Audio feedback added.                                *
 *=========================================================================*/
MessageLabel* MessageListClass::Add_Message(const char* name, int id,
                                            const char* txt,
                                            PlayerColorType color,
                                            FontType font, TextPrintType style,
                                            int timeout) {
  MessageLabel* txtlabel = nullptr;
  int i = 0;
  char message[MAX_MESSAGE_LENGTH + 30];
  char temp[MAX_MESSAGE_LENGTH + 30];
  char save = 0;
  int mess_start = 0;

  //------------------------------------------------------------------------
  // Combine the name & message text, if there's a name given
  //------------------------------------------------------------------------
  if (name) {
    absl::SNPrintF(message, sizeof(message), "%s:%s", name, txt);
  } else {
    base::SafeCopy(message, txt);
  }

  //------------------------------------------------------------------------
  //	Check that printing this wont overrun the width of the print area on
  // screen
  //------------------------------------------------------------------------

  int print_this_pass = 0;
  const FontStyle font_style = TextFontStyle(font, style);
  int wid = StringPixelWidth(font_style, message);
  if (wid >= Width - 8) {
    //------------------------------------------------------------------------
    //	Bugger. Its too long. Loop through and find out how many chars we can
    // print
    //------------------------------------------------------------------------
    if (name) {
      absl::SNPrintF(temp, sizeof(temp), "%s:", name);
      mess_start = static_cast<int>(std::string_view(name).size()) + 1;
    } else {
      mess_start = 0;
    }
    for (int j = 1; std::cmp_less(j, std::string_view(txt).size()); j++) {
      base::SafeCopy(base::Suffix(temp, mess_start),
                     std::string_view(txt).substr(0, base::ToSize(j)));
      base::At(temp, mess_start + j) = 0;
      wid = StringPixelWidth(font_style, temp);
      if (wid >= Width - 8) {
        print_this_pass = mess_start + j - 1;
        break;
      }
    }

    //------------------------------------------------------------------------
    //	Prematurely terminate the string so it doesn't all print.
    // We will re-enter at the end to print the rest.
    //------------------------------------------------------------------------
    if (print_this_pass) {
      save = base::At(message, print_this_pass);
      base::At(message, print_this_pass) = 0;
    }
  }

  //------------------------------------------------------------------------
  //	Remove the top-most message if we're about to exceed the max allowed
  //------------------------------------------------------------------------
  if (MaxMessages > 0 && Num_Messages() + 1 > MaxMessages) {
    if (MessageList.empty()) {
      return nullptr;
    }
    auto& top = dynamic_cast<MessageLabel&>(*MessageList.gadgets().front());
    txtlabel = &top;

    //.....................................................................
    //	Remove this message from the list; mark its buffer as being available.
    //.....................................................................
    MessageList.Remove(*txtlabel);
    for (i = 0; i < MAX_NUM_MESSAGES; i++) {
      if (txtlabel->text() == base::At(MessageBuffers, i)) {
        base::At(BufferAvail, i) = 1;
      }
    }
    Delete_Label(txtlabel);
  }

  //------------------------------------------------------------------------
  //	Create the message
  //------------------------------------------------------------------------
  //------------------------------------------------------------------------
  //	Find a buffer to store our message in; if there are none, don't add the
  //	message.
  //------------------------------------------------------------------------
  int found = 0;
  for (i = 0; i < MAX_NUM_MESSAGES; i++) {
    if (base::At(BufferAvail, i)) {
      base::At(BufferAvail, i) = 0;
      base::FillBytes(base::ObjectBytes(base::At(MessageBuffers, i)), 0,
                      MAX_MESSAGE_LENGTH + 30);
      base::SafeCopy(base::At(MessageBuffers, i), message);
      found = 1;
      break;
    }
  }
  if (!found) {
    return nullptr;
  }

  // The label keeps a pointer to its text, so it is built on the message
  // buffer, never on the local copy.
  txtlabel = Labels
                 .emplace_back(std::make_unique<MessageLabel>(
                     kUiSkin, base::At(MessageBuffers, i), MessageX, MessageY,
                     &ThePalettes().color_remaps().at(color), font, style))
                 .get();
  if (timeout == -1) {
    txtlabel->set_expires_at(0);
  } else {
    txtlabel->set_expires_at(engine::platform::SystemTicks() + timeout);
  }
  txtlabel->set_message_id(id);

  PlaySoundEffect(VOC_INCOMING_MESSAGE);

  //------------------------------------------------------------------------
  //	Attach the message to our list
  //------------------------------------------------------------------------
  MessageList.Add(*txtlabel);

  //------------------------------------------------------------------------
  //	Recompute all messages' y-coordinate values
  //------------------------------------------------------------------------
  Compute_Y();

  //------------------------------------------------------------------------
  //	If we terminated the string before the end then we need to reenter to
  // add a new message with the rest of the string.
  //------------------------------------------------------------------------
  if (save) {
    base::At(message, print_this_pass) = save;
    Add_Message(name, id, base::Suffix(message, print_this_pass).data(), color,
                font, style, timeout);
  }

  return txtlabel;

}  // end of Add_Message

/***************************************************************************
 * MessageListClass::Get_Message -- retrieves given message                *
 *                                                                         *
 * INPUT:                                                                  *
 *		id			ID of message to get
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		ptr to message text, NULL if not found
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/07/1995 BRR : Created.                                             *
 *=========================================================================*/
const char* MessageListClass::Get_Message(int id) {
  //------------------------------------------------------------------------
  // Scan the message list, searching for the given ID
  //------------------------------------------------------------------------
  for (game::Gadget* const gadg : MessageList.gadgets()) {
    const auto& label = dynamic_cast<MessageLabel&>(*gadg);
    if (label.message_id() == id) {
      return label.text();
    }
  }

  return nullptr;

}  // end of Get_Message

/***************************************************************************
 * MessageListClass::Get_Label -- retrieves given text label
 **
 *                                                                         *
 * INPUT:                                                                  *
 *		id			ID of message to get
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		ptr to message text, NULL if not found
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/07/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageLabel* MessageListClass::Get_Label(int id) {
  //------------------------------------------------------------------------
  // Scan the message list, searching for the given ID
  //------------------------------------------------------------------------
  for (game::Gadget* const gadg : MessageList.gadgets()) {
    auto& label = dynamic_cast<MessageLabel&>(*gadg);
    if (label.message_id() == id) {
      return &label;
    }
  }

  return nullptr;

}  // end of Get_Label

/***************************************************************************
 * MessageListClass::Concat_Message -- concats the given message           *
 *                                                                         *
 * INPUT:                                                                  *
 *		name			name of sender; NULL = none
 ** id				ID of message to concatenate to
 ** txt			text to concatenate onto existing message
 ** timeout		new timeout for message
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		1 = OK, 0 = error (id or name not found)
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		If the required message doesn't exist, this routine does
 *nothing.		*
 *                                                                         *
 * HISTORY:                                                                *
 *   11/07/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Concat_Message(const char* name, int id, const char* txt,
                                     int timeout) {
  int min_chars = 0;
  int max_chars = 0;
  MessageLabel* tlabel = nullptr;

  //------------------------------------------------------------------------
  // If no name is given, or the concatenation feature is turned off,
  // don't concatenate the message
  //------------------------------------------------------------------------
  if (!name || !EnableOverflow) {
    return 0;
  }

  //------------------------------------------------------------------------
  // Scan through all active messages, searching for one with a matching
  // name & ID
  //------------------------------------------------------------------------
  for (game::Gadget* const gadg : MessageList.gadgets()) {
    auto& label = dynamic_cast<MessageLabel&>(*gadg);
    if (label.message_id() == id &&
        std::string_view(label.text()).starts_with(name)) {
      tlabel = &label;
      break;
    }
  }

  //------------------------------------------------------------------------
  // name and ID not found; return
  //------------------------------------------------------------------------
  if (tlabel == nullptr) {
    return 0;
  }

  //------------------------------------------------------------------------
  // set a pointer to the text string, plus the name and colon
  //------------------------------------------------------------------------
  std::span<char> message_storage;
  for (auto& buffer : MessageBuffers) {
    if (std::data(buffer) == tlabel->text()) {
      message_storage = buffer;
      break;
    }
  }
  const auto prefix = std::string_view(name).size() + 1;
  if (prefix >= message_storage.size()) {
    return 0;
  }
  const auto msg = message_storage.subspan(prefix);

  //------------------------------------------------------------------------
  // If there's room enough in the message, just add the given string
  //------------------------------------------------------------------------
  if (static_cast<int>(std::string_view(msg.data()).size()) +
          static_cast<int>(std::string_view(txt).size()) <
      MaxChars) {
    //---------------------------------------------------------------------
    // We need to trim the message if there is no room to draw it
    //---------------------------------------------------------------------
    std::vector<char> concat_test(base::ToSize(MaxChars + 1));
    const FontStyle font =
        TextFontStyle(tlabel->font().As<FontType>(), tlabel->print_flags());
    const int name_width = StringPixelWidth(font, tlabel->text()) -
                           StringPixelWidth(font, msg.data());

    base::SafeCopy(std::span(concat_test).first(base::ToSize(MaxChars)),
                   msg.data());
    base::SafeAppend(std::span(concat_test).first(base::ToSize(MaxChars)), txt);
    int width = StringPixelWidth(font, concat_test.data()) + name_width;
    min_chars = 10;

    while (width >= Width - 8) {
      max_chars = std::max<int>(
          static_cast<int>(std::string_view(msg.data()).size()), min_chars);

      if (Trim_Message({}, msg, min_chars, max_chars, 0) == 0) {
        break;
      }

      base::SafeCopy(std::span(concat_test).first(base::ToSize(MaxChars)),
                     msg.data());
      base::SafeAppend(std::span(concat_test).first(base::ToSize(MaxChars)),
                       txt);

      width = StringPixelWidth(font, concat_test.data()) + name_width;
    }

    base::SafeAppend(msg, txt);
  }

  //------------------------------------------------------------------------
  // Otherwise, trim off some characters from the beginning of the
  // message.  Trim off at least enough to leave room for the new text.
  // Trim from left to right to remove the minimum required text.
  //------------------------------------------------------------------------
  else {
    min_chars = static_cast<int>(std::string_view(msg.data()).size()) +
                static_cast<int>(std::string_view(txt).size()) - MaxChars;
    max_chars = std::max<int>(
        static_cast<int>(std::string_view(msg.data()).size()), min_chars);
    Trim_Message({}, msg, min_chars, max_chars, 0);
    base::SafeCopy(msg, txt);
  }

  //------------------------------------------------------------------------
  // Set the new timeout value for the message
  //------------------------------------------------------------------------
  if (timeout == -1) {
    tlabel->set_expires_at(0);
  } else {
    tlabel->set_expires_at(engine::platform::SystemTicks() + timeout);
  }

  return 1;

}  // end of Concat_Message

/***********************************************************************************************
 * MessageListClass::Set_Edit_Focus -- Give the gadget system focus to the edit
 *box            *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   Nothing *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 10/19/96 4:41PM ST : Created *
 *=============================================================================================*/
void MessageListClass::Set_Edit_Focus() {
  if (IsEdit) {
    EditLabel->SetFocus();
  }
}

/***********************************************************************************************
 * MessageListClass::Has_Edit_Focus -- Find out if the edit box has the input
 *focus            *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   Nothing *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 10/19/96 4:41PM ST : Created *
 *=============================================================================================*/
bool MessageListClass::Has_Edit_Focus() {
  if (IsEdit) {
    return EditLabel->HasFocus();
  }
  return false;
}

/***************************************************************************
 * MessageListClass::Add_Edit -- Adds editable string to message list      *
 *                                                                         *
 * INPUT:                                                                  *
 *    color			color of edit message * style
 *style of edit message                                		* to
 *string: who to send to; NULL = none
 ** cursor		character to use as a cursor; 0 = none
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *    ptr to new MessageLabel *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/22/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageLabel* MessageListClass::Add_Edit(PlayerColorType color, FontType font,
                                         TextPrintType style, const char* to,
                                         char cursor, int width) {
  //------------------------------------------------------------------------
  //	Do nothing if we're already in "edit" mode
  //------------------------------------------------------------------------
  if (IsEdit) {
    EditLabel->SetFocus();
    return nullptr;
  }

  //------------------------------------------------------------------------
  //	Remove the top-most message if we're about to exceed the max allowed
  //------------------------------------------------------------------------
  if (AdjustEdit && Num_Messages() + 1 > MaxMessages && !MessageList.empty()) {
    auto& txtlabel =
        dynamic_cast<MessageLabel&>(*MessageList.gadgets().front());
    MessageList.Remove(txtlabel);
    for (int i = 0; i < MAX_NUM_MESSAGES; i++) {
      if (txtlabel.text() == base::At(MessageBuffers, i)) {
        base::At(BufferAvail, i) = 1;
      }
    }
    Delete_Label(&txtlabel);
  }

  //------------------------------------------------------------------------
  // If no 'to' field was passed in, ignore it
  //------------------------------------------------------------------------
  if (!to) {
    to = "";
  }

  //------------------------------------------------------------------------
  // Set the cursor character
  //------------------------------------------------------------------------
  CursorChar = cursor;

  //------------------------------------------------------------------------
  //	Initialize the buffer positions; create a new text label object
  //------------------------------------------------------------------------
  base::FillBytes(base::ObjectBytes(EditBuf), 0, sizeof(EditBuf));
  base::SafeCopy(EditBuf, to);
  OverflowBuf[0] = 0;
  EditCurPos = EditInitPos = static_cast<int>(std::string_view(to).size());
  EditLabel = std::make_unique<MessageLabel>(
      kUiSkin, EditBuf, EditX, EditY, &ThePalettes().color_remaps().at(color),
      font, style);

  Width = width;

  if (EditLabel) {
    IsEdit = true;
    EditLabel->SetFocus();
  } else {
    IsEdit = false;
  }

  //------------------------------------------------------------------------
  // If the edit field appears over the message list, recompute the y-value
  // for all messages.  Also, adjust MaxMessages down by one, since there
  // is now one less slot available.
  //------------------------------------------------------------------------
  if (AdjustEdit) {
    Compute_Y();
    MaxMessages--;
  }

  return EditLabel.get();

}  // end of Add_Edit

/***************************************************************************
 * MessageListClass::Remove_Edit -- removes the edit field                 *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/06/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Remove_Edit() {
  //------------------------------------------------------------------------
  // If the edit field is active, delete it
  //------------------------------------------------------------------------
  if (IsEdit) {
    IsEdit = false;
    EditLabel.reset();

    //.....................................................................
    // If the edit field appears over the message list, recompute the
    // y-value for all messages.  Adjust MaxMessages back up, since there
    // is now a new available slot.
    //.....................................................................
    if (AdjustEdit) {
      Compute_Y();
      MaxMessages++;
    }
  }

}  // end if Remove_Edit

/***************************************************************************
 * MessageListClass::Get_Edit_Buf -- gets edit buffer                      *
 *                                                                         *
 * INPUT:                                                                  *
 *    none. *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    ptr to edit buffer, minus the "To:" header *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
char* MessageListClass::Get_Edit_Buf() {
  return std::span(EditBuf).subspan(base::ToSize(EditInitPos)).data();

}  // end of Get_Edit_Buf

/***************************************************************************
 * MessageListClass::Set_Edit_Color -- sets color of edit gizmo            *
 *                                                                         *
 * INPUT:                                                                  *
 *		color		color to set edit label to
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   12/08/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Set_Edit_Color(PlayerColorType color) {
  if (IsEdit) {
    EditLabel->set_color(&ThePalettes().color_remaps().at(color));
  }

}  // end of Set_Edit_Color

/***************************************************************************
 * MessageListClass::Manage -- Manages multiplayer messages                *
 *                                                                         *
 * If this routine returns true, the caller should update the display.     *
 *                                                                         *
 * INPUT:                                                                  *
 *    none. *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    0 = no change has occurred, 1 = changed *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Manage() {
  int changed = 0;

  //------------------------------------------------------------------------
  //	Loop through all messages
  //------------------------------------------------------------------------
  // Walks a copy: removing a label changes the list's own span.
  const std::span<game::Gadget* const> current = MessageList.gadgets();
  const std::vector<game::Gadget*> gadgets(current.begin(), current.end());
  for (game::Gadget* const gadg : gadgets) {
    auto& txtlabel = dynamic_cast<MessageLabel&>(*gadg);
    //.....................................................................
    //	If this message's time is up, remove it from the list
    //.....................................................................
    if (txtlabel.expires_at() != 0 &&
        engine::platform::SystemTicks() > txtlabel.expires_at()) {
      MessageList.Remove(txtlabel);
      for (int i = 0; i < MAX_NUM_MESSAGES; i++) {
        if (txtlabel.text() == base::At(MessageBuffers, i)) {
          base::At(BufferAvail, i) = 1;
        }
      }
      Delete_Label(&txtlabel);
      changed = 1;
    }
  }

  //------------------------------------------------------------------------
  //	If a changed has been made, recompute the y-coord of all messages
  //------------------------------------------------------------------------
  if (changed) {
    Compute_Y();
  }

  return changed;

}  // end of Manage

/***************************************************************************
 * MessageListClass::Input -- Handles input for sending messages           *
 *                                                                         *
 * INPUT:                                                                  *
 *    input         key value to process *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    1 = caller should redraw the message list (no need to complete * refresh,
 *though)                                                 * 2 = caller should
 *completely refresh the display.                  	* 3 = caller should send
 *the edit message.                           	* (sets 'input' to 0 if it
 *processes it.)                          * 4 = caller should send the Overflow
 *buffer *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Input(engine::window::KeyNumber& input) {
  int retcode = 0;

  //------------------------------------------------------------------------
  //	Do nothing if nothing to do.
  //------------------------------------------------------------------------
  if (input == KN_NONE) {
    return 0;
  }

  //------------------------------------------------------------------------
  //	If we're in 'edit mode', handle keys
  //------------------------------------------------------------------------
  if (IsEdit) {
    const auto ascii = game::TheKeyboard().TypedCharacter(input);

    /*
    ** Filter out all special keys except return, escape and backspace
    */
    if (((input & KN_BUTTON) || ascii < ' ') && KeyCode(input) != KN_RETURN &&
        KeyCode(input) != KN_BACKSPACE && KeyCode(input) != KN_ESC) {
      input = KN_NONE;
      return 0;
    }

    switch (ascii) {
      //..................................................................
      //	ESC = abort message
      //..................................................................
      case '\x1b':
        Remove_Edit();
        retcode = 2;
        input = KN_NONE;
        break;

      //..................................................................
      //	RETURN = send the message.
      // Add a space to the end, in case another message gets concatenated
      // onto this one after we send it; then, they won't be mushed
      // together.
      //..................................................................
      case '\r':
        if (EditCurPos == EditInitPos) {
          retcode = 0;
          input = KN_NONE;
          break;
        }
        if (EditCurPos - EditInitPos < MaxChars - 1) {
          base::At(EditBuf, EditCurPos) = ' ';
          EditCurPos++;
          base::At(EditBuf, EditCurPos) = 0;
        }
        Remove_Edit();
        retcode = 3;
        input = KN_NONE;
        break;

      //..................................................................
      //	BACKSPACE = remove a character
      //..................................................................
      case '\b':
        if (EditCurPos > EditInitPos) {
          EditCurPos--;
          base::At(EditBuf, EditCurPos) = 0;
          retcode = 2;
        }
        input = KN_NONE;
        EditLabel->SetFocus();
        break;

      //..................................................................
      // default: add a character.  Reserve the last buffer position for
      // null.  (EditCurPos - EditInitPos) is the buffer index # of the
      // next character, after the "To:" prefix.
      //..................................................................
      default:
        EditLabel->SetFocus();
        bool overflowed = false;
        if (ascii >= ' ') {
          if (EditCurPos - EditInitPos < MaxChars - 1) {
            base::At(EditBuf, EditCurPos) = ascii;
            EditCurPos++;
            base::At(EditBuf, EditCurPos) = 0;
            retcode = 1;

            /*
            ** Verify that the additional character would not overrun the on
            *screen edit box.
            */
            const int width =
                StringPixelWidth(TextFontStyle(EditLabel->font().As<FontType>(),
                                               EditLabel->print_flags()),
                                 EditBuf);
            if (width >= Width - 10) {
              overflowed = true;
              EditCurPos--;
              base::At(EditBuf, EditCurPos) = 0;
              retcode = 0;
            }
          } else {
            //............................................................
            // If there's no room in the buffer, and overflow is enabled,
            // trim the extra characters off (from right to left, to
            // remove the max possible characters), and then add the new
            // character in.
            //............................................................
            overflowed = true;
          }

          if (/*BGEnableOverflow &&*/ overflowed) {
            const int numchars = Trim_Message(
                OverflowBuf,
                std::span(EditBuf).subspan(base::ToSize(EditInitPos)),
                OverflowStart, OverflowEnd, 1);
            EditCurPos -= numchars;
            base::At(EditBuf, EditCurPos) = ascii;
            EditCurPos++;
            base::At(EditBuf, EditCurPos) = 0;
            retcode = 4;
          }
        }
        input = KN_NONE;
        break;
    }
  }

  return retcode;

}  // end of Input

/***************************************************************************
 * MessageListClass::Draw -- draws messages                                *
 *                                                                         *
 * INPUT:                                                                  *
 *    none *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/22/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Draw(PixelView& view) {
  char txt[2] = {0, 0};

  if (IsEdit) {
    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Hide();
    }
    EditLabel->DrawIfNeeded(view, true);

    if (CursorChar && EditCurPos - EditInitPos < MaxChars - 1 &&
        EditLabel->HasFocus()) {
      txt[0] = CursorChar;
      TextPrinter(view,
                  {&game::SchemeOf(EditLabel->color()), game::kTransparentBlack,
                   EditLabel->font().As<FontType>(), EditLabel->print_flags()})
          .Print(txt, {EditLabel->x() +
                           StringPixelWidth(
                               TextFontStyle(EditLabel->font().As<FontType>(),
                                             EditLabel->print_flags()),
                               EditLabel->text()),
                       EditLabel->y()});
    }

    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Show();
    }
  }
  if (!MessageList.empty()) {
    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Hide();
    }
    MessageList.DrawAll(view);
    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Show();
    }
  }

}  // end of Draw

/***************************************************************************
 * MessageListClass::Num_Messages -- returns # messages in the list        *
 *                                                                         *
 * INPUT:                                                                  *
 *    none. *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    # of messages, including the edit field if it's above the messages
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/26/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Num_Messages() {
  int num = static_cast<int>(MessageList.gadgets().size());

  if (IsEdit && AdjustEdit) {
    num++;
  }

  return num;

}  // end of Num_Messages

/***************************************************************************
 * MessageListClass::Set_Width -- sets allowable width of messages         *
 *                                                                         *
 * INPUT:                                                                  *
 *    width      pixel width *
 *                                                                         *
 * OUTPUT:                                                                 *
 *    none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *    none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/26/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Set_Width(int width) {
  for (game::Gadget* const gadg : MessageList.gadgets()) {
    dynamic_cast<MessageLabel&>(*gadg).set_clip_width(width);
  }

  if (IsEdit) {
    EditLabel->set_clip_width(width);
  }

}  // end of Set_Width

/***************************************************************************
 * MessageListClass::Trim_Message -- trims chars off start of message      *
 *                                                                         *
 * INPUT:                                                                  *
 *		dest				buffer to store removed
 *characters in; NULL = none		* src				text
 *buffer to trim
 ** min_chars		min # chars that must be trimmed off
 ** max_chars		max # chars allowed to trim
 ** scandir			0 = left-to-right, 1 = right-to-left
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		# characters removed
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/07/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Trim_Message(std::span<char> dest, std::span<char> src,
                                   int min_chars, int max_chars, int scandir) {
  int i = 0;

  //------------------------------------------------------------------------
  // validate parameters
  //------------------------------------------------------------------------
  if (min_chars <= 0 || src.empty() || src.front() == '\0') {
    return 0;
  }

  const int len = static_cast<int>(std::string_view(src.data()).size());
  min_chars = std::min(min_chars, len);
  max_chars = std::min(max_chars, len);

  //------------------------------------------------------------------------
  // find 1st available white space; if there is none, just trim off
  // 'min_chars' characters.  'i' will be the number of chars to trim.
  // The chars removed will include the white space.
  //------------------------------------------------------------------------
  int found = 0;
  //........................................................................
  // scan from left to right
  //........................................................................
  if (scandir == 0) {
    for (i = min_chars; i <= max_chars; i++) {
      if (isspace(
              static_cast<unsigned char>(base::At(src, base::ToSize(i - 1))))) {
        found = 1;
        break;
      }
    }
  }
  //........................................................................
  // scan from right to left
  //........................................................................
  else {
    for (i = max_chars; i >= min_chars; i--) {
      if (isspace(
              static_cast<unsigned char>(base::At(src, base::ToSize(i - 1))))) {
        found = 1;
        break;
      }
    }
  }
  //........................................................................
  // If no whitespace was found, just set 'i' to the min # characters
  //........................................................................
  if (!found) {
    i = min_chars;
  }

  //------------------------------------------------------------------------
  // Save trimmed characters in the dest buffer, if there is one
  //------------------------------------------------------------------------
  if (!dest.empty()) {
    base::CopyBytes(std::as_writable_bytes(dest), std::as_bytes(src), i);
    base::At(dest, base::ToSize(i)) = '\0';
  }

  //------------------------------------------------------------------------
  // Shift characters over in the source buffer
  //------------------------------------------------------------------------
  base::MoveBytes(std::as_writable_bytes(src),
                  std::as_bytes(src.subspan(base::ToSize(i))), len - i + 1);

  return i;

}  // end of Trim_Message

/***************************************************************************
 * MessageListClass::Compute_Y -- recomputes y-coord for all messages      *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/07/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Compute_Y() {
  int y = 0;

  //------------------------------------------------------------------------
  // If the editable message is attached to the message list, 'AdjustEdit'
  // will be set; so, adjust all y-values downward one line.  Otherwise,
  // the editable message has its own screen coordinates.
  //------------------------------------------------------------------------
  if (IsEdit && AdjustEdit) {
    y = MessageY + Height;
  } else {
    y = MessageY;
  }
  for (game::Gadget* const gadg : MessageList.gadgets()) {
    gadg->SetPosition(base::Point{gadg->x(), y});
    y += Height;
  }

}  // end of Compute_Y

/*************************** end of msglist.cpp ****************************/

}  // namespace ra
