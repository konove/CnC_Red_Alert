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

#include "game/ui/toggle.h"

#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"

namespace game {

ToggleClass::ToggleClass(int id, const base::Rect& region) noexcept
    : Control(id, region, InputFlags::kLeftPress | InputFlags::kLeftRelease,
              true) {}

void ToggleClass::Turn_On() {
  IsOn = true;
  FlagToRedraw();
}

void ToggleClass::Turn_Off() {
  IsOn = false;
  FlagToRedraw();
}

bool ToggleClass::Action(InputFlags flags, engine::window::KeyNumber& key,
                         base::Point event_position) {
  // TODO: bug - the mouse's position now, not the event's: a release is
  // judged by where the mouse has got to since, not where it happened.
  const bool overbutton = region().Contains(TheMouse().x(), TheMouse().y());

  // No events: the list's turn for the gadget holding the mouse, which must
  // not act like a click but only follow the mouse on and off the button.
  if (!base::Any(flags)) {
    if (overbutton) {
      if (!IsPressed) {
        IsPressed = true;
        FlagToRedraw();
      }
    } else {
      if (IsPressed) {
        IsPressed = false;
        FlagToRedraw();
      }
    }
  }

  // Capture or release the mouse now: the press is taken out of `flags`
  // below, so Control::Action() never sees it.
  UpdateMouseCapture(flags);

  // A press shows the button down and ends the sweep with the key erased, so
  // no gadget beneath it takes the same click; the ID waits for the release.
  if (base::Any(flags & InputFlags::kLeftPress)) {
    IsPressed = true;
    FlagToRedraw();
    flags &= ~InputFlags::kLeftPress;
    Control::Action(flags, key, event_position);
    key = engine::window::KN_NONE;
    return true;
  }

  // A release counts only if it ends a press still showing; one that does not
  // (the press began elsewhere, or the mouse was dragged off) is dropped, so
  // Control::Action() reports no ID for it.
  // TODO: bug - IsPressed is only as fresh as the last turn with no events, so
  // a release queued right after a drag off the button still counts.
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    if (IsPressed) {
      if (IsToggleType && overbutton) {
        IsOn = !static_cast<bool>(IsOn);
      }
      IsPressed = false;
      FlagToRedraw();
    } else {
      flags &= ~InputFlags::kLeftRelease;
    }
  }

  // Control::Action() turns what is left of `flags` into the button's ID,
  // which GadgetList::Input() returns.
  return Control::Action(flags, key, event_position);
}

}  // namespace game
