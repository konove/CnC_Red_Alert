// Tests for ListBox: adding and removing lines, the selection, the view
// and its scroll bar, and what a press or a key does.

#include "game/ui/list_box.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "base/array.h"
#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/types.h"
#include "base/unaligned.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/slider.h"
#include "game/ui/widget_skin.h"
#include "gtest/gtest.h"

namespace game {

// One line Draw_List_Entry() was asked to draw.
struct DrawnLine {
  std::string text;
  int x = 0;
  int y = 0;
  int width = 0;
  int line_height = 0;
  bool selected = false;
  base::ssize tab_count = 0;
};

// Lines 10 pixels high (the font's 11 less one), out-of-range selections
// ignored as in Tiberian Dawn; records the lines it draws and nothing else.
// Outside the anonymous namespace: with internal linkage, clang reports the
// functions only the StaticWidgetSkin concept and the templates' virtuals name
// as never emitted.
struct ListTestSkin {
  enum class Font { kOnly };
  enum class PrintFlags { kNone };
  static constexpr int kTextNone = -1;
  static constexpr int kTextSeven = 7;
  static constexpr bool kListOutOfRangeSelectsFirst = false;
  // The skin the list box's scroll arrows are drawn by.
  static const WidgetSkin& Instance() { return arrow_skin; }
  static inline const FakeWidgetSkin arrow_skin{};
  static constexpr int kGaugeThumbPixels = 4;
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline std::vector<DrawnLine> drawn{};
  static int Text_Height(Font /*font*/, PrintFlags /*flags*/) { return 11; }
  static const char* Text_String(const int text) {
    return text == kTextSeven ? "seven" : "another";
  }
  static void Draw_List_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                            int /*width*/, int /*height*/) {}
  static void Draw_List_Entry(PixelView& /*view*/, const std::string_view text,
                              const int x, const int y, const int width,
                              const int line_height, Font /*font*/,
                              PrintFlags /*flags*/, const bool selected,
                              const std::span<const int> tabs) {
    drawn.push_back({.text = std::string(text),
                     .x = x,
                     .y = y,
                     .width = width,
                     .line_height = line_height,
                     .selected = selected,
                     .tab_count = std::ssize(tabs)});
  }
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static int Gauge_Scale(const int amount, const int numerator,
                         const int denominator) {
    return denominator == 0 ? 0 : amount * numerator / denominator;
  }
  static void Draw_Gauge_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                             int /*width*/, int /*height*/, bool /*raised*/) {}
  static engine::gfx::PaletteIndex Gauge_Fill_Color() {
    return engine::gfx::PaletteIndex{9};
  }
};

// Red Alert's rule: a selection past either end selects the first line.
struct FirstSelectingSkin : ListTestSkin {
  static constexpr bool kListOutOfRangeSelectsFirst = true;
};

namespace {

using engine::window::ButtonKey;
using engine::window::KeyNumber;
using InputFlags = Gadget::InputFlags;

constexpr int kId = 4;
constexpr int kArrowWidth = 12;
constexpr int kArrowHeight = 8;

// The header of a shape file whose frames are kArrowWidth by kArrowHeight:
// all a button reads of its shapes until it draws.
std::span<const std::byte> ArrowShapes() {
  static const std::array<std::byte, 14> kShapes = [] {
    std::array<std::byte, 14> header{};
    base::WriteUnaligned<uint16_t>(std::span(header).subspan(6), kArrowWidth);
    base::WriteUnaligned<uint16_t>(std::span(header).subspan(8), kArrowHeight);
    return header;
  }();
  return kShapes;
}

// A box at (10, 20), 100 by 52 pixels: five whole lines from y = 21 to 70,
// a row under them and the bottom edge at y = 71. Exposes Action(), which
// GadgetList::Input() calls.
class TestList : public ListBox<ListTestSkin> {
 public:
  TestList()
      : ListBox(kId, base::Rect{10, 20, 100, 52}, ListTestSkin::Font::kOnly,
                ListTestSkin::PrintFlags::kNone, ArrowShapes(), ArrowShapes()) {
  }
  // Adds lines "0", "1", ... up to `count` lines in all.
  void Fill(const int count) {
    for (int i = 0; i < count; ++i) {
      AddItem(std::to_string(i).c_str());
    }
  }
  using ListBox::Action;
  using ListBox::Draw;
  using ListBox::font;
  using ListBox::line_height;
  using ListBox::print_flags;
  using ListBox::scroll_bar_shown;
  using ListBox::set_selected_index;
  using ListBox::set_top_index;
  using ListBox::set_visible_line_count;
  using ListBox::slider;
  using ListBox::tabs;
  using ListBox::top_index;
  using ListBox::up_button;
  using ListBox::visible_line_count;
};

// The same box with Red Alert's out-of-range rule.
class FirstSelectingList : public ListBox<FirstSelectingSkin> {
 public:
  FirstSelectingList()
      : ListBox(kId, base::Rect{10, 20, 100, 52},
                FirstSelectingSkin::Font::kOnly,
                FirstSelectingSkin::PrintFlags::kNone, ArrowShapes(),
                ArrowShapes()) {}
  using ListBox::top_index;
};

class ListTest : public testing::Test {
 protected:
  ListTest() { ListTestSkin::drawn.clear(); }

