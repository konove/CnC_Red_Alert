// Tests for CheckBox: its size, which clicks tick the box and which leave it
// as it was, and what it asks the skin to draw.

#include "game/ui/checkbox.h"

#include <type_traits>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/button.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/gadget.h"
#include "game/ui/widget_skin.h"
#include "gtest/gtest.h"

namespace game {
namespace {

constexpr int kId = 7;

// Exposes Action(), which Gadget::Input() calls.
class TestCheckBox : public CheckBox {
 public:
  explicit TestCheckBox(const WidgetSkin& skin)
      : CheckBox(skin, kId, base::Point{10, 10}) {}
  using CheckBox::Action;
};

// Gadget deletes all four copy and move operations. The widget keeps its skin
// in a pointer (the style guide forbids reference members), so these pin that
// the pointer member leaves the deletion as it was.
static_assert(!std::is_copy_constructible_v<CheckBox>);
static_assert(!std::is_move_constructible_v<CheckBox>);
static_assert(!std::is_copy_assignable_v<CheckBox>);
static_assert(!std::is_move_assignable_v<CheckBox>);

class CheckBoxTest : public testing::Test {
 protected:
  FakeWidgetSkin skin_;
  TestCheckBox box_{skin_};
  PixelView view_;
};

TEST_F(CheckBoxTest, TheBoxIsASevenPixelSquareAtItsPosition) {
  EXPECT_EQ(box_.region(), (base::Rect{10, 10, 7, 7}));
  EXPECT_FALSE(box_.is_on());
}

TEST_F(CheckBoxTest, DrawsItsRegionTickedOnlyWhileOn) {
  box_.DrawIfNeeded(view_, /*forced=*/true);
  ASSERT_EQ(skin_.check_box_calls.size(), 1);
  EXPECT_EQ(skin_.check_box_calls.back().box, box_.region());
  EXPECT_FALSE(skin_.check_box_calls.back().on);

  box_.TurnOn();
  box_.DrawIfNeeded(view_, /*forced=*/true);
  ASSERT_EQ(skin_.check_box_calls.size(), 2);
  EXPECT_TRUE(skin_.check_box_calls.back().on);

  box_.TurnOff();
  box_.DrawIfNeeded(view_, /*forced=*/true);
  ASSERT_EQ(skin_.check_box_calls.size(), 3);
  EXPECT_FALSE(skin_.check_box_calls.back().on);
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
