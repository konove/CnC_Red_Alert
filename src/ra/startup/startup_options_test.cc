// Tests of the questions StartupOptions answers.

#include "ra/startup/startup_options.h"

#include "gtest/gtest.h"

namespace ra {
namespace {

TEST(StartsGameDirectlyTest, IsFalseWithoutAGameToStart) {
  EXPECT_FALSE(StartsGameDirectly({}));
}

TEST(StartsGameDirectlyTest, IsTrueForANewGame) {
  StartupOptions options;
  options.new_game = "SCG01EA";
  EXPECT_TRUE(StartsGameDirectly(options));
}

TEST(StartsGameDirectlyTest, IsTrueForEverySaveSlot) {
  StartupOptions options;
  options.load_game = 0;
  EXPECT_TRUE(StartsGameDirectly(options));
  options.load_game = 99;
  EXPECT_TRUE(StartsGameDirectly(options));
}

// -NETGAME only says which player this is; the map comes from -NEWGAME.
TEST(StartsGameDirectlyTest, IsFalseForANetGameWithoutAMap) {
  StartupOptions options;
  options.net_game = 1;
  EXPECT_FALSE(StartsGameDirectly(options));
}

}  // namespace
}  // namespace ra
