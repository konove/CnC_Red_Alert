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

Control::Control(const int id, const int x, const int y, const int width,
                 const int height, const InputFlags flags,
                 const bool sticky) noexcept
    : Gadget(base::Rect{x, y, width, height}, flags, sticky), id_(id) {}

void Control::SetPeer(Gadget& peer) { peer_ = &peer; }

bool Control::DrawIfNeeded(PixelView& view, const bool forced) {
  // While a sticky control holds the mouse its list draws no other gadget, so
  // a list box scrolled by its slider would not show the scroll until the
  // button is released.
  if (peer_) {
    peer_->DrawIfNeeded(view);
  }
  return Gadget::DrawIfNeeded(view, forced);
}

int Control::id() const { return id_; }

bool Control::Action(const InputFlags flags, engine::window::KeyNumber& key,
                     const base::Point event_position) {
  // With no events nothing happened to this gadget (the list offers the
  // mouse holder every turn); the key the list is carrying is not its to
  // replace.
  if (base::Any(flags)) {
    key = id_ != 0 ? engine::window::ButtonKey(id_) : engine::window::KN_NONE;
  }

  // Told after `key` is set, so the peer can replace it.
  NotifyPeer(flags, key);

  return Gadget::Action(flags, key, event_position);
}

void Control::NotifyPeer(const InputFlags flags,
                         engine::window::KeyNumber& key) {
  if (peer_) {
    peer_->OnPeerAction(flags, key, *this);
  }
}

}  // namespace game
