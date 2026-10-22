// Tests for CheckBox: its size, which clicks tick the box and which leave it
// as it was, and what it asks the skin to draw.

#include "game/ui/checkbox.h"

#include <cstddef>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/button.h"
#include "game/ui/gadget.h"
#include "gtest/gtest.h"

namespace game {

// Draws nothing, but records the box it was last asked to draw.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the StaticWidgetSkin concept names, as never
// emitted.
struct CheckBoxTestSkin {
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline base::Rect drawn_region{};
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline bool drawn_on = false;
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static void Draw_Check_Box(PixelView& /*view*/, const int x, const int y,
                             const int width, const int height, const bool on) {
    drawn_region = base::Rect{x, y, width, height};
    drawn_on = on;
  }
};

namespace {

constexpr int kId = 7;

// Exposes Action(), which Gadget::Input() calls.
class TestCheckBox : public CheckBox<CheckBoxTestSkin> {
 public:
  TestCheckBox() : CheckBox(kId, base::Point{10, 10}) {}
  using CheckBox::Action;
};

class CheckBoxTest : public testing::Test {
 protected:
  TestCheckBox box_;
  PixelView view_;
};

TEST_F(CheckBoxTest, TheBoxIsASevenPixelSquareAtItsPosition) {
  EXPECT_EQ(box_.region(), (base::Rect{10, 10, 7, 7}));
  EXPECT_FALSE(box_.is_on());
}

TEST_F(CheckBoxTest, DrawsItsRegionTickedOnlyWhileOn) {
  box_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(CheckBoxTestSkin::drawn_region, box_.region());
  EXPECT_FALSE(CheckBoxTestSkin::drawn_on);

  box_.TurnOn();
  box_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_TRUE(CheckBoxTestSkin::drawn_on);

  box_.TurnOff();
  box_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_FALSE(CheckBoxTestSkin::drawn_on);
}

TEST_F(CheckBoxTest, ClickTurnsTheBoxOnAndReportsIt) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftPress, key, base::Point{12, 12});
  key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{12, 12});
  EXPECT_TRUE(box_.is_on());
  EXPECT_EQ(key, engine::window::ButtonKey(kId));
}

// A release that did not end a press on the box (the press began elsewhere)
// returns no ID, so the box must not change: the dialog would never learn of
// it, and would apply a setting the box no longer shows.
TEST_F(CheckBoxTest, ReleaseWithoutAPressLeavesTheBoxAlone) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{12, 12});
  EXPECT_FALSE(box_.is_on());
  EXPECT_NE(key, engine::window::ButtonKey(kId));
}

// Released off the box, the click is no click: Button reports no ID for
// it, so the box must stay as it was.
TEST_F(CheckBoxTest, ReleaseOffTheBoxLeavesItAlone) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftPress, key, base::Point{12, 12});
  key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{40, 40});
  EXPECT_FALSE(box_.is_on());
  EXPECT_NE(key, engine::window::ButtonKey(kId));
}

}  // namespace
}  // namespace game
