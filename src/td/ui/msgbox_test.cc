// Tests for CCMessageBox, played by a script on a headless screen: which
// button each key and click picks, and what the box draws.

#include "td/ui/msgbox.h"

#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "gtest/gtest.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

using engine::window::KN_ESC;

using CCMessageBoxTest = UiFixture;

TEST_F(CCMessageBoxTest, EscPicksALoneButton) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(CCMessageBox().Process("Hi", "OK"), 0);
}

TEST_F(CCMessageBoxTest, EscPicksTheRightOfTwoButtons) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(CCMessageBox().Process("Hi", "Yes", "No"), 1);
}

}  // namespace
}  // namespace td
