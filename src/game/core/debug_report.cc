#include "game/core/debug_report.h"

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "engine/net/connmgr.h"
#include "engine/window/debug_source.h"

namespace game {

int FrameRateMeter::Sample(const int64_t frame, const int64_t milliseconds) {
  constexpr int64_t kSecond = 1000;
  const int64_t elapsed = milliseconds - start_milliseconds_;
  const bool restarted = !started_ || frame < start_frame_;
  if (!restarted && elapsed < kSecond) {
    return rate_;
  }
  if (!restarted) {
    // Rounded: the second is a little long, since it ends with a sample.
    rate_ = static_cast<int>(
        (((frame - start_frame_) * kSecond) + (elapsed / 2)) / elapsed);
  }
  started_ = true;
  start_frame_ = frame;
  start_milliseconds_ = milliseconds;
  return rate_;
}

std::string SetFlagNames(const std::initializer_list<DebugFlag> flags) {
  std::string names;
  for (const DebugFlag& flag : flags) {
    if (flag.is_set) {
      absl::StrAppend(&names, names.empty() ? "" : ", ", flag.name);
    }
  }
  return names.empty() ? "-" : names;
}

std::string_view WithoutEnumPrefix(const std::string_view name) {
  // npos + 1 is 0, which keeps a name without an underscore whole.
  return name.substr(name.find('_') + 1);
}

std::string FrameTime(const int64_t frames, const int frames_per_second) {
  const int64_t seconds = frames / frames_per_second;
  return absl::StrFormat("%d:%02d:%02d", seconds / 3600, seconds / 60 % 60,
                         seconds % 60);
}

std::vector<engine::window::DebugField> ConnectionFields(
    const std::string_view name, engine::net::ConnManClass& manager) {
  std::vector<engine::window::DebugField> fields;
  const int count = manager.Num_Connections();
  if (count == 0) {
    return fields;
  }
  for (int index = 0; index < count; index++) {
    const int id = manager.Connection_ID(index);
    fields.push_back(
        {.name = absl::StrCat(name, " ", id),
         .value = absl::StrCat("send ", manager.Private_Num_Send(id),
                               ", receive ", manager.Private_Num_Receive(id))});
  }
  fields.push_back({.name = absl::StrCat(name, " response"),
                    .value = absl::StrCat(manager.Response_Time(), " ticks")});
  return fields;
}

}  // namespace game
