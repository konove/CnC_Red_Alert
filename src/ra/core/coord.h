// Geometry on Red Alert's coordinates and cells: distances, directions, moves
// and neighbours, and the lists of the cells an object's image covers.
//
// A cell offset list holds differences between cell indices (MAP_CELL_W is one
// row down), relative to the cell an object stands in. It ends at kRefreshEol,
// not at the end of its span, which may be longer.

#ifndef CNC_RED_ALERT_RA_CORE_COORD_H_
#define CNC_RED_ALERT_RA_CORE_COORD_H_

#include <cstdint>
#include <span>
#include <vector>

#include "base/enum_array.h"
#include "base/point.h"
#include "base/rect.h"
#include "game/sim/direction.h"
#include "ra/core/defines.h"
#include "ra/core/packed.h"  // IWYU pragma: export

namespace ra {

/***************************************************************************
**	This array is used to index a facing in order to retrieve a cell
**	offset that, when added to another cell, will achieve the adjacent cell
**	in the indexed direction.
*/
constexpr base::EnumArray<game::Facing, int> kAdjacentCellOffsets = {
    -MAP_CELL_W,        // North
    -(MAP_CELL_W - 1),  // North East
    1,                  // East
    MAP_CELL_W + 1,     // South East
    MAP_CELL_W,         // South
    MAP_CELL_W - 1,     // South West
    -1,                 // West
    -(MAP_CELL_W + 1)   // North West
};

// The lepton offset of the adjacent cell in each direction. Negative
// components wrap to their 16-bit words, which operator+ undoes.
constexpr base::EnumArray<game::Facing, Coordinate> kAdjacentCoordOffsets = {
    Coordinate::FromLeptons(0, -0x100),        // North
    Coordinate::FromLeptons(0x100, -0x100),    // North East
    Coordinate::FromLeptons(0x100, 0),         // East
    Coordinate::FromLeptons(0x100, 0x100),     // South East
    Coordinate::FromLeptons(0, 0x100),         // South
    Coordinate::FromLeptons(-0x100, 0x100),    // South West
    Coordinate::FromLeptons(-0x100, 0),        // West
    Coordinate::FromLeptons(-0x100, -0x100)};  // North West

// Returns the offset list of the cells that `rect` touches, relative to the
// cell `coord` lies in, which is left out. `rect` is in pixels, its corner
// relative to `coord`. An empty `rect` gives an empty list, and so does one
// that reaches past the world's left or top edge.
//
// The list lies in a static buffer that the next call overwrites.
std::span<const int16_t> OverlappedCellOffsets(Coordinate coord,
                                               const base::Rect& rect);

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

// Returns the offset `x` pixels right and `y` pixels down as a coordinate, for
// adding to a position: a building's exit point, a tree's base, or the mouse's
// place in the tactical view. Each component is rounded to a whole lepton, and
// a negative one wraps to its 16-bit word, which operator+ undoes.
inline Coordinate CoordFromPixels(const int x, const int y) noexcept {
  return Coordinate::FromLeptons(Pixel_To_Lepton(x), Pixel_To_Lepton(y));
}

// Returns the direction from `from` to `to` at the full 256-step
// resolution.
inline game::Direction DirectionBetween(const Coordinate from,
                                        const Coordinate to) {
  return game::Direction256Toward({from.x(), from.y()}, {to.x(), to.y()});
}

// Returns the direction from `from` to `to` as one of the eight compass
// points, which is cheaper to work out than DirectionBetween().
inline game::Direction Direction8(const Coordinate from, const Coordinate to) {
  return game::Direction8Toward({from.x(), from.y()}, {to.x(), to.y()});
}

// Returns the center of the cell next to the one `coord` lies in, in direction
// `facing`. A `facing` outside the eight, Facing::kNone included, wraps
// into them. No map edge check: the result may lie off the map.
inline Coordinate AdjacentCell(const Coordinate coord,
                               const game::Facing facing) {
  return (kAdjacentCoordOffsets.at(game::AsFacing(static_cast<int>(facing))) +
          coord)
      .Snapped();
}

// As above, with `direction` rounded to the nearest of the eight facings.
inline Coordinate AdjacentCell(const Coordinate coord,
                               const game::Direction direction) {
  return AdjacentCell(coord, game::NearestFacing(direction));
}

// Returns the cell next to `cell` in direction `facing`. A `facing` outside the
// eight, Facing::kNone included, wraps into them. No map edge check:
// stepping off the east or west edge lands on the opposite edge of a
// neighbouring row, and off the north edge on a negative index.
inline Cell AdjacentCell(const Cell cell, const game::Facing facing) {
  // Wrapped so that Facing::kNone (-1) does not index before the start of
  // the table.
  return cell.Offset(
      kAdjacentCellOffsets.at(game::AsFacing(static_cast<int>(facing))));
}

// As above, with `direction` rounded to the nearest of the eight facings.
inline Cell AdjacentCell(const Cell cell, const game::Direction direction) {
  return AdjacentCell(cell, game::NearestFacing(direction));
}

// Returns the direction from `from` to `to` as one of the eight compass
// points, unlike the Coordinate overload above.
inline game::Direction DirectionBetween(const Cell from, const Cell to) {
  return game::Direction8Toward({from.x(), from.y()}, {to.x(), to.y()});
}

// Returns the approximate distance between two points, in the unit they are
// given in: the longer axis difference plus half the shorter one (the "Dragon
// Strike" method). Exact along an axis, up to 12% long in between.
int Distance(base::Point a, base::Point b);

// As above, between two coordinates, in leptons.
int Distance(Coordinate a, Coordinate b);

// As above, between two targets. A target that is not on the map, such as
// Target{}, counts as Coordinate{}, the world's upper left corner.
int Distance(Target a, Target b);

// Returns the offset list of the cells that a square image `size` pixels on
// a side, centered on `coord`, touches. Above 48 pixels (two cells) the list is
// always the 5x5 block around the object's cell, which an image more than 96
// pixels across can reach past.
//
// Up to 48 pixels the object's own cell (offset 0) comes first, so callers that
// want only the others skip one element. In the 5x5 block it is in the middle.
//
// The list may lie in a static buffer that the next call overwrites.
std::span<const int16_t> OverlappedCellOffsets(Coordinate coord, int size);

// Returns the offsets of a cell offset list, without the kRefreshEol that ends
// it. The copy outlives the next call to the function whose static buffer
// `list` lies in, so the caller can loop over it while calling code that may
// ask for another list.
std::vector<int16_t> CopyOffsetList(std::span<const int16_t> list);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_CORE_COORD_H_
