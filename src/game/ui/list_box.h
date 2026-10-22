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

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/shape_button.h"
#include "game/ui/slider.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

// A box of text lines, one of them selected, with up and down buttons and a
// slider that appear when there are more lines than fit. The list owns copies
// of its lines. A click selects the line under it and the arrow keys move the
// selection; both report the list's ID, as Control does. Subclasses keep
// per-item state alongside the text (check marks, colours, icons) by
// overriding AddItem(), RemoveItem(int) and DrawItem(). The skin draws the
// frame and the lines and says what an out-of-range selection does.
//
// Example:
//   ListBox list(kUiSkin, kListId, base::Rect{x, y, width, height}, font,
//                flags, up_arrow_shapes, down_arrow_shapes);
//   list.AddItem("Allies");
//   list.AddItem("Soviet");
//   gadgets.Add(list);
//   ...
//   if (input == ButtonKey(kListId)) side = list.selected_index();
class ListBox : public Control {
 public:
  // A list box drawn by `skin`, which must outlive it, reported as
  // ButtonKey(`id`) over `region`, the scroll bar's strip on its right
  // included, with lines in `font` and `flags`. `up_shapes` and `down_shapes`
  // are the scroll arrows' shapes, which must outlive the list box.
  ListBox(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
          const base::Rect& region, FontId font, TextPrintType flags,
          std::span<const std::byte> up_shapes,
          std::span<const std::byte> down_shapes);
  // Not copyable -- see Gadget.
  ListBox(const ListBox&) = delete;
  ListBox& operator=(const ListBox&) = delete;
  ListBox(ListBox&&) = delete;
  ListBox& operator=(ListBox&&) = delete;
  ~ListBox() override { HideScrollBar(); }

  // Appends a copy of `text` and returns the new item's index. A nullptr
  // text adds nothing; the returned index is then that of the last item.
  virtual int AddItem(const char* text);
  // Appends the text table string `text_id`; the "no text" number adds
  // nothing.
  virtual int AddItem(int text_id);

  // Shows the scroll bar: narrows the box by the bar's width and puts the
  // bar's gadgets after the box in its gadget list, as peers that scroll it.
  // Returns false if the bar was already shown. AddItem() calls it once the
  // lines overflow the box.
  bool ShowScrollBar();

  // The number of lines.
  [[nodiscard]] int Count() const { return static_cast<int>(items_.size()); }
  // The selected line's index; 0 when the list is empty.
  [[nodiscard]] int selected_index() const { return selected_index_; }
  // The selected item's text, or nullptr when the list is empty.
  [[nodiscard]] const char* SelectedItem() const ABSL_ATTRIBUTE_LIFETIME_BOUND;

  // The item's text, or nullptr when the list is empty. An out-of-range
  // index is clamped to the nearest item.
  [[nodiscard]] const char* Item(int index) const ABSL_ATTRIBUTE_LIFETIME_BOUND;

  // Moves the selection by `step` lines; returns the old selection.
  int MoveSelection(const int step) {
    const int old_index = selected_index_;
    SelectItem(old_index + step);
    return old_index;
  }

  // Redraws the scroll bar, when it is shown, along with the box.
  void FlagToRedraw() final;

  // The scroll bar's gadgets report here: an arrow's release scrolls the view
  // one line, and any change of the slider moves the view to it.
  void OnPeerAction(InputFlags flags, engine::window::KeyNumber& key,
                    const Gadget& sender) override;

  // Removes the first item whose text equals `text` (nullptr: nothing).
  virtual void RemoveItem(const char* text);
  // Removes the item at `index`; out-of-range indices are ignored.
  virtual void RemoveItem(int index);
  // Removes every item, one at a time through RemoveItem(int), so
  // subclasses that keep per-item state alongside the text stay aligned.
  // From the back, so that no removal shifts the lines after it.
  virtual void Clear();
  // Replaces the text of the item at `index`; out-of-range indices are
  // ignored.
  void SetItem(int index, std::string_view text);

  // Hides the scroll bar, giving its width back to the box. Returns false if
  // it was not shown.
  bool HideScrollBar();

  // Selects line `index` and scrolls it into view. An out-of-range index
  // selects the first line in a game whose skin says so, and is ignored in
  // the other.
  // TODO: Selecting the first line that way neither scrolls it into view nor
  // redraws the box: in Red Alert, Down on the last line moves the selection
  // out of sight to the top.
  void SelectItem(int index);
  // Selects the first line equal to `text`, ignoring case.
  void SelectItem(const char* text);
  // Sets the tab stops, in pixels from a line's left edge, that a tab in a
  // line moves the text to. The list keeps a view of `tabs`, which must
  // outlive it.
  void set_tabs(const std::span<const int> tabs) { tabs_ = tabs; }

  // Scrolls line `index` to the top. Returns whether the view moved.
  bool ScrollTo(int index);

  // Scrolls the view one line up or down, moving the slider with it.
  // Without a scroll bar there is nothing to scroll.
  void ScrollLine(bool up);

  // Moves the box's top left corner to `position`, and the scroll bar with
  // it.
  void SetPosition(base::Point position) override;

 protected:
  // Draws the frame and the lines in view.
  void Draw(PixelView& view) override;

  // A press selects the line at `event_position`; Up and Down move the
  // selection a line. Both report the list's ID. A release is swallowed, and
  // other keys are left to the gadgets after the list.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;

  // Draws line `index` with its top left corner at x, y, clipped to `width`
  // pixels and highlighted when `selected`. Subclasses override it to draw
  // their per-item state.
  virtual void DrawItem(PixelView& view, int index, int x, int y, int width,
                        bool selected);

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

  // The skin the list draws and measures with.
  [[nodiscard]] const WidgetSkin& skin() const { return *skin_; }
  // The font and the print flags the lines render with, as a TextPrinter
  // takes them.
  [[nodiscard]] FontId font() const { return font_; }
  [[nodiscard]] TextPrintType print_flags() const { return print_flags_; }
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
  [[nodiscard]] const ShapeButton& up_button() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return up_button_;
  }
  [[nodiscard]] const Slider& slider() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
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
  void AddScrollGadgets(GadgetList& list);

  // Takes the scroll gadgets out of `list`.
  void RemoveScrollGadgets(GadgetList& list);

  // Lays the scroll bar out in the strip along the box's right edge: the
  // arrows at its ends and the slider between them, as wide as the wider
  // arrow. While the bar is shown, width() leaves the strip out.
  void LayOutScrollBar();

  const WidgetSkin* skin_;  // Never null.

  // See font() and print_flags().
  FontId font_;
  TextPrintType print_flags_;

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
  ShapeButton up_button_;
  ShapeButton down_button_;
  Slider slider_;

  // The selected line, drawn highlighted; 0 when the list is empty.
  int selected_index_{0};

  // The line shown at the top of the box.
  int top_index_{0};
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_LIST_BOX_H_
