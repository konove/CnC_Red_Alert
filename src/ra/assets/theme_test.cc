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

  EXPECT_EQ(ThemePlayer::NextTheme(Theme::kNone), Theme::kNone);
  EXPECT_EQ(ThemePlayer::NextTheme(Theme::kBigf), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeIsNoneWhenNoScoreIsAllowed) {
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemePlayer::NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeRepeatsTheOnlyAllowedScore) {
  WriteScore("BIGF226M.AUD");
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(ThemePlayer::NextTheme(Theme::kBigf), Theme::kBigf);
  EXPECT_EQ(ThemePlayer::NextTheme(Theme::kNone), Theme::kBigf);
}

TEST_F(ThemeTest, BaseNameOfARequestIsNoTheme) {
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kNone), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kQuiet), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kPickAnother), "No theme");
}

TEST_F(ThemeTest, SetThemeDataIgnoresARequest) {
  ThemePlayer::SetThemeControl(Theme::kQuiet, 3, kHouseFlagSoviet);
  ThemePlayer::SetThemeControl(Theme::kPickAnother, 3, kHouseFlagSoviet);
  ThemePlayer::SetThemeControl(Theme::kNone, 3, kHouseFlagSoviet);
}

}  // namespace
}  // namespace ra
