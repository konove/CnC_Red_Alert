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

// ListClass, the box of text lines dialogs use to pick a game, a player, a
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
#include "game/ui/input.h"
#include "game/ui/shapebtn.h"
#include "game/ui/slider.h"
#include "game/ui/widget_skin.h"

namespace game {

// A box of text lines, one of them selected, with up and down buttons and a
// slider that appear when there are more lines than fit. The list owns copies
// of its lines. A click selects the line under it and the arrow keys move the
// selection; both report the list's ID, as Control does. Subclasses keep
// per-item state alongside the text (check marks, colours, icons) by
// overriding Add_Item(), Remove_Item(int) and Draw_Entry().
//
// Example:
//   ListClass list(kListId, base::Rect{x, y, width, height}, font, flags,
//                  up_arrow_shapes, down_arrow_shapes);
//   list.Add_Item("Allies");
//   list.Add_Item("Soviet");
//   gadgets.Add(list);
//   ...
//   if (input == ButtonKey(kListId)) side = list.Current_Index();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class ListClass : public Control {
 public:
  // A list reported as ButtonKey(`id`) over `region`, the scroll bar's strip
  // on its right included, with lines in `font` and `flags`. `up` and `down`
  // are the scroll arrows' shapes, which must outlive the list.
  ListClass(int id, const base::Rect& region, Skin::Font font,
            Skin::PrintFlags flags, std::span<const std::byte> up,
            std::span<const std::byte> down)
      : Control(id, region,
                InputFlags::kLeftPress | InputFlags::kLeftRelease |
                    InputFlags::kKeyboard,
                false),
        TextFont(font),
        TextFlags(flags),
        LineHeight(Skin::Text_Height(font, flags) - 1),
        LineCount((region.height() - 1) / LineHeight),
        UpGadget(0, up, base::Point{region.right(), region.y()}),
        DownGadget(0, down, base::Point{region.right(), region.bottom()}),
        ScrollGadget(0,
                     base::Rect{region.right(), region.y(), 0, region.height()},
                     game::SliderStyle::kSunkenBar) {
    // Lay the scroll bar out along the region's right edge now, arrows at the
    // ends and the slider between them. It joins a gadget list only when
    // Add_Scroll_Bar() shows it.
    UpGadget.SetPosition(
        base::Point{UpGadget.x() - UpGadget.width(), UpGadget.y()});
    DownGadget.SetPosition(base::Point{DownGadget.x() - DownGadget.width(),
                                       DownGadget.y() - DownGadget.height()});
    ScrollGadget.SetPosition(base::Point{
        ScrollGadget.x() - std::max(UpGadget.width(), DownGadget.width()),
        region.y() + UpGadget.height()});
    ScrollGadget.set_height(ScrollGadget.height() -
                            (UpGadget.height() + DownGadget.height()));
    ScrollGadget.set_width(std::max(UpGadget.width(), DownGadget.width()));
  }
  // Not copyable -- see Gadget.
  ListClass(const ListClass&) = delete;
  ~ListClass() override { ListClass::Remove_Scroll_Bar(); }
  ListClass& operator=(const ListClass&) = delete;
  ListClass(ListClass&&) = delete;
  ListClass& operator=(ListClass&&) = delete;

  // Appends a copy of `text` and returns the new item's index. A nullptr
  // text adds nothing; the returned index is then that of the last item.
  virtual int Add_Item(const char* text) {
    if (text) {
      List.emplace_back(text);
      FlagToRedraw();

      // Add scroll gadget if the list gets too large to display all of the
      // items at the same time.
      if (Count() > LineCount) {
        Add_Scroll_Bar();
      }

      // Tell the slider that there is one more entry in the list.
      if (IsScrollActive) {
        ScrollGadget.SetMaximum(Count());
      }
    }
    return Count() - 1;
  }
  // Appends the text table string `text`; the "no text" number adds nothing.
  virtual int Add_Item(int text) {
    if (text != Skin::kTextNone) {
      Add_Item(Skin::Text_String(text));
    }
    return Count() - 1;
  }

  // Shows the scroll bar: narrows the box by the bar's width and puts the
  // bar's gadgets after the box in its gadget list, as peers that scroll it.
  // Returns false if the bar was already shown. Add_Item() calls it once the
  // lines overflow the box.
  virtual bool Add_Scroll_Bar() {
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
    DownGadget.SetPeer(*this);
    ScrollGadget.SetPeer(*this);

    // Add these gadgets to the same gadget list that the list box is part of.
    if (this->list() != nullptr) {
      AddScrollGadgets(*this->list());
    }

    // Make sure these added gadgets get redrawn at the next opportunity.
    UpGadget.FlagToRedraw();
    DownGadget.FlagToRedraw();
    ScrollGadget.FlagToRedraw();

    // Inform the slider of the size of the window and the current view
    // position.
    ScrollGadget.SetMaximum(Count());
    ScrollGadget.Set_Thumb_Size(LineCount);
    ScrollGadget.SetValue(CurrentTopIndex);
    return true;
  }

