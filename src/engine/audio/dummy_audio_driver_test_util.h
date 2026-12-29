// File: DummyAudioDriver, for a test that plays through a real audio device
// without a sound.

#ifndef CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_
#define CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>

#include "gtest/gtest.h"

namespace engine::audio {

// Runs SDL's audio on its dummy driver, whose device takes sound at the normal
// rate and drops it, for as long as it lives. An AudioMixer opened meanwhile
// must be closed before it goes.
//
// Example:
//   const DummyAudioDriver driver;
//   AudioMixer mixer;
//   ASSERT_TRUE(mixer.Open(22050, /*stereo=*/false));
class DummyAudioDriver {
 public:
  DummyAudioDriver() {
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    EXPECT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO));
  }
  ~DummyAudioDriver() {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
  }

  DummyAudioDriver(const DummyAudioDriver&) = delete;
  DummyAudioDriver& operator=(const DummyAudioDriver&) = delete;
  DummyAudioDriver(DummyAudioDriver&&) = delete;
  DummyAudioDriver& operator=(DummyAudioDriver&&) = delete;
};

}  // namespace engine::audio

#endif  // CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_
