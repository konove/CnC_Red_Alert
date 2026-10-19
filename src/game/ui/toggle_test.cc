// Tests for ToggleClass: when a press and release over the button count as a
// click, and what the button shows meanwhile.

#include "game/ui/toggle.h"

#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {
namespace {

using engine::window::ButtonKey;
using engine::window::KeyNumber;
using InputFlags = Gadget::InputFlags;

constexpr int kId = 7;
constexpr base::Point kOver{15, 15};
constexpr base::Point kOff{100, 100};

// Exposes Action(), which GadgetList::Input() calls.
class TestToggle : public ToggleClass {
 public:
  TestToggle() : ToggleClass(kId, base::Rect{10, 10, 20, 10}) {}
  using ToggleClass::Action;
};

class ToggleTest : public testing::Test {
 protected:
  // Moves the mouse to `position`, as the event handlers report it.
  static void MoveMouse(const base::Point position) {
    TheMouse().RecordPosition(position.x(), position.y());
  }

  // Calls Action() with `flags` at `position`, and returns the key it left.
  KeyNumber Act(const InputFlags flags, const base::Point position) {
    KeyNumber key = engine::window::KN_NONE;
    button_.Action(flags, key, position);
    return key;
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  TestToggle button_;
};

// The release is judged where it happened: by the time the list reads it, the
// mouse may have moved on.
TEST_F(ToggleTest, ReleaseOverTheButtonFlipsItWhereverTheMouseIsNow) {
  button_.IsToggleType = true;
  MoveMouse(kOver);
  Act(InputFlags::kLeftPress, kOver);
  MoveMouse(kOff);
  EXPECT_EQ(Act(InputFlags::kLeftRelease, kOver), ButtonKey(kId));
  EXPECT_TRUE(button_.IsOn);
}

// Dragged off the button and released before the list had a turn without
// events to see the drag, the button still shows pressed; the release is
// still not a click.
TEST_F(ToggleTest, ReleaseOffTheButtonIsNoClick) {
  button_.IsToggleType = true;
  MoveMouse(kOver);
  Act(InputFlags::kLeftPress, kOver);
  MoveMouse(kOff);
  EXPECT_NE(Act(InputFlags::kLeftRelease, kOff), ButtonKey(kId));
  EXPECT_FALSE(button_.IsOn);
  EXPECT_FALSE(button_.IsPressed);
  EXPECT_FALSE(button_.HoldsMouse());
}

}  // namespace
}  // namespace game
