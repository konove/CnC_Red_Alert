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

// ListBox, the box of text lines dialogs use to pick a game, a player, a
// scenario or a file, with a scroll bar that appears when the lines overflow
// it.

#ifndef CNC_RED_ALERT_GAME_UI_LIST_BOX_H_
#define CNC_RED_ALERT_GAME_UI_LIST_BOX_H_

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/strings/match.h"
#include "base/algorithm.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/shapebtn.h"
#include "game/ui/slider.h"
#include "game/ui/widget_skin.h"

namespace game {

// A box of text lines, one of them selected, with up and down buttons and a
// slider that appear when there are more lines than fit. The list owns copies
// of its lines. A click selects the line under it and the arrow keys move the
// selection; both report the list's ID, as Control does. Subclasses keep
// per-item state alongside the text (check marks, colours, icons) by
// overriding AddItem(), RemoveItem(int) and DrawItem().
//
// Example:
//   ListBox list(kListId, base::Rect{x, y, width, height}, font, flags,
//                  up_arrow_shapes, down_arrow_shapes);
//   list.AddItem("Allies");
//   list.AddItem("Soviet");
//   gadgets.Add(list);
//   ...
//   if (input == ButtonKey(kListId)) side = list.selected_index();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class ListBox : public Control {
 public:
  // A list box reported as ButtonKey(`id`) over `region`, the scroll bar's
  // strip on its right included, with lines in `font` and `flags`.
  // `up_shapes` and `down_shapes` are the scroll arrows' shapes, which must
  // outlive the list box.
  ListBox(const int id, const base::Rect& region, Skin::Font font,
          Skin::PrintFlags flags, std::span<const std::byte> up_shapes,
          std::span<const std::byte> down_shapes)
      : Control(id, region,
                InputFlags::kLeftPress | InputFlags::kLeftRelease |
                    InputFlags::kKeyboard,
                false),
        font_(font),
        print_flags_(flags),
        line_height_(Skin::Text_Height(font, flags) - 1),
        visible_line_count_((region.height() - 1) / line_height_),
        up_button_(0, up_shapes, base::Point{}),
        down_button_(0, down_shapes, base::Point{}),
        slider_(0, base::Rect{}, game::SliderStyle::kSunkenBar) {
    // The scroll bar is laid out now, but joins a gadget list only when
    // ShowScrollBar() shows it. Its gadgets tell the list box when they are
    // touched, so that it scrolls under their control.
    LayOutScrollBar();
    up_button_.SetPeer(*this);
    down_button_.SetPeer(*this);
    slider_.SetPeer(*this);
  }
  // Not copyable -- see Gadget.
  ListBox(const ListBox&) = delete;
  ListBox& operator=(const ListBox&) = delete;
  ListBox(ListBox&&) = delete;
  ListBox& operator=(ListBox&&) = delete;
  ~ListBox() override { HideScrollBar(); }

  // Appends a copy of `text` and returns the new item's index. A nullptr
  // text adds nothing; the returned index is then that of the last item.
  virtual int AddItem(const char* text) {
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
  // Appends the text table string `text_id`; the "no text" number adds
  // nothing.
  virtual int AddItem(int text_id) {
    if (text_id != Skin::kTextNone) {
      AddItem(Skin::Text_String(text_id));
    }
    return Count() - 1;
  }

  // Shows the scroll bar: narrows the box by the bar's width and puts the
  // bar's gadgets after the box in its gadget list, as peers that scroll it.
  // Returns false if the bar was already shown. AddItem() calls it once the
  // lines overflow the box.
  bool ShowScrollBar() {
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
    if (this->list() != nullptr) {
      AddScrollGadgets(*this->list());
    }

    // Inform the slider of the size of the window and the current view
    // position.
    slider_.SetMaximum(Count());
    slider_.Set_Thumb_Size(visible_line_count_);
    slider_.SetValue(top_index_);
    return true;
  }

  // The number of lines.
  [[nodiscard]] int Count() const { return static_cast<int>(items_.size()); }
  // The selected line's index; 0 when the list is empty.
  [[nodiscard]] int selected_index() const { return selected_index_; }
  // The selected item's text, or nullptr when the list is empty.
  [[nodiscard]] const char* SelectedItem() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (Count() <= selected_index_) {
      return nullptr;
    }
    return items_.at(base::ToSize(selected_index_)).c_str();
  }

  // The item's text, or nullptr when the list is empty. An out-of-range
  // index is clamped to the nearest item.
  [[nodiscard]] const char* Item(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (items_.empty()) {
      return nullptr;
    }
    index = std::clamp(index, 0, Count() - 1);
    return items_.at(base::ToSize(index)).c_str();
  }

