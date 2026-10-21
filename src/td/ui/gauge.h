// File: Gauge and TriColorGauge, game::Gauge and
// game::TriColorGauge drawn Tiberian Dawn's way.

#ifndef CNC_RED_ALERT_TD_UI_GAUGE_H_
#define CNC_RED_ALERT_TD_UI_GAUGE_H_

#include "game/ui/gauge.h"  // IWYU pragma: export
#include "td/ui/ui_skin.h"

namespace td {

using Gauge = game::Gauge<UiSkin>;
using TriColorGauge = game::TriColorGauge<UiSkin>;

}  // namespace td

#endif  // CNC_RED_ALERT_TD_UI_GAUGE_H_
