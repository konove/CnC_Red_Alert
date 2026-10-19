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

#include "game/ui/control.h"

#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"

namespace game {

ControlClass::ControlClass(int id, int x, int y, int width, int height,
                           InputFlags flags, bool sticky) noexcept
    : Gadget(base::Rect{x, y, width, height}, flags, sticky), ID(id) {}

bool ControlClass::Action(InputFlags flags, engine::window::KeyNumber& key,
                          base::Point event_position) {
  // A call with no events is a derived control passing on a change of its
  // own; the key the list is carrying is not this gadget's to replace.
  if (base::Any(flags)) {
    if (ID) {
      key = engine::window::ButtonKey(ID);
    } else {
      key = engine::window::KN_NONE;
    }
  }

  // Told after `key` is set, so the peer can replace it.
  if (peer_) {
    peer_->OnPeerAction(flags, key, *this);
  }

  return Gadget::Action(flags, key, event_position);
}

void ControlClass::SetPeer(Gadget& peer) { peer_ = &peer; }

int ControlClass::id() const { return ID; }

bool ControlClass::DrawIfNeeded(PixelView& view, bool forced) {
  // While a sticky control holds the mouse its list draws no other gadget, so
  // a list box scrolled by its slider would not show the scroll until the
  // button is released.
  if (peer_) {
    peer_->DrawIfNeeded(view);
  }
  return Gadget::DrawIfNeeded(view, forced);
}

}  // namespace game
