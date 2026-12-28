// File: DebugReport, what the debug overlay shows of Tiberian Dawn.

#ifndef CNC_RED_ALERT_TD_DEBUG_DEBUG_REPORT_H_
#define CNC_RED_ALERT_TD_DEBUG_DEBUG_REPORT_H_

#include <vector>

#include "engine/window/debug_source.h"
#include "game/core/debug_report.h"

namespace td {

// Reports the first selected object, the house that owns it (the player's
// while nothing is selected), how fast the logic runs and how full the object
// heaps are, and what waits in the network queues. The debug key Ctrl+D shows
// it, in place of the pages the original drew on a second, monochrome monitor.
//
// It reads the installed Game, and only reads: a multiplayer game stays in
// step while it shows. It holds nothing between two reports but the frame
// rate, so missions may end and games be loaded meanwhile.
//
// Example:
//   TheDisplay().set_debug_source(std::make_unique<DebugReport>());
class DebugReport final : public engine::window::DebugSource {
 public:
  // The sections "Object", "House", "Logic" and "Network", in this order.
  // "Object" and "House" have no fields while there is none.
  std::vector<engine::window::DebugSection> Report() override;

 private:
  game::FrameRateMeter frame_rate_;
};

}  // namespace td

#endif  // CNC_RED_ALERT_TD_DEBUG_DEBUG_REPORT_H_
