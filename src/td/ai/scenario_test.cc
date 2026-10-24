// Tests for reading a Tiberian Dawn scenario in a real Game on a headless
// screen, with no game data.

#include "td/ai/scenario.h"

#include "gtest/gtest.h"
#include "td/data/ini.h"
#include "td/map/world.h"
#include "td/startup/game_state.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

// With the game's files on the hard drive, so no CD is asked for.
class ScenarioTest : public UiFixture {
 protected:
  ScenarioTest() { TheGameState().required_cd() = -2; }
};

TEST_F(ScenarioTest, AnUnreadableScenarioLeavesScenarioInitAsItWas) {
  EXPECT_FALSE(Read_Scenario_Ini("MISSING"));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

TEST_F(ScenarioTest, AFailedReadLeavesScenarioInitAsItWas) {
  char root[] = "MISSING";

  EXPECT_FALSE(Read_Scenario(root));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

}  // namespace
}  // namespace td
