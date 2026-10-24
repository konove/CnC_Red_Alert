// Tests for the scenario life cycle in a real Game on a headless screen,
// with no game data.

#include "ra/ai/scenario.h"

#include <string>

#include "base/pooled.h"
#include "engine/window/keyboard.h"
#include "gtest/gtest.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/map/world.h"
#include "ra/objects/house.h"
#include "ra/startup/ui_test_util.h"

namespace ra {
namespace {

using engine::window::KN_ESC;
using engine::window::KN_RETURN;
using engine::window::KN_RIGHT;

using ScenarioTest = UiFixture;

TEST_F(ScenarioTest, AnUnreadableScenarioLeavesScenarioInitAsItWas) {
  EXPECT_FALSE(Read_Scenario_INI("MISSING.INI"));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

TEST_F(ScenarioTest, AFailedReadLeavesScenarioInitAsItWas) {
  char name[] = "MISSING.INI";

  EXPECT_FALSE(Read_Scenario(name));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

// The briefing box of an Allied player with a briefing video: "RESUME" on
// the left, "VIDEO" on the right, and "MORE" between them while the text
// runs on. Every key is pressed well after the page has typed itself out.
class BriefingBoxTest : public UiFixture {
 protected:
  BriefingBoxTest() {
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);
    SetText(TXT_RESUME_MISSION, "RESUME");
    SetText(TXT_VIDEO, "VIDEO");
  }

  // The frame each page's keys start on: the first page's, and then each
  // following page's.
  static constexpr int kFirstPageKeys = 300;
  static constexpr int kNextPageKeys = 600;

  static int Show(const std::string& msg) {
    return ShowBriefingMessageBox(msg, TXT_RESUME_MISSION, TXT_VIDEO);
  }
};

TEST_F(BriefingBoxTest, ReturnOnTheHighlightedMoreButtonTurnsThePage) {
  std::string msg;
  while (msg.size() < 600) {
    msg += "WORD ";
  }
  player().At(kFirstPageKeys).Key(KN_RIGHT);
  player().At(kFirstPageKeys + 2).Key(KN_RETURN);
  player().At(kNextPageKeys).Key(KN_RETURN);

  EXPECT_EQ(Show(msg), TXT_RESUME_MISSION);

  EXPECT_TRUE(player().finished());
}

// A page holds at most 511 characters, and "MORE" shows while 512 or more
// are left. Of 1023 characters with no space to break at, the second page
// starts at the 512th and so still has 512: it has "MORE" too, and the right
// arrow pressed twice reaches the right-hand button.
TEST_F(BriefingBoxTest, APageCutWithoutASpaceLosesNoCharacter) {
  player().At(kFirstPageKeys).Key(KN_RIGHT);
  player().At(kFirstPageKeys + 2).Key(KN_RETURN);
  player().At(kNextPageKeys).Key(KN_RIGHT);
  player().At(kNextPageKeys + 2).Key(KN_RIGHT);
  player().At(kNextPageKeys + 4).Key(KN_RETURN);

  EXPECT_EQ(Show(std::string(1023, 'X')), TXT_VIDEO);

  EXPECT_TRUE(player().finished());
}

// 511 characters with no space fill the first page, and the space after them
// is skipped, which leaves the second page empty.
TEST_F(BriefingBoxTest, AnEmptyLastPageStillShowsItsButtons) {
  player().At(kFirstPageKeys).Key(KN_RIGHT);
  player().At(kFirstPageKeys + 2).Key(KN_RETURN);
  player().At(kNextPageKeys).Key(KN_RETURN);

  EXPECT_EQ(Show(std::string(511, 'X') + " "), TXT_RESUME_MISSION);

  EXPECT_TRUE(player().finished());
}

TEST_F(BriefingBoxTest, EscWithTwoButtonsDoesNothing) {
  player().At(kFirstPageKeys).Key(KN_ESC);
  player().At(kFirstPageKeys + 2).Key(KN_RETURN);

  EXPECT_EQ(Show("A SHORT BRIEFING"), TXT_RESUME_MISSION);

  EXPECT_TRUE(player().finished());
}

}  // namespace
}  // namespace ra
