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

/* $Header:   F:\projects\c&c\vcs\code\msglist.cpv   1.4   16 Oct 1995 16:48:20
 * JOE_BOSTIC  $ */
/***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : MSGLIST.CPP                              *
 *                                                                         *
 *                   Programmer : Bill R. Randolph                         *
 *                                                                         *
 *                   Start Date : 05/22/95                                 *
 *                                                                         *
 *                  Last Update : June 26, 1995 [BRR]                      *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   MessageListClass::Add_Edit -- Adds editable string to message list    *
 *   MessageListClass::Add_Message -- displays the given message           *
 *   MessageListClass::Draw -- Draws the messages                          *
 *   MessageListClass::Get_Edit_Buf -- gets edit buffer                    *
 *   MessageListClass::Init -- Inits message system, sets options          *
 *   MessageListClass::Input -- Handles input for sending messages         *
 *   MessageListClass::Manage -- Manages multiplayer messages              *
 *   MessageListClass::MessageListClass -- constructor                     *
 *   MessageListClass::~MessageListClass -- destructor                     *
 *   MessageListClass::Num_Messages -- returns # messages in the list      *
 *   MessageListClass::Set_Width -- sets allowable width of messages       *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "td/ui/msglist.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "base/array.h"
#include "base/bit.h"
#include "base/buffer.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/text_color.h"
#include "game/ui/text_label.h"
#include "game/ui/widget_skin.h"
#include "td/core/defines.h"
#include "td/ui/dialog.h"
#include "td/ui/ui_skin.h"

namespace td {

MessageLabel::MessageLabel(const game::WidgetSkin& skin, const char* text,
                           const int x, const int y,
                           const engine::gfx::PaletteIndex color,
                           const FontType font, const TextPrintType print_flags)
    : game::TextLabel(skin, text, x, y, color, font, print_flags) {}

MessageLabel::~MessageLabel() = default;

using enum engine::window::KeyNumber;

char MessageListClass::MessageBuffers[MAX_NUM_MESSAGES]
                                     [MAX_MESSAGE_LENGTH + 30];
char MessageListClass::BufferAvail[MAX_NUM_MESSAGES];

/***************************************************************************
 * MessageListClass::MessageListClass -- constructor                       *
 *                                                                         *
 * INPUT:                                                                  *
 *      x,y         coord of upper-left of top message                     *
 *      max_msg      max messages allowed, including edit message          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageListClass::MessageListClass() {
  for (char& i : BufferAvail) {
    i = 1;
  }
}

/***************************************************************************
 * MessageListClass::~MessageListClass -- destructor                       *
 *                                                                         *
 * INPUT:                                                                  *
 *      x,y         coord of upper-left of top message                     *
 *      max_msg      max messages allowed, including edit message          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageListClass::~MessageListClass() { Init(0, 0, 0, 0, 0); }

void MessageListClass::Destroy_Label(const MessageLabel* label) {
  std::erase_if(Labels, [label](const std::unique_ptr<MessageLabel>& owned) {
    return owned.get() == label;
  });
}

/***************************************************************************
 * MessageListClass::Init -- Inits message system, sets options            *
 *                                                                         *
 * INPUT:                                                                  *
 *      x,y         coord of upper-left of top message                     *
 *      max_msg      max messages allowed, including edit message          *
 *      maxchars      max # characters allowed per message                 *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Init(int x, int y, int max_msg, int maxchars,
                            int height) {

  /*------------------------------------------------------------------------
  Remove every entry in the list
  ------------------------------------------------------------------------*/
  while (!MessageList.empty()) {
    game::Gadget* const gadget = MessageList.gadgets().front();
    MessageList.Remove(*gadget);
    Destroy_Label(dynamic_cast<const MessageLabel*>(gadget));
  }

  /*------------------------------------------------------------------------
  Mark all buffers as available
  ------------------------------------------------------------------------*/
  for (char& i : BufferAvail) {
    i = 1;
  }

  /*------------------------------------------------------------------------
  Init variables
  ------------------------------------------------------------------------*/
  MessageX = x;
  MessageY = y;

  MaxMessages = std::min(max_msg, MAX_NUM_MESSAGES);
  MaxChars = std::min<int>(maxchars, static_cast<int>(MAX_MESSAGE_LENGTH));

  Height = height;
  EditLabel = nullptr;
  EditBuf = {};
  EditCurPos = 0;
  EditInitPos = 0;
}