  // Calls Action() with `flags` at `position`, and returns the key it left.
  static KeyNumber Act(TestList& list, const InputFlags flags,
                       const base::Point position,
                       KeyNumber key = engine::window::KN_NONE) {
    list.Action(flags, key, position);
    return key;
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelBuffer page_{128, 128};
};

// A press is placed where it happened: by the time the list reads it, the
// mouse may have moved on.
TEST_F(ListTest, APressSelectsTheLineWhereThePressHappened) {
  TestList list;
  list.Fill(5);
  TheMouse().RecordPosition(50, 62);
  EXPECT_EQ(Act(list, InputFlags::kLeftPress, base::Point{50, 33}),
            ButtonKey(kId));
  EXPECT_EQ(list.selected_index(), 1);
}

// The row under the last whole line belongs to the last line in view, not
// to the hidden one below it.
TEST_F(ListTest, APressUnderTheLastWholeLineSelectsTheLastLineInView) {
  TestList list;
  list.Fill(7);
  TheMouse().RecordPosition(50, 71);
  Act(list, InputFlags::kLeftPress, base::Point{50, 71});
  EXPECT_EQ(list.selected_index(), 4);
}

TEST_F(ListTest, SetPositionKeepsAShownScrollBarOnTheRightOfTheBox) {
  TestList list;
  list.Fill(7);
  GadgetList gadgets;
  gadgets.Add(list);
  ASSERT_EQ(gadgets.gadgets().size(), 4U);

  list.SetPosition(base::Point{30, 50});

  EXPECT_EQ(list.region(), (base::Rect{30, 50, 100 - kArrowWidth, 52}));
  for (const Gadget* const part : gadgets.gadgets()) {
    if (part != &list) {
      EXPECT_EQ(part->x(), 130 - kArrowWidth);
      EXPECT_EQ(part->region().right(), 130);
    }
  }
}

// With the view scrolled down, removing a line moves it up rather than
// leaving a blank line at the bottom.
TEST_F(ListTest, RemovingALineKeepsTheViewFull) {
  TestList list;
  list.Fill(8);
  list.ScrollTo(3);
  list.RemoveItem(7);
  EXPECT_EQ(list.top_index(), 2);
}

// When the scroll bar goes, the view goes back to the top: there is nothing
// left to scroll it back with.
TEST_F(ListTest, RemovingTheScrollBarShowsTheFirstLine) {
  TestList list;
  list.Fill(6);
  list.ScrollTo(1);
  list.RemoveItem(5);
  EXPECT_EQ(list.top_index(), 0);
}

// The scroll bar is three gadgets of its own, which go where the list box
// goes.
TEST_F(ListTest, TheScrollBarFollowsTheListBoxIntoAGadgetList) {
  TestList list;
  Gadget button(base::Rect{0, 0, 10, 10}, InputFlags::kNone);
  GadgetList gadgets;
  list.ShowScrollBar();
  gadgets.Add(list);
  gadgets.Add(button);

  ASSERT_EQ(gadgets.gadgets().size(), 5U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 0), &list);
  EXPECT_EQ(base::At(gadgets.gadgets(), 4), &button);

  gadgets.Remove(list);
  ASSERT_EQ(gadgets.gadgets().size(), 1U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 0), &button);
}

TEST_F(ListTest, AScrollBarAddedLaterJoinsTheListBoxesGadgetList) {
  TestList list;
  Gadget button(base::Rect{0, 0, 10, 10}, InputFlags::kNone);
  GadgetList gadgets;
  gadgets.Add(list);
  gadgets.Add(button);
  list.ShowScrollBar();

  ASSERT_EQ(gadgets.gadgets().size(), 5U);
  EXPECT_EQ(base::At(gadgets.gadgets(), 0), &list);
  EXPECT_EQ(base::At(gadgets.gadgets(), 4), &button);

  list.HideScrollBar();
  EXPECT_EQ(gadgets.gadgets().size(), 2U);
}

