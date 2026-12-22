// The lists of cells that an object stands on or its image covers.

#ifndef CNC_RED_ALERT_RA_CORE_CELL_OFFSET_LIST_H_
#define CNC_RED_ALERT_RA_CORE_CELL_OFFSET_LIST_H_

#include <cstdint>

#include "absl/container/inlined_vector.h"

namespace ra {

// Differences between cell indices (MAP_CELL_W is one row down), relative to
// the cell an object stands in. Cell::Offset() applies them.
//
// The inline capacity is the 5x5 block of cells that a large object gets, so
// only help text and the editor's map templates allocate.
using CellOffsetList = absl::InlinedVector<int16_t, 25>;

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_CORE_CELL_OFFSET_LIST_H_
