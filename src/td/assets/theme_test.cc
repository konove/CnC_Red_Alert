// Tests the music player's play list and playback against a real Game.

#include "td/assets/theme.h"

#include <SDL_audio.h>

#include <filesystem>
#include <span>
#include <string>

#include "absl/base/attributes.h"
#include "engine/audio/audio_mixer.h"
#include "engine/audio/silent_score_test_util.h"
#include "gtest/gtest.h"
#include "td/core/defines.h"
#include "td/core/randomstate.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

// A Game whose score files are the ones a test writes. The table of scores is
// static, so every test starts by scanning for them again.
class ThemeTest : public GameFixture {
 protected:
  // Writes a file that ScanThemeFiles() finds but the mixer rejects.
  void WriteScore(const char* file_name) { WriteGameFile(file_name, "score"); }
};

TEST_F(ThemeTest, BaseNameOfANonScoreIsNoTheme) {
  EXPECT_STREQ(ThemePlayer::BaseName(Theme::kNone), "No theme");
  EXPECT_STREQ(ThemePlayer::BaseName(Theme::kPickAnother), "No theme");
}

TEST_F(ThemeTest, FullNameOfANonScoreIsNull) {
  EXPECT_EQ(ThemePlayer::Title(Theme::kNone), nullptr);
  EXPECT_EQ(ThemePlayer::Title(Theme::kPickAnother), nullptr);
}

TEST_F(ThemeTest, NamesIncludeTheFirstAndLastScores) {
  SetText(TXT_THEME_AIRSTRIKE, "Air Strike");
  SetText(TXT_THEME_VALK, "Ride of the Valkyries");

  EXPECT_STREQ(ThemePlayer::BaseName(Theme::kAirstrike), "AIRSTRIK");
  EXPECT_STREQ(ThemePlayer::Title(Theme::kAirstrike), "Air Strike");
  EXPECT_STREQ(ThemePlayer::BaseName(Theme::kValkyrie), "VALKYRIE");
  EXPECT_STREQ(ThemePlayer::Title(Theme::kValkyrie), "Ride of the Valkyries");
}

TEST_F(ThemeTest, ScanFindsEachScoreByItsOwnFile) {
  WriteScore("CHRG226M.AUD");
  ThemePlayer::ScanThemeFiles();

  EXPECT_TRUE(ThemePlayer::IsOnPlayList(Theme::kChrg));
  EXPECT_FALSE(ThemePlayer::IsOnPlayList(Theme::kCrep));
}

TEST_F(ThemeTest, NextSongIsNoneWhenNoScoreIsAllowed) {
  ThemePlayer::ScanThemeFiles();

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextSongIsNoneWhenNoScoreIsAllowed) {
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextSongRepeatsTheOnlyAllowedScore) {
  WriteScore("CHRG226M.AUD");
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kChrg);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kChrg);
}

TEST_F(ThemeTest, ShuffleLeavesGameplayRandomStreamsUnchanged) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  const auto original = CaptureRandomState();
  SeedGameRandom(12345);
  const auto before = CaptureRandomState();
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kCrep);
  const auto after = CaptureRandomState();
  RestoreRandomState(original);

  // Despite its name, simulation_index tracks the local effects table.
  EXPECT_NE(after.simulation_index, before.simulation_index);
  EXPECT_EQ(after.gameplay, before.gameplay);
  EXPECT_EQ(after.byte_stream, before.byte_stream);
}

TEST_F(ThemeTest, NextSongStartsThePlayListAtItsFirstScore) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  ThemePlayer::ScanThemeFiles();

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kChrg);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kPickAnother), Theme::kChrg);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kCrep);
}

// Plays into SDL's dummy device so AI() runs through the real mixer.
class ThemePlaybackTest : public ThemeTest {
 protected:
  void SetUp() override {
    ASSERT_EQ(SDL_AudioInit("dummy"), 0);
    ASSERT_TRUE(engine::audio::TheAudio().Open(kRate, /*stereo=*/false));
    TheGameState().scores_present() = true;
  }

  void TearDown() override {
    engine::audio::TheAudio().Close();
    SDL_AudioQuit();
    ThemeTest::TearDown();
  }

  // Returns a playable score long enough to outlast the test.
  [[nodiscard]] const std::string& score() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return score_;
  }

 private:
  static constexpr int kRate = 22050;
  // The mixer borrows the effect bytes until the device closes.
  const std::string score_ = engine::audio::SilentScore(kRate, 2000);
};

TEST_F(ThemePlaybackTest, RepeatMovesOnAfterARejectedScore) {
  WriteScore("CHRG226M.AUD");
  WriteGameFile("CREP226M.AUD", score());
  ThemePlayer::ScanThemeFiles();
  TheOptions().IsScoreRepeat = true;
  ASSERT_TRUE(ThemePlayer::IsOnPlayList(Theme::kChrg));

  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);
  EXPECT_FALSE(ThemePlayer::IsOnPlayList(Theme::kChrg));

  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kCrep);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, ScreenScoreRepeatsOnlyWhileAvailable) {
  WriteGameFile("MAP1.AUD", score());
  ThemePlayer::ScanThemeFiles();
  ASSERT_EQ(TheThemePlayer().NextTheme(Theme::kMap1), Theme::kMap1);

  ASSERT_TRUE(std::filesystem::remove(GameFilePath("MAP1.AUD")));
  ASSERT_EQ(TheThemePlayer().PlayNow(Theme::kMap1), -1);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kMap1), Theme::kNone);
}

TEST_F(ThemePlaybackTest, RejectingTheOnlyScoreLeavesThePlayListEmpty) {
  WriteScore("CHRG226M.AUD");
  ThemePlayer::ScanThemeFiles();
  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);

  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemePlaybackTest, ScoreStartsWhenAChannelBecomesFree) {
  WriteGameFile("CHRG226M.AUD", score());
  ThemePlayer::ScanThemeFiles();
  int effect = -1;
  for (int i = 0; i < 4; ++i) {
    effect = engine::audio::TheAudio().Play(std::as_bytes(std::span(score())),
                                            /*priority=*/255);
    ASSERT_NE(effect, -1);
  }

  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_TRUE(ThemePlayer::IsOnPlayList(Theme::kChrg));

  engine::audio::TheAudio().Stop(effect);
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

}  // namespace
}  // namespace td
