// Tests for how SimpleEditDlgClass closes on Esc, played by a script on a
// headless screen.

#include "ra/ui/seditdlg.h"

#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "gtest/gtest.h"
#include "ra/startup/ui_test_util.h"

namespace ra {
namespace {

using engine::window::KN_ESC;

constexpr char kOk[] = "OK";
constexpr char kCancel[] = "Cancel";

class SimpleEditDlgTest : public UiFixture {
 protected:
  SimpleEditDlgTest() { dialog_.SetButtons(kOk, kCancel); }

  SimpleEditDlgClass dialog_{300, "Title", "Name:", 20};
};

TEST_F(SimpleEditDlgTest, AHeldEscPicksCancelOnlyWhenReleased) {
  bool open_while_held = false;
  player()
      .At(3)
      .KeyDown(KN_ESC)
      .At(6)
      .Do([&open_while_held] { open_while_held = true; })
      .At(8)
      .KeyUp(KN_ESC);

  EXPECT_EQ(dialog_.Show(), kCancel);
  EXPECT_TRUE(open_while_held);
}

}  // namespace
}  // namespace ra
