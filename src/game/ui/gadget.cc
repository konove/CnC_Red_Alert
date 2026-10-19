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

#include "game/ui/gadget.h"

#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"

namespace game {

Gadget::Gadget(const base::Rect& region, const InputFlags flags,
               const bool sticky) noexcept
    : region_(region), event_mask_(flags) {
  set_sticky(sticky);
}

Gadget::~Gadget() {
  // The focus and the hold on the mouse go with the gadget: they are its own
  // state, and nothing else points at it but its list.
  //
  // Not through Remove(): its hook is a virtual call this destructor cannot
  // make any more.
  if (list_ != nullptr) {
    list_->Erase(*this);
  }
}

void Gadget::Disable() {
  disabled_ = true;
  to_redraw_ = true;
  ClearFocus();
  // A held gadget would otherwise get every event, the release that triggers
  // it among them, while the sweep skips it.
  ReleaseMouse();
}

void Gadget::Enable() {
  disabled_ = false;
  to_redraw_ = true;
  ClearFocus();
}

void Gadget::FlagToRedraw() { to_redraw_ = true; }

void Gadget::SetFocus() {
  // Not this gadget's own ClearFocus(): an override reacts to losing the focus
  // (a drop list collapses). Out of a list there is no other to look for.
  Gadget* const holder = list_ != nullptr ? list_->FocusedGadget() : nullptr;
  if (holder != nullptr && holder != this) {
    holder->FlagToRedraw();
    holder->ClearFocus();
  }
  has_focus_ = true;
}

void Gadget::ClearFocus() { has_focus_ = false; }

void Gadget::SetPosition(const base::Point position) {
  region_ =
      base::Rect{position.x(), position.y(), region_.width(), region_.height()};
}

bool Gadget::DrawIfNeeded(PixelView& view, const bool forced) {
  if (!forced && !to_redraw_) {
    return false;
  }
  to_redraw_ = false;
  if (list_ != nullptr) {
    list_->drew_in_input_ = true;
  }
  Draw(view);
  return true;
}

void Gadget::set_sticky(const bool sticky) {
  sticky_ = sticky;
  if (sticky) {
    event_mask_ |= InputFlags::kLeftPress | InputFlags::kLeftRelease;
  }
}

void Gadget::UpdateMouseCapture(const InputFlags flags) {
  if (sticky_ && base::Any(flags & InputFlags::kLeftPress)) {
    holds_mouse_ = true;
  }
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    holds_mouse_ = false;
  }
}

bool Gadget::Action(const InputFlags flags, engine::window::KeyNumber& /*key*/,
                    base::Point /*event_position*/) {
  // TryAction() also calls this with no events for the gadget holding
  // the mouse; that is not an action, and the sweep goes on.
  if (base::Any(flags)) {
    to_redraw_ = true;
    UpdateMouseCapture(flags);
    return true;
  }
  return false;
}

bool Gadget::Offer(PixelView& view, const bool forced, PendingInput& input) {
  DrawIfNeeded(view, forced);
  if (disabled_) {
    return false;
  }

  const bool had_focus = has_focus_;
  const bool acted = TryAction(input);
  // Action() flags a gadget whose look it changed, whether it acted or not (a
  // held button the mouse slid off shows itself raised); show the change now.
  // Losing the focus flags nothing, but takes the cursor away.
  DrawIfNeeded(view, had_focus && !has_focus_);
  // The focus may have moved on to another gadget, which shows it now. Action()
  // may also have taken this gadget out of its list (a drop list collapsing).
  if (list_ != nullptr) {
    if (Gadget* const focused = list_->FocusedGadget();
        focused != nullptr && focused != this) {
      focused->DrawIfNeeded(view, false);
    }
  }
  return acted;
}

void Gadget::DropFocusAndMouse() {
  has_focus_ = false;
  holds_mouse_ = false;
}

bool Gadget::TryAction(PendingInput& input) {
  // Keep only the events this gadget listens for; none left means a mouse
  // event is not for it. The sweep offers `input` to the next gadget too, so
  // its flags stay as they are.
  const InputFlags mask =
      has_focus_ ? event_mask_ | InputFlags::kKeyboard : event_mask_;
  const InputFlags flags = input.flags & mask;

  // A key always reaches Action(), which decides whether it wants it; so does
  // anything while this gadget holds the mouse, even a drag outside it. Other
  // mouse events must fall inside the region.
  if (holds_mouse_ || base::Any(flags & InputFlags::kKeyboard) ||
      (base::Any(flags) && region_.Contains(input.position))) {
    return Action(flags, input.key, input.position);
  }
  return false;
}

}  // namespace game
