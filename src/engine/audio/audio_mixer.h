/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// File: AudioMixer, which plays .AUD sounds and streamed scores on the SDL
// audio device. It stands where the Westwood 32-bit library's sound driver did
// (AUDIO.H, Phil W. Gorrow, March 1995).

#ifndef CNC_RED_ALERT_ENGINE_AUDIO_AUDIO_MIXER_H_
#define CNC_RED_ALERT_ENGINE_AUDIO_AUDIO_MIXER_H_

#include <SDL3/SDL_audio.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "base/installed.h"
#include "engine/codec/aud_decoder.h"
#include "engine/stream/byte_stream.h"

namespace engine::audio {

// What the VQA player installs to have its sound track mixed in first. It
// fills device_buffer, which arrives silenced, in the mixer's output format.
using AudioCallback = std::function<void(std::span<std::byte> device_buffer)>;

// Plays Westwood .AUD sounds on the SDL audio device: up to four at once, each
// an in-memory sample or a score streamed from a file. Play() and Stream()
// return an opaque handle for that playback, or -1 on failure. A stale or
// invalid handle reports nothing playing and cannot stop or fade a new sound.
//
// The device calls Mix() on SDL's audio thread. Everything else belongs to the
// main thread, which must call PumpStreams() regularly to keep scores fed.
//
// Example:
//   engine::audio::AudioMixer mixer;
//   if (mixer.Open(22050, /*stereo=*/false)) {
//     const int score = mixer.Stream("BIGF226M.AUD", 255);
//     mixer.Play(MixArchive::RetrieveData("CANNON1.AUD"));
//     while (mixer.IsPlaying(score)) { mixer.PumpStreams(); }
//   }
class AudioMixer {
 public:
  // How many sample frames the channels are mixed in at a time: 23 ms at the
  // games' 22,050 Hz. A sound can start up to one buffer late, and a fade
  // takes one step per buffer.
  static constexpr int kMixFrames = 512;

  AudioMixer() = default;
  ~AudioMixer() { Close(); }

  // The device holds a pointer to the mixer while it is open.
  AudioMixer(const AudioMixer&) = delete;
  AudioMixer& operator=(const AudioMixer&) = delete;
  AudioMixer(AudioMixer&&) = delete;
  AudioMixer& operator=(AudioMixer&&) = delete;

  // Opens the default audio device for 16-bit output and starts it. SDL
  // converts that to what the device plays. Returns false if there is no
  // usable device.
  bool Open(int rate, bool stereo);

  // Sets the mixer up for mono 16-bit output at `rate` with no device behind
  // it, for tests, which call Mix() themselves. is_open() stays false.
  void OpenWithoutDevice(int rate);

  // Stops every sound and closes the device. Does nothing if it is closed.
  void Close();

  // The games skip their sound code altogether while this is false.
  [[nodiscard]] bool is_open() const { return stream_ != nullptr; }

  // Silences the device, as when the game loses focus, and starts it again.
  // Sounds do not advance while paused.
  void Pause();
  void Resume();

  // Plays `sample`, a whole .AUD file image that must stay alive until the
  // sound ends or is stopped. `volume` is 0..255. If all channels are busy the
  // first one playing at a lower `priority` is cut off. `pan` is ignored:
  // output is mixed in mono. Returns -1 if the mixer is not open, no channel
  // could be had or the sample is not mono 16-bit ADPCM or 8-bit Westwood
  // compressed.
  int Play(std::span<const std::byte> sample, int priority = 0xFF,
           int volume = 0xFF, int16_t pan = 0);

  // Plays the score in the game file `file_name`, loose or packed in a
  // mixfile, at `volume` times the score volume, reading it a block at a time
  // from PumpStreams(). Returns -1 if the mixer is not open, there is no
  // free channel, the file cannot be opened, or it is not mono 16-bit ADPCM.
  int Stream(std::string_view file_name, int volume);

  // As above, from `file`, which must be open for reading at the AudHeader.
  // The mixer closes and destroys it when the score ends or is stopped, or at
  // once if it cannot be played.
  int Stream(std::unique_ptr<ByteStream> file, int volume);

  // Whether the game file `file_name` holds a score Stream() can play: it can
  // be opened and its header says mono 16-bit ADPCM. Stream() fails for want
  // of a channel as well, so this is how its caller learns that the file was
  // the reason. Needs no open mixer.
  [[nodiscard]] static bool IsScoreFile(std::string_view file_name);

  // As above, for `file`, which must be open for reading at the AudHeader and
  // is left just past it.
  [[nodiscard]] static bool IsScoreFile(ByteStream& file);

  // Queues the next block of each streamed score that is running low, and
  // closes the files of those that ended or were faded out.
  void PumpStreams();

  void Stop(int handle);
  [[nodiscard]] bool IsPlaying(int handle) const;

  // The same for every channel playing the sample whose data starts at
  // `sample`. A null `sample`, as from a file that failed to load, is never
  // playing.
  void Stop(const void* sample);
  [[nodiscard]] bool IsPlaying(const void* sample) const;

  // Fades the sound to silence over `ticks` 60ths of a second, then stops it.
  void FadeOut(int handle, int ticks);

  // Sets the volume, 0..255, that scales every score, including one playing.
  void SetScoreVolume(int volume);

  // Mixes at least `bytes_wanted` bytes and queues them on `stream`, in whole
  // buffers of kMixFrames; queues nothing for 0. What the device callback does
  // with the device's stream; public for tests.
  void Feed(SDL_AudioStream& stream, int bytes_wanted);

