// Moving the keyboard highlight along a row of buttons.

#ifndef CNC_RED_ALERT_GAME_UI_BUTTON_ROW_H_
#define CNC_RED_ALERT_GAME_UI_BUTTON_ROW_H_

#include <concepts>
#include <iterator>
#include <ranges>

#include "absl/log/check.h"
#include "game/ui/button.h"

namespace game {

// Moves the keyboard highlight `step` buttons along `row`, which holds the
// buttons in the order the player sees them, wrapping at either end: -1 is one
// to the left (or up), 1 one to the right. Turns off the button at index
// `highlighted`, turns on the one it lands on and returns that one's index. A
// row of fewer than two buttons keeps its highlight: nothing is turned off or
// on, and `highlighted` comes back as it was.
//
// Example:
//   case KN_LEFT:
//     current = StepHighlight(buttons, current, -1);
//     break;
template <std::ranges::random_access_range Row>
  requires std::convertible_to<std::ranges::range_reference_t<const Row>,
                               Button*>
int StepHighlight(const Row& row, const int highlighted, const int step) {
  const int count = static_cast<int>(std::ranges::ssize(row));
  if (count < 2) {
    return highlighted;
  }
  CHECK(highlighted >= 0 && highlighted < count);
  const auto button = [&row](const int index) -> Button& {
    Button* const pointer = *std::ranges::next(std::ranges::begin(row), index);
    return *pointer;
  };
  button(highlighted).TurnOff();
  // The second modulo brings a step to the left of the first button round to
  // the end of the row.
  const int landed = (((highlighted + step) % count) + count) % count;
  button(landed).TurnOn();
  return landed;
}

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_BUTTON_ROW_H_