/***************************************************************************
 * MessageListClass::Add_Message -- displays the given message             *
 *                                                                         *
 * INPUT:                                                                  *
 *      txt         text to display                                        *
 *      color         color to draw text in                                *
 *      style         style to use                                         *
 *      timeout      # of ticks the thing is supposed to last (-1 = forever)*
 *                                                                         *
 * OUTPUT:                                                                 *
 *      ptr to new MessageLabel object.                                  *
 *                                                                         *
 * WARNINGS:                                                               *
 * The MessageLabel's text buffer is free'd when the class is free'd,    *
 * so never pass it a static buffer.                                       *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *=========================================================================*/
std::span<char> MessageListClass::Text_Storage(const MessageLabel& label) {
  for (auto& buffer : MessageBuffers) {
    if (label.text() == buffer) {
      return buffer;
    }
  }
  return {};
}

MessageLabel* MessageListClass::Add_Message(char* txt,
                                            engine::gfx::PaletteIndex color,
                                            FontType font, TextPrintType style,
                                            int timeout, uint16_t magic_number,
                                            uint16_t crc) {
  MessageLabel* txtlabel = nullptr;
  int y = 0;
  int position = 0;

  /*------------------------------------------------------------------------
  Prevent a duplicate message.  (The IPXManager Global Channel cannot detect
  a resend of a packet, so sometimes two identical messages appear in a row.)
  ------------------------------------------------------------------------*/
  for (game::Gadget* const gadget : MessageList.gadgets()) {
    txtlabel = dynamic_cast<MessageLabel*>(gadget);
    /*
    ** Dont check for duplicates in multi-segment strings
    */
    if ((!txtlabel->segments()) &&
        ((std::string_view(txtlabel->text()) == txt) &&
         game::PaletteIndexOf(txtlabel->color()) == color &&
         txtlabel->font() == font && txtlabel->print_flags() == style)) {
      return txtlabel;
    }
  }

  /*
  ** If the magic number is a valid message tail then see if we
  ** can add this message to the tail of an existing message (crc's must also
  *match)
  */
  if (magic_number > MESSAGE_HEAD_MAGIC_NUMBER &&
      magic_number < MESSAGE_HEAD_MAGIC_NUMBER + MAX_MESSAGE_SEGMENTS) {
    position = magic_number - MESSAGE_HEAD_MAGIC_NUMBER;
    for (game::Gadget* const gadget : MessageList.gadgets()) {
      txtlabel = dynamic_cast<MessageLabel*>(gadget);
      if (game::PaletteIndexOf(txtlabel->color()) == color &&
          txtlabel->font() == font && txtlabel->print_flags() == style &&
          txtlabel->crc() == crc) {
        const std::string_view current(txtlabel->text());
        const std::string_view incoming(txt);
        const auto current_colon = current.find(':');
        const auto incoming_colon = incoming.find(':');
        const bool same = current_colon == std::string_view::npos ||
                          incoming_colon == std::string_view::npos ||
                          current.substr(0, current_colon) ==
                              incoming.substr(0, incoming_colon);

        if (same) {
          /*
          ** If this message segment hasnt already come through then add it to
          *the existing text
          */
          if ((txtlabel->segments() & base::Bit<uint8_t>(position)) == 0) {
            /*
            ** Search for the ':' to find the actual message after the players
            *name
            */
            if (current_colon != std::string_view::npos &&
                incoming_colon != std::string_view::npos) {
              const auto storage = Text_Storage(*txtlabel);
              const auto offset =
                  current_colon + 1 +
                  (base::ToSize(position) * (COMPAT_MESSAGE_LENGTH - 5));
              if (offset >= storage.size()) {
                return txtlabel;
              }
              base::SafeCopy(
                  storage.subspan(offset).first(std::min<size_t>(
                      storage.size() - offset, COMPAT_MESSAGE_LENGTH - 4)),
                  incoming.substr(incoming_colon + 1));
              /*
              ** Flag this string segment as complete
              */
              txtlabel->set_segments(static_cast<uint8_t>(
                  txtlabel->segments() | base::Bit<uint8_t>(position)));
              return txtlabel;
            }
          } else {
            /*
            ** This segment has already come through for this string so discard
            *it.
            */
            return txtlabel;
          }
        }
      }
    }
  }

  /*------------------------------------------------------------------------
  Count the # of messages; if MaxMessages is going to be exceeded, remove
  the top-most message.
  ------------------------------------------------------------------------*/
  const int num_msg = Num_Messages();
  /*........................................................................
  Remove the top-most message, but don't remove the edit message.
  ........................................................................*/
  if (MaxMessages > 0 && num_msg + 1 > MaxMessages) {
    /*.....................................................................
    If the top label is the edit label, go to the next one; if there is
    no next one, just return.
    .....................................................................*/
    const auto gadgets = MessageList.gadgets();
    const auto top = std::ranges::find_if(
        gadgets,
        [this](const game::Gadget* gadget) { return gadget != EditLabel; });
    if (top == gadgets.end()) {
      return nullptr;
    }
    txtlabel = dynamic_cast<MessageLabel*>(*top);

    /*.....................................................................
    Remove this message from the list; mark its buffer as being available.
    .....................................................................*/
    MessageList.Remove(*txtlabel);
    for (int i = 0; i < MAX_NUM_MESSAGES; i++) {
      if (txtlabel->text() == base::At(MessageBuffers, i)) {
        base::At(BufferAvail, i) = 1;
      }
    }
    Destroy_Label(txtlabel);

    /*.....................................................................
    Recompute everyone's y-coordinate
    .....................................................................*/
    y = MessageY;
    for (game::Gadget* const gadget : MessageList.gadgets()) {
      gadget->SetPosition(base::Point{gadget->x(), y});
      y += Height;
    }
  }

  /*------------------------------------------------------------------------
  Figure out the message's y-coordinate; put it below the other messages
  ------------------------------------------------------------------------*/
  const int x = MessageX;
  y = MessageY + (Height * Num_Messages());

  /*------------------------------------------------------------------------
  Create the message
  ------------------------------------------------------------------------*/
  auto label =
      std::make_unique<MessageLabel>(kUiSkin, txt, x, y, color, font, style);
  if (timeout == -1) {
    label->set_expires_at(0);
  } else {
    label->set_expires_at(engine::platform::SystemTicks() + timeout);
  }

  /*------------------------------------------------------------------------
  Find a buffer to store our message in; if there are none, don't add the
  message.
  ------------------------------------------------------------------------*/
  int found = 0;
  label->set_segments(0);
  label->set_crc(crc);

  for (int i = 0; i < MAX_NUM_MESSAGES; i++) {
    if (base::At(BufferAvail, i)) {
      base::At(BufferAvail, i) = 0;
      base::FillBytes(base::ObjectBytes(base::At(MessageBuffers, i)), 0,
                      MAX_MESSAGE_LENGTH + 30);
      base::SafeCopy(base::At(MessageBuffers, i), txt);

      /*
      ** If this is a segment from a larger message then put it in the right
      *place
      ** in the buffer and clear out the rest with spaces
      */
      if (magic_number >= MESSAGE_HEAD_MAGIC_NUMBER &&
          magic_number < MESSAGE_HEAD_MAGIC_NUMBER + MAX_MESSAGE_SEGMENTS) {
        const std::string_view incoming(txt);
        const auto colon = incoming.find(':');
        if (colon != std::string_view::npos) {
          const auto storage = std::span(base::At(MessageBuffers, i));
          const auto prefix = std::min(colon + 1, storage.size() - 1);
          const auto destination = storage.subspan(prefix);
          constexpr size_t kSegmentSize = COMPAT_MESSAGE_LENGTH - 4;
          for (int segment = 0; segment < MAX_MESSAGE_SEGMENTS; ++segment) {
            const auto offset = base::ToSize(segment) * kSegmentSize;
            if (offset >= destination.size()) {
              break;
            }
            const auto slot = destination.subspan(offset).first(
                std::min(kSegmentSize, destination.size() - offset));
            if (magic_number - segment != MESSAGE_HEAD_MAGIC_NUMBER) {
              std::ranges::fill(slot, ' ');
            } else {
              base::SafeCopy(slot, incoming.substr(colon + 1));
            }
          }
          base::At(destination, std::min(destination.size(),
                                         kSegmentSize * MAX_MESSAGE_SEGMENTS) -
                                    1) = '\0';
        }
        position = magic_number - MESSAGE_HEAD_MAGIC_NUMBER;
        label->set_segments(base::Bit<uint8_t>(position));
      }

      label->set_text(base::At(MessageBuffers, i));
      found = 1;
      break;
    }
  }
  if (!found) {
    return nullptr;
  }
  txtlabel = Labels.emplace_back(std::move(label)).get();

  /*------------------------------------------------------------------------
  Attach the message to our list
  ------------------------------------------------------------------------*/
  MessageList.Add(*txtlabel);

  return txtlabel;
}

