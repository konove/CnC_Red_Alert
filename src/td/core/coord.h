// Geometry on Tiberian Dawn's coordinates: moving a point, scattering around
// it, and the lists of the cells an object's image covers.
//
// A cell offset list holds differences between cell indices (MAP_CELL_W is one
// row down), relative to the cell an object stands in. It ends at REFRESH_EOL,
// not at the end of its span, which may be longer.

#ifndef CNC_RED_ALERT_TD_CORE_COORD_H_
#define CNC_RED_ALERT_TD_CORE_COORD_H_

#include <cstdint>
#include <span>

#include "game/sim/direction.h"
#include "td/core/defines.h"

namespace td {

// Returns `start` moved `distance` leptons in `direction`, or in the
// opposite one if `distance` is negative. The distance keeps its low 16 bits,
// read as signed. A move past the edge of the world wraps around: there is no
// map edge check.
Coordinate MoveCoordinate(Coordinate start, game::Direction direction,
                          int distance);

// Returns the point `distance` leptons from `coord` in a random direction, or
// `coord` itself if that point is off the map. To scatter over an area, pass a
// random distance.
//
// Draws the direction from the synchronized random stream.
Coordinate ScatterCoordinate(Coordinate coord, int distance);

// Returns the offset list of the cells that a square image `size` pixels on
// a side, centered on `coord`, touches. Above 48 pixels (two cells) the list is
// always the 5x5 block around the object's cell, which an image more than 96
// pixels across can reach past.
//
// Up to 48 pixels the object's own cell (offset 0) comes first, so callers that
// want only the others skip one element. In the 5x5 block it is in the middle.
//
// The list is a constant: later calls do not change it.
std::span<const int16_t> CellOffsetsUnder(Coordinate coord, int size);

}  // namespace td

#endif  // CNC_RED_ALERT_TD_CORE_COORD_H_
