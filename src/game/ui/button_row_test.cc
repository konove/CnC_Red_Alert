// Tests for StepHighlight: where the highlight lands and which buttons it
// turns on and off.

#include "game/ui/button_row.h"

#include <array>
#include <span>
#include <vector>

#include "base/rect.h"
#include "game/ui/button.h"
#include "gtest/gtest.h"

namespace game {
namespace {

class ButtonRowTest : public testing::Test {
 protected:
  ButtonRowTest() {
    for (Button& button : buttons_) {
      row_.push_back(&button);
    }
    buttons_.front().TurnOn();
  }

  // Which of the three buttons are on, as 0s and 1s, left to right.
  [[nodiscard]] std::array<int, 3> OnState() const {
    return {buttons_.at(0).is_on() ? 1 : 0, buttons_.at(1).is_on() ? 1 : 0,
            buttons_.at(2).is_on() ? 1 : 0};
  }

  std::array<Button, 3> buttons_ = {Button(1, base::Rect{0, 0, 10, 10}),
                                    Button(2, base::Rect{10, 0, 10, 10}),
                                    Button(3, base::Rect{20, 0, 10, 10})};
  std::vector<Button*> row_;
};

TEST_F(ButtonRowTest, ARightStepMovesTheHighlightOneAlong) {
  EXPECT_EQ(StepHighlight(row_, 0, 1), 1);
  EXPECT_EQ(OnState(), (std::array{0, 1, 0}));
}

TEST_F(ButtonRowTest, ARightStepFromTheLastWrapsToTheFirst) {
  const int highlighted = StepHighlight(row_, 0, -1);
  ASSERT_EQ(highlighted, 2);

  EXPECT_EQ(StepHighlight(row_, highlighted, 1), 0);
  EXPECT_EQ(OnState(), (std::array{1, 0, 0}));
}

TEST_F(ButtonRowTest, ALeftStepFromTheFirstWrapsToTheLast) {
  EXPECT_EQ(StepHighlight(row_, 0, -1), 2);
  EXPECT_EQ(OnState(), (std::array{0, 0, 1}));
}

TEST_F(ButtonRowTest, AStepWorksOnASubrangeOfTheRow) {
  // Only the first two buttons take part, as in a dialog whose row does not
  // use every slot of its array.
  EXPECT_EQ(StepHighlight(std::span(row_).first(2), 0, -1), 1);
  EXPECT_EQ(OnState(), (std::array{0, 1, 0}));
}

TEST_F(ButtonRowTest, ALoneButtonKeepsItsHighlight) {
  EXPECT_EQ(StepHighlight(std::span(row_).first(1), 0, 1), 0);
  EXPECT_EQ(OnState(), (std::array{1, 0, 0}));
}

TEST_F(ButtonRowTest, AnEmptyRowReturnsTheIndexAsItWas) {
  EXPECT_EQ(StepHighlight(std::span(row_).first(0), 0, 1), 0);
}

TEST_F(ButtonRowTest, AnIndexOutsideTheRowIsAProgrammingError) {
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(StepHighlight(row_, 3, 1), "Check failed");
}

}  // namespace
}  // namespace game