/***************************************************************************
 * MessageListClass::Add_Edit -- Adds editable string to message list      *
 *                                                                         *
 * INPUT:                                                                  *
 *      color         color of edit message                                *
 *      style         style of edit message                                *
 *      to            string: who to send to                               *
 *      width			width of editbox in pixels *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      ptr to new MessageLabel                                          *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/22/1995 BRR : Created.                                             *
 *=========================================================================*/
MessageLabel* MessageListClass::Add_Edit(engine::gfx::PaletteIndex color,
                                         FontType font, TextPrintType style,
                                         char* to, int width) {
  /*------------------------------------------------------------------------
  Do nothing if we're already in "edit" mode
  ------------------------------------------------------------------------*/
  if (EditLabel) {
    return nullptr;
  }

  /*------------------------------------------------------------------------
  Initialize the buffer positions; add a new label to the label list.
  ------------------------------------------------------------------------*/
  EditCurPos = EditInitPos = static_cast<int>(std::string_view(to).size());
  EditLabel = Add_Message(to, color, font, style, -1, 0, 0);
  Width = width;

  /*------------------------------------------------------------------------
  Save our edit buffer pointer.
  ------------------------------------------------------------------------*/
  if (EditLabel) {
    EditBuf = Text_Storage(*EditLabel);
    EditCurPos = EditInitPos =
        static_cast<int>(std::string_view(EditLabel->text()).size());
  } else {
    EditBuf = {};
  }

  return EditLabel;
}

