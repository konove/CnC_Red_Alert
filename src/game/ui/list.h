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

#ifndef CNC_RED_ALERT_GAME_UI_LIST_H_
#define CNC_RED_ALERT_GAME_UI_LIST_H_

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/strings/match.h"
#include "base/algorithm.h"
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
  ListBox(int id, const base::Rect& region, Skin::Font font,
          Skin::PrintFlags flags, std::span<const std::byte> up_shapes,
          std::span<const std::byte> down_shapes)
      : Control(id, region,
                InputFlags::kLeftPress | InputFlags::kLeftRelease |
                    InputFlags::kKeyboard,
                false),
        TextFont(font),
        TextFlags(flags),
        LineHeight(Skin::Text_Height(font, flags) - 1),
        LineCount((region.height() - 1) / LineHeight),
        UpGadget(0, up_shapes, base::Point{region.right(), region.y()}),
        down_button_(0, down_shapes,
                     base::Point{region.right(), region.bottom()}),
        ScrollGadget(0,
                     base::Rect{region.right(), region.y(), 0, region.height()},
                     game::SliderStyle::kSunkenBar) {
    // Lay the scroll bar out along the region's right edge now, arrows at the
    // ends and the slider between them. It joins a gadget list only when
    // ShowScrollBar() shows it.
    UpGadget.SetPosition(
        base::Point{UpGadget.x() - UpGadget.width(), UpGadget.y()});
    down_button_.SetPosition(
        base::Point{down_button_.x() - down_button_.width(),
                    down_button_.y() - down_button_.height()});
    ScrollGadget.SetPosition(base::Point{
        ScrollGadget.x() - std::max(UpGadget.width(), down_button_.width()),
        region.y() + UpGadget.height()});
    ScrollGadget.set_height(ScrollGadget.height() -
                            (UpGadget.height() + down_button_.height()));
    ScrollGadget.set_width(std::max(UpGadget.width(), down_button_.width()));
  }
  // Not copyable -- see Gadget.
  ListBox(const ListBox&) = delete;
  ~ListBox() override { ListBox::HideScrollBar(); }
  ListBox& operator=(const ListBox&) = delete;
  ListBox(ListBox&&) = delete;
  ListBox& operator=(ListBox&&) = delete;

  // Appends a copy of `text` and returns the new item's index. A nullptr
  // text adds nothing; the returned index is then that of the last item.
  virtual int AddItem(const char* text) {
    if (text) {
      List.emplace_back(text);
      FlagToRedraw();

      // Add scroll gadget if the list gets too large to display all of the
      // items at the same time.
      if (Count() > LineCount) {
        ShowScrollBar();
      }

      // Tell the slider that there is one more entry in the list.
      if (IsScrollActive) {
        ScrollGadget.SetMaximum(Count());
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
  virtual bool ShowScrollBar() {
    if (IsScrollActive) {
      return false;
    }
    IsScrollActive = true;

    // Redraw the list box, which must now be made narrower to make room for
    // the scroll bar.
    FlagToRedraw();
    set_width(width() - ScrollGadget.width());

    // Tell the newly created gadgets that they should inform this list box
    // whenever they get touched. In this way, the list box will
    // automatically be updated under control of the slider buttons.
    UpGadget.SetPeer(*this);
    down_button_.SetPeer(*this);
    ScrollGadget.SetPeer(*this);

    // Add these gadgets to the same gadget list that the list box is part of.
    if (this->list() != nullptr) {
      AddScrollGadgets(*this->list());
    }

    // Make sure these added gadgets get redrawn at the next opportunity.
    UpGadget.FlagToRedraw();
    down_button_.FlagToRedraw();
    ScrollGadget.FlagToRedraw();

    // Inform the slider of the size of the window and the current view
    // position.
    ScrollGadget.SetMaximum(Count());
    ScrollGadget.Set_Thumb_Size(LineCount);
    ScrollGadget.SetValue(CurrentTopIndex);
    return true;
  }

  // Scrolls the view one line up or down, as ScrollLine() does.
  virtual void Bump(bool up) {
    if (IsScrollActive && ScrollGadget.Step(up)) {
      CurrentTopIndex = ScrollGadget.value();
      FlagToRedraw();
    }
  }
  // The number of lines.
  [[nodiscard]] virtual int Count() const {
    return static_cast<int>(List.size());
  }
  // The selected line's index; 0 when the list is empty.
  [[nodiscard]] virtual int selected_index() const { return SelectedIndex; }
  // The selected item's text, or nullptr when the list is empty.
  [[nodiscard]] virtual const char* SelectedItem() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (Count() <= SelectedIndex) {
      return nullptr;
    }
    return List.at(base::ToSize(SelectedIndex)).c_str();
  }

  // The item's text, or nullptr when the list is empty. An out-of-range
  // index is clamped to the nearest item.
  [[nodiscard]] virtual const char* Item(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (List.empty()) {
      return nullptr;
    }
    index = std::clamp(index, 0, Count() - 1);
    return List.at(base::ToSize(index)).c_str();
  }

  // Moves the selection by `step` lines; returns the old selection.
  virtual int MoveSelection(int step) {
    const int old_index = SelectedIndex;
    SelectItem(old_index + step);
    return old_index;
  }

  // Redraws the scroll bar, when it is shown, along with the box.
  void FlagToRedraw() final {
    if (IsScrollActive) {
      UpGadget.FlagToRedraw();
      down_button_.FlagToRedraw();
      ScrollGadget.FlagToRedraw();
    }
    Control::FlagToRedraw();
  }

  // The scroll bar's gadgets report here: an arrow's release scrolls the view
  // one line, and any change of the slider moves the view to it.
  void OnPeerAction(InputFlags flags, engine::window::KeyNumber& /*unused*/,
                    const Gadget& sender) override {
    if (base::Any(flags & InputFlags::kLeftRelease)) {
      if (&sender == &UpGadget) {
        ScrollLine(true);
      }
      if (&sender == &down_button_) {
        ScrollLine(false);
      }
    }

    // The slider has changed, so reflect the current list position according
    // to the slider setting.
    if (&sender == &ScrollGadget) {
      ScrollTo(ScrollGadget.value());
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
    RemoveItem(static_cast<int>(base::IndexOf(List, text)));
  }
  // Removes the item at `index`; out-of-range indices are ignored.
  virtual void RemoveItem(int index) {
    if (index < 0 || index >= Count()) {
      return;
    }
    List.erase(List.begin() + index);

    // If the list now fits in the box, hide the scroll bar.
    if (Count() <= LineCount) {
      HideScrollBar();
    }

    // Tell the slider that there is one less entry in the list.
    if (IsScrollActive) {
      ScrollGadget.SetMaximum(Count());
    }

    // If the selection was the last line, which is gone, select the new last
    // line. Otherwise the selection keeps its index, so it moves to the line
    // after a removed one.
    // TODO: Removing a line above the selection moves the selection to the
    // line below it; IconListClass::RemoveItem() shifts it back itself.
    if (SelectedIndex >= Count()) {
      SelectedIndex--;
      SelectedIndex = std::max(SelectedIndex, 0);
    }

    // Keep the view full: with fewer lines below the top one than the box
    // holds, scroll up, which takes it back to the top once the scroll bar
    // has gone and could no longer scroll it.
    ScrollTo(CurrentTopIndex);
  }
  // Removes every item, one at a time through RemoveItem(int), so
  // subclasses that keep per-item state alongside the text stay aligned.
  virtual void Clear() {
    while (Count() > 0) {
      RemoveItem(0);
    }
    FlagToRedraw();
  }
  // Replaces the text of the item at `index`; out-of-range indices are
  // ignored.
  void SetItem(int index, std::string_view text) {
    if (index >= 0 && index < Count()) {
      List.at(base::ToSize(index)).assign(text);
      FlagToRedraw();
    }
  }

  // Hides the scroll bar, giving its width back to the box. Returns false if
  // it was not shown.
  bool HideScrollBar() {
    if (!IsScrollActive) {
      return false;
    }
    IsScrollActive = false;
    set_width(width() + ScrollGadget.width());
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
  virtual void SelectItem(int index) {
    if (index >= 0 && index < Count()) {
      SelectedIndex = index;
      FlagToRedraw();
      if (SelectedIndex < CurrentTopIndex) {
        ScrollTo(SelectedIndex);
      }
      if (SelectedIndex >= CurrentTopIndex + LineCount) {
        ScrollTo(SelectedIndex - (LineCount - 1));
      }
    } else if (Skin::kListOutOfRangeSelectsFirst) {
      SelectedIndex = 0;
    }
  }
  // Selects the first line equal to `text`, ignoring case.
  virtual void SelectItem(const char* text) {
    if (text && Count() > 0) {
      for (int index = 0; index < Count(); index++) {
        if (absl::EqualsIgnoreCase(List.at(base::ToSize(index)), text)) {
          SelectItem(index);
          break;
        }
      }
    }
  }
  // Sets the tab stops, in pixels from a line's left edge, that a tab in a
  // line moves the text to. The list keeps a view of `tabs`, which must
  // outlive it.
  virtual void set_tabs(std::span<const int> tabs) { Tabs = tabs; }

  // Scrolls line `index` to the top. Returns whether the view moved.
  virtual bool ScrollTo(int index) {
    index = std::clamp(index, 0, std::max(0, Count() - LineCount));
    if (index != CurrentTopIndex) {
      CurrentTopIndex = index;
      FlagToRedraw();
      if (IsScrollActive) {
        ScrollGadget.SetValue(CurrentTopIndex);
      }
      return true;
    }
    return false;
  }

  // Scrolls the view one line up or down, moving the slider with it.
  // Without a scroll bar there is nothing to scroll.
  virtual void ScrollLine(bool up) {
    if (IsScrollActive && ScrollGadget.Step(up)) {
      CurrentTopIndex = ScrollGadget.value();
      FlagToRedraw();
    }
  }

  // Moves the box's top left corner to `position`, and the scroll bar with
  // it.
  void SetPosition(const base::Point position) override {
    Control::SetPosition(position);
    // While the scroll bar is shown, width() leaves out its strip.
    const int right =
        position.x() + width() + (IsScrollActive ? ScrollGadget.width() : 0);
    UpGadget.SetPosition(base::Point{right - UpGadget.width(), position.y()});
    down_button_.SetPosition(
        base::Point{right - down_button_.width(),
                    position.y() + height() - down_button_.height()});
    ScrollGadget.SetPosition(
        base::Point{right - std::max(UpGadget.width(), down_button_.width()),
                    position.y() + UpGadget.height()});
    ScrollGadget.set_height(height() -
                            (UpGadget.height() + down_button_.height()));
    ScrollGadget.set_width(std::max(UpGadget.width(), down_button_.width()));
  }

 protected:
  // Draws the frame and the lines in view.
  void Draw(PixelView& view) override {
    Skin::Draw_List_Box(view, x(), y(), width(), height());

    if (Count() > 0) {
      for (int row = 0; row < LineCount; row++) {
        const int line = CurrentTopIndex + row;
        if (Count() > line) {
          // Prints the text and handles right edge clipping and tabs.
          DrawItem(view, line, x() + 1, y() + (LineHeight * row) + 1,
                   width() - 2, line == SelectedIndex);
        }
      }
    }
  }

  // A press selects the line at `event_position`; Up and Down move the
  // selection a line. Both report the list's ID. A release is swallowed, and
  // other keys are left to the gadgets after the list.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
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
      const int row = std::min(offset_pixels / LineHeight, LineCount - 1);
      SelectedIndex = CurrentTopIndex + row;
      SelectedIndex = std::min(SelectedIndex, Count() - 1);
      if (SelectedIndex == -1) {
        SelectedIndex = 0;
      }
    }
    return Control::Action(flags, key, event_position);
  }

  // Draws line `index` with its top left corner at x, y, clipped to `width`
  // pixels and highlighted when `selected`. Subclasses override it to draw
  // their per-item state.
  virtual void DrawItem(PixelView& view, int index, int x, int y, int width,
                        bool selected) {
    Skin::Draw_List_Entry(view, List.at(base::ToSize(index)).c_str(), x, y,
                          width, LineHeight, TextFont, TextFlags, selected,
                          Tabs);
  }

  // The scroll bar follows the list box into a list and out of it.
  void OnAdded(GadgetList& list) override {
    if (IsScrollActive) {
      AddScrollGadgets(list);
    }
  }
  void OnRemoved(GadgetList& list) override {
    if (IsScrollActive) {
      RemoveScrollGadgets(list);
    }
  }

  // Puts the scroll gadgets behind the list box in `list`.
  void AddScrollGadgets(GadgetList& list) {
    list.AddAfter(UpGadget, *this);
    list.AddAfter(down_button_, UpGadget);
    list.AddAfter(ScrollGadget, down_button_);
  }

  // Takes the scroll gadgets out of `list`.
  void RemoveScrollGadgets(GadgetList& list) {
    list.Remove(ScrollGadget);
    list.Remove(down_button_);
    list.Remove(UpGadget);
  }

  // The font and the print flags the lines render with, as a TextPrinter
  // takes them.
  Skin::Font TextFont;
  Skin::PrintFlags TextFlags;

  // The tab stops a tab in a line moves the text to, in pixels from the
  // line's left edge. Not owned; empty when there are none.
  std::span<const int> Tabs;

  // The items' text, in display order. Owned by the list.
  std::vector<std::string> List;

  // The pixel height of a line: the font's line height less one.
  int LineHeight;

  // The number of whole lines that fit inside the box's frame.
  int LineCount;

  // Whether the scroll bar is shown (ShowScrollBar()). Its three gadgets
  // always exist, laid out by the constructor and SetPosition(); they are in
  // the box's gadget list only while it is shown.
  bool IsScrollActive{false};
  ShapeButtonClass<Skin> UpGadget;
  ShapeButtonClass<Skin> down_button_;
  SliderClass<Skin> ScrollGadget;

  // The selected line, drawn highlighted; 0 when the list is empty.
  int SelectedIndex{0};

  // The line shown at the top of the box.
  int CurrentTopIndex{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_LIST_H_
