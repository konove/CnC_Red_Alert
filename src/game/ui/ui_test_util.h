// File: Helpers the game/ui widget tests share: a fixture with an Input
// installed, and a call of a gadget's Action() that returns the key it left.

#ifndef CNC_RED_ALERT_GAME_UI_UI_TEST_UTIL_H_
#define CNC_RED_ALERT_GAME_UI_UI_TEST_UTIL_H_

#include "absl/base/attributes.h"
#include "base/installed.h"
#include "base/point.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {

// A fixture that installs an Input for each test, so that what the widgets
// reach through TheInput(), TheMouse() and TheKeyboard() exists. The tests
// queue events on input().keyboard().
//
// Example:
//   class SliderTest : public InputTest { ... };
//   input().keyboard().PutClick(MouseButton::kLeft, true, 100, 14);
class InputTest : public testing::Test {
 public:
  InputTest() = default;
  InputTest(const InputTest&) = delete;
  InputTest& operator=(const InputTest&) = delete;
  InputTest(InputTest&&) = delete;
  InputTest& operator=(InputTest&&) = delete;
  ~InputTest() override;

 protected:
  // The installed Input.
  [[nodiscard]] Input& input() ABSL_ATTRIBUTE_LIFETIME_BOUND { return input_; }

 private:
  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
};

// Calls `gadget`'s Action() with `flags` at `position`, carrying `key`, and
// returns the key it left. `G` is a test subclass that makes Action() public.
template <typename G>
engine::window::KeyNumber Act(
    G& gadget, const Gadget::InputFlags flags, const base::Point position,
    engine::window::KeyNumber key = engine::window::KN_NONE) {
  gadget.Action(flags, key, position);
  return key;
}

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_UI_TEST_UTIL_H_
