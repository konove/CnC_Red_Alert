// Where the placement cursor goes: the block of cells that follows the mouse
// while the player places a building or the scenario editor an object.

#ifndef CNC_RED_ALERT_GAME_CORE_PLACEMENT_CURSOR_H_
#define CNC_RED_ALERT_GAME_CORE_PLACEMENT_CURSOR_H_

#include <cstdint>
#include <span>

#include "base/point.h"
#include "base/rect.h"

namespace game {

// Returns the smallest rectangle, in cells relative to the object's own cell,
// that holds every one of `offsets`, or an empty one if there are none. The
// offsets are differences between cell indices on a map `map_width` cells
// wide, each less than half the map to the left or right.
base::Rect CellOffsetBounds(std::span<const int16_t> offsets, int map_width);

// Returns the difference between cell indices that takes the cell under the
// mouse to the object's own cell, so that `bounds` (from CellOffsetBounds())
// is centered on the mouse. In an even number of columns or rows the mouse is
// on the one right of or below the middle.
int CenteringOffset(const base::Rect& bounds, int map_width);

// Returns the cell nearest to `mouse` on which `bounds` can be centered with
// all of it inside `view`, the cells the player sees. Bounds larger than the
// view keep their left or top edge in it.
base::Point KeepInView(base::Point mouse, const base::Rect& bounds,
                       const base::Rect& view);

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_CORE_PLACEMENT_CURSOR_H_
