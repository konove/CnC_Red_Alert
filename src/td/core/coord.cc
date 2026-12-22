/*
**	Command & Conquer(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "td/core/coord.h"

#include <array>
#include <cstdint>
#include <span>

#include "base/array.h"
#include "base/cardinal.h"
#include "base/point.h"
#include "base/trig.h"
#include "game/core/cell_size.h"
#include "game/sim/direction.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/core/rand.h"

namespace td {

namespace {

// The offset list of the 5x5 block of cells around an object's own, row by row
// and each row from right to left.
constexpr std::array<int16_t, 26> kFiveByFiveBlock = [] {
  std::array<int16_t, 26> offsets{};
  std::span<int16_t> free_slots(offsets);
  for (int y = -2; y <= 2; ++y) {
    for (int x = 2; x >= -2; --x) {
      base::ConsumeFront(free_slots) =
          static_cast<int16_t>((y * MAP_CELL_W) + x);
    }
  }
  free_slots.front() = REFRESH_EOL;
  return offsets;
}();

// Whether an image reaches the cells before and after its object's own along
// one axis: west and east of it, or north and south.
struct AxisReach {
  bool before;
  bool after;
};

// Returns how far an image of `size` pixels, at most two cells, reaches along
// an axis. `position` is where its center lies within the object's cell, in
// leptons. Cells are square, so the axes are alike.
AxisReach ReachAlongAxis(const int position, const int size) {
  if (size > game::kCellWidthPixels) {
    // In pixels from the edge of the cell. An image this large can reach the
    // cells on both sides.
    const int center = base::FixedToCardinal(game::kCellWidthPixels, position);
    const int reach = size / 2;
    return {.before = center - reach < 0,
            .after = center + reach >= game::kCellWidthPixels};
  }
  // In leptons from the center of the cell: how far the image can be from there
  // before it spills over.
  const int leeway = Pixel_To_Lepton((game::kCellWidthPixels - size) / 2);
  const int offset = position - (game::kCellWidthLeptons / 2);
  return {.before = offset + leeway < 0, .after = offset - leeway > 0};
}

// The place in kNeighbourLists of the list for an image that reaches the given
// sides of its cell.
constexpr int NeighbourListIndex(const bool west, const bool east,
                                 const bool north, const bool south) {
  return (west ? 1 : 0) + (east ? 2 : 0) + (north ? 4 : 0) + (south ? 8 : 0);
}

// The object's own cell, its eight neighbours and the terminator.
using NeighbourList = std::array<int16_t, 10>;

constexpr NeighbourList MakeNeighbourList(const bool west, const bool east,
                                          const bool north, const bool south) {
  const struct {
    bool is_reached;
    int16_t offset;
  } cells[] = {
      {true, 0},
      {west, -1},
      {north, -MAP_CELL_W},
      {east, 1},
      {south, MAP_CELL_W},
      {north && west, -MAP_CELL_W - 1},
      {south && east, MAP_CELL_W + 1},
      {south && west, MAP_CELL_W - 1},
      {north && east, -MAP_CELL_W + 1},
  };

  NeighbourList offsets{};
  std::span<int16_t> free_slots(offsets);
  for (const auto& [is_reached, offset] : cells) {
    if (is_reached) {
      base::ConsumeFront(free_slots) = offset;
    }
  }
  free_slots.front() = REFRESH_EOL;
  return offsets;
}

// The offset list for every set of sides an image can reach. They are constants
// because callers redraw objects while they walk a list, which asks for further
// lists: a shared buffer would change under them.
constexpr std::array<NeighbourList, 16> kNeighbourLists = [] {
  std::array<NeighbourList, 16> lists{};
  for (const bool west : {false, true}) {
    for (const bool east : {false, true}) {
      for (const bool north : {false, true}) {
        for (const bool south : {false, true}) {
          base::At(lists, NeighbourListIndex(west, east, north, south)) =
              MakeNeighbourList(west, east, north, south);
        }
      }
    }
  }
  return lists;
}();

}  // namespace

Coordinate MoveCoordinate(const Coordinate start,
                          const game::Direction direction, const int distance) {
  const base::Point offset = base::MoveOffset(
      static_cast<uint8_t>(direction.value()), static_cast<int16_t>(distance));
  return Coordinate::FromLeptons(start.x() + offset.x(),
                                 start.y() + offset.y());
}

Coordinate ScatterCoordinate(const Coordinate coord, const int distance) {
  const Coordinate result = MoveCoordinate(
      coord, Random_Pick(game::Direction::kNorth, kMaxRandomDirection),
      distance);

  const bool is_off_map = (result.packed() & kHighCoordMask) != 0;
  return is_off_map ? coord : result;
}

std::span<const int16_t> CellOffsetsUnder(const Coordinate coord,
                                          const int size) {
  // An object larger than two cells gets the whole 5x5 block around its cell.
  if (size > game::kCellWidthPixels * 2) {
    return kFiveByFiveBlock;
  }

  // Finding out which neighbours the image reaches is cheaper than redrawing a
  // cell for nothing.
  const auto [west, east] = ReachAlongAxis(coord.sub_x(), size);
  const auto [north, south] = ReachAlongAxis(coord.sub_y(), size);
  return base::At(kNeighbourLists,
                  NeighbourListIndex(west, east, north, south));
}

}  // namespace td
