/*
**	Command & Conquer Red Alert(tm)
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

#include "ra/core/coord.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/trig.h"
#include "game/core/cell_size.h"
#include "game/sim/direction.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/core/target.h"

namespace ra {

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
  free_slots.front() = kRefreshEol;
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
    const int center =
        game::kCellWidthPixels * position / game::kCellWidthLeptons;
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
      coord, RandomPick(game::Direction::kNorth, kMaxRandomDirection),
      distance);

  const bool is_off_map = (result.packed() & kHighCoordMask) != 0;
  return is_off_map ? coord : result;
}

int Distance(const base::Point a, const base::Point b) {
  const int dx = std::abs(a.x() - b.x());
  const int dy = std::abs(a.y() - b.y());
  return std::max(dx, dy) + (std::min(dx, dy) / 2);
}

int Distance(const Coordinate a, const Coordinate b) {
  return Distance(base::Point{a.x(), a.y()}, base::Point{b.x(), b.y()});
}

int Distance(const Target a, const Target b) {
  return Distance(a.AsCoordinate(), b.AsCoordinate());
}

std::span<const int16_t> OverlappedCellOffsets(const Coordinate coord,
                                               const base::Rect& rect) {
  static int16_t offsets[128];
  std::span<int16_t> free_slots(offsets);

  if (rect.IsValid()) {
    // The rect in world leptons. Each edge is a 16-bit lepton word, so a rect
    // reaching past the world's left or top edge wraps to a left or top beyond
    // its right or bottom, and the loops below find no cells.
    const int left = coord.x() + Pixel_To_Lepton(rect.x());
    const int top = coord.y() + Pixel_To_Lepton(rect.y());
    const int right = Lepton_Cell(left + Pixel_To_Lepton(rect.width() - 1));
    const int bottom = Lepton_Cell(top + Pixel_To_Lepton(rect.height() - 1));

    const int own_index = Cell::Containing(coord).index();
    for (int cell_y = Lepton_Cell(top); cell_y <= bottom; cell_y++) {
      for (int cell_x = Lepton_Cell(left); cell_x <= right; cell_x++) {
        const int offset = Cell::FromXY(cell_x, cell_y).index() - own_index;
        // A rect that covers more cells than fit is cut short, leaving room for
        // the terminator.
        if (offset != 0 && free_slots.size() > 1) {
          base::ConsumeFront(free_slots) = static_cast<int16_t>(offset);
        }
      }
    }
  }

  free_slots.front() = kRefreshEol;
  return offsets;
}

std::span<const int16_t> OverlappedCellOffsets(const Coordinate coord,
                                               const int size) {
  // An object larger than two cells gets the whole 5x5 block around its cell.
  //
  // TODO: VesselClass::Overlap_List() skips the first element to leave out the
  // object's own cell, which is not first here. So a vessel overlaps its own
  // cell but never the block's upper right corner, (+2, -2).
  if (size > game::kCellWidthPixels * 2) {
    return kFiveByFiveBlock;
  }

  // Finding out which neighbours the image reaches is cheaper than redrawing a
  // cell for nothing.
  const auto [west, east] = ReachAlongAxis(coord.sub_x(), size);
  const auto [north, south] = ReachAlongAxis(coord.sub_y(), size);
  const struct {
    bool is_reached;
    int16_t offset;
  } neighbours[] = {
      {west, -1},
      {east, 1},
      {north, -MAP_CELL_W},
      {south, MAP_CELL_W},
      {north && west, -MAP_CELL_W - 1},
      {north && east, -MAP_CELL_W + 1},
      {south && west, MAP_CELL_W - 1},
      {south && east, MAP_CELL_W + 1},
  };

  // The object's own cell, its eight neighbours and the terminator.
  static int16_t offsets[10];
  std::span<int16_t> free_slots(offsets);
  base::ConsumeFront(free_slots) = 0;
  for (const auto& [is_reached, offset] : neighbours) {
    if (is_reached) {
      base::ConsumeFront(free_slots) = offset;
    }
  }
  free_slots.front() = kRefreshEol;
  return offsets;
}

std::span<const int16_t> OffsetsIn(const std::span<const int16_t> list) {
  const auto end = std::ranges::find(list, kRefreshEol);
  return list.first(base::ToSize(end - list.begin()));
}

std::vector<int16_t> CopyOffsetList(const std::span<const int16_t> list) {
  const std::span<const int16_t> offsets = OffsetsIn(list);
  return {offsets.begin(), offsets.end()};
}

}  // namespace ra