  // Scrolls the view one line up or down, as Step() does.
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
  [[nodiscard]] virtual int Current_Index() const { return SelectedIndex; }
  // The selected item's text, or nullptr when the list is empty.
  [[nodiscard]] virtual const char* Current_Item() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (Count() <= SelectedIndex) {
      return nullptr;
    }
    return List.at(base::ToSize(SelectedIndex)).c_str();
  }

  // The item's text, or nullptr when the list is empty. An out-of-range
  // index is clamped to the nearest item.
  [[nodiscard]] virtual const char* Get_Item(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    if (List.empty()) {
      return nullptr;
    }
    index = std::clamp(index, 0, Count() - 1);
    return List.at(base::ToSize(index)).c_str();
  }

  // Moves the selection by `step` lines; returns the old selection.
  virtual int Step_Selected_Index(int step) {
    const int old = SelectedIndex;
    Set_Selected_Index(old + step);
    return old;
  }

  // Redraws the scroll bar, when it is shown, along with the box.
  void FlagToRedraw() final {
    if (IsScrollActive) {
      UpGadget.FlagToRedraw();
      DownGadget.FlagToRedraw();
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
        Step(true);
      }
      if (&sender == &DownGadget) {
        Step(false);
      }
    }

    // The slider has changed, so reflect the current list position according
    // to the slider setting.
    if (&sender == &ScrollGadget) {
      Set_View_Index(ScrollGadget.value());
    }
  }

  // Removes the first item whose text equals `text` (nullptr: nothing).
  virtual void Remove_Item(const char* text) {
    if (text == nullptr) {
      return;
    }
    // Items are copies, so a pointer handed out by Get_Item can only be
    // matched by content; the first equal item is the one such a pointer
    // came from.
    Remove_Item(static_cast<int>(base::IndexOf(List, text)));
  }
  // Removes the item at `index`; out-of-range indices are ignored.
  virtual void Remove_Item(int index) {
    if (index < 0 || index >= Count()) {
      return;
    }
    List.erase(List.begin() + index);

    // If the list now fits in the box, hide the scroll bar.
    if (Count() <= LineCount) {
      Remove_Scroll_Bar();
    }

    // Tell the slider that there is one less entry in the list.
    if (IsScrollActive) {
      ScrollGadget.SetMaximum(Count());
    }

    // If the selection was the last line, which is gone, select the new last
    // line. Otherwise the selection keeps its index, so it moves to the line
    // after a removed one.
    // TODO: Removing a line above the selection moves the selection to the
    // line below it; IconListClass::Remove_Item() shifts it back itself.
    if (SelectedIndex >= Count()) {
      SelectedIndex--;
      SelectedIndex = std::max(SelectedIndex, 0);
    }

    // If the top line was the last one, which is gone, show the line before.
    // TODO: The view is only moved when the top line itself is gone. With the
    // view at the bottom, a removal leaves a blank line under the last one;
    // and when the scroll bar goes, a view not at the top hides the lines
    // above it with no way to scroll back. Clamp it as Set_View_Index() does.
    if (CurrentTopIndex >= Count()) {
      CurrentTopIndex--;
      CurrentTopIndex = std::max(CurrentTopIndex, 0);
      if (IsScrollActive) {
        ScrollGadget.Step(true);
      }
    }
  }
  // Removes every item, one at a time through Remove_Item(int), so
  // subclasses that keep per-item state alongside the text stay aligned.
  virtual void Clear() {
    while (Count() > 0) {
      Remove_Item(0);
    }
    FlagToRedraw();
  }
  // Replaces the text of the item at `index`; out-of-range indices are
  // ignored.
  void Set_Item(int index, std::string_view text) {
    if (index >= 0 && index < Count()) {
      List.at(base::ToSize(index)).assign(text);
      FlagToRedraw();
    }
  }

  // Hides the scroll bar, giving its width back to the box. Returns false if
  // it was not shown.
  bool Remove_Scroll_Bar() {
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
  virtual void Set_Selected_Index(int index) {
    if (index >= 0 && index < Count()) {
      SelectedIndex = index;
      FlagToRedraw();
      if (SelectedIndex < CurrentTopIndex) {
        Set_View_Index(SelectedIndex);
      }
      if (SelectedIndex >= CurrentTopIndex + LineCount) {
        Set_View_Index(SelectedIndex - (LineCount - 1));
      }
    } else if (Skin::kListOutOfRangeSelectsFirst) {
      SelectedIndex = 0;
    }
  }
  // Selects the first line equal to `text`, ignoring case.
  virtual void Set_Selected_Index(const char* text) {
    if (text && Count() > 0) {
      for (int index = 0; index < Count(); index++) {
        if (absl::EqualsIgnoreCase(List.at(base::ToSize(index)), text)) {
          Set_Selected_Index(index);
          break;
        }
      }
    }
  }
  // Sets the tab stops, in pixels from a line's left edge, that a tab in a
  // line moves the text to. The list keeps a view of `tabs`, which must
  // outlive it.
  virtual void Set_Tabs(std::span<const int> tabs) { Tabs = tabs; }

  // Scrolls line `index` to the top. Returns whether the view moved.
  virtual bool Set_View_Index(int index) {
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
  virtual void Step(bool up) {
    if (IsScrollActive && ScrollGadget.Step(up)) {
      CurrentTopIndex = ScrollGadget.value();
      FlagToRedraw();
    }
  }

  // Moves the box's top left corner to `position`, and the scroll bar with
  // it.
  // TODO: width() excludes the scroll bar while it is shown, so the bar is
  // then laid out its own width inside the box instead of on its right.
  void SetPosition(const base::Point position) override {
    Control::SetPosition(position);
    UpGadget.SetPosition(
        base::Point{position.x() + width() - UpGadget.width(), position.y()});
    DownGadget.SetPosition(
        base::Point{position.x() + width() - DownGadget.width(),
                    position.y() + height() - DownGadget.height()});
    ScrollGadget.SetPosition(base::Point{
        position.x() + width() - std::max(UpGadget.width(), DownGadget.width()),
        position.y() + UpGadget.height()});
    ScrollGadget.set_height(height() -
                            (UpGadget.height() + DownGadget.height()));
    ScrollGadget.set_width(std::max(UpGadget.width(), DownGadget.width()));
  }

 protected:
  // Draws the frame and the lines in view.
  void Draw(PixelView& view) override {
    Skin::Draw_List_Box(view, x(), y(), width(), height());

    if (Count() > 0) {
      for (int index = 0; index < LineCount; index++) {
        const int line = CurrentTopIndex + index;
        if (Count() > line) {
          // Prints the text and handles right edge clipping and tabs.
          Draw_Entry(view, line, x() + 1, y() + (LineHeight * index) + 1,
                     width() - 2, line == SelectedIndex);
        }
      }
    }
  }

  // A press selects the line under the mouse; Up and Down move the selection
  // a line. Both report the list's ID. A release is swallowed, and other keys
  // are left to the gadgets after the list.
  // TODO: The press reads TheMouse() instead of `event_position`, so in a
  // busy frame it selects the line under wherever the mouse has got to. A
  // press in the rows under the last whole line selects the line below the
  // view, which is not shown.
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
        Step_Selected_Index(-1);
        key = KN_NONE;
      } else if (key == KN_DOWN) {
        Step_Selected_Index(1);
        key = KN_NONE;
      } else {
        flags &= ~InputFlags::kKeyboard;
      }
    } else {
      int index = TheMouse().y() - (y() + 1);
      index = index / LineHeight;
      SelectedIndex = CurrentTopIndex + index;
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
  virtual void Draw_Entry(PixelView& view, int index, int x, int y, int width,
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
    list.AddAfter(DownGadget, UpGadget);
    list.AddAfter(ScrollGadget, DownGadget);
  }

  // Takes the scroll gadgets out of `list`.
  void RemoveScrollGadgets(GadgetList& list) {
    list.Remove(ScrollGadget);
    list.Remove(DownGadget);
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

  // Whether the scroll bar is shown (Add_Scroll_Bar()). Its three gadgets
  // always exist, laid out by the constructor and SetPosition(); they are in
  // the box's gadget list only while it is shown.
  bool IsScrollActive{false};
  ShapeButtonClass<Skin> UpGadget;
  ShapeButtonClass<Skin> DownGadget;
  SliderClass<Skin> ScrollGadget;

  // The selected line, drawn highlighted; 0 when the list is empty.
  int SelectedIndex{0};

  // The line shown at the top of the box.
  int CurrentTopIndex{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_LIST_H_
