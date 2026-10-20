// Tests for Button: when a press and release over the button count as a
// click, and what the button shows meanwhile.

#include "game/ui/button.h"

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
class TestButton : public Button {
 public:
  TestButton() : Button(kId, base::Rect{10, 10, 20, 10}) {}
  using Button::Action;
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

  // Presses the button and lets it redraw, so that a test sees only the
  // redraws asked for after the press.
  void Press() {
    Act(InputFlags::kLeftPress, kOver);
    button_.CancelRedraw();
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  TestButton button_;
};

// The release is judged where it happened: by the time the list reads it, the
// mouse may have moved on.
TEST_F(ToggleTest, ReleaseOverTheButtonFlipsItWhereverTheMouseIsNow) {
  button_.set_toggles(true);
  MoveMouse(kOver);
  Act(InputFlags::kLeftPress, kOver);
  MoveMouse(kOff);
  EXPECT_EQ(Act(InputFlags::kLeftRelease, kOver), ButtonKey(kId));
  EXPECT_TRUE(button_.is_on());
}

// Dragged off the button and released before the list had a turn without
// events to see the drag, the button still shows pressed; the release is
// still not a click.
TEST_F(ToggleTest, ReleaseOffTheButtonIsNoClick) {
  button_.set_toggles(true);
  MoveMouse(kOver);
  Act(InputFlags::kLeftPress, kOver);
  MoveMouse(kOff);
  EXPECT_NE(Act(InputFlags::kLeftRelease, kOff), ButtonKey(kId));
  EXPECT_FALSE(button_.is_on());
  EXPECT_FALSE(button_.is_pressed());
  EXPECT_FALSE(button_.HoldsMouse());
}

TEST_F(ToggleTest, TurnOnAndTurnOffSetTheStateAndRedraw) {
  button_.TurnOn();
  EXPECT_TRUE(button_.is_on());
  EXPECT_TRUE(button_.IsToRedraw());
  button_.CancelRedraw();
  button_.TurnOff();
  EXPECT_FALSE(button_.is_on());
  EXPECT_TRUE(button_.IsToRedraw());
}

TEST_F(ToggleTest, ShowPressedAndShowRaisedSetTheLookAndRedraw) {
  button_.ShowPressed();
  EXPECT_TRUE(button_.is_pressed());
  EXPECT_TRUE(button_.IsToRedraw());
  button_.CancelRedraw();
  button_.ShowRaised();
  EXPECT_FALSE(button_.is_pressed());
  EXPECT_TRUE(button_.IsToRedraw());
}

// A press shows the button down and ends the sweep, taking the key the list
// carried so that no gadget beneath it sees the click; the ID waits for the
// release.
TEST_F(ToggleTest, PressShowsTheButtonDownAndSwallowsTheKey) {
  KeyNumber key = engine::window::KN_RETURN;
  EXPECT_TRUE(button_.Action(InputFlags::kLeftPress, key, kOver));
  EXPECT_EQ(key, engine::window::KN_NONE);
  EXPECT_TRUE(button_.is_pressed());
  EXPECT_TRUE(button_.HoldsMouse());
  EXPECT_TRUE(button_.IsToRedraw());
}

// While the mouse holds the button, the turns without events follow it off
// the button and back, redrawing only when the look changes.
TEST_F(ToggleTest, HeldButtonFollowsTheMouseOffAndBack) {
  Press();
  KeyNumber key = engine::window::KN_RETURN;

  EXPECT_FALSE(button_.Action(InputFlags::kNone, key, kOver));
  EXPECT_TRUE(button_.is_pressed());
  EXPECT_FALSE(button_.IsToRedraw());

  EXPECT_FALSE(button_.Action(InputFlags::kNone, key, kOff));
  EXPECT_FALSE(button_.is_pressed());
  EXPECT_TRUE(button_.IsToRedraw());
  button_.CancelRedraw();

  EXPECT_FALSE(button_.Action(InputFlags::kNone, key, kOff));
  EXPECT_FALSE(button_.IsToRedraw());

  EXPECT_FALSE(button_.Action(InputFlags::kNone, key, kOver));
  EXPECT_TRUE(button_.is_pressed());
  EXPECT_TRUE(button_.IsToRedraw());

  // A turn without events is no action: the key the list carries is left.
  EXPECT_EQ(key, engine::window::KN_RETURN);
}

TEST_F(ToggleTest, ReleaseAfterDraggingOffAndBackIsAClick) {
  Press();
  Act(InputFlags::kNone, kOff);
  Act(InputFlags::kNone, kOver);
  EXPECT_EQ(Act(InputFlags::kLeftRelease, kOver), ButtonKey(kId));
  EXPECT_FALSE(button_.is_pressed());
  EXPECT_FALSE(button_.HoldsMouse());
}

// Dragged off, the button shows raised; the release there is dropped, and
// lets go of the mouse.
TEST_F(ToggleTest, ReleaseAfterDraggingOffIsNoClick) {
  button_.set_toggles(true);
  Press();
  Act(InputFlags::kNone, kOff);
  KeyNumber key = engine::window::KN_NONE;
  EXPECT_FALSE(button_.Action(InputFlags::kLeftRelease, key, kOff));
  EXPECT_NE(key, ButtonKey(kId));
  EXPECT_FALSE(button_.is_on());
  EXPECT_FALSE(button_.HoldsMouse());
}

// A release over the button whose press began elsewhere (the mouse was
// pressed outside and slid on) is not a click either.
TEST_F(ToggleTest, ReleaseWithoutAPressIsNoClick) {
  button_.set_toggles(true);
  KeyNumber key = engine::window::KN_NONE;
  EXPECT_FALSE(button_.Action(InputFlags::kLeftRelease, key, kOver));
  EXPECT_NE(key, ButtonKey(kId));
  EXPECT_FALSE(button_.is_on());
  EXPECT_FALSE(button_.IsToRedraw());
}

TEST_F(ToggleTest, ClickOnAButtonThatDoesNotToggleLeavesItsState) {
  Press();
  EXPECT_EQ(Act(InputFlags::kLeftRelease, kOver), ButtonKey(kId));
  EXPECT_FALSE(button_.is_on());
}

TEST_F(ToggleTest, EachClickOnAToggleFlipsIt) {
  button_.set_toggles(true);
  Press();
  Act(InputFlags::kLeftRelease, kOver);
  EXPECT_TRUE(button_.is_on());
  Press();
  Act(InputFlags::kLeftRelease, kOver);
  EXPECT_FALSE(button_.is_on());
}

// Any other event (a key, for a button holding the focus) is reported as the
// button's ID without touching its look.
TEST_F(ToggleTest, KeyIsReportedAsTheButtonsId) {
  EXPECT_EQ(Act(InputFlags::kKeyboard, kOff), ButtonKey(kId));
  EXPECT_FALSE(button_.is_pressed());
  EXPECT_FALSE(button_.is_on());
}

}  // namespace
}  // namespace game