TEST_F(ListTest, ClearingTheGadgetListReleasesTheScrollBar) {
  TestList list;
  GadgetList gadgets;
  list.ShowScrollBar();
  gadgets.Add(list);
  gadgets.Clear();
  EXPECT_TRUE(gadgets.empty());

  // Nothing is left behind that a second add would trip over.
  gadgets.Add(list);
  EXPECT_EQ(gadgets.gadgets().size(), 4U);
}

TEST_F(ListTest, AddItemCopiesTheText) {
  TestList list;
  std::string buffer = "first";
  EXPECT_EQ(list.AddItem(buffer.c_str()), 0);
  buffer.at(0) = 'X';

  ASSERT_EQ(list.Count(), 1);
  EXPECT_STREQ(list.Item(0), "first");
}

TEST_F(ListTest, NullTextAddsNothing) {
  TestList list;
  list.AddItem("only");
  EXPECT_EQ(list.AddItem(static_cast<const char*>(nullptr)), 0);
  EXPECT_EQ(list.Count(), 1);
}

TEST_F(ListTest, EmptyListHasNoItems) {
  const TestList list;
  EXPECT_EQ(list.Item(0), nullptr);
  EXPECT_EQ(list.SelectedItem(), nullptr);
}

TEST_F(ListTest, RemoveItemByContentRemovesTheFirstMatch) {
  TestList list;
  list.AddItem("alpha");
  list.AddItem("beta");
  list.AddItem("alpha");

  list.RemoveItem("alpha");

  ASSERT_EQ(list.Count(), 2);
  EXPECT_STREQ(list.Item(0), "beta");
  EXPECT_STREQ(list.Item(1), "alpha");
}

TEST_F(ListTest, RemoveItemAcceptsAPointerFromItem) {
  TestList list;
  list.AddItem("alpha");
  list.AddItem("beta");

  list.RemoveItem(list.Item(1));

  ASSERT_EQ(list.Count(), 1);
  EXPECT_STREQ(list.Item(0), "alpha");
}

TEST_F(ListTest, RemoveItemIgnoresUnknownTextAndIndex) {
  TestList list;
  list.AddItem("alpha");

  list.RemoveItem("missing");
  list.RemoveItem(static_cast<const char*>(nullptr));
  list.RemoveItem(-1);
  list.RemoveItem(1);

  EXPECT_EQ(list.Count(), 1);
}

TEST_F(ListTest, SetItemReplacesTheText) {
  TestList list;
  list.AddItem("alpha");
  list.AddItem("beta");

  list.SetItem(1, std::string_view("gamma"));
  list.SetItem(2, "ignored");
  list.SetItem(-1, "ignored");

  ASSERT_EQ(list.Count(), 2);
  EXPECT_STREQ(list.Item(0), "alpha");
  EXPECT_STREQ(list.Item(1), "gamma");
}

TEST_F(ListTest, ClearRemovesEverything) {
  TestList list;
  list.AddItem("alpha");
  list.AddItem("beta");

  list.Clear();

  EXPECT_EQ(list.Count(), 0);
  EXPECT_EQ(list.Item(0), nullptr);
}

TEST_F(ListTest, AddItemOfATextNumberAddsTheTableString) {
  TestList list;
  EXPECT_EQ(list.AddItem(ListTestSkin::kTextSeven), 0);
  EXPECT_EQ(list.AddItem(ListTestSkin::kTextNone), 0);
  ASSERT_EQ(list.Count(), 1);
  EXPECT_STREQ(list.Item(0), "seven");
}

// Showing the bar takes its strip from the box; hiding it gives it back.
// Neither happens twice.
TEST_F(ListTest, ShowAndHideScrollBarNarrowAndWidenTheBoxOnce) {
  TestList list;
  EXPECT_TRUE(list.ShowScrollBar());
  EXPECT_FALSE(list.ShowScrollBar());
  EXPECT_EQ(list.width(), 100 - kArrowWidth);
  EXPECT_TRUE(list.scroll_bar_shown());

  EXPECT_TRUE(list.HideScrollBar());
  EXPECT_FALSE(list.HideScrollBar());
  EXPECT_EQ(list.width(), 100);
  EXPECT_FALSE(list.scroll_bar_shown());
}

