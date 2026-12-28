// File: The pieces of a debug overlay report that both games build the same
// way (see engine::window::DebugSource).

#ifndef CNC_RED_ALERT_GAME_CORE_DEBUG_REPORT_H_
#define CNC_RED_ALERT_GAME_CORE_DEBUG_REPORT_H_

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_cat.h"
#include "engine/window/debug_source.h"

namespace engine::net {
class ConnManClass;
}  // namespace engine::net

namespace game {

// Measures how many logic frames a second the game runs at. Feed it the frame
// counter as often as convenient; it updates the rate once a second.
//
// Example:
//   const int rate = meter.Sample(CurrentFrame(), SystemMilliseconds());
class FrameRateMeter {
 public:
  // Returns the rate over the last full second, given the current frame and
  // the time in milliseconds. 0 until a second has been measured. A frame
  // counter that went back, as a new mission makes it, starts a new second
  // and leaves the rate as it was.
  int Sample(int64_t frame, int64_t milliseconds);

 private:
  bool started_ = false;
  int64_t start_frame_ = 0;
  int64_t start_milliseconds_ = 0;
  int rate_ = 0;  // frames a second
};

// A yes-or-no property and the name to show when it holds.
struct DebugFlag {
  std::string_view name;
  bool is_set;
};

// Returns the names of the flags that are set, separated by commas, or "-"
// when none is.
std::string SetFlagNames(std::initializer_list<DebugFlag> flags);

// Returns what a legacy enumerator's name says after its prefix:
// "STATE_BUILDUP" gives "BUILDUP". A name without an underscore, which the
// empty name of an unlisted value is, comes back whole.
std::string_view WithoutEnumPrefix(std::string_view name);

// Returns the time `frames` logic frames take at `frames_per_second`, as
// h:mm:ss.
std::string FrameTime(int64_t frames, int frames_per_second);

// Returns how much of an ObjectHeap or a QueueClass is in use: "12 / 500".
template <class Heap>
std::string HeapUse(const Heap& heap) {
  return absl::StrCat(heap.Count(), " / ", heap.Capacity());
}

// Returns a line for each of the connections `manager` has, with the packets
// waiting in its queues, and one for its response time; nothing when it has
// no connection. `name` starts each line, such as "IPX".
std::vector<engine::window::DebugField> ConnectionFields(
    std::string_view name, engine::net::ConnManClass& manager);

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_CORE_DEBUG_REPORT_H_
