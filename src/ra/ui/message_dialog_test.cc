// Tests for MessageDialog, played by a script on a headless screen: which
// button each key and click picks, where the buttons and the message go, and
// what the box leaves on the screen.

#include "ra/ui/message_dialog.h"

#include <initializer_list>
#include <span>
#include <string_view>

#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "game/ui/gadget_list.h"
#include "gtest/gtest.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/startup/ui_test_util.h"
#include "ra/ui/color_scheme.h"

namespace ra {
namespace {

using engine::window::KN_A;
using engine::window::KN_ESC;
using engine::window::KN_LEFT;
using engine::window::KN_RETURN;
using engine::window::KN_RIGHT;

// Where the box puts things on the 640x400 screen for a short message. The
// text column is its 180-pixel minimum, so the box is 260 by 130 (120 of it
// margins and button row, 10 the one line of text), centred at 190, 135.
constexpr int kBoxX = 190;
constexpr int kBoxY = 135;
constexpr int kBoxWidth = 260;
constexpr int kBoxHeight = 130;
// A row through the buttons, which sit 30 pixels above the bottom edge.
constexpr int kButtonsY = kBoxY + kBoxHeight - 30 - 7;
// The first two buttons are the 60-pixel minimum wide, 40 in from each side;
// a third is centred between them, and so is a lone first button.
constexpr int kLeftX = kBoxX + 40 + 30;
constexpr int kRightX = kBoxX + kBoxWidth - 40 - 30;
constexpr int kCentreX = kBoxX + (kBoxWidth / 2);
// The top of the message: 40 below the top of the box.
constexpr int kTextY = kBoxY + 40;

// The box in the dialog colour scheme the game starts with, so its text and
// buttons draw in SchemeColor(PCOLOR_DIALOG_BLUE). The box's own frame is
// drawn from shapes the fixture does not have, and draws nothing.
//
// The player's frames count from the start of the test, so a test that opens
// a second box scripts it from a later frame.
class MessageDialogTest : public UiFixture {
 public:
  ~MessageDialogTest() override { Set_Color_Scheme(previous_scheme_); }

  MessageDialogTest(const MessageDialogTest&) = delete;
  MessageDialogTest& operator=(const MessageDialogTest&) = delete;
  MessageDialogTest(MessageDialogTest&&) = delete;
  MessageDialogTest& operator=(MessageDialogTest&&) = delete;

 protected:
  static constexpr engine::gfx::PaletteIndex kDialogColor =
      SchemeColor(PCOLOR_DIALOG_BLUE);

  MessageDialogTest() : previous_scheme_(Get_Color_Scheme()) {
    Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE));
  }

  // The leftmost column of the screen's rows `top` to `top + 9` that holds
  // the dialog colour, or -1 when none does.
  static int LeftmostDialogColumn(const int top) {
    const PixelView& view = TheScreen().visible_view();
    for (int x = 0; x < view.width(); ++x) {
      if (ColumnHoldsDialogColor(x, top)) {
        return x;
      }
    }
    return -1;
  }

  // The same from the right.
  static int RightmostDialogColumn(const int top) {
    const PixelView& view = TheScreen().visible_view();
    for (int x = view.width() - 1; x >= 0; --x) {
      if (ColumnHoldsDialogColor(x, top)) {
        return x;
      }
    }
    return -1;
  }

  // The number of pixels that are `color` in the 60-pixel button slot centred
  // on column `centre_x`, over the rows of the button row.
  static int CountInButtonSlot(const int centre_x,
                               const engine::gfx::PaletteIndex color) {
    PixelView& view = TheScreen().visible_view();
    int count = 0;
    for (int y = kButtonsY - 10; y < kButtonsY + 10; ++y) {
      for (int x = centre_x - 30; x < centre_x + 30; ++x) {
        count += view.GetPixel(x, y) == color ? 1 : 0;
      }
    }
    return count;
  }

  // Shows `message` with one button for each of `labels`.
  static int Ask(const std::string_view message,
                 const std::initializer_list<std::string_view> labels,
                 const bool restore_screen = false) {
    return MessageDialog().Show(
        message, std::span(labels.begin(), labels.end()), restore_screen);
  }