// The bar appears with the first line that does not fit, and its range
// follows the lines added after.
TEST_F(ListTest, AddingMoreLinesThanFitShowsTheScrollBar) {
  TestList list;
  list.Fill(5);
  EXPECT_FALSE(list.scroll_bar_shown());

  list.AddItem("5");
  EXPECT_TRUE(list.scroll_bar_shown());

  // The slider reaches the new last line: with a range of 6 it would stop
  // one short, at 1.
  list.AddItem("6");
  list.SelectItem(6);
  EXPECT_EQ(list.slider().value(), 2);
}

TEST_F(ListTest, MoveSelectionMovesItAndReturnsWhereItWas) {
  TestList list;
  list.Fill(5);
  EXPECT_EQ(list.MoveSelection(2), 0);
  EXPECT_EQ(list.selected_index(), 2);
  EXPECT_EQ(list.MoveSelection(-1), 2);
  EXPECT_EQ(list.selected_index(), 1);
}

TEST_F(ListTest, SelectItemScrollsTheLineIntoView) {
  TestList list;
  list.Fill(8);
  list.SelectItem(7);
  EXPECT_EQ(list.top_index(), 3);
  EXPECT_EQ(list.slider().value(), 3);

  list.SelectItem(1);
  EXPECT_EQ(list.top_index(), 1);

  // A line already in view leaves the view where it is.
  list.SelectItem(4);
  EXPECT_EQ(list.top_index(), 1);
}

TEST_F(ListTest, AnOutOfRangeSelectionIsIgnored) {
  TestList list;
  list.Fill(3);
  list.SelectItem(1);
  list.SelectItem(3);
  list.SelectItem(-1);
  EXPECT_EQ(list.selected_index(), 1);
}

// Red Alert's skin selects the first line instead, without scrolling to it.
TEST_F(ListTest, ARedAlertOutOfRangeSelectionSelectsTheFirstLine) {
  FirstSelectingList list;
  for (const char* const line : {"0", "1", "2", "3", "4", "5", "6"}) {
    list.AddItem(line);
  }
  list.SelectItem(6);
  ASSERT_EQ(list.top_index(), 2);

  list.SelectItem(7);
  EXPECT_EQ(list.selected_index(), 0);
  EXPECT_EQ(list.top_index(), 2);
}

TEST_F(ListTest, SelectItemByTextIgnoresCaseAndUnknownText) {
  TestList list;
  list.AddItem("Alpha");
  list.AddItem("Beta");
  list.SelectItem("beta");
  EXPECT_EQ(list.selected_index(), 1);
  EXPECT_STREQ(list.SelectedItem(), "Beta");

  list.SelectItem("gamma");
  list.SelectItem(static_cast<const char*>(nullptr));
  EXPECT_EQ(list.selected_index(), 1);
}

// The arrows scroll a line when released, not when pressed.
TEST_F(ListTest, TheScrollArrowsScrollTheViewALine) {
  TestList list;
  list.Fill(8);
  GadgetList gadgets;
  gadgets.Add(list);
  const Gadget& down_arrow = *base::At(gadgets.gadgets(), 2);
  KeyNumber key = engine::window::KN_NONE;

  list.OnPeerAction(InputFlags::kLeftPress, key, down_arrow);
  EXPECT_EQ(list.top_index(), 0);

  list.OnPeerAction(InputFlags::kLeftRelease, key, down_arrow);
  EXPECT_EQ(list.top_index(), 1);
  EXPECT_EQ(list.slider().value(), 1);

  list.OnPeerAction(InputFlags::kLeftRelease, key, list.up_button());
  EXPECT_EQ(list.top_index(), 0);

  // At the top there is nowhere further up to go.
  list.OnPeerAction(InputFlags::kLeftRelease, key, list.up_button());
  EXPECT_EQ(list.top_index(), 0);
}

TEST_F(ListTest, MovingTheSliderMovesTheView) {
  TestList list;
  list.Fill(8);
  GadgetList gadgets;
  gadgets.Add(list);
  auto& slider =
      dynamic_cast<Slider<ListTestSkin>&>(*base::At(gadgets.gadgets(), 3));
  KeyNumber key = engine::window::KN_NONE;

  slider.SetValue(2);
  list.OnPeerAction(InputFlags::kLeftHeld, key, slider);
  EXPECT_EQ(list.top_index(), 2);
}

TEST_F(ListTest, ScrollLineWithoutAScrollBarDoesNothing) {
  TestList list;
  list.Fill(3);
  list.ScrollLine(false);
  EXPECT_EQ(list.top_index(), 0);
}

