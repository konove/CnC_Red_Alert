// File: SilentScore(), the contents of a score file for a test to stream.

#ifndef CNC_RED_ALERT_ENGINE_AUDIO_SILENT_SCORE_TEST_UTIL_H_
#define CNC_RED_ALERT_ENGINE_AUDIO_SILENT_SCORE_TEST_UTIL_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "base/buffer.h"
#include "engine/codec/aud_decoder.h"

namespace engine::audio {

namespace silent_score_internal {

// Returns the bytes of `object` as file contents.
template <typename T>
std::string Bytes(const T& object) {
  std::string out;
  for (const std::byte byte : base::ObjectBytes(object)) {
    out.push_back(static_cast<char>(byte));
  }
  return out;
}

}  // namespace silent_score_internal

// Returns the bytes of a silent .AUD score that AudioMixer::Stream() accepts:
// mono 16-bit ADPCM at `rate`, in `block_count` blocks of 128 samples. At
// 22050 Hz a block lasts 5.8 ms, so 2000 of them play for about ten seconds
// and 2 are over before a test can look.
inline std::string SilentScore(const int rate, const int block_count) {
  using silent_score_internal::Bytes;
  constexpr int kPayloadBytes = 64;
  // ADPCM decodes each byte into two 16-bit samples.
  constexpr int kDecodedBytes = kPayloadBytes * 4;

  std::string aud;
  aud += Bytes(AudHeader{.sample_rate = static_cast<uint16_t>(rate),
                         .compressed_bytes = 0,
                         .uncompressed_bytes = block_count * kDecodedBytes,
                         .flags = kAudFlag16Bit,
                         .compression = static_cast<uint8_t>(SCOMP_SOS)});
  for (int block = 0; block < block_count; block++) {
    aud += Bytes(AudBlockHeader{.compressed_bytes = kPayloadBytes,
                                .decoded_bytes = kDecodedBytes,
                                .magic = 0x0000DEAF});
    aud.append(std::size_t{kPayloadBytes}, '\0');
  }
  return aud;
}

}  // namespace engine::audio

#endif  // CNC_RED_ALERT_ENGINE_AUDIO_SILENT_SCORE_TEST_UTIL_H_