  // The number of the box's pixels that are `color`.
  static int CountInBox(const engine::gfx::PaletteIndex color) {
    PixelView& view = TheScreen().visible_view();
    int count = 0;
    for (int y = kBoxY; y < kBoxY + kBoxHeight; ++y) {
      for (int x = kBoxX; x < kBoxX + kBoxWidth; ++x) {
        count += view.GetPixel(x, y) == color ? 1 : 0;
      }
    }
    return count;
  }

 private:
  static bool ColumnHoldsDialogColor(const int x, const int top) {
    PixelView& view = TheScreen().visible_view();
    for (int y = top; y < top + 10; ++y) {
      if (view.GetPixel(x, y) == kDialogColor) {
        return true;
      }
    }
    return false;
  }

  RemapControlType* previous_scheme_;
};

TEST_F(MessageDialogTest, ReturnPicksTheFirstButton) {
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 0);
  EXPECT_TRUE(player().finished());
}

TEST_F(MessageDialogTest, EscPicksTheRightmostButton) {
  player().At(2).Key(KN_ESC);

  // The second button is on the right even when there is a third.
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 1);
}

TEST_F(MessageDialogTest, EscPicksALoneButton) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, AClickPicksTheButtonByItsArgumentPosition) {
  player().At(2).Click(kLeftX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 0);

  player().At(10).Click(kRightX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 1);

  player().At(20).Click(kCentreX, kButtonsY);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 2);
}

TEST_F(MessageDialogTest, ALoneButtonIsCentred) {
  player().At(2).Click(kCentreX, kButtonsY);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, RightMovesTheHighlightInScreenOrder) {
  // Left to right the buttons are the first, the third and the second.
  player().At(2).Key(KN_RIGHT).At(3).Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 2);

  player().At(10).Key(KN_RIGHT).At(11).Key(KN_RIGHT).At(12).Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 1);
}

TEST_F(MessageDialogTest, TheHighlightWrapsAtEitherEnd) {
  player().At(2).Key(KN_LEFT).At(3).Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 1);

  player()
      .At(10)
      .Key(KN_RIGHT)
      .At(11)
      .Key(KN_RIGHT)
      .At(12)
      .Key(KN_RIGHT)
      .At(13)
      .Key(KN_RETURN);
  EXPECT_EQ(Ask("Hi", {"Yes", "No", "Maybe"}), 0);
}

TEST_F(MessageDialogTest, ALoneButtonKeepsTheHighlight) {
  player().At(2).Key(KN_RIGHT).At(3).Key(KN_LEFT).At(4).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(MessageDialogTest, TheFirstButtonStartsHighlightedEvenWhenAlone) {
  // The fixture draws every colour of a scheme in one index; give the
  // highlight one of its own.
  constexpr engine::gfx::PaletteIndex kHighlight{200};
  RemapControlType scheme = *Get_Color_Scheme();
  scheme.Bright = kHighlight;
  scheme.BrightColor = kHighlight;
  Set_Color_Scheme(&scheme);
  int left = 0;
  int right = 0;
  int lone = 0;
  player()
      .At(2)
      .Do([&] {
        left = CountInButtonSlot(kLeftX, kHighlight);
        right = CountInButtonSlot(kRightX, kHighlight);
      })
      .Key(KN_RETURN)
      .At(10)
      .Do([&] { lone = CountInButtonSlot(kCentreX, kHighlight); })
      .Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 0);
  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
  EXPECT_GT(left, 0);
  EXPECT_EQ(right, 0);
  EXPECT_GT(lone, 0);
}

TEST_F(MessageDialogTest, OtherKeysAreIgnored) {
  player().At(2).Key(KN_A).At(3).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);
  EXPECT_TRUE(player().finished());
}

TEST_F(MessageDialogTest, ARequestedCancelActsAsEsc) {
  // Requested from inside the loop, as WOL does from its callbacks.
  player().At(2).Do([] { game::GadgetList::RequestCancel(); });
  // Never reached: the cancel closes the box first.
  player().At(5).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);
  EXPECT_FALSE(game::GadgetList::TakeCancelRequest());
  EXPECT_FALSE(player().finished());
}