/***************************************************************************
 * MessageListClass::Get_Edit_Buf -- gets edit buffer                      *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      ptr to edit buffer, minus the "To:" header                         *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/21/1995 BRR : Created.                                             *
 *=========================================================================*/
char* MessageListClass::Get_Edit_Buf() {
  if (EditBuf.empty()) {
    return nullptr;
  }

  return EditBuf.subspan(base::ToSize(EditInitPos)).data();
}

/***************************************************************************
 * MessageListClass::Manage -- Manages multiplayer messages                *
 *                                                                         *
 * If this routine returns true, the caller should update the display.     *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      0 = no change has occurred, 1 = changed                            *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Manage() {
  int changed = 0;

  /*------------------------------------------------------------------------
  Loop through all messages
  ------------------------------------------------------------------------*/
  // A copy: the loop takes labels out of MessageList.
  const auto current = MessageList.gadgets();
  const std::vector<game::Gadget*> gadgets(current.begin(), current.end());
  for (game::Gadget* const gadget : gadgets) {
    auto* const txtlabel = dynamic_cast<MessageLabel*>(gadget);
    /*.....................................................................
    If this message's time is up, remove it from the list
    .....................................................................*/
    if (txtlabel->expires_at() != 0 &&
        engine::platform::SystemTicks() > txtlabel->expires_at()) {
      /*..................................................................
      If we're about to delete the edit message, clear our edit message
      values.
      ..................................................................*/
      if (txtlabel == EditLabel) {
        EditLabel = nullptr;
        EditBuf = {};
      }
      /*..................................................................
      Remove this entry
      ..................................................................*/
      MessageList.Remove(*txtlabel);
      for (int i = 0; i < MAX_NUM_MESSAGES; i++) {
        if (txtlabel->text() == base::At(MessageBuffers, i)) {
          base::At(BufferAvail, i) = 1;
        }
      }
      Destroy_Label(txtlabel);
      changed = 1;
    }
  }

  /*------------------------------------------------------------------------
  If a changed has been made, recompute the y-coord of all messages
  ------------------------------------------------------------------------*/
  if (changed) {
    int y = MessageY;
    for (game::Gadget* const gadget : MessageList.gadgets()) {
      gadget->SetPosition(base::Point{gadget->x(), y});
      y += Height;
    }
  }

  return changed;
}

