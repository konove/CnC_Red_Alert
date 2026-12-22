// Tests the music player against a real Game: its table of scores, its play
// list, and what it plays through SDL's dummy audio device.

#include "ra/assets/theme.h"

#include <SDL_audio.h>

#include <array>
#include <chrono>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <thread>

#include "base/fixed.h"
#include "base/pooled.h"
#include "engine/audio/audio_mixer.h"
#include "engine/audio/silent_score_test_util.h"
#include "engine/file/ini_file.h"
#include "gtest/gtest.h"
#include "ra/ai/scenario.h"
#include "ra/core/defines.h"
#include "ra/data/rules.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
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

TEST_F(ThemeTest, FromNameFindsAFileNameInAnyCase) {
  EXPECT_EQ(ThemePlayer::FromName("BIGF226M"), Theme::kBigf);
  EXPECT_EQ(ThemePlayer::FromName("wastelnd"), Theme::kWastelnd);
}

TEST_F(ThemeTest, FromNameFindsAPieceOfATitleAsWritten) {
  SetText(TXT_THEME_HELL, "Hell March");

  EXPECT_EQ(ThemePlayer::FromName("March"), Theme::kHell);
  EXPECT_EQ(ThemePlayer::FromName("march"), Theme::kNone);
}

TEST_F(ThemeTest, FromNamePrefersAFileNameToATitle) {
  SetText(TXT_THEME_BIGF, "The MAP room");

  EXPECT_EQ(ThemePlayer::FromName("MAP"), Theme::kMap);
}

TEST_F(ThemeTest, FromNameOfNoScoreIsNone) {
  SetText(TXT_THEME_HELL, "Hell March");

  EXPECT_EQ(ThemePlayer::FromName(""), Theme::kNone);
  EXPECT_EQ(ThemePlayer::FromName("POLKA"), Theme::kNone);
}

TEST_F(ThemeTest, BaseNameIsTheFileNameWithoutItsExtension) {
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kBigf), "BIGF226M");
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kSecondHand), "2ND_HAND");
}

TEST_F(ThemeTest, BaseNameOfNoneIsNoTheme) {
  EXPECT_EQ(ThemePlayer::BaseName(Theme::kNone), "No theme");
}

TEST_F(ThemeTest, TitleIsTheScoresTextAndNullForNone) {
  SetText(TXT_THEME_BIGF, "Bigfoot");

  EXPECT_STREQ(ThemePlayer::Title(Theme::kBigf), "Bigfoot");
  EXPECT_EQ(ThemePlayer::Title(Theme::kNone), nullptr);
}

TEST_F(ThemeTest, DurationIsTheTablesAndZeroForNone) {
  EXPECT_EQ(ThemePlayer::DurationSeconds(Theme::kBigf), 307);
  EXPECT_EQ(ThemePlayer::DurationSeconds(Theme::kMap), 63);
  EXPECT_EQ(ThemePlayer::DurationSeconds(Theme::kNone), 0);
}

TEST_F(ThemeTest, AScoreWithoutItsFileIsNotOnThePlayList) {
  SetScoreFiles({"BIGF226M.AUD"});

  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kFac1));
}

TEST_F(ThemeTest, NoneIsNotOnThePlayList) {
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kNone));
}

TEST_F(ThemeTest, TheOtherSidesScoreIsNotOnThePlayList) {
  // Without a player, as in the menus, every side's music is.
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kCrus));

  ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);

  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kCrus));
}

TEST_F(ThemeTest, AScoreTheCampaignHasNotReachedIsNotOnThePlayList) {
  TheThemePlayer().SetThemeControl(Theme::kBigf, 5, kHouseFlagAllies);

  TheScenario().set_number(4);
  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
  TheScenario().set_number(5);
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));

  // A skirmish is not a place in the campaign.
  TheScenario().set_number(4);
  TheSession().Type = GAME_SKIRMISH;
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
}

TEST_F(ThemeTest, SetThemeControlChangesWhoHearsAScore) {
  ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);
  ASSERT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kCrus));

  TheThemePlayer().SetThemeControl(Theme::kCrus, 0, kHouseFlagAllies);

  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kCrus));
}

