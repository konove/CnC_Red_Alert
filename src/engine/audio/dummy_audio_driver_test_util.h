// File: DummyAudioDriver, for a test that plays through a real audio device
// without a sound.

#ifndef CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_
#define CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_

#include <SDL_audio.h>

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
  DummyAudioDriver() { EXPECT_EQ(SDL_AudioInit("dummy"), 0); }
  ~DummyAudioDriver() { SDL_AudioQuit(); }

  DummyAudioDriver(const DummyAudioDriver&) = delete;
  DummyAudioDriver& operator=(const DummyAudioDriver&) = delete;
  DummyAudioDriver(DummyAudioDriver&&) = delete;
  DummyAudioDriver& operator=(DummyAudioDriver&&) = delete;
};

}  // namespace engine::audio

#endif  // CNC_RED_ALERT_ENGINE_AUDIO_DUMMY_AUDIO_DRIVER_TEST_UTIL_H_
