// Tests the random picks against a real Game: the synchronized generator
// belongs to its scenario.

#include "ra/core/random_pick.h"

#include <cstdint>

#include "game/sim/direction.h"
#include "gtest/gtest.h"
#include "ra/map/world.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

using RandomPickTest = GameFixture;

constexpr uint32_t kSeed = 0x1234;
constexpr int kDraws = 200;

TEST_F(RandomPickTest, RandomPickStaysInRange) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  for (int draw = 0; draw < kDraws; draw++) {
    const int value = RandomPick(3, 9);
    EXPECT_GE(value, 3);
    EXPECT_LE(value, 9);
  }
}

TEST_F(RandomPickTest, RandomPickKeepsTheEnumType) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  const game::Facing facing =
      RandomPick(game::Facing::kEast, game::Facing::kSouth);

  EXPECT_GE(facing, game::Facing::kEast);
  EXPECT_LE(facing, game::Facing::kSouth);
}

TEST_F(RandomPickTest, RandomPickStaysOnTheArcOfDirections) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  for (int draw = 0; draw < kDraws; draw++) {
    const game::Direction dir =
        RandomPick(game::Direction::kNorthEast, game::Direction::kSouthEast);
    EXPECT_GE(dir, game::Direction::kNorthEast);
    EXPECT_LE(dir, game::Direction::kSouthEast);
  }
}

TEST_F(RandomPickTest, RandomPickRepeatsFromTheSameSeed) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);
  const int first = RandomPick(0, 1000);
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  EXPECT_EQ(RandomPick(0, 1000), first);
}

TEST_F(RandomPickTest, PercentChanceIsNeverAtZeroAndAlwaysAtHundred) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  for (int draw = 0; draw < kDraws; draw++) {
    EXPECT_FALSE(PercentChance(0));
    EXPECT_TRUE(PercentChance(100));
  }
}

TEST_F(RandomPickTest, PercentChanceDrawsFromTheSynchronizedGenerator) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  (void)PercentChance(50);

  EXPECT_NE(TheScenario().sync_rng().seed(), kSeed);
}

TEST_F(RandomPickTest, LocalPicksLeaveTheSynchronizedGeneratorAlone) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);

  for (int draw = 0; draw < kDraws; draw++) {
    const int value = LocalRandomPick(-2, 2);
    EXPECT_GE(value, -2);
    EXPECT_LE(value, 2);
    EXPECT_FALSE(LocalPercentChance(0));
    EXPECT_TRUE(LocalPercentChance(100));
  }

  EXPECT_EQ(TheScenario().sync_rng().seed(), kSeed);
}

}  // namespace
}  // namespace ra
