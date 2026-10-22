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

/***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : MSGLIST.H                                *
 *                                                                         *
 *                   Programmer : Bill R. Randolph                         *
 *                                                                         *
 *                   Start Date : 05/22/95                                 *
 *                                                                         *
 *                  Last Update : May 22, 1995 [BRR]                       *
 *                                                                         *
 * How the messages work:
 **
 * - MPlayerMessageList is a gadget list of all current messages
 **
 * - MPlayerMessageX & Y are the upper left corner of the 1st message *
 * - MPlayerMaxMessages is the max # of messages allowed, including
 ** the editable message; 0 = no limit.
 **
 * - EditLabel points to the textmessage gadget for the current editable
 ** field.  EditBuf points to the char buffer being edited.  EditInitPos
 ** & EditCurPos define buffer index positions.
 **
 * - EditSendAddress is the IPX Address to send the message to when RETURN
 ** is pressed.
 **
 *																									*
 * MessageLabel::expires_at() tells when each message times out (0 means
 * never).
 * When a message's timeout expires, it's deleted.  When a new message is
 * added, the top message is deleted if MPlayerMaxMessages is exceeded.
 *                                                                         *
 * The Edit-able message is never deleted until ESC or RETURN is pressed.
 **
 *                                                                         *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef CNC_RED_ALERT_TD_UI_MSGLIST_H_
#define CNC_RED_ALERT_TD_UI_MSGLIST_H_

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/text_label.h"
#include "game/ui/widget_skin.h"
#include "td/core/defines.h"

namespace td {

// A TextLabel with the fields the message list keeps on each message.
// expires_at is the SystemTicks() value after which the list removes the
// message; 0 means never. segments has one bit set for each segment of a
// multi-packet message received so far, and crc identifies the message those
// segments belong to.
class MessageLabel final : public game::TextLabel {
 public:
  // Takes TextLabel's arguments. Defined in msglist.cc, with the destructor,
  // so the class has an out-of-line virtual function to put its vtable in.
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  MessageLabel(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
               const char* text, int x, int y, engine::gfx::PaletteIndex color,
               FontType font, TextPrintType print_flags);
  ~MessageLabel() override;
  MessageLabel(const MessageLabel&) = delete;
  MessageLabel& operator=(const MessageLabel&) = delete;
  MessageLabel(MessageLabel&&) = delete;
  MessageLabel& operator=(MessageLabel&&) = delete;

  [[nodiscard]] int64_t expires_at() const { return expires_at_; }
  void set_expires_at(const int64_t expires_at) { expires_at_ = expires_at; }

  [[nodiscard]] uint8_t segments() const { return segments_; }
  void set_segments(const uint8_t segments) { segments_ = segments; }

  [[nodiscard]] uint16_t crc() const { return crc_; }
  void set_crc(const uint16_t crc) { crc_ = crc; }

 private:
  int64_t expires_at_{0};
  uint8_t segments_{0};
  uint16_t crc_{0};
};

/*
**	Class declaration
*/
class MessageListClass {
 public:
  /*
  **	Constructor/Destructor
  */
  MessageListClass();
  ~MessageListClass();
  MessageListClass(const MessageListClass&) = delete;
  MessageListClass& operator=(const MessageListClass&) = delete;
  MessageListClass(MessageListClass&&) = delete;
  MessageListClass& operator=(MessageListClass&&) = delete;

  /*
  **	Initialization
  */
  void Init(int x, int y, int max_msg, int maxchars, int height);
  MessageLabel* Add_Message(char* txt, engine::gfx::PaletteIndex color,
                            FontType font, TextPrintType style, int timeout,
                            uint16_t magic_number, uint16_t crc);

  /*
  **	Message-editing routines
  */
  MessageLabel* Add_Edit(engine::gfx::PaletteIndex color, FontType font,
                         TextPrintType style, char* to, int width);
  char* Get_Edit_Buf();

  /*
  **	Maintenance routines
  */
  int Manage();
  int Input(engine::window::KeyNumber& input);
  void Draw(PixelView& view);
  int Num_Messages();
  void Set_Width(int width);

 private:
  // Destroys `label`, which the caller has already unlinked from MessageList.
  void Destroy_Label(const MessageLabel* label);

  game::GadgetList MessageList;  // list of messages
  // Owns every label linked into MessageList.
  std::vector<std::unique_ptr<MessageLabel>> Labels;
  int MessageX{0};                       // x-coord of upper-left
  int MessageY{0};                       // y-coord of upper-left
  int MaxMessages{0};                    // max messages allowed
  int MaxChars{0};                       // max allowed chars per message
  int Height{0};                         // height in pixels
  MessageLabel* EditLabel{nullptr};      // ptr to current edit label
  std::span<char> EditBuf;               // ptr to current edit buffer
  int EditCurPos{0};                     // current edit position
  int EditInitPos{0};                    // initial edit position
  int Width = 0;                // Maximum width in pixels of editable string

  /*
  ** Static buffers provided for messages.  They must be long enough for
  ** both the message, and for the "To" prefix on edited messages, or
  ** the "From:" prefix on received messages.
  */
  static std::span<char> Text_Storage(const MessageLabel& label);
  static char MessageBuffers[MAX_NUM_MESSAGES][MAX_MESSAGE_LENGTH + 30];
  static char BufferAvail[MAX_NUM_MESSAGES];
};

}  // namespace td

#endif  // CNC_RED_ALERT_TD_UI_MSGLIST_H_
