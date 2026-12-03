// Tests the music player's play list against a real Game.

#include "ra/assets/theme.h"

#include "gtest/gtest.h"
#include "ra/core/defines.h"
#include "ra/screens/goptions.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

// A Game whose score files are the ones a test writes. The table of scores is
// static, so every test starts by scanning for them again.
class ThemeTest : public GameFixture {
 protected:
  // Puts a score file where the game looks for it. Its contents do not
  // matter to the play list.
  void WriteScore(const char* file_name) { WriteGameFile(file_name, "score"); }
};

TEST_F(ThemeTest, NextSongIsNoneWhenNoScoreIsAllowed) {
  ThemeClass::Scan();

  EXPECT_EQ(ThemeClass::Next_Song(THEME_NONE), THEME_NONE);
  EXPECT_EQ(ThemeClass::Next_Song(THEME_BIGF), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextSongIsNoneWhenNoScoreIsAllowed) {
  ThemeClass::Scan();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemeClass::Next_Song(THEME_NONE), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextSongRepeatsTheOnlyAllowedScore) {
  WriteScore("BIGF226M.AUD");
  ThemeClass::Scan();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemeClass::Next_Song(THEME_BIGF), THEME_BIGF);
  EXPECT_EQ(ThemeClass::Next_Song(THEME_NONE), THEME_BIGF);
}

}  // namespace
}  // namespace ra
