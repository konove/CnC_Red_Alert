// File: Gauge and TriColorGauge, game::Gauge and
// game::TriColorGauge drawn Red Alert's way.

#ifndef CNC_RED_ALERT_RA_UI_GAUGE_H_
#define CNC_RED_ALERT_RA_UI_GAUGE_H_

#include "game/ui/gauge.h"  // IWYU pragma: export
#include "ra/ui/ui_skin.h"

namespace ra {

using Gauge = game::Gauge<UiSkin>;
using TriColorGauge = game::TriColorGauge<UiSkin>;

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_GAUGE_H_
