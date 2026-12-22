// Tests for MessageDialog, played by a script on a headless screen: which
// button each key and click picks, and what the box draws.

#include "td/ui/message_dialog.h"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "base/numeric.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "gtest/gtest.h"
#include "td/assets/screen.h"
#include "td/startup/conquer.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

using engine::window::KN_ESC;
using engine::window::KN_LEFT;
using engine::window::KN_RETURN;
using engine::window::KN_RIGHT;

// Where the box puts its buttons on the 640x400 screen for a short message:
// the box is 180 by 130 at 230, 135, and its buttons sit on the row through
// y 248, the outer two 60 wide and 20 in from each side.
constexpr int kButtonsY = 248;
constexpr int kLeftX = 280;
constexpr int kRightX = 360;
constexpr int kCentreX = 320;

class MessageDialogTest : public UiFixture {
 protected:
  // Shows `message` with `labels` as the buttons, in screen order.
  static int Ask(const std::string_view message,
                 const std::initializer_list<std::string_view> labels) {
    return MessageDialog().Show(message, labels);
  }

  // Every pixel of the visible screen, row by row.
  static std::vector<uint8_t> Screen() {
    PixelView& view = TheScreen().visible_view();
    std::vector<uint8_t> pixels(base::ToSize(view.width() * view.height()));
    view.CopyToBuffer(base::Rect{0, 0, view.width(), view.height()}, pixels);
    return pixels;
  }

  // The pixels of the 60-pixel-wide button centred on column `centre_x`.
  static std::vector<uint8_t> Button(const int centre_x) {
    constexpr int kWidth = 60;
    constexpr int kHeight = 14;
    const base::Rect box{centre_x - (kWidth / 2), kButtonsY - (kHeight / 2),
                         kWidth, kHeight};
    std::vector<uint8_t> pixels(base::ToSize(kWidth * kHeight));
    TheScreen().visible_view().CopyToBuffer(box, pixels);
    return pixels;
  }
};

TEST_F(MessageDialogTest, EscPicksALoneButton) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, EscPicksTheRightOfTwoButtons) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);
}

TEST_F(MessageDialogTest, AMessageNumberWithoutTextDrawsAnEmptyBox) {
  SetText(TXT_OK, "OK");
  std::vector<uint8_t> empty;
  std::vector<uint8_t> null;
  player()
      .At(2)
      .Do([&empty] { empty = Screen(); })
      .Key(KN_RETURN)
      .At(10)
      .Do([&null] { null = Screen(); })
      .Key(KN_RETURN);

  EXPECT_EQ(Ask("", {"OK"}), 0);
  // Past the end of the text table, so Text_String() has nothing for it.
  constexpr int kNoSuchText = 9999;
  EXPECT_EQ(MessageDialog().Show(kNoSuchText, TXT_OK), 0);
  EXPECT_EQ(null, empty);
}

TEST_F(MessageDialogTest, ReturnPicksTheFirstButton) {
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 0);
  EXPECT_TRUE(player().finished());
}

TEST_F(MessageDialogTest, EscPicksTheRightOfThreeButtons) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 2);
}

TEST_F(MessageDialogTest, AClickPicksTheButtonByItsPlace) {
  player().At(2).Click(kLeftX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 0);

  player().At(10).Click(kCentreX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 1);

  player().At(20).Click(kRightX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 2);
}

TEST_F(MessageDialogTest, AClickOnTwoButtonsPicksByPlace) {
  player().At(2).Click(kRightX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);

  player().At(10).Click(kLeftX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 0);
}

TEST_F(MessageDialogTest, ALoneButtonIsCentred) {
  player().At(2).Click(kCentreX, kButtonsY);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, LeftAndRightMoveTheHighlightAndWrap) {
  player().At(2).Key(KN_RIGHT).At(3).Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 1);

  player().At(10).Key(KN_LEFT).At(11).Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 2);

  player()
      .At(20)
      .Key(KN_RIGHT)
      .At(21)
      .Key(KN_RIGHT)
      .At(22)
      .Key(KN_RIGHT)
      .At(23)
      .Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "Maybe", "No"}), 0);
}