TEST_F(MessageDialogTest, ALabelAfterAMissingOneMakesNoButton) {
  SetText(TXT_OK, "OK");
  SetText(TXT_YES, "Maybe");
  // The third label alone would be a second button for Esc to pick.
  player().At(2).Key(KN_ESC);
  EXPECT_EQ(MessageDialog().Show("Hi", TXT_OK, TXT_NONE, TXT_YES), 0);

  // So would it after a number the table has no text for.
  player().At(10).Key(KN_ESC);
  EXPECT_EQ(MessageDialog().Show("Hi", TXT_OK, TXT_NO, TXT_YES), 0);
}

TEST_F(MessageDialogTest, WithoutButtonsItReturnsAtOnceAndStaysUp) {
  EXPECT_EQ(Ask("Hi", {}), -1);
  EXPECT_EQ(MessageDialog().Show("Hi", TXT_NONE), -1);

  // The message is still on the screen.
  EXPECT_GT(CountInBox(kDialogColor), 0);
}

TEST_F(MessageDialogTest, AnEmptyMessageIsAnEmptyBox) {
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("", {"OK"}), 0);
  EXPECT_EQ(LeftmostDialogColumn(kTextY), -1);
}

TEST_F(MessageDialogTest, AOneLineMessageIsCentred) {
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
  // The text's ends are the same distance from the box's centre line, give or
  // take the pixel a glyph's shadow column adds.
  const int left = LeftmostDialogColumn(kTextY);
  const int right = RightmostDialogColumn(kTextY);
  EXPECT_GT(left, kBoxX + 40);
  EXPECT_NEAR(kCentreX - left, right - kCentreX, 1);
}

TEST_F(MessageDialogTest, ALongerMessageIsSetFlushLeft) {
  player().At(2).Key(KN_RETURN);

  // '@' asks for a line break.
  EXPECT_EQ(Ask("Hi@there", {"OK"}), 0);
  EXPECT_EQ(LeftmostDialogColumn(kTextY), kBoxX + 40);
  EXPECT_EQ(LeftmostDialogColumn(kTextY + 10), kBoxX + 40);
}

TEST_F(MessageDialogTest, RestoreScreenPutsBackWhatTheBoxCovered) {
  constexpr engine::gfx::PaletteIndex kBehind{5};
  TheScreen().visible_view().Clear(kBehind);
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}, true), 0);
  EXPECT_EQ(CountInBox(kBehind), kBoxWidth * kBoxHeight);
}

TEST_F(MessageDialogTest, WithoutRestoreScreenTheBoxStaysDrawn) {
  constexpr engine::gfx::PaletteIndex kBehind{5};
  TheScreen().visible_view().Clear(kBehind);
  player().At(2).Key(KN_RETURN);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 0);
  EXPECT_GT(CountInBox(kDialogColor), 0);
}

TEST_F(MessageDialogTest, TextNumbersAreLookedUpInTheTextTable) {
  SetText(TXT_CONFIRM_EXIT, "Hi");
  SetText(TXT_YES, "Yes");
  SetText(TXT_NO, "No");
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(MessageDialog().Show(TXT_CONFIRM_EXIT, TXT_YES, TXT_NO), 1);
}

TEST_F(MessageDialogTest, AMessageNeedNotBeNullTerminated) {
  player().At(2).Key(KN_RETURN);

  // Only "Hi" is shown: it is centred, which a message of two lines is not.
  EXPECT_EQ(Ask(std::string_view("Hi@there").substr(0, 2), {"OK"}), 0);
  EXPECT_GT(LeftmostDialogColumn(kTextY), kBoxX + 40);
}

TEST_F(MessageDialogTest, MoreThanThreeLabelsAreAProgrammingError) {
  // NOLINTNEXTLINE(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH(Ask("Hi", {"1", "2", "3", "4"}), "Check failed");
}

TEST_F(MessageDialogTest, TheLabelsDefaultToASingleOk) {
  SetText(TXT_OK, "OK");
  player().At(2).Key(KN_ESC);

  // With TXT_NONE for the rest, Esc has only the one button to pick.
  EXPECT_EQ(MessageDialog().Show("Hi"), 0);
}

}  // namespace
}  // namespace ra