// The release that ends a press on the list reports nothing.
TEST_F(ListTest, AReleaseIsSwallowed) {
  TestList list;
  list.Fill(3);
  KeyNumber key = ButtonKey(kId);
  EXPECT_TRUE(list.Action(InputFlags::kLeftRelease, key, base::Point{50, 33}));
  EXPECT_EQ(key, engine::window::KN_NONE);
  EXPECT_EQ(list.selected_index(), 0);
}

TEST_F(ListTest, TheArrowKeysMoveTheSelectionAndReportTheList) {
  TestList list;
  list.Fill(3);
  EXPECT_EQ(
      Act(list, InputFlags::kKeyboard, base::Point{}, engine::window::KN_DOWN),
      ButtonKey(kId));
  EXPECT_EQ(list.selected_index(), 1);
  EXPECT_EQ(
      Act(list, InputFlags::kKeyboard, base::Point{}, engine::window::KN_UP),
      ButtonKey(kId));
  EXPECT_EQ(list.selected_index(), 0);
}

TEST_F(ListTest, OtherKeysAreLeftForTheGadgetsAfterTheList) {
  TestList list;
  list.Fill(3);
  KeyNumber key = engine::window::KN_A;
  EXPECT_FALSE(list.Action(InputFlags::kKeyboard, key, base::Point{}));
  EXPECT_EQ(key, engine::window::KN_A);
  EXPECT_EQ(list.selected_index(), 0);
}

// Each line in view is drawn inside the frame, one line height apart, with
// the selection highlighted and the tab stops passed on.
TEST_F(ListTest, DrawDrawsTheLinesInView) {
  static constexpr std::array<int, 2> kTabs = {20, 40};
  TestList list;
  list.Fill(7);
  list.set_tabs(kTabs);
  list.SelectItem(2);
  list.ScrollTo(1);

  list.Draw(page_.view());

  ASSERT_EQ(ListTestSkin::drawn.size(), 5U);
  const DrawnLine& first = ListTestSkin::drawn.front();
  EXPECT_EQ(first.text, "1");
  EXPECT_EQ(first.x, 11);
  EXPECT_EQ(first.y, 21);
  EXPECT_EQ(first.width, 100 - kArrowWidth - 2);
  EXPECT_EQ(first.line_height, 10);
  EXPECT_FALSE(first.selected);
  EXPECT_EQ(first.tab_count, 2);
  EXPECT_EQ(ListTestSkin::drawn.at(1).y, 31);
  EXPECT_TRUE(ListTestSkin::drawn.at(1).selected);
  EXPECT_EQ(ListTestSkin::drawn.back().text, "5");
}

TEST_F(ListTest, DrawStopsAtTheLastLine) {
  TestList list;
  list.Fill(2);
  list.Draw(page_.view());
  EXPECT_EQ(ListTestSkin::drawn.size(), 2U);
}

// What a subclass reads of the box: its text style, its geometry and its
// scroll bar.
TEST_F(ListTest, TheSubclassAccessorsReportTheBox) {
  static constexpr std::array<int, 1> kTabs = {30};
  TestList list;
  list.set_tabs(kTabs);
  EXPECT_EQ(list.font(), ListTestSkin::Font::kOnly);
  EXPECT_EQ(list.print_flags(), ListTestSkin::PrintFlags::kNone);
  EXPECT_EQ(list.tabs().data(), kTabs.data());
  EXPECT_EQ(list.line_height(), 10);
  EXPECT_EQ(list.visible_line_count(), 5);
  EXPECT_EQ(list.up_button().width(), kArrowWidth);
  EXPECT_EQ(list.up_button().x(), 110 - kArrowWidth);
}

// The setters change only what they name: no scrolling, no slider.
TEST_F(ListTest, TheSubclassSettersBypassTheView) {
  TestList list;
  list.Fill(8);
  list.set_selected_index(7);
  EXPECT_EQ(list.selected_index(), 7);
  EXPECT_EQ(list.top_index(), 0);

  list.set_top_index(2);
  EXPECT_EQ(list.top_index(), 2);
  EXPECT_EQ(list.slider().value(), 0);

  list.set_visible_line_count(3);
  list.Draw(page_.view());
  ASSERT_EQ(ListTestSkin::drawn.size(), 3U);
  EXPECT_EQ(ListTestSkin::drawn.front().text, "2");
}

}  // namespace
}  // namespace game
