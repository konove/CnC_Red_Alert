// Geometry on Red Alert's coordinates and cells: distances, directions, moves
// and neighbours, and the lists of the cells an object's image covers.
//
// A cell offset list holds differences between cell indices (MAP_CELL_W is one
// row down), relative to the cell an object stands in. It ends at kRefreshEol,
// not at the end of its span, which may be longer.

#ifndef CNC_RED_ALERT_RA_CORE_COORD_H_
#define CNC_RED_ALERT_RA_CORE_COORD_H_

#include <algorithm>
#include <cstdint>
#include <span>

#include "base/rect.h"
#include "game/sim/direction.h"
#include "ra/core/const.h"
#include "ra/core/defines.h"
#include "ra/core/packed.h"  // IWYU pragma: export

namespace ra {

// Returns the offset list of the cells that `rect` touches, relative to the
// cell `coord` lies in. `rect` is in pixels, its corner relative to `coord`. If
// `no_center` is true, the cell `coord` lies in (offset 0) is left out. An
// empty `rect` gives an empty list, and so does one that reaches past the
// world's left or top edge.
//
// The list lies in a static buffer that the next call overwrites.
std::span<const int16_t> Coord_Spillage_List(Coordinate coord,
                                             const base::Rect& rect,
                                             bool no_center = true);

// Returns `start` moved `distance` leptons in direction `facing`. A distance
// of 0x8000 or more moves backwards, and a move past the edge of the world
// wraps around: there is no map edge check.
Coordinate Coord_Move(Coordinate start, game::Direction facing,
                      uint16_t distance);

// Returns the point `distance` leptons from `coord` in a random direction, or
// `coord` itself if that point is off the map. To scatter over an area, pass a
// random distance. If `lock` is true, the result is the center of the cell it
// lies in.
//
// Draws the direction from the synchronized random stream.
Coordinate Coord_Scatter(Coordinate coord, int distance, bool lock = false);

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
// `dir`. A `dir` outside the eight facings, Facing::kNone included, wraps
// into them. No map edge check: the result may lie off the map.
inline Coordinate AdjacentCell(const Coordinate coord, const game::Facing dir) {
  return (kAdjacentCoordOffsets.at(game::AsFacing(static_cast<int>(dir))) +
          coord)
      .Snapped();
}

// As above, with `dir` rounded to the nearest of the eight facings.
inline Coordinate AdjacentCell(const Coordinate coord,
                               const game::Direction dir) {
  return AdjacentCell(coord, game::NearestFacing(dir));
}

// Returns the cell next to `cell` in direction `dir`. A `dir` outside the eight
// facings, Facing::kNone included, wraps into them. No map edge check:
// stepping off the east or west edge lands on the opposite edge of a
// neighbouring row, and off the north edge on a negative index.
inline Cell AdjacentCell(const Cell cell, const game::Facing dir) {
  // Wrapped so that Facing::kNone (-1) does not index before the start of
  // the table.
  return cell.Offset(
      kAdjacentCellOffsets.at(game::AsFacing(static_cast<int>(dir))));
}

// As above, with `dir` rounded to the nearest of the eight facings.
inline Cell AdjacentCell(const Cell cell, const game::Direction dir) {
  return AdjacentCell(cell, game::NearestFacing(dir));
}

// Returns the direction from `cell1` to `cell2` as one of the eight compass
// points, unlike the Coordinate overload above.
inline game::Direction DirectionBetween(Cell cell1, Cell cell2) {
  return game::Direction8Toward({cell1.x(), cell1.y()}, {cell2.x(), cell2.y()});
}

// Returns the approximate distance between two coordinates in leptons: the
// longer axis difference plus half the shorter one (the "Dragon Strike"
// method). Exact along an axis, up to 12% long in between.
int Distance(Coordinate coord1, Coordinate coord2);

// As above, between two targets. A target that is not on the map, such as
// Target{}, counts as Coordinate{}, the world's upper left corner.
int Distance(Target target1, Target target2);

// Returns the offset list of the cells that a square image `maxsize` pixels on
// a side, centered on `coord`, touches. Above 48 pixels (two cells) the list is
// always the 5x5 block around the object's cell, which an image more than 96
// pixels across can reach past.
//
// Up to 48 pixels the object's own cell (offset 0) comes first, so callers that
// want only the others skip one element. In the 5x5 block it is in the middle.
//
// The list may lie in a static buffer that the next call overwrites.
std::span<const int16_t> Coord_Spillage_List(Coordinate coord, int maxsize);

// Returns `value`, a position in 0..old_base, as the matching position in
// 0..new_base, rounded to the nearest. Returns 0xFFFF if `old_base` is 0 or the
// result would be larger, as the fixed-point functions this replaced did.
constexpr uint32_t Rescale(const uint32_t value, const uint32_t old_base,
                           const uint32_t new_base) {
  if (old_base == 0) {
    return 0xFFFF;
  }

  // The product of two 32-bit values needs 64 bits.
  const uint64_t intermediate = static_cast<uint64_t>(value) * new_base;
  const uint64_t rounded = (intermediate + (old_base / 2)) / old_base;

  return static_cast<uint32_t>(std::min<uint64_t>(rounded, 0xFFFF));
}

// Copies an offset list, its kRefreshEol included, so that it outlives the next
// call to the function whose static buffer it lies in. At most `len` elements
// are written, and `dest` must have room for that many; a longer list is cut
// short and then has no terminator.
void List_Copy(std::span<const int16_t> source, int len,
               std::span<int16_t> dest);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_CORE_COORD_H_