TEST_F(ThemeTest, ThemeControlAddsScreenScoresWithoutChangingHowTheyRepeat) {
  constexpr std::array kScreenScores = {Theme::kMap, Theme::kScore,
                                        Theme::kIntro, Theme::kCredits};
  engine::file::IniFile ini;
  for (const Theme theme : kScreenScores) {
    EXPECT_FALSE(TheThemePlayer().IsOnPlayList(theme));
    ASSERT_TRUE(ini.PutString("ThemeControl", ThemePlayer::BaseName(theme),
                              "1,Allies"));
  }

  ASSERT_TRUE(RulesClass::Themes(ini));
  ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);
  TheScenario().set_number(1);
  TheOptions().IsScoreRepeat = false;
  // Another score must be available for the player to have a choice.
  ASSERT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));
  for (const Theme theme : kScreenScores) {
    SCOPED_TRACE(ThemePlayer::BaseName(theme));
    EXPECT_TRUE(TheThemePlayer().IsOnPlayList(theme));
    EXPECT_EQ(TheThemePlayer().NextTheme(theme), theme);
  }
}

TEST_F(ThemeTest, SetThemeControlIgnoresNone) {
  TheThemePlayer().SetThemeControl(Theme::kNone, 3, kHouseFlagSoviet);

  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kNone));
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

TEST_F(ThemeTest, ShuffledNextThemeIsAnotherScoreOnThePlayList) {
  SetScoreFiles({"BIGF226M.AUD", "FAC1226M.AUD", "HELL226M.AUD"});
  TheOptions().IsScoreShuffle = true;

  bool picked_fac1 = false;
  bool picked_hell = false;
  for (int pick = 0; pick < 200; pick++) {
    const Theme next = TheThemePlayer().NextTheme(Theme::kBigf);
    ASSERT_TRUE(next == Theme::kFac1 || next == Theme::kHell);
    picked_fac1 = picked_fac1 || next == Theme::kFac1;
    picked_hell = picked_hell || next == Theme::kHell;
  }
  EXPECT_TRUE(picked_fac1);
  EXPECT_TRUE(picked_hell);
}

TEST_F(ThemeTest, NextThemeStartsThePlayListAtItsFirstTheme) {
  SetScoreFiles({"BIGF226M.AUD", "FAC1226M.AUD"});

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kBigf);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kBigf), Theme::kFac1);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kFac1), Theme::kBigf);
}

TEST_F(ThemeTest, NextThemeRepeatsAScreenScore) {
  SetScoreFiles({"BIGF226M.AUD", "FAC1226M.AUD", "MAP.AUD"});

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kMap), Theme::kMap);
}

TEST_F(ThemeTest, NextThemeRepeatsEveryScoreWhenTheOptionIsOn) {
  SetScoreFiles({"BIGF226M.AUD", "FAC1226M.AUD"});
  TheOptions().IsScoreRepeat = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kFac1), Theme::kFac1);
  // There is nothing to repeat yet.
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kNone), Theme::kBigf);
}

TEST_F(ThemeTest, NextThemeDoesNotRepeatAScoreWhoseFileIsMissing) {
  SetScoreFiles({"BIGF226M.AUD"});

  // A screen score, which otherwise repeats whatever the options say.
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kMap), Theme::kBigf);

  TheOptions().IsScoreRepeat = true;
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kFac1), Theme::kBigf);
}

TEST_F(ThemeTest, NextThemeIsNoneWhenTheOnlyScoreToRepeatIsMissing) {
  SetScoreFiles({});
  TheOptions().IsScoreRepeat = true;

  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kBigf), Theme::kNone);
  EXPECT_EQ(TheThemePlayer().NextTheme(Theme::kMap), Theme::kNone);
}

TEST_F(ThemeTest, NothingPlaysWithoutASoundDevice) {
  SetScoreFiles({"BIGF226M.AUD"});
  TheOptions().ScoreVolume = Fixed(1, 2);

  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().AI();
  TheThemePlayer().PlayNow(Theme::kBigf);

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
}

constexpr int kRate = 22050;
// About ten seconds, far more than a test plays, and about ten milliseconds.
constexpr int kLongScoreBlocks = 2000;
constexpr int kShortScoreBlocks = 2;

// A Game whose mixer plays into SDL's dummy device. BIGF226M and FAC1226M
// are long scores, HELL226M and MAP are over almost at once, and SMSH226M is
// not a score file at all. In table order that is kBigf, kFac1, kHell, kSmsh.
class ThemePlaybackTest : public GameFixture {
 public:
  ThemePlaybackTest() {
    using engine::audio::SilentScore;
    WriteGameFile("BIGF226M.AUD", SilentScore(kRate, kLongScoreBlocks));
    WriteGameFile("FAC1226M.AUD", SilentScore(kRate, kLongScoreBlocks));
    WriteGameFile("HELL226M.AUD", SilentScore(kRate, kShortScoreBlocks));
    WriteGameFile("MAP.AUD", SilentScore(kRate, kShortScoreBlocks));
    WriteGameFile("SMSH226M.AUD", "not a score");
    TheThemePlayer().ScanThemeFiles();
    TheOptions().ScoreVolume = Fixed(1, 2);
  }

