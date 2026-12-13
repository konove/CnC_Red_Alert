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
  // Writes a file that Scan() finds but the mixer rejects.
  void WriteScore(const char* file_name) { WriteGameFile(file_name, "score"); }
};

TEST_F(ThemeTest, BaseNameOfANonScoreIsNoTheme) {
  EXPECT_STREQ(ThemeClass::Base_Name(THEME_NONE), "No theme");
  EXPECT_STREQ(ThemeClass::Base_Name(THEME_PICK_ANOTHER), "No theme");
  EXPECT_STREQ(ThemeClass::Base_Name(THEME_COUNT), "No theme");
}

TEST_F(ThemeTest, FullNameOfANonScoreIsNull) {
  EXPECT_EQ(ThemeClass::Full_Name(THEME_NONE), nullptr);
  EXPECT_EQ(ThemeClass::Full_Name(THEME_PICK_ANOTHER), nullptr);
  EXPECT_EQ(ThemeClass::Full_Name(THEME_COUNT), nullptr);
}

TEST_F(ThemeTest, NamesIncludeTheFirstAndLastScores) {
  SetText(TXT_THEME_AIRSTRIKE, "Air Strike");
  SetText(TXT_THEME_VALK, "Ride of the Valkyries");

  EXPECT_STREQ(ThemeClass::Base_Name(THEME_AIRSTRIKE), "AIRSTRIK");
  EXPECT_STREQ(ThemeClass::Full_Name(THEME_AIRSTRIKE), "Air Strike");
  EXPECT_STREQ(ThemeClass::Base_Name(THEME_VALKYRIE), "VALKYRIE");
  EXPECT_STREQ(ThemeClass::Full_Name(THEME_VALKYRIE), "Ride of the Valkyries");
}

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

TEST_F(ThemeTest, ShuffleLeavesGameplayRandomStreamsUnchanged) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  ThemeClass::Scan();
  TheOptions().IsScoreShuffle = true;

  const auto original = CaptureRandomState();
  SeedGameRandom(12345);
  const auto before = CaptureRandomState();
  EXPECT_EQ(TheTheme().Next_Song(THEME_CHRG), THEME_CREP);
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
  ThemeClass::Scan();

  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_CHRG);
  EXPECT_EQ(TheTheme().Next_Song(THEME_PICK_ANOTHER), THEME_CHRG);
  EXPECT_EQ(TheTheme().Next_Song(THEME_CHRG), THEME_CREP);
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
  ThemeClass::Scan();
  TheOptions().IsScoreRepeat = true;
  ASSERT_TRUE(ThemeClass::Is_Allowed(THEME_CHRG));

  TheTheme().Queue_Song(THEME_CHRG);
  TheTheme().AI();
  ASSERT_EQ(TheTheme().What_Is_Playing(), THEME_CHRG);
  EXPECT_FALSE(ThemeClass::Is_Allowed(THEME_CHRG));

  TheTheme().AI();
  EXPECT_EQ(TheTheme().What_Is_Playing(), THEME_CREP);
  EXPECT_TRUE(TheTheme().Still_Playing());
}

TEST_F(ThemePlaybackTest, ScreenScoreRepeatsOnlyWhileAvailable) {
  WriteGameFile("MAP1.AUD", score());
  ThemeClass::Scan();
  ASSERT_EQ(TheTheme().Next_Song(THEME_MAP1), THEME_MAP1);

  ASSERT_TRUE(std::filesystem::remove(GameFilePath("MAP1.AUD")));
  ASSERT_EQ(TheTheme().Play_Song(THEME_MAP1), -1);
  EXPECT_EQ(TheTheme().Next_Song(THEME_MAP1), THEME_NONE);
}

TEST_F(ThemePlaybackTest, RejectingTheOnlyScoreLeavesThePlayListEmpty) {
  WriteScore("CHRG226M.AUD");
  ThemeClass::Scan();
  TheTheme().Queue_Song(THEME_CHRG);
  TheTheme().AI();
  ASSERT_EQ(TheTheme().What_Is_Playing(), THEME_CHRG);

  TheTheme().AI();
  EXPECT_EQ(TheTheme().What_Is_Playing(), THEME_NONE);
  EXPECT_EQ(TheTheme().Next_Song(THEME_NONE), THEME_NONE);
}

TEST_F(ThemePlaybackTest, ScoreStartsWhenAChannelBecomesFree) {
  WriteGameFile("CHRG226M.AUD", score());
  ThemeClass::Scan();
  int effect = -1;
  for (int i = 0; i < 4; ++i) {
    effect = engine::audio::TheAudio().Play(std::as_bytes(std::span(score())),
                                            /*priority=*/255);
    ASSERT_NE(effect, -1);
  }

  TheTheme().Queue_Song(THEME_CHRG);
  TheTheme().AI();
  ASSERT_FALSE(TheTheme().Still_Playing());
  EXPECT_TRUE(ThemeClass::Is_Allowed(THEME_CHRG));

  engine::audio::TheAudio().Stop(effect);
  TheTheme().AI();
  EXPECT_TRUE(TheTheme().Still_Playing());
}

}  // namespace
}  // namespace td
