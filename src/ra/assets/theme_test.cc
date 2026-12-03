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

TEST_F(ThemeTest, NextThemeIsNoneWhenNoScoreIsAllowed) {
  ThemePlayer::ScanThemeFiles();

  EXPECT_EQ(ThemePlayer::NextTheme(THEME_NONE), THEME_NONE);
  EXPECT_EQ(ThemePlayer::NextTheme(THEME_BIGF), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextThemeIsNoneWhenNoScoreIsAllowed) {
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemePlayer::NextTheme(THEME_NONE), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextThemeRepeatsTheOnlyAllowedScore) {
  WriteScore("BIGF226M.AUD");
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemePlayer::NextTheme(THEME_BIGF), THEME_BIGF);
  EXPECT_EQ(ThemePlayer::NextTheme(THEME_NONE), THEME_BIGF);
}

TEST_F(ThemeTest, BaseNameOfARequestIsNoTheme) {
  EXPECT_EQ(ThemePlayer::BaseName(THEME_NONE), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(THEME_QUIET), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(THEME_PICK_ANOTHER), "No theme");
}

TEST_F(ThemeTest, SetThemeDataIgnoresARequest) {
  ThemePlayer::SetThemeControl(THEME_QUIET, 3, kHouseFlagSoviet);
  ThemePlayer::SetThemeControl(THEME_PICK_ANOTHER, 3, kHouseFlagSoviet);
  ThemePlayer::SetThemeControl(THEME_NONE, 3, kHouseFlagSoviet);
}

}  // namespace
}  // namespace ra