  ~ThemePlaybackTest() override {
    engine::audio::TheAudio().Close();
    SDL_AudioQuit();
  }

  ThemePlaybackTest(const ThemePlaybackTest&) = delete;
  ThemePlaybackTest& operator=(const ThemePlaybackTest&) = delete;
  ThemePlaybackTest(ThemePlaybackTest&&) = delete;
  ThemePlaybackTest& operator=(ThemePlaybackTest&&) = delete;

 protected:
  void SetUp() override {
    SDL_AudioInit("dummy");
    ASSERT_TRUE(engine::audio::TheAudio().Open(kRate, /*stereo=*/false));
  }

  // Feeds the mixer until the current score has ended or faded out, without
  // letting the player start another. Returns false if it still sounds after
  // five seconds.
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

  // Starts a long sound on every channel of the mixer, at the priority that
  // nothing may cut off, a score included. Returns the handle of one of them.
  int TakeEveryChannel() {
    int handle = -1;
    for (int i = 0; i < 4; i++) {
      handle = engine::audio::TheAudio().Play(std::as_bytes(std::span(effect_)),
                                              /*priority=*/255);
      EXPECT_NE(handle, -1);
    }
    return handle;
  }

 private:
  // The sound TakeEveryChannel() plays. The mixer reads it while it sounds,
  // which the destructor ends before this goes.
  std::string effect_ = engine::audio::SilentScore(kRate, kLongScoreBlocks);
};

TEST_F(ThemePlaybackTest, AQueuedScoreStartsOnTheNextFrame) {
  TheThemePlayer().Queue(Theme::kBigf);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
}

TEST_F(ThemePlaybackTest, TheFirstScoreQueuedWins) {
  TheThemePlayer().Queue(Theme::kFac1);
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().AI();

  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kFac1);
}

TEST_F(ThemePlaybackTest, ARequestForNothingReplacesAQueuedScore) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().Queue(Theme::kNone);
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
}

TEST_F(ThemePlaybackTest, FadeOutKeepsTheMusicOffUntilAScoreIsQueued) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().FadeOut();
  // Neither before the silence has set in nor after it does the play list
  // carry on, not even when it is asked to.
  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();
  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
}

TEST_F(ThemePlaybackTest, StopEndsTheSilenceOfAFadeOut) {
  TheThemePlayer().FadeOut();
  TheThemePlayer().AI();
  TheThemePlayer().Stop();
  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
}

TEST_F(ThemePlaybackTest, QueueNextFadesIntoTheNextScoreOnThePlayList) {
  TheThemePlayer().PlayNow(Theme::kBigf);
  TheThemePlayer().QueueNext();
  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kFac1);
}

TEST_F(ThemePlaybackTest, QueueNextLeavesAQueuedScoreAlone) {
  TheThemePlayer().Queue(Theme::kFac1);
  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();

  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kFac1);
}

TEST_F(ThemePlaybackTest, QueueNextStartsTheMusicAgainAfterARequestForNothing) {
  TheThemePlayer().Queue(Theme::kNone);
  TheThemePlayer().AI();
  ASSERT_FALSE(TheThemePlayer().IsPlaying());

  TheThemePlayer().QueueNext();
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, QueueFadesTheCurrentScoreOutBeforeTheNextStarts) {
  TheThemePlayer().PlayNow(Theme::kBigf);
  ASSERT_TRUE(TheThemePlayer().IsPlaying());

  TheThemePlayer().Queue(Theme::kFac1);
  TheThemePlayer().AI();
  // The fade takes a second; until then the old score is the current one.
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);

  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kFac1);
}

TEST_F(ThemePlaybackTest, ThePlayListCarriesOnWhenAScoreEnds) {
  TheThemePlayer().Queue(Theme::kHell);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kHell);

  // The short score ends by itself, and the next one down the table follows:
  // kSmsh, whose file cannot be streamed, and then kBigf.
  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kSmsh);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());

  TheThemePlayer().AI();
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, AScreenScoreStartsAgainWhenItEnds) {
  TheThemePlayer().Queue(Theme::kMap);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kMap);

  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kMap);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, PlayNowCutsTheCurrentScoreOff) {
  TheThemePlayer().PlayNow(Theme::kBigf);
  TheThemePlayer().PlayNow(Theme::kFac1);

  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kFac1);
}