  // Adds what the channels have to play to `output`, 16-bit samples in the
  // output format. Public for tests.
  void Mix(std::span<std::byte> output);

  // Holds off the audio thread, for touching what an extra callback reads.
  // BasicLockable, and may be nested.
  void lock() const;
  void unlock() const;

  // The VQA player shares the device (see engine/video/mixer_vqa_audio.h): it
  // converts to the output format and installs a callback that fills each
  // buffer before Mix() adds to it.
  [[nodiscard]] const SDL_AudioSpec& output_spec() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return output_spec_;
  }

  // Installs that callback. Returns false, installing nothing, when one is
  // installed already.
  bool AttachExtraCallback(AudioCallback callback);
  // Removes it, waiting out a device callback in progress.
  void DetachExtraCallback();
  // Stops calling it while paused, without removing it: for while the game
  // window is out of focus. A movie paced by its sound waits meanwhile.
  void SetExtraPaused(bool paused);

 private:
  // Windows original had 5 slots; DOS had 4. One slot was reserved for disk
  // streaming, leaving 4 usable slots on both platforms.
  static constexpr int kChannelCount = 4;

  struct SampleFormat {
    uint16_t rate = 0;
    uint8_t channels = 0;
    uint8_t bits = 0;
    friend bool operator==(const SampleFormat&, const SampleFormat&) = default;
  };

  // Fields are ordered by decreasing alignment to minimize padding
  // (clang-analyzer-optin.performance.Padding).
  struct Channel {
    const void* sample_data = nullptr;  // identifies the sample being played
    std::unique_ptr<ByteStream> file;   // the streamed score; main thread only
    SDL_AudioStream* converter = nullptr;  // to the output format; mixed from
    std::span<const std::byte> remaining_input;  // blocks not yet decoded

    int generation = 0;  // Main thread only. Zero until the first start.
    int priority = 0;
    int play_volume = 255;  // per-sound volume [0, 255], set at play time
    int scaled_volume = 0;  // play_volume * score volume, or * 255
    int fade_step = 0;      // taken off scaled_volume per buffer; 0 is no fade
    // What of the header's uncompressed size is still to be decoded from
    // remaining_input. A streamed score ends with its file instead.
    int samples_left = 0;

    int16_t amplitude = 32767;  // scaled_volume as a Q15 mixing factor
    SampleFormat format;        // what `converter` converts from
    AdpcmState adpcm;

    bool playing = false;
    // A score streamed from a file: its volume follows the score volume.
    bool is_score = false;
    // PumpStreams() has more of the file to queue, so an empty converter is
    // an underrun and not the end of the sound.
    bool expecting_data = false;
    AudCompression compression = SCOMP_NONE;
  };

  // Called by SDL on its audio thread, with `stream` locked.
  static void DeviceCallback(void* mixer, SDL_AudioStream* stream,
                             int bytes_wanted, int total_bytes);

  // Sets the output format and makes the buffers for it.
  void SetOutputSpec(int rate, int channels);

  // Returns the handle for the latest sound started on channel `index`.
  [[nodiscard]] int CurrentHandle(int index) const;

  // Returns the channel index, or -1 for an invalid or superseded handle.
  [[nodiscard]] int ChannelIndex(int handle) const;

  // Returns the index of a free channel, or the first one whose priority is
  // below `priority`, stopped and with any file it held closed. Returns -1 if
  // there is none.
  int AcquireChannel(int priority);

  // Stops the current sound and closes any score file still on the channel.
  void StopChannel(Channel& channel);

  // Points `channel` at a new sound described by `header` and starts it. The
  // caller holds the device lock and sets the source of the data afterwards.
  void StartChannel(Channel& channel, const AudHeader& header, int priority,
                    int volume, int volume_scale);

  // Gives `channel` a converter from the header's format to the output's,
  // reusing the one it has if the format is the same.
  void ResetConverter(Channel& channel, const AudHeader& header) const;

  // Queues about one buffer's worth of an in-memory sample, ending its
  // input once it is complete or turns out corrupt. Audio thread.
  static void RefillConverter(Channel& channel);

  // Leaves `channel` nothing more to decode, so that it ends when its
  // converter drains.
  static void EndInput(Channel& channel);

  // Sets the volume and the mixing amplitude that follows from it.
  static void SetVolume(Channel& channel, int scaled_volume);

  // Closes the file a channel streams from, after which the channel plays out
  // what is queued. Main thread only.
  void EndFileStream(Channel& channel) const;

  // Feeds the device, which it holds open; null while closed.
  SDL_AudioStream* stream_ = nullptr;
  SDL_AudioSpec output_spec_{};         // what the mixer mixes to
  std::vector<int16_t> output_buffer_;  // the buffer Feed() is filling
  std::vector<int16_t> mix_buffer_;     // a buffer's worth from one channel
  AudioCallback extra_callback_;
  bool extra_paused_ = false;
  int score_volume_ = 255;
  std::array<Channel, kChannelCount> channels_;
};

// Returns the mixer the game installed. CHECK-fails outside a Game's
// lifetime unless a test installed its own.
inline AudioMixer& TheAudio() { return base::Installed<AudioMixer>::Get(); }

}  // namespace engine::audio

#endif  // CNC_RED_ALERT_ENGINE_AUDIO_AUDIO_MIXER_H_
