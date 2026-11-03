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

#include "ra/screens/special_options.h"

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/checkbox.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/core/special_flags.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/event.h"
#include "ra/net/network.h"
#include "ra/net/session.h"
#include "ra/startup/conquer.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"

namespace ra {

using enum engine::window::KeyNumber;

void RunSpecialOptionsDialog() {
  // The dialog, centred on the screen.
  constexpr base::Rect kDialog =
      base::Rect::CenteredIn(472, 324, Screen::kWidth, Screen::kHeight);

  // OK sits in the bottom left corner and Cancel in the bottom right.
  constexpr int kOkButtonX = kDialog.x() + 30;
  constexpr int kCancelButtonX = kDialog.right() - 120;
  constexpr int kButtonY = kDialog.bottom() - 30;

  // The check box, with its label to the right.
  constexpr int kCheckBoxX = kDialog.x() + 34;
  constexpr int kCheckBoxY = kDialog.y() + 40;
  constexpr int kLabelGapX = 13;  // Between the box and its label.

  // Gadget ids; Input() reports a clicked button as ButtonKey(id).
  constexpr int kSpeedBuildBoxId = 101;
  constexpr int kOkButtonId = 200;
  constexpr int kCancelButtonId = 201;

  // A copy the dialog edits. The installed flags change only when the event OK
  // queues is executed.
  SpecialFlags edited_flags = TheSpecialFlags();

  game::TextButton ok_button(kUiSkin, kOkButtonId, TXT_OK, kButtonFont,
                             kButtonFlags, base::Point{kOkButtonX, kButtonY});
  game::TextButton cancel_button(kUiSkin, kCancelButtonId, TXT_CANCEL,
                                 kButtonFont, kButtonFlags,
                                 base::Point{kCancelButtonX, kButtonY});
  game::GadgetList gadgets;
  gadgets.Add(ok_button);
  gadgets.AddAfter(cancel_button, ok_button);

  // Speed build is the one flag the dialog offers. The box toggles itself
  // when clicked, so the flag is only read back from it on OK.
  game::CheckBox speed_build_box(kUiSkin, kSpeedBuildBoxId,
                                 base::Point{kCheckBoxX, kCheckBoxY});
  gadgets.AddAfter(speed_build_box, ok_button);
  if (edited_flags.speed_build) {
    speed_build_box.TurnOn();
  }

  TheMap().Override_Mouse_Shape(MOUSE_NORMAL);
  PixelView& view = TheScreen().visible_view();
  bool redraw = true;
  bool process = true;
  while (process) {
    // A multiplayer game cannot pause for a dialog: the other players' frames
    // keep coming, so the game runs on behind it. RunFrame() returns true when
    // that game is over, which closes the dialog without applying anything.
    if (TheSession().Type == GAME_NORMAL) {
      ServiceRealTime();
    } else {
      if (RunFrame()) {
        process = false;
      }
    }

    if (redraw) {
      redraw = false;

      game::TheMouse().Hide();
      Dialog_Box(kDialog.x(), kDialog.y(), kDialog.width(), kDialog.height());
      Draw_Caption(view, TXT_SPECIAL_OPTIONS, kDialog.x(), kDialog.y(),
                   kDialog.width());

      TextPrinter(view,
                  {Get_Color_Scheme(), game::kTransparentBlack,
                   FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW})
          .Print(TXT_SPEED_BUILD,
                 {speed_build_box.region().right() + kLabelGapX,
                  speed_build_box.y()});
      gadgets.DrawAll(view);
      game::TheMouse().Show();
    }

    switch (static_cast<int>(gadgets.Input(view).key)) {
      case engine::window::ButtonKey(kOkButtonId):
        process = false;
        edited_flags.speed_build = speed_build_box.is_on();
        // Queued as an event rather than assigned, so that every machine
        // changes its flags on the same frame.
        TheNetwork().out_list().Add(EventClass(edited_flags));
        break;

      case KN_ESC:
      case engine::window::ButtonKey(kCancelButtonId):
        process = false;
        break;

      // No input, the check box (which has already toggled itself) or a key.
      default:
        break;
    }
  }

  TheMap().Revert_Mouse_Shape();
  TheScreen().hidden_view().Clear();
  TheMap().Flag_To_Redraw(true);
  TheMap().Render();
}

}  // namespace ra
