#include "engine/window/error_exit.h"

#include "gtest/gtest.h"

namespace engine::window {
namespace {

// No video driver runs here, so no message box waits for a click.
TEST(ErrorExitDeathTest, LogsTheMessageAndExitsWithStatusOne) {
  EXPECT_EXIT(ExitWithError("A Game", "Cannot find the game data."),
              testing::ExitedWithCode(1), "Cannot find the game data\\.");
}

}  // namespace
}  // namespace engine::window