TEST_F(ThemePlaybackTest, PlayNowWithNoneOnlyStopsTheMusic) {
  TheThemePlayer().PlayNow(Theme::kBigf);
  TheThemePlayer().PlayNow(Theme::kNone);

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
}

TEST_F(ThemePlaybackTest, AScoreStartedOverAnotherIsFollowedBySilence) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().AI();
  // Cutting kBigf off also forgets that the play list was to carry on.
  TheThemePlayer().PlayNow(Theme::kHell);

  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kHell);
}

TEST_F(ThemePlaybackTest, AFileThatIsNotAScoreDoesNotPlay) {
  TheThemePlayer().PlayNow(Theme::kSmsh);

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kSmsh);
}

TEST_F(ThemePlaybackTest, AFileThatIsNotAScoreLeavesThePlayList) {
  ASSERT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kSmsh));

  TheThemePlayer().PlayNow(Theme::kSmsh);

  EXPECT_FALSE(TheThemePlayer().IsOnPlayList(Theme::kSmsh));
}

// With the repeat option on the same score would follow, and its file would be
// opened and turned down again every frame.
TEST_F(ThemePlaybackTest, AFileThatIsNotAScoreIsNotTriedAgain) {
  TheOptions().IsScoreRepeat = true;
  TheThemePlayer().Queue(Theme::kSmsh);
  TheThemePlayer().AI();
  ASSERT_EQ(TheThemePlayer().current_theme(), Theme::kSmsh);
  ASSERT_FALSE(TheThemePlayer().IsPlaying());

  TheThemePlayer().AI();

  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

// The mixer turns a score down for want of a channel too, and that says
// nothing about its file.
TEST_F(ThemePlaybackTest, AScoreThatFindsNoChannelStaysOnThePlayList) {
  const int effect = TakeEveryChannel();

  TheThemePlayer().PlayNow(Theme::kBigf);
  ASSERT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_TRUE(TheThemePlayer().IsOnPlayList(Theme::kBigf));

  engine::audio::TheAudio().Stop(effect);
  TheThemePlayer().PlayNow(Theme::kBigf);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, StopForgetsThePlayingAndThePendingScore) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().AI();

  TheThemePlayer().Stop();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  // Nothing is pending either: the play list does not carry on.
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

// With no score started there is no mixer handle to stop, but what is pending
// is forgotten all the same.
TEST_F(ThemePlaybackTest, StopBeforeAnyScoreStartedForgetsTheQueuedScore) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheThemePlayer().Stop();
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);
}

TEST_F(ThemePlaybackTest, AScoreStartedOverAQueuedOneIsFollowedBySilence) {
  TheThemePlayer().Queue(Theme::kBigf);
  // Nothing has played yet; the queued score is dropped, not kept for later.
  TheThemePlayer().PlayNow(Theme::kHell);

  ASSERT_TRUE(WaitForSilence());
  TheThemePlayer().AI();

  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kHell);
}

TEST_F(ThemePlaybackTest, NothingStartsAtZeroVolume) {
  TheOptions().ScoreVolume = Fixed(0);

  TheThemePlayer().PlayNow(Theme::kBigf);
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  // A score queued at zero volume is dropped, not kept for later.
  TheThemePlayer().Queue(Theme::kBigf);
  TheOptions().ScoreVolume = Fixed(1, 2);
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, AQueuedScoreWaitsForTheVolumeToComeBack) {
  TheThemePlayer().Queue(Theme::kBigf);
  TheOptions().ScoreVolume = Fixed(0);
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());

  TheOptions().ScoreVolume = Fixed(1, 2);
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
}

// The quiet flag keeps scores from starting. One that already plays is still
// reported and can still be stopped.
TEST_F(ThemePlaybackTest, StopEndsAScoreAfterSoundIsTurnedOff) {
  TheThemePlayer().PlayNow(Theme::kBigf);
  TheDebugState().set_quiet(true);
  EXPECT_TRUE(TheThemePlayer().IsPlaying());

  TheThemePlayer().Queue(Theme::kFac1);
  TheThemePlayer().Stop();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kNone);

  TheDebugState().set_quiet(false);
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

TEST_F(ThemePlaybackTest, StopForgetsTheQueuedScoreWithoutASoundDevice) {
  TheThemePlayer().Queue(Theme::kBigf);
  engine::audio::TheAudio().Close();
  TheThemePlayer().Stop();

  ASSERT_TRUE(engine::audio::TheAudio().Open(kRate, /*stereo=*/false));
  TheThemePlayer().AI();
  EXPECT_FALSE(TheThemePlayer().IsPlaying());
}

}  // namespace
}  // namespace ra