/***************************************************************************
 * MessageListClass::Input -- Handles input for sending messages           *
 *                                                                         *
 * INPUT:                                                                  *
 *      input         key value to process                                 *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      1 = caller should redraw the message list (no need to complete     *
 *        refresh, though)                                                 *
 *      2 = caller should completely refresh the display.                  *
 *      3 = caller should send the edit message.                           *
 *      (sets 'input' to 0 if it processes it.)                            *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Input(engine::window::KeyNumber& input) {
  int retcode = 0;

  /*------------------------------------------------------------------------
  Do nothing if nothing to do.
  ------------------------------------------------------------------------*/
  if (input == KN_NONE) {
    return 0;
  }

  /*------------------------------------------------------------------------
  If we're in 'edit mode', handle keys
  ------------------------------------------------------------------------*/
  if (EditLabel) {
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
      /*------------------------------------------------------------------
      ESC = abort message
      ------------------------------------------------------------------*/
      case '\x1b':
        EditLabel->set_expires_at(1);  // force it to be removed
        input = KN_NONE;
        break;

      /*------------------------------------------------------------------
      RETURN = send the message
      ------------------------------------------------------------------*/
      case '\r':
        EditLabel->set_expires_at(1);  // force it to be removed
        retcode = 3;
        input = KN_NONE;
        break;

      /*------------------------------------------------------------------
      BACKSPACE = remove a character
      ------------------------------------------------------------------*/
      case '\b':
        if (EditCurPos > EditInitPos) {
          EditCurPos--;
          base::At(EditBuf, base::ToSize(EditCurPos)) = 0;
          retcode = 2;
        }
        input = KN_NONE;
        break;

      /*------------------------------------------------------------------
      default: add a character.  Reserve the last buffer position for null.
      (EditCurPos - EditInitPos) is the buffer index # of the next
      character, after the "To:" prefix.
      ------------------------------------------------------------------*/
      default:
        if ((EditCurPos - EditInitPos < MaxChars - 1) &&
            base::ToSize(EditCurPos + 1) < EditBuf.size() && (ascii >= ' ')) {
          base::At(EditBuf, base::ToSize(EditCurPos)) = ascii;
          EditCurPos++;
          base::At(EditBuf, base::ToSize(EditCurPos)) = '\0';
          retcode = 1;

          /*
          ** Verify that the additional character would not overrun the on
          *screen edit box.
          */
          const int width =
              StringPixelWidth(TextFontStyle(EditLabel->font().As<FontType>(),
                                             EditLabel->print_flags()),
                               EditBuf.data());
          if (width >= Width) {
            --EditCurPos;
            base::At(EditBuf, base::ToSize(EditCurPos)) = 0;
            retcode = 0;
          }
        }

        input = KN_NONE;
        break;
    }
  }

  return retcode;
}

/***************************************************************************
 * MessageListClass::Draw -- draws messages                                *
 *                                                                         *
 * INPUT:                                                                  *
 *      none                                                               *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/22/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Draw(PixelView& view) {
  if (!MessageList.empty()) {
    game::TheMouse().Hide();
    MessageList.DrawAll(view);
    game::TheMouse().Show();
  }
}

/***************************************************************************
 * MessageListClass::Num_Messages -- returns # messages in the list        *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      # of messages                                                      *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/26/1995 BRR : Created.                                             *
 *=========================================================================*/
int MessageListClass::Num_Messages() {
  return static_cast<int>(MessageList.gadgets().size());
}

/***************************************************************************
 * MessageListClass::Set_Width -- sets allowable width of messages         *
 *                                                                         *
 * INPUT:                                                                  *
 *      width      pixel width                                             *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/26/1995 BRR : Created.                                             *
 *=========================================================================*/
void MessageListClass::Set_Width(int width) {
  for (game::Gadget* const gadget : MessageList.gadgets()) {
    dynamic_cast<MessageLabel*>(gadget)->set_clip_width(width);
  }
}

}  // namespace td
