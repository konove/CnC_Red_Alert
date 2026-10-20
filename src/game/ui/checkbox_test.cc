// Tests for CheckBox: which clicks tick the box, and which leave it as it
// was.

#include "game/ui/checkbox.h"

#include <cstddef>
#include <span>

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/button.h"
#include "game/ui/gadget.h"
#include "gtest/gtest.h"

namespace game {

// Draws nothing; the check box's logic is what is under test.
struct CheckBoxTestSkin {
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static void Draw_Check_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                             int /*w*/, int /*h*/, bool /*on*/) {}
};

namespace {

constexpr int kId = 7;

// Exposes Action(), which Gadget::Input() calls.
class TestCheckBox : public CheckBox<CheckBoxTestSkin> {
 public:
  TestCheckBox() : CheckBox<CheckBoxTestSkin>(kId, base::Point{10, 10}) {}
  using CheckBox<CheckBoxTestSkin>::Action;
};

class CheckBoxTest : public testing::Test {
 protected:
  TestCheckBox box_;
};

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
