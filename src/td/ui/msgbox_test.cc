// Tests for CCMessageBox, played by a script on a headless screen: which
// button each key and click picks, and what the box draws.

#include "td/ui/msgbox.h"

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "base/numeric.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "gtest/gtest.h"
#include "td/assets/screen.h"
#include "td/startup/conquer.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

using engine::window::KN_ESC;
using engine::window::KN_RETURN;

class CCMessageBoxTest : public UiFixture {
 protected:
  // Shows `message` with `labels` as the buttons, in screen order.
  static int Ask(const std::string_view message,
                 const std::initializer_list<std::string_view> labels) {
    return CCMessageBox().Process(message,
                                  std::span(labels.begin(), labels.end()));
  }

  // Every pixel of the visible screen, row by row.
  static std::vector<uint8_t> Screen() {
    PixelView& view = TheScreen().visible_view();
    std::vector<uint8_t> pixels(base::ToSize(view.width() * view.height()));
    view.CopyToBuffer(base::Rect{0, 0, view.width(), view.height()}, pixels);
    return pixels;
  }
};

TEST_F(CCMessageBoxTest, EscPicksALoneButton) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"OK"}), 0);
}

TEST_F(CCMessageBoxTest, EscPicksTheRightOfTwoButtons) {
  player().At(2).Key(KN_ESC);

  EXPECT_EQ(Ask("Hi", {"Yes", "No"}), 1);
}

TEST_F(CCMessageBoxTest, AMessageNumberWithoutTextDrawsAnEmptyBox) {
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
  EXPECT_EQ(CCMessageBox().Process(kNoSuchText, TXT_OK), 0);
  EXPECT_EQ(null, empty);
}

}  // namespace
}  // namespace td
