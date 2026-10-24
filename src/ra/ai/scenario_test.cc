// Tests for the scenario life cycle in a real Game on a headless screen,
// with no game data.

#include "ra/ai/scenario.h"

#include "gtest/gtest.h"
#include "ra/map/world.h"
#include "ra/startup/ui_test_util.h"

namespace ra {
namespace {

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

}  // namespace
}  // namespace ra
