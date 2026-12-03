// Tests the music player's play list against a real Game.

#include "ra/assets/theme.h"

#include <initializer_list>
#include <string_view>

#include "gtest/gtest.h"
#include "ra/core/defines.h"
#include "ra/screens/goptions.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

class ThemeTest : public GameFixture {
 protected:
  // Makes `file_names` the score files the game has and has the player look
  // for them. What a file holds does not matter to the play list.
  void SetScoreFiles(const std::initializer_list<std::string_view> file_names) {
    for (const std::string_view file_name : file_names) {
      WriteGameFile(file_name, "score");
    }
    TheThemePlayer().ScanThemeFiles();
  }
};

TEST_F(ThemeTest, NextThemeIsNoneWhenNoScoreIsAllowed) {
  SetScoreFiles({});

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kBigf), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeIsNoneWhenNoScoreIsAllowed) {
  SetScoreFiles({});
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeRepeatsTheOnlyAllowedScore) {
  SetScoreFiles({"BIGF226M.AUD"});
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kBigf), Theme::kBigf);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kBigf);
}

TEST_F(ThemeTest, NextThemeStartsThePlayListAtItsFirstTheme) {
  SetScoreFiles({"BIGF226M.AUD", "FAC1226M.AUD"});

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kBigf);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kPickAnother), Theme::kBigf);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kBigf), Theme::kFac1);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kFac1), Theme::kBigf);
}

TEST_F(ThemeTest, ARequestIsNotOnThePlayList) {
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kNone));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kQuiet));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kPickAnother));
}

TEST_F(ThemeTest, BaseNameOfARequestIsNoTheme) {
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kNone), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kQuiet), "No theme");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kPickAnother), "No theme");
}

TEST_F(ThemeTest, SetThemeControlIgnoresARequest) {
  TheThemePlayer().SetThemeControl(Theme::kQuiet, 3, kHouseFlagSoviet);
  TheThemePlayer().SetThemeControl(Theme::kPickAnother, 3, kHouseFlagSoviet);
  TheThemePlayer().SetThemeControl(Theme::kNone, 3, kHouseFlagSoviet);

  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kQuiet));
}

TEST_F(ThemeTest, EveryPlayerStartsWithItsOwnPlayList) {
  // The map score is not battle music until a rules file says so.
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kMap));
  TheThemePlayer().SetThemeControl(Theme::kMap, 0, kHouseFlagAllies);
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kMap));

  const ThemePlayer fresh;
  EXPECT_FALSE(fresh.IsOnPlayList(Theme::kMap));
  EXPECT_TRUE(fresh.IsOnPlayList(Theme::kBigf));
}

}  // namespace
}  // namespace ra
