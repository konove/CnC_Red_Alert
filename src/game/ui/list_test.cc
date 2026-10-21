// Tests for ListBox: adding and removing lines, the selection, the view
// and its scroll bar, and what a press or a key does.

#include "game/ui/list.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "base/array.h"
#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/unaligned.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {

// Lines 10 pixels high (the font's 11 less one); draws nothing. Outside the
// anonymous namespace: with internal linkage, clang reports the functions
// only the WidgetSkin concept and the templates' virtuals name as never
// emitted.
struct ListTestSkin {
  enum class Font { kOnly };
  enum class PrintFlags { kNone };
  static constexpr int kTextNone = -1;
  static constexpr bool kListOutOfRangeSelectsFirst = false;
  static constexpr int kGaugeThumbPixels = 4;
  static int Text_Height(Font /*font*/, PrintFlags /*flags*/) { return 11; }
  static const char* Text_String(int /*text*/) { return "from the table"; }
  static void Draw_List_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                            int /*width*/, int /*height*/) {}
  static void Draw_List_Entry(PixelView& /*view*/, const char* /*text*/,
                              int /*x*/, int /*y*/, int /*width*/,
                              int /*line_height*/, Font /*font*/,
                              PrintFlags /*flags*/, bool /*selected*/,
                              std::span<const int> /*tabs*/) {}
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static int Scale(const int amount, const int numerator,
                   const int denominator) {
    return denominator == 0 ? 0 : amount * numerator / denominator;
  }
  static void Draw_Gauge_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                             int /*width*/, int /*height*/, bool /*raised*/) {}
  static engine::gfx::PaletteIndex Gauge_Fill_Color() {
    return engine::gfx::PaletteIndex{9};
  }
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
  [[nodiscard]] int top() const { return top_index(); }
  using ListBox::Action;
};

class ListTest : public testing::Test {
 protected:
  // Calls Action() with `flags` at `position`, and returns the key it left.
  static KeyNumber Act(TestList& list, const InputFlags flags,
                       const base::Point position,
                       KeyNumber key = engine::window::KN_NONE) {
    list.Action(flags, key, position);
    return key;
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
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
  EXPECT_EQ(list.top(), 2);
}

// When the scroll bar goes, the view goes back to the top: there is nothing
// left to scroll it back with.
TEST_F(ListTest, RemovingTheScrollBarShowsTheFirstLine) {
  TestList list;
  list.Fill(6);
  list.ScrollTo(1);
  list.RemoveItem(5);
  EXPECT_EQ(list.top(), 0);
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

}  // namespace
}  // namespace game
