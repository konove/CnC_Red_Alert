// Tests the music player's play list and playback against a real Game.

#include "td/assets/theme.h"

#include <SDL_audio.h>

#include <chrono>
#include <filesystem>
#include <span>
#include <string>
#include <thread>

#include "absl/base/attributes.h"
#include "engine/audio/audio_mixer.h"
#include "engine/audio/silent_score_test_util.h"
#include "gtest/gtest.h"
#include "td/core/defines.h"
#include "td/core/randomstate.h"
#include "td/core/special_flags.h"
#include "td/debug/debug_state.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

// A Game whose score files are the ones a test writes.
class ThemeTest : public GameFixture {
 protected:
  // Writes a file that ScanThemeFiles() finds but the mixer rejects.
  void WriteScore(const char* file_name) { WriteGameFile(file_name, "score"); }
};

TEST_F(ThemeTest, BaseNameIsTheFileNameWithoutItsExtension) {
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kAirstrike), "AIRSTRIK");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kValkyrie), "VALKYRIE");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kNone), "No theme");
}

TEST_F(ThemeTest, TitleIsTheScoresText) {
  SetText(TXT_THEME_AIRSTRIKE, "Air Strike");
  SetText(TXT_THEME_VALK, "Ride of the Valkyries");

  EXPECT_STREQ(ThemePlayer::Title(Theme::kAirstrike), "Air Strike");
  EXPECT_STREQ(ThemePlayer::Title(Theme::kValkyrie), "Ride of the Valkyries");
}

TEST_F(ThemeTest, DurationIsTheTables) {
  EXPECT_EQ(ThemePlayer::DurationSeconds(Theme::kAirstrike), 200);
  EXPECT_EQ(ThemePlayer::DurationSeconds(Theme::kValkyrie), 306);
}

TEST_F(ThemeTest, FromNameFindsAFileNameInAnyCase) {
  EXPECT_EQ(ThemePlayer::FromName("AOI"), Theme::kAoi);
  EXPECT_EQ(ThemePlayer::FromName("befeared"), Theme::kBFeared);
}

TEST_F(ThemeTest, FromNameFindsAPieceOfATitleAsWritten) {
  SetText(TXT_THEME_AOI, "Act On Instinct");

  EXPECT_EQ(ThemePlayer::FromName("Instinct"), Theme::kAoi);
  EXPECT_EQ(ThemePlayer::FromName("instinct"), Theme::kNone);
}

TEST_F(ThemeTest, FromNamePrefersAFileNameToATitle) {
  SetText(TXT_THEME_AIRSTRIKE, "MARCH of the Airstrike");

  EXPECT_EQ(ThemePlayer::FromName("MARCH"), Theme::kMarch);
}

TEST_F(ThemeTest, FromNameOfNoScoreIsNone) {
  SetText(TXT_THEME_AOI, "Act On Instinct");

  EXPECT_EQ(ThemePlayer::FromName(""), Theme::kNone);
  EXPECT_EQ(ThemePlayer::FromName("No Theme"), Theme::kNone);
}

TEST_F(ThemeTest, ScanThemeFilesFindsEachScoreByItsOwnFile) {
  WriteScore("CHRG226M.AUD");
  TheThemePlayer().ScanThemeFiles();

  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kChrg));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kCrep));
}

TEST_F(ThemeTest, NoneIsNotOnThePlayList) {
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kNone));
}

TEST_F(ThemeTest, EveryPlayerStartsWithEveryScoreAvailable) {
  TheThemePlayer().ScanThemeFiles();
  ASSERT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kChrg));

  const ThemePlayer fresh;
  EXPECT_TRUE(fresh.IsOnPlayList(Theme::kChrg));
}

TEST_F(ThemeTest, AVariationJoinsThePlayListWhenTheCampaignReachesIt) {
  // kHeart is a variation that the campaign unlocks in scenario 5.
  TheSession().type() = GAME_NORMAL;
  TheWorld().scenario() = 5;
  TheSpecialFlags().score_variations = false;
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kHeart));

  TheSpecialFlags().score_variations = true;
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kHeart));
  TheWorld().scenario() = 4;
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kHeart));

  // A skirmish is not a place in the campaign.
  TheSession().type() = GAME_IPX;
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kHeart));
}

TEST_F(ThemeTest, TheVariationsOptionAddsOnlyVariationsToThePlayList) {
  TheSpecialFlags().score_variations = true;

  // The score screen's music has a variation, the others here have none.
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kWin1));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kMap1));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kDie));
}

TEST_F(ThemeTest, AVariationsFileCountsOnlyWithTheVariationsOn) {
  WriteScore("AOI.VAR");
  TheSpecialFlags().score_variations = false;
  TheThemePlayer().ScanThemeFiles();
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kAoi));

  TheSpecialFlags().score_variations = true;
  TheThemePlayer().ScanThemeFiles();
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kAoi));
}

TEST_F(ThemeTest, NextThemeIsNoneWhenNoScoreIsAllowed) {
  TheThemePlayer().ScanThemeFiles();

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeIsNoneWhenNoScoreIsAllowed) {
  TheThemePlayer().ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemeTest, ShuffledNextThemeRepeatsTheOnlyAllowedScore) {
  WriteScore("CHRG226M.AUD");
  TheThemePlayer().ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kChrg);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kChrg);
}

TEST_F(ThemeTest, ShuffleLeavesGameplayRandomStreamsUnchanged) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  TheThemePlayer().ScanThemeFiles();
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

TEST_F(ThemeTest, NextThemeStartsThePlayListAtItsFirstScore) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  TheThemePlayer().ScanThemeFiles();

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kChrg);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kChrg), Theme::kCrep);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kCrep), Theme::kChrg);
}

