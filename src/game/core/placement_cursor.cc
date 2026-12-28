#include "game/core/placement_cursor.h"

#include <algorithm>
#include <cstdint>
#include <span>

#include "base/point.h"
#include "base/rect.h"

namespace game {
namespace {

// The position nearest to `mouse` that a run of `size` cells can be centered
// on without leaving the `view_size` cells from `view_start`.
int KeepRunInView(const int mouse, const int size, const int view_start,
                  const int view_size) {
  const int center = size / 2;
  const int last_start = view_start + view_size - size;
  // Not std::clamp(), which needs last_start to be at or after view_start.
  return std::max(view_start, std::min(mouse - center, last_start)) + center;
}

}  // namespace

base::Rect CellOffsetBounds(const std::span<const int16_t> offsets,
                            const int map_width) {
  if (offsets.empty()) {
    return {};
  }
  int left = map_width;
  int top = map_width;
  int right = -map_width;
  int bottom = -map_width;
  for (const int offset : offsets) {
    // The cell one left of the object is offset -1, and one up and one right
    // of it 1 - map_width: the column is the remainder nearest to 0.
    const int half = map_width / 2;
    int column = (offset + half) % map_width;
    if (column < 0) {
      column += map_width;
    }
    column -= half;
    const int row = (offset - column) / map_width;
    left = std::min(left, column);
    right = std::max(right, column);
    top = std::min(top, row);
    bottom = std::max(bottom, row);
  }
  return base::Rect::FromCorners(left, top, right, bottom);
}

int CenteringOffset(const base::Rect& bounds, const int map_width) {
  const int column = bounds.x() + (bounds.width() / 2);
  const int row = bounds.y() + (bounds.height() / 2);
  return -((row * map_width) + column);
}

base::Point KeepInView(const base::Point mouse, const base::Rect& bounds,
                       const base::Rect& view) {
  return {KeepRunInView(mouse.x(), bounds.width(), view.x(), view.width()),
          KeepRunInView(mouse.y(), bounds.height(), view.y(), view.height())};
}

}  // namespace game
