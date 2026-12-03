// Tests the music player's play list against a real Game.

#include "td/assets/theme.h"

#include "gtest/gtest.h"
#include "td/core/defines.h"
#include "td/screens/goptions.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

// A Game whose score files are the ones a test writes. The table of scores is
// static, so every test starts by scanning for them again.
class ThemeTest : public GameFixture {
 protected:
  // Puts a score file where the game looks for it. Its contents do not
  // matter to the play list.
  void WriteScore(const char* file_name) { WriteGameFile(file_name, "score"); }
};

TEST_F(ThemeTest, ScanFindsEachScoreByItsOwnFile) {
  WriteScore("CHRG226M.AUD");
  ThemeClass::Scan();

  EXPECT_TRUE(ThemeClass::Is_Allowed(THEME_CHRG));
  EXPECT_FALSE(ThemeClass::Is_Allowed(THEME_CREP));
}

TEST_F(ThemeTest, NextSongIsNoneWhenNoScoreIsAllowed) {
  ThemeClass::Scan();

  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_NONE);
  EXPECT_EQ(TheTheme().Next_Song(THEME_CHRG), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextSongIsNoneWhenNoScoreIsAllowed) {
  ThemeClass::Scan();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_NONE);
}

TEST_F(ThemeTest, ShuffledNextSongRepeatsTheOnlyAllowedScore) {
  WriteScore("CHRG226M.AUD");
  ThemeClass::Scan();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheTheme().Next_Song(THEME_CHRG), THEME_CHRG);
  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_CHRG);
}

TEST_F(ThemeTest, NextSongStartsThePlayListAtItsFirstScore) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  ThemeClass::Scan();

  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_CHRG);
  EXPECT_EQ(TheTheme().Next_Song(THEME_PICK_ANOTHER), THEME_CHRG);
  EXPECT_EQ(TheTheme().Next_Song(THEME_CHRG), THEME_CREP);
}

}  // namespace
}  // namespace td
