// Unified 256-entry trig tables and direction-based movement helpers
// shared by RA and TD.

#ifndef CNC_RED_ALERT_BASE_TRIG_H_
#define CNC_RED_ALERT_BASE_TRIG_H_

#include <cstdint>

#include "base/array.h"
#include "base/point.h"

namespace base {

// 256-entry trig tables covering a full circle (step = 2*pi/256).
// Amplitude 128: kSin256[i] = int(128 * sin(i * 2*pi / 256))
//                kCos256[i] = int(128 * cos(i * 2*pi / 256))
// Range [-128, 128]. kCos256 is kSin256 shifted by 64 entries.
//
// Used by movement (MovePoint).
// For game directions (0=N, 64=E, 128=S, 192=W clockwise):
//   X displacement = kSin256[dir],  Y displacement = kCos256[dir].

// clang-format off
inline constexpr int16_t kSin256[256] = {
       0,    3,    6,    9,   12,   15,   18,   21,   24,   28,   31,
      34,   37,   40,   43,   46,   48,   51,   54,   57,   60,   63,
      65,   68,   71,   73,   76,   78,   81,   83,   85,   88,   90,
      92,   94,   96,   98,  100,  102,  104,  106,  108,  109,  111,
     112,  114,  115,  117,  118,  119,  120,  121,  122,  123,  124,
     124,  125,  126,  126,  127,  127,  127,  127,  127,  128,  127,
     127,  127,  127,  127,  126,  126,  125,  124,  124,  123,  122,
     121,  120,  119,  118,  117,  115,  114,  112,  111,  109,  108,
     106,  104,  102,  100,   98,   96,   94,   92,   90,   88,   85,
      83,   81,   78,   76,   73,   71,   68,   65,   63,   60,   57,
      54,   51,   48,   46,   43,   40,   37,   34,   31,   28,   24,
      21,   18,   15,   12,    9,    6,    3,    0,   -3,   -6,   -9,
     -12,  -15,  -18,  -21,  -24,  -28,  -31,  -34,  -37,  -40,  -43,
     -46,  -48,  -51,  -54,  -57,  -60,  -63,  -65,  -68,  -71,  -73,
     -76,  -78,  -81,  -83,  -85,  -88,  -90,  -92,  -94,  -96,  -98,
    -100, -102, -104, -106, -108, -109, -111, -112, -114, -115, -117,
    -118, -119, -120, -121, -122, -123, -124, -124, -125, -126, -126,
    -127, -127, -127, -127, -127, -128, -127, -127, -127, -127, -127,
    -126, -126, -125, -124, -124, -123, -122, -121, -120, -119, -118,
    -117, -115, -114, -112, -111, -109, -108, -106, -104, -102, -100,
     -98,  -96,  -94,  -92,  -90,  -88,  -85,  -83,  -81,  -78,  -76,
     -73,  -71,  -68,  -65,  -63,  -60,  -57,  -54,  -51,  -48,  -46,
     -43,  -40,  -37,  -34,  -31,  -28,  -24,  -21,  -18,  -15,  -12,
      -9,   -6,   -3,
};

inline constexpr int16_t kCos256[256] = {
     128,  127,  127,  127,  127,  127,  126,  126,  125,  124,  124,
     123,  122,  121,  120,  119,  118,  117,  115,  114,  112,  111,
     109,  108,  106,  104,  102,  100,   98,   96,   94,   92,   90,
      88,   85,   83,   81,   78,   76,   73,   71,   68,   65,   63,
      60,   57,   54,   51,   48,   46,   43,   40,   37,   34,   31,
      28,   24,   21,   18,   15,   12,    9,    6,    3,    0,   -3,
      -6,   -9,  -12,  -15,  -18,  -21,  -24,  -28,  -31,  -34,  -37,
     -40,  -43,  -46,  -48,  -51,  -54,  -57,  -60,  -63,  -65,  -68,
     -71,  -73,  -76,  -78,  -81,  -83,  -85,  -88,  -90,  -92,  -94,
     -96,  -98, -100, -102, -104, -106, -108, -109, -111, -112, -114,
    -115, -117, -118, -119, -120, -121, -122, -123, -124, -124, -125,
    -126, -126, -127, -127, -127, -127, -127, -128, -127, -127, -127,
    -127, -127, -126, -126, -125, -124, -124, -123, -122, -121, -120,
    -119, -118, -117, -115, -114, -112, -111, -109, -108, -106, -104,
    -102, -100,  -98,  -96,  -94,  -92,  -90,  -88,  -85,  -83,  -81,
     -78,  -76,  -73,  -71,  -68,  -65,  -63,  -60,  -57,  -54,  -51,
     -48,  -46,  -43,  -40,  -37,  -34,  -31,  -28,  -24,  -21,  -18,
     -15,  -12,   -9,   -6,   -3,    0,    3,    6,    9,   12,   15,
      18,   21,   24,   28,   31,   34,   37,   40,   43,   46,   48,
      51,   54,   57,   60,   63,   65,   68,   71,   73,   76,   78,
      81,   83,   85,   88,   90,   92,   94,   96,   98,  100,  102,
     104,  106,  108,  109,  111,  112,  114,  115,  117,  118,  119,
     120,  121,  122,  123,  124,  124,  125,  126,  126,  127,  127,
     127,  127,  127,
};
// clang-format on

// Returns how far a move of `distance` leptons in direction `dir` goes along
// each axis, Y growing downward. The result is not confined to the 16 bits of
// a lepton, so a move that leaves the world can be clipped afterwards.
// The >> 7 (divide by 128) exactly cancels the amplitude-128 scaling. It is a
// floor division of a signed product, which `/ 128` (rounding toward zero)
// would change for the negative quadrants.
inline Point MoveOffset(const uint8_t dir, const int distance) {
  // NOLINTNEXTLINE(bugprone-signed-bitwise)
  const int dx = (base::At(kSin256, dir) * distance) >> 7;
  // NOLINTNEXTLINE(bugprone-signed-bitwise)
  const int dy = (base::At(kCos256, dir) * distance) >> 7;
  return {dx, -dy};
}

// Returns `point` with each component wrapped to a signed 16-bit value.
inline Point WrapTo16Bits(const Point point) {
  return {static_cast<int16_t>(point.x()), static_cast<int16_t>(point.y())};
}

// Returns `point` moved by `distance` in the given direction, each component
// wrapped to a signed 16-bit value.
inline Point MovePoint(const Point point, const uint8_t dir,
                       const int distance) {
  const Point offset = MoveOffset(dir, distance);
  return WrapTo16Bits({point.x() + offset.x(), point.y() + offset.y()});
}

// Like MovePoint(), but halves the Y offset for the 2:1 isometric projection
// (turret offsets).
inline Point MovePointIsometric(const Point point, const uint8_t dir,
                                const int distance) {
  // NOLINTNEXTLINE(bugprone-signed-bitwise)
  const int dx = (base::At(kSin256, dir) * distance) >> 7;
  // NOLINTNEXTLINE(bugprone-signed-bitwise)
  const int dy = ((base::At(kCos256, dir) / 2) * distance) >> 7;
  return WrapTo16Bits({point.x() + dx, point.y() - dy});
}

}  // namespace base

#endif  // CNC_RED_ALERT_BASE_TRIG_H_
