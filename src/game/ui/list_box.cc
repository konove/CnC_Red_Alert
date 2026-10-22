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

#include "game/ui/list_box.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "absl/strings/match.h"
#include "base/algorithm.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

ListBox::ListBox(const WidgetSkin& skin, const int id, const base::Rect& region,
                 const FontId font, const TextPrintType flags,
                 const std::span<const std::byte> up_shapes,
                 const std::span<const std::byte> down_shapes)
    : Control(id, region,
              InputFlags::kLeftPress | InputFlags::kLeftRelease |
                  InputFlags::kKeyboard,
              false),
      skin_(&skin),
      font_(font),
      print_flags_(flags),
      line_height_(skin.TextHeight(font, flags) - 1),
      visible_line_count_((region.height() - 1) / line_height_),
      up_button_(skin, 0, up_shapes, base::Point{}),
      down_button_(skin, 0, down_shapes, base::Point{}),
      slider_(skin, 0, base::Rect{}) {
  // The scroll bar is laid out now, but joins a gadget list only when
  // ShowScrollBar() shows it. Its gadgets tell the list box when they are
  // touched, so that it scrolls under their control.
  LayOutScrollBar();
  up_button_.SetPeer(*this);
  down_button_.SetPeer(*this);
  slider_.SetPeer(*this);
}

int ListBox::AddItem(const char* text) {
  if (text) {
    items_.emplace_back(text);
    FlagToRedraw();

    // Tell a shown slider that there is one more line, or show it once the
    // lines no longer fit; ShowScrollBar() sets its range.
    if (scroll_bar_shown_) {
      slider_.SetMaximum(Count());
    } else if (Count() > visible_line_count_) {
      ShowScrollBar();
    }
  }
  return Count() - 1;
}

int ListBox::AddItem(const int text_id) {
  if (text_id != WidgetSkin::kTextNone) {
    AddItem(skin().TextString(text_id));
  }
  return Count() - 1;
}

bool ListBox::ShowScrollBar() {
  if (scroll_bar_shown_) {
    return false;
  }
  scroll_bar_shown_ = true;

  // Redraw the list box, which must now be made narrower to make room for
  // the scroll bar.
  FlagToRedraw();
  set_width(width() - slider_.width());

  // Add these gadgets to the same gadget list that the list box is part of.
  // FlagToRedraw() above has marked them to be drawn there.
  if (list() != nullptr) {
    AddScrollGadgets(*list());
  }

  // Inform the slider of the size of the window and the current view
  // position.
  slider_.SetMaximum(Count());
  slider_.SetThumbSize(visible_line_count_);
  slider_.SetValue(top_index_);
  return true;
}

const char* ListBox::SelectedItem() const {
  if (Count() <= selected_index_) {
    return nullptr;
  }
  return items_.at(base::ToSize(selected_index_)).c_str();
}

const char* ListBox::Item(int index) const {
  if (items_.empty()) {
    return nullptr;
  }
  index = std::clamp(index, 0, Count() - 1);
  return items_.at(base::ToSize(index)).c_str();
}

void ListBox::FlagToRedraw() {
  if (scroll_bar_shown_) {
    up_button_.FlagToRedraw();
    down_button_.FlagToRedraw();
    slider_.FlagToRedraw();
  }
  Control::FlagToRedraw();
}

void ListBox::OnPeerAction(const InputFlags flags,
                           engine::window::KeyNumber& /*key*/,
                           const Gadget& sender) {
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    if (&sender == &up_button_) {
      ScrollLine(true);
    }
    if (&sender == &down_button_) {
      ScrollLine(false);
    }
  }

  // The slider has changed, so reflect the current list position according
  // to the slider setting.
  if (&sender == &slider_) {
    ScrollTo(slider_.value());
  }
}

void ListBox::RemoveItem(const char* text) {
  if (text == nullptr) {
    return;
  }
  // Items are copies, so a pointer handed out by Item can only be
  // matched by content; the first equal item is the one such a pointer
  // came from.
  RemoveItem(static_cast<int>(base::IndexOf(items_, text)));
}

void ListBox::RemoveItem(const int index) {
  if (index < 0 || index >= Count()) {
    return;
  }
  items_.erase(items_.begin() + index);

  // If the list now fits in the box, hide the scroll bar.
  if (Count() <= visible_line_count_) {
    HideScrollBar();
  }

  // Tell the slider that there is one less entry in the list.
  if (scroll_bar_shown_) {
    slider_.SetMaximum(Count());
  }

  // If the selection was the last line, which is gone, select the new last
  // line. Otherwise the selection keeps its index, so it moves to the line
  // after a removed one.
  // TODO: Removing a line above the selection moves the selection to the
  // line below it; IconListClass::RemoveItem() shifts it back itself.
  selected_index_ = std::max(0, std::min(selected_index_, Count() - 1));

  // Keep the view full: with fewer lines below the top one than the box
  // holds, scroll up, which takes it back to the top once the scroll bar
  // has gone and could no longer scroll it.
  ScrollTo(top_index_);
}