  // Moves the selection by `step` lines; returns the old selection.
  int MoveSelection(const int step) {
    const int old_index = selected_index_;
    SelectItem(old_index + step);
    return old_index;
  }

  // Redraws the scroll bar, when it is shown, along with the box.
  void FlagToRedraw() final {
    if (scroll_bar_shown_) {
      up_button_.FlagToRedraw();
      down_button_.FlagToRedraw();
      slider_.FlagToRedraw();
    }
    Control::FlagToRedraw();
  }

  // The scroll bar's gadgets report here: an arrow's release scrolls the view
  // one line, and any change of the slider moves the view to it.
  void OnPeerAction(const InputFlags flags,
                    engine::window::KeyNumber& /*unused*/,
                    const Gadget& sender) override {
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

  // Removes the first item whose text equals `text` (nullptr: nothing).
  virtual void RemoveItem(const char* text) {
    if (text == nullptr) {
      return;
    }
    // Items are copies, so a pointer handed out by Item can only be
    // matched by content; the first equal item is the one such a pointer
    // came from.
    RemoveItem(static_cast<int>(base::IndexOf(items_, text)));
  }
  // Removes the item at `index`; out-of-range indices are ignored.
  virtual void RemoveItem(const int index) {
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
  // Removes every item, one at a time through RemoveItem(int), so
  // subclasses that keep per-item state alongside the text stay aligned.
  // From the back, so that no removal shifts the lines after it.
  virtual void Clear() {
    while (Count() > 0) {
      RemoveItem(Count() - 1);
    }
    FlagToRedraw();
  }
  // Replaces the text of the item at `index`; out-of-range indices are
  // ignored.
  void SetItem(const int index, const std::string_view text) {
    if (index >= 0 && index < Count()) {
      items_.at(base::ToSize(index)).assign(text);
      FlagToRedraw();
    }
  }

  // Hides the scroll bar, giving its width back to the box. Returns false if
  // it was not shown.
  bool HideScrollBar() {
    if (!scroll_bar_shown_) {
      return false;
    }
    scroll_bar_shown_ = false;
    set_width(width() + slider_.width());
    if (this->list() != nullptr) {
      RemoveScrollGadgets(*this->list());
    }
    FlagToRedraw();
    return true;
  }

  // Selects line `index` and scrolls it into view. An out-of-range index
  // selects the first line in a game whose skin says so, and is ignored in
  // the other.
  // TODO: Selecting the first line that way neither scrolls it into view nor
  // redraws the box: in Red Alert, Down on the last line moves the selection
  // out of sight to the top.
  void SelectItem(const int index) {
    if (index >= 0 && index < Count()) {
      selected_index_ = index;
      FlagToRedraw();
      if (selected_index_ < top_index_) {
        ScrollTo(selected_index_);
      }
      if (selected_index_ >= top_index_ + visible_line_count_) {
        ScrollTo(selected_index_ - (visible_line_count_ - 1));
      }
    } else if (Skin::kListOutOfRangeSelectsFirst) {
      selected_index_ = 0;
    }
  }
  // Selects the first line equal to `text`, ignoring case.
  void SelectItem(const char* text) {
    if (text == nullptr) {
      return;
    }
    const auto it =
        std::ranges::find_if(items_, [text](const std::string& item) {
          return absl::EqualsIgnoreCase(item, text);
        });
    if (it != items_.end()) {
      SelectItem(static_cast<int>(it - items_.begin()));
    }
  }
  // Sets the tab stops, in pixels from a line's left edge, that a tab in a
  // line moves the text to. The list keeps a view of `tabs`, which must
  // outlive it.
  void set_tabs(const std::span<const int> tabs) { tabs_ = tabs; }

  // Scrolls line `index` to the top. Returns whether the view moved.
  bool ScrollTo(int index) {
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

  // Scrolls the view one line up or down, moving the slider with it.
  // Without a scroll bar there is nothing to scroll.
  void ScrollLine(bool up) {
    if (scroll_bar_shown_ && slider_.Step(up)) {
      top_index_ = slider_.value();
      FlagToRedraw();
    }
  }

  // Moves the box's top left corner to `position`, and the scroll bar with
  // it.
  void SetPosition(const base::Point position) override {
    Control::SetPosition(position);
    LayOutScrollBar();
  }

 protected:
  // Draws the frame and the lines in view.
  void Draw(PixelView& view) override {
    Skin::Draw_List_Box(view, x(), y(), width(), height());

    const int end = std::min(Count(), top_index_ + visible_line_count_);
    for (int line = top_index_; line < end; line++) {
      const int row = line - top_index_;
      DrawItem(view, line, x() + 1, y() + (line_height_ * row) + 1, width() - 2,
               line == selected_index_);
    }
  }

  // A press selects the line at `event_position`; Up and Down move the
  // selection a line. Both report the list's ID. A release is swallowed, and
  // other keys are left to the gadgets after the list.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              const base::Point event_position) override {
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

  // Draws line `index` with its top left corner at x, y, clipped to `width`
  // pixels and highlighted when `selected`. Subclasses override it to draw
  // their per-item state.
  virtual void DrawItem(PixelView& view, const int index, int x, int y,
                        int width, bool selected) {
    Skin::Draw_List_Entry(view, items_.at(base::ToSize(index)).c_str(), x, y,
                          width, line_height_, font_, print_flags_, selected,
                          tabs_);
  }

  // The scroll bar follows the list box into a list and out of it.
  void OnAdded(GadgetList& list) override {
    if (scroll_bar_shown_) {
      AddScrollGadgets(list);
    }
  }
  void OnRemoved(GadgetList& list) override {
    if (scroll_bar_shown_) {
      RemoveScrollGadgets(list);
    }
  }

  // The font and the print flags the lines render with, as a TextPrinter
  // takes them.
  [[nodiscard]] Skin::Font font() const { return font_; }
  [[nodiscard]] Skin::PrintFlags print_flags() const { return print_flags_; }
  // See set_tabs().
  [[nodiscard]] std::span<const int> tabs() const { return tabs_; }
  // The items' text, in display order. Subclasses that change it keep their
  // per-item state in step.
  [[nodiscard]] const std::vector<std::string>& items() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return items_;
  }
  std::vector<std::string>& mutable_items() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return items_;
  }
  // The pixel height of a line.
  [[nodiscard]] int line_height() const { return line_height_; }
  // The number of whole lines that fit inside the box's frame. Setting it
  // does not resize the box or the scroll bar.
  [[nodiscard]] int visible_line_count() const { return visible_line_count_; }
  void set_visible_line_count(const int count) { visible_line_count_ = count; }
  // Whether the scroll bar is shown.
  [[nodiscard]] bool scroll_bar_shown() const { return scroll_bar_shown_; }
  [[nodiscard]] const ShapeButtonClass<Skin>& up_button() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return up_button_;
  }
  [[nodiscard]] const SliderClass<Skin>& slider() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return slider_;
  }
  // Sets the selection without redrawing or scrolling it into view.
  void set_selected_index(const int index) { selected_index_ = index; }
  // The line shown at the top of the box. Setting it does not move the
  // slider or redraw.
  [[nodiscard]] int top_index() const { return top_index_; }
  void set_top_index(const int index) { top_index_ = index; }

 private:
  // Puts the scroll gadgets behind the list box in `list`.
  void AddScrollGadgets(GadgetList& list) {
    list.AddAfter(up_button_, *this);
    list.AddAfter(down_button_, up_button_);
    list.AddAfter(slider_, down_button_);
  }

  // Takes the scroll gadgets out of `list`.
  void RemoveScrollGadgets(GadgetList& list) {
    list.Remove(slider_);
    list.Remove(down_button_);
    list.Remove(up_button_);
  }

  // Lays the scroll bar out in the strip along the box's right edge: the
  // arrows at its ends and the slider between them, as wide as the wider
  // arrow. While the bar is shown, width() leaves the strip out.
  void LayOutScrollBar() {
    const int bar_width = std::max(up_button_.width(), down_button_.width());
    const int right = x() + width() + (scroll_bar_shown_ ? bar_width : 0);
    up_button_.SetPosition(base::Point{right - up_button_.width(), y()});
    down_button_.SetPosition(base::Point{
        right - down_button_.width(), y() + height() - down_button_.height()});
    slider_.SetPosition(
        base::Point{right - bar_width, y() + up_button_.height()});
    slider_.set_height(height() -
                       (up_button_.height() + down_button_.height()));
    slider_.set_width(bar_width);
  }

  // See font() and print_flags().
  Skin::Font font_;
  Skin::PrintFlags print_flags_;

  // The tab stops a tab in a line moves the text to, in pixels from the
  // line's left edge. Not owned; empty when there are none.
  std::span<const int> tabs_;

  // The items' text, in display order. Owned by the list.
  std::vector<std::string> items_;

  // The pixel height of a line: the font's line height less one.
  int line_height_;

  // The number of whole lines that fit inside the box's frame.
  int visible_line_count_;

  // Whether the scroll bar is shown (ShowScrollBar()). Its three gadgets
  // always exist, laid out by the constructor and SetPosition(); they are in
  // the box's gadget list only while it is shown.
  bool scroll_bar_shown_{false};
  ShapeButtonClass<Skin> up_button_;
  ShapeButtonClass<Skin> down_button_;
  SliderClass<Skin> slider_;

  // The selected line, drawn highlighted; 0 when the list is empty.
  int selected_index_{0};

  // The line shown at the top of the box.
  int top_index_{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_LIST_BOX_H_