TEST_F(MessageDialogTest, ALoneButtonKeepsItsPlace) {
  player().At(2).Key(KN_RIGHT).At(3).Key(KN_LEFT).At(4).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, TheFirstButtonStartsHighlightedEvenWhenAlone) {
  // The same label everywhere, so that only the highlight can differ.
  std::vector<uint8_t> left;
  std::vector<uint8_t> right;
  std::vector<uint8_t> lone;
  player()
      .At(2)
      .Do([&] {
        left = Button(kLeftX);
        right = Button(kRightX);
      })
      .Key(KN_RETURN)
      .At(10)
      .Do([&] { lone = Button(kCentreX); })
      .Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"OK", "OK"}), 0);
  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
  EXPECT_NE(left, right);
  EXPECT_EQ(lone, left);
}

TEST_F(MessageDialogTest, ThePickedButtonIsLeftPressedAndHighlighted) {
  // The same label on both, so that only their state can differ.
  std::vector<uint8_t> highlighted;
  std::vector<uint8_t> plain;
  player()
      .At(2)
      .Do([&] {
        highlighted = Button(kLeftX);
        plain = Button(kRightX);
      })
      .Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"OK", "OK"}), 1);
  EXPECT_EQ(Button(kLeftX), plain);
  EXPECT_NE(Button(kRightX), plain);
  EXPECT_NE(Button(kRightX), highlighted);
}

TEST_F(MessageDialogTest, OtherKeysAreIgnored) {
  player().At(2).Key(engine::window::KN_A).At(3).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);
  EXPECT_TRUE(player().finished());
}

TEST_F(MessageDialogTest, TextNumbersPutTheThirdLabelInTheMiddle) {
  SetText(TXT_ABORT, "Abort");
  SetText(TXT_CANCEL, "Cancel");
  SetText(TXT_RESTART, "Restart");
  // The options menu's quit box: Restart, the third label, is in the middle
  // and so is place 1; Cancel, on the right, is place 2.
  player().At(2).Click(kCentreX, kButtonsY);
  EXPECT_EQ(MessageDialog().Show("Hi", TXT_ABORT, TXT_CANCEL, TXT_RESTART), 1);

  player().At(10).Key(KN_ESC);
  EXPECT_EQ(MessageDialog().Show("Hi", TXT_ABORT, TXT_CANCEL, TXT_RESTART), 2);
}

TEST_F(MessageDialogTest, ALabelAfterAMissingNumberMakesNoButton) {
  SetText(TXT_OK, "OK");
  SetText(TXT_RESTART, "Restart");
  // The third label alone would be a second button for Esc to pick.
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(MessageDialog().Show("Hi", TXT_OK, TXT_NONE, TXT_RESTART), 0);
}

TEST_F(MessageDialogTest, TheLabelsDefaultToASingleOk) {
  SetText(TXT_OK, "OK");
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(MessageDialog().Show("Hi"), 0);
}

TEST_F(MessageDialogTest, WithoutButtonsItReturnsAtOnceAndStaysUp) {
  TheScreen().visible_view().Clear(engine::gfx::PaletteIndex{5});
  const std::vector<uint8_t> before = Screen();
  const int64_t start = engine::platform::SystemTicks();

  EXPECT_EQ(Ask("Hi", {}), -1);
  EXPECT_EQ(engine::platform::SystemTicks(), start);
  EXPECT_NE(Screen(), before);
}

TEST_F(MessageDialogTest, RestoreScreenPutsBackWhatTheBoxCovered) {
  TheScreen().visible_view().Clear(engine::gfx::PaletteIndex{5});
  const std::vector<uint8_t> before = Screen();
  SetText(TXT_OK, "OK");
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(MessageDialog().Show("Hi", TXT_OK, TXT_NONE, TXT_NONE, true), 0);
  EXPECT_EQ(Screen(), before);
}

TEST_F(MessageDialogTest, MoreThanThreeLabelsAreAProgrammingError) {
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(Ask("Hi", {"1", "2", "3", "4"}), "Check failed");
}

}  // namespace
}  // namespace td