TEST_F(ThemeTest, ShuffledNextThemeIsAnotherScoreOnThePlayList) {
  WriteScore("CHRG226M.AUD");
  WriteScore("CREP226M.AUD");
  WriteScore("DRIL226M.AUD");
  TheThemePlayer().ScanThemeFiles();
  TheOptions().IsScoreShuffle = true;

  bool picked_crep = false;
  bool picked_dril = false;
  for (int pick = 0; pick < 256; pick++) {
    const Theme next = TheThemePlayer().NextTheme(Theme::kChrg);
    ASSERT_TRUE(next == Theme::kCrep || next == Theme::kDril);
    picked_crep = picked_crep || next == Theme::kCrep;
    picked_dril = picked_dril || next == Theme::kDril;
  }
  EXPECT_TRUE(picked_crep);
  EXPECT_TRUE(picked_dril);
}

TEST_F(ThemeTest, NothingPlaysWithoutASoundDevice) {
  TheGameState().scores_present() = true;

  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().QueueNext();
  TheThemePlayer().FadeOut();
  TheThemePlayer().AI();
  TheThemePlayer().PlayNow(Theme::kChrg);

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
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

  // Feeds the mixer until the current score has faded out, without letting the
  // player start another. Returns false if it still sounds after five seconds.
  static bool WaitForSilence() {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (TheThemePlayer().IsPlaying()) {
      if (std::chrono::steady_clock::now() > deadline) {
        return false;
      }
      engine::audio::TheAudio().PumpStreams();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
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
  TheThemePlayer().ScanThemeFiles();
  TheOptions().IsScoreRepeat = true;
  ASSERT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kChrg));

  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kChrg));

  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kCrep);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, ScreenScoreRepeatsOnlyWhileAvailable) {
  WriteGameFile("MAP1.AUD", score());
  TheThemePlayer().ScanThemeFiles();
  ASSERT_EQ(TheThemePlayer().NextTheme(Theme::kMap1), Theme::kMap1);

  ASSERT_TRUE(std::filesystem::remove(GameFilePath("MAP1.AUD")));
  TheThemePlayer().PlayNow(Theme::kMap1);
  ASSERT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kMap1), Theme::kNone);
}

TEST_F(ThemePlaybackTest, RejectingTheOnlyScoreLeavesThePlayListEmpty) {
  WriteScore("CHRG226M.AUD");
  TheThemePlayer().ScanThemeFiles();
  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);

  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kNone);
}

TEST_F(ThemePlaybackTest, ScoreStartsWhenAChannelBecomesFree) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().ScanThemeFiles();
  int effect = -1;
  for (int i = 0; i < 4; ++i) {
    effect = engine::audio::TheAudio().Play(std::as_bytes(std::span(score())),
                                            /*priority=*/255);
    ASSERT_NE(effect, -1);
  }

  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kChrg));

  engine::audio::TheAudio().Stop(effect);
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, QueueFadesTheCurrentScoreOutBeforeTheNextStarts) {
  WriteGameFile("CHRG226M.AUD", score());
  WriteGameFile("DRIL226M.AUD", score());
  TheThemePlayer().PlayNow(Theme::kChrg);
  ASSERT_TRUE(TheThemePlayer().IsPlaying());

  TheThemePlayer().Queue(Theme::kDril);
  TheThemePlayer().AI();
  // The fade takes a second; until then the old score is the current one.
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);

  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kDril);
}

TEST_F(ThemePlaybackTest, TheFirstScoreQueuedWins) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().Queue(Theme::kDril);
  TheThemePlayer().QueueNext();
  TheThemePlayer().FadeOut();
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);
}

TEST_F(ThemePlaybackTest, FadeOutKeepsTheMusicOffUntilTheNextRequest) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().ScanThemeFiles();
  TheThemePlayer().PlayNow(Theme::kChrg);
  TheThemePlayer().FadeOut();
  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  // Not kNone, which would have the main loop start the play list again.
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kChrg);

  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, StopForgetsThePlayingAndThePendingScore) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().AI();
  ASSERT_TRUE(TheThemePlayer().IsPlaying());

  TheThemePlayer().Stop();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  // Nothing is pending either: the play list does not carry on.
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, StopBeforeAnyScoreStartedKeepsTheQueuedScore) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().Queue(Theme::kChrg);
  TheThemePlayer().Stop();
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, NothingStartsAtZeroVolume) {
  WriteGameFile("CHRG226M.AUD", score());
  TheOptions().ScoreVolume = 0;

  TheThemePlayer().PlayNow(Theme::kChrg);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());

  // A score queued at zero volume is dropped, not kept for later.
  TheThemePlayer().Queue(Theme::kChrg);
  TheOptions().ScoreVolume = 128;
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, AVariationIsPlayedInPlaceOfTheScore) {
  WriteScore("AOI.AUD");
  WriteGameFile("AOI.VAR", score());

  TheSpecialFlags().score_variations = false;
  TheThemePlayer().PlayNow(Theme::kAoi);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());

  TheSpecialFlags().score_variations = true;
  TheThemePlayer().PlayNow(Theme::kAoi);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

// The quiet flag keeps scores from starting. One that already plays can still
// be stopped.
TEST_F(ThemePlaybackTest, StopEndsAScoreAfterSoundIsTurnedOff) {
  WriteGameFile("CHRG226M.AUD", score());
  TheThemePlayer().PlayNow(Theme::kChrg);
  TheDebugState().set_quiet(true);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());

  TheThemePlayer().Stop();
  TheDebugState().set_quiet(false);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

}  // namespace
}  // namespace td
