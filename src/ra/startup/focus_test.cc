// Tests what losing and regaining the window's focus does to the music.

#include <SDL_audio.h>

#include <string>
#include <string_view>

#include "base/fixed.h"
#include "engine/audio/audio_mixer.h"
#include "engine/audio/silent_score_test_util.h"
#include "gtest/gtest.h"
#include "ra/assets/theme.h"
#include "ra/screens/goptions.h"
#include "ra/startup/game_state.h"
#include "ra/startup/game_test_util.h"
#include "ra/startup/winstub.h"

namespace ra {
namespace {

constexpr int kRate = 22050;

// A Game whose mixer plays into SDL's dummy device, with a score on disk.
class FocusTest : public GameFixture {
 public:
  FocusTest() {
    SDL_AudioInit("dummy");
    // About ten seconds long, far more than a test plays.
    WriteGameFile("BIGF226M.AUD",
                  engine::audio::SilentScore(kRate, /*block_count=*/2000));
    TheGameState().scores_present() = true;
    TheOptions().ScoreVolume = Fixed(1, 2);
  }

  ~FocusTest() override {
    engine::audio::TheAudio().Close();
    SDL_AudioQuit();
  }

  FocusTest(const FocusTest&) = delete;
  FocusTest& operator=(const FocusTest&) = delete;
  FocusTest(FocusTest&&) = delete;
  FocusTest& operator=(FocusTest&&) = delete;
};

TEST_F(FocusTest, LosingTheFocusKeepsTheSongWhereItWas) {
  ASSERT_TRUE(engine::audio::TheAudio().Open(kRate, /*stereo=*/false));
  TheThemePlayer().PlayNow(Theme::kBigf);
  ASSERT_TRUE(TheThemePlayer().IsPlaying());

  Focus_Loss();
  // A stopped song would be started again from its first note.
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);

  Focus_Restore();
  TheThemePlayer().AI();
  EXPECT_TRUE(TheThemePlayer().IsPlaying());
  EXPECT_EQ(TheThemePlayer().current_theme(), Theme::kBigf);
}

}  // namespace
}  // namespace ra