void ListBox::Clear() {
  while (Count() > 0) {
    RemoveItem(Count() - 1);
  }
  FlagToRedraw();
}

void ListBox::SetItem(const int index, const std::string_view text) {
  if (index >= 0 && index < Count()) {
    items_.at(base::ToSize(index)).assign(text);
    FlagToRedraw();
  }
}

bool ListBox::HideScrollBar() {
  if (!scroll_bar_shown_) {
    return false;
  }
  scroll_bar_shown_ = false;
  set_width(width() + slider_.width());
  if (list() != nullptr) {
    RemoveScrollGadgets(*list());
  }
  FlagToRedraw();
  return true;
}

void ListBox::SelectItem(const int index) {
  if (index >= 0 && index < Count()) {
    selected_index_ = index;
    FlagToRedraw();
    if (selected_index_ < top_index_) {
      ScrollTo(selected_index_);
    }
    if (selected_index_ >= top_index_ + visible_line_count_) {
      ScrollTo(selected_index_ - (visible_line_count_ - 1));
    }
  } else if (skin().Metrics().list_out_of_range_selects_first) {
    selected_index_ = 0;
  }
}

void ListBox::SelectItem(const char* text) {
  if (text == nullptr) {
    return;
  }
  const auto it = std::ranges::find_if(items_, [text](const std::string& item) {
    return absl::EqualsIgnoreCase(item, text);
  });
  if (it != items_.end()) {
    SelectItem(static_cast<int>(it - items_.begin()));
  }
}

bool ListBox::ScrollTo(int index) {
  index = std::clamp(index, 0, std::max(0, Count() - visible_line_count_));
  if (index != top_index_) {
    top_index_ = index;
    FlagToRedraw();
    if (scroll_bar_shown_) {
      slider_.SetValue(top_index_);
    }
    return true;
  }
  return false;
}

void ListBox::ScrollLine(const bool up) {
  if (scroll_bar_shown_ && slider_.Step(up)) {
    top_index_ = slider_.value();
    FlagToRedraw();
  }
}

void ListBox::SetPosition(const base::Point position) {
  Control::SetPosition(position);
  LayOutScrollBar();
}

void ListBox::Draw(PixelView& view) {
  skin().DrawListBox(view, base::Rect{x(), y(), width(), height()});

  const int end = std::min(Count(), top_index_ + visible_line_count_);
  for (int line = top_index_; line < end; line++) {
    const int row = line - top_index_;
    DrawItem(view, line, x() + 1, y() + (line_height_ * row) + 1, width() - 2,
             line == selected_index_);
  }
}

bool ListBox::Action(InputFlags flags, engine::window::KeyNumber& key,
                     const base::Point event_position) {
  using engine::window::KN_DOWN;
  using engine::window::KN_NONE;
  using engine::window::KN_UP;
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    key = KN_NONE;
    flags &= ~InputFlags::kLeftRelease;
    Control::Action(flags, key, event_position);
    return true;
  }

  if (base::Any(flags & InputFlags::kKeyboard)) {
    // The arrow keys are the list's: Control::Action() replaces them with
    // the list's ID. Any other key is not, and with the keyboard flag
    // cleared Control::Action() leaves it for the gadgets after the list.
    if (key == KN_UP) {
      MoveSelection(-1);
      key = KN_NONE;
    } else if (key == KN_DOWN) {
      MoveSelection(1);
      key = KN_NONE;
    } else {
      flags &= ~InputFlags::kKeyboard;
    }
  } else {
    const int offset_pixels = event_position.y() - (y() + 1);
    // The rows under the last whole line belong to it, not to the hidden
    // line below the view.
    const int row =
        std::min(offset_pixels / line_height_, visible_line_count_ - 1);
    selected_index_ = std::max(0, std::min(top_index_ + row, Count() - 1));
  }
  return Control::Action(flags, key, event_position);
}

void ListBox::DrawItem(PixelView& view, const int index, const int x,
                       const int y, const int width, const bool selected) {
  skin().DrawListEntry(view, items_.at(base::ToSize(index)),
                       base::Rect{x, y, width, line_height_}, font_,
                       print_flags_, selected, tabs_);
}

void ListBox::AddScrollGadgets(GadgetList& list) {
  list.AddAfter(up_button_, *this);
  list.AddAfter(down_button_, up_button_);
  list.AddAfter(slider_, down_button_);
}

void ListBox::RemoveScrollGadgets(GadgetList& list) {
  list.Remove(slider_);
  list.Remove(down_button_);
  list.Remove(up_button_);
}

void ListBox::LayOutScrollBar() {
  const int bar_width = std::max(up_button_.width(), down_button_.width());
  const int right = x() + width() + (scroll_bar_shown_ ? bar_width : 0);
  up_button_.SetPosition(base::Point{right - up_button_.width(), y()});
  down_button_.SetPosition(base::Point{right - down_button_.width(),
                                       y() + height() - down_button_.height()});
  slider_.SetPosition(
      base::Point{right - bar_width, y() + up_button_.height()});
  slider_.set_height(height() - (up_button_.height() + down_button_.height()));
  slider_.set_width(bar_width);
}

}  // namespace game
