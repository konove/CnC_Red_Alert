// Tests for ListClass: adding and removing lines, the selection, the view
// and its scroll bar, and what a press or a key does.

#include "game/ui/list.h"

#include <array>
#include <cstddef>
#include <span>

#include "base/array.h"
#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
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
constexpr std::array<std::byte, 14> kArrowShapes = {
    std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0},
    std::byte{0}, std::byte{0}, std::byte{kArrowWidth}, std::byte{0},
    std::byte{kArrowHeight}, std::byte{0}, std::byte{0}, std::byte{0},
    std::byte{0}, std::byte{0}};

// A box at (10, 20), 100 by 52 pixels: five whole lines from y = 21 to 70,
// a row under them and the bottom edge at y = 71. Exposes Action(), which
// GadgetList::Input() calls.
class TestList : public ListClass<ListTestSkin> {
 public:
  TestList()
      : ListClass(kId, base::Rect{10, 20, 100, 52}, ListTestSkin::Font::kOnly,
                  ListTestSkin::PrintFlags::kNone, kArrowShapes,
                  kArrowShapes) {}
  // Adds lines "0", "1", ... up to `count` lines in all.
  void Fill(const int count) {
    static constexpr std::array<const char*, 10> kNames = {
        "0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    for (int i = 0; i < count; ++i) {
      Add_Item(base::At(kNames, i));
    }
  }
  [[nodiscard]] int top() const { return CurrentTopIndex; }
  using ListClass::Action;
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
  EXPECT_EQ(list.Current_Index(), 1);
}

// The row under the last whole line belongs to the last line in view, not
// to the hidden one below it.
TEST_F(ListTest, APressUnderTheLastWholeLineSelectsTheLastLineInView) {
  TestList list;
  list.Fill(7);
  TheMouse().RecordPosition(50, 71);
  Act(list, InputFlags::kLeftPress, base::Point{50, 71});
  EXPECT_EQ(list.Current_Index(), 4);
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
  list.Set_View_Index(3);
  list.Remove_Item(7);
  EXPECT_EQ(list.top(), 2);
}

// When the scroll bar goes, the view goes back to the top: there is nothing
// left to scroll it back with.
TEST_F(ListTest, RemovingTheScrollBarShowsTheFirstLine) {
  TestList list;
  list.Fill(6);
  list.Set_View_Index(1);
  list.Remove_Item(5);
  EXPECT_EQ(list.top(), 0);
}

}  // namespace
}  // namespace game
