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

/* $Header: /CounterStrike/MAP.CPP 3     3/14/97 5:15p Joe_b $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : MAP.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : September 10, 1993 *
 *                                                                                             *
 *                  Last Update : October 5, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * MapClass::Base_Region -- Finds the owner and base zone for
 *specified cell.                * MapClass::Cell_Region -- Determines the
 *region from a specified cell number.              * MapClass::Cell_Threat --
 *Gets a houses threat value for a cell                            *
 *   MapClass::Close_Object -- Finds a clickable close object to the specified
 *coordinate.     * MapClass::Destroy_Bridge_At -- Destroyes the bridge at
 *location specified.                * MapClass::Detach -- Remove specified
 *object from map references.                          * MapClass::In_Radar --
 *Is specified cell in the radar map?                                 *
 *   MapClass::Init -- clears all cells * MapClass::Intact_Bridge_Count --
 *Determine the number of intact bridges.                  * MapClass::Logic --
 *Handles map related logic functions.                                   *
 *   MapClass::Nearby_Location -- Finds a generally clear location near a
 *specified cell.      * MapClass::One_Time -- Performs special one time
 *initializations for the map.              * MapClass::Overlap_Down -- computes
 *& marks object's overlap cells                         * MapClass::Overlap_Up
 *-- Computes & clears object's overlap cells                          *
 *   MapClass::Overpass -- Performs any final cleanup to a freshly constructed
 *map.            * MapClass::Pick_Up -- Removes specified object from the map.
 ** MapClass::Place_Down -- Places the specified object onto the map. *
 *   MapClass::Place_Random_Crate -- Places a crate at random location on map. *
 *   MapClass::Read_Binary -- Reads the binary data from the straw specified. *
 *   MapClass::Remove_Crate -- Remove a crate from the specified cell. *
 *   MapClass::Set_Map_Dimensions -- Initialize the map. * MapClass::Sight_From
 *-- Mark as visible the cells within a specified radius.              *
 *   MapClass::Validate -- validates every cell on the map *
 *   MapClass::Write_Binary -- Pipes the map template data to the destination
 *specified.       * MapClass::Zone_Reset -- Resets all zone numbers to match
 *the map.                         * MapClass::Zone_Span -- Flood fills the
 *specified zone from the cell origin.               *
 *   MapClass::Pick_Random_Location -- Picks a random location on the map. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/map/map.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <new>
#include <span>
#include <vector>

#include "base/array.h"
#include "base/buffer.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "engine/codec/block_codec.h"
#include "engine/codec/lcw_sink.h"
#include "engine/codec/lcw_source.h"
#include "engine/gfx/tile.h"
#include "engine/stream/byte_sink.h"
#include "engine/stream/byte_source.h"
#include "game/core/cell_size.h"
#include "game/core/game_clock.h"
#include "game/sim/enums.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/ai/trigger.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/core/special_flags.h"
#include "ra/core/target.h"
#include "ra/data/rules.h"
#include "ra/editor/mapedit.h"
#include "ra/map/display.h"
#include "ra/map/gscreen.h"
#include "ra/map/layer.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/anim.h"
#include "ra/objects/techno.h"
#include "ra/objects/template.h"
#include "ra/objects/tracker.h"
#include "ra/objects/type.h"

namespace ra {

#define MCW MAP_CELL_W
const int MapClass::RadiusOffset[] = {
    /* 0  */ 0,
    /* 1  */ (-MCW * 1) - 1,
    (-MCW * 1) + 0,
    (-MCW * 1) + 1,
    -1,
    1,
    (MCW * 1) - 1,
    (MCW * 1) + 0,
    (MCW * 1) + 1,
    /* 2  */ (-MCW * 2) - 1,
    (-MCW * 2) + 0,
    (-MCW * 2) + 1,
    (-MCW * 1) - 2,
    (-MCW * 1) + 2,
    -2,
    2,
    (MCW * 1) - 2,
    (MCW * 1) + 2,
    (MCW * 2) - 1,
    (MCW * 2) + 0,
    (MCW * 2) + 1,
    /* 3  */ (-MCW * 3) - 1,
    (-MCW * 3) + 0,
    (-MCW * 3) + 1,
    (-MCW * 2) - 2,
    (-MCW * 2) + 2,
    (-MCW * 1) - 3,
    (-MCW * 1) + 3,
    -3,
    3,
    (MCW * 1) - 3,
    (MCW * 1) + 3,
    (MCW * 2) - 2,
    (MCW * 2) + 2,
    (MCW * 3) - 1,
    (MCW * 3) + 0,
    (MCW * 3) + 1,
    /* 4  */ (-MCW * 4) - 1,
    (-MCW * 4) + 0,
    (-MCW * 4) + 1,
    (-MCW * 3) - 3,
    (-MCW * 3) - 2,
    (-MCW * 3) + 2,
    (-MCW * 3) + 3,
    (-MCW * 2) - 3,
    (-MCW * 2) + 3,
    (-MCW * 1) - 4,
    (-MCW * 1) + 4,
    -4,
    4,
    (MCW * 1) - 4,
    (MCW * 1) + 4,
    (MCW * 2) - 3,
    (MCW * 2) + 3,
    (MCW * 3) - 3,
    (MCW * 3) - 2,
    (MCW * 3) + 2,
    (MCW * 3) + 3,
    (MCW * 4) - 1,
    (MCW * 4) + 0,
    (MCW * 4) + 1,
    /* 5  */ (-MCW * 5) - 1,
    (-MCW * 5) + 0,
    (-MCW * 5) + 1,
    (-MCW * 4) - 3,
    (-MCW * 4) - 2,
    (-MCW * 4) + 2,
    (-MCW * 4) + 3,
    (-MCW * 3) - 4,
    (-MCW * 3) + 4,
    (-MCW * 2) - 4,
    (-MCW * 2) + 4,
    (-MCW * 1) - 5,
    (-MCW * 1) + 5,
    -5,
    5,
    (MCW * 1) - 5,
    (MCW * 1) + 5,
    (MCW * 2) - 4,
    (MCW * 2) + 4,
    (MCW * 3) - 4,
    (MCW * 3) + 4,
    (MCW * 4) - 3,
    (MCW * 4) - 2,
    (MCW * 4) + 2,
    (MCW * 4) + 3,
    (MCW * 5) - 1,
    (MCW * 5) + 0,
    (MCW * 5) + 1,
    /* 6  */ (-MCW * 6) - 1,
    (-MCW * 6) + 0,
    (-MCW * 6) + 1,
    (-MCW * 5) - 3,
    (-MCW * 5) - 2,
    (-MCW * 5) + 2,
    (-MCW * 5) + 3,
    (-MCW * 4) - 4,
    (-MCW * 4) + 4,
    (-MCW * 3) - 5,
    (-MCW * 3) + 5,
    (-MCW * 2) - 5,
    (-MCW * 2) + 5,
    (-MCW * 1) - 6,
    (-MCW * 1) + 6,
    -6,
    6,
    (MCW * 1) - 6,
    (MCW * 1) + 6,
    (MCW * 2) - 5,
    (MCW * 2) + 5,
    (MCW * 3) - 5,
    (MCW * 3) + 5,
    (MCW * 4) - 4,
    (MCW * 4) + 4,
    (MCW * 5) - 3,
    (MCW * 5) - 2,
    (MCW * 5) + 2,
    (MCW * 5) + 3,
    (MCW * 6) - 1,
    (MCW * 6) + 0,
    (MCW * 6) + 1,
    /* 7  */ (-MCW * 7) - 1,
    (-MCW * 7) + 0,
    (-MCW * 7) + 1,
    (-MCW * 6) - 3,
    (-MCW * 6) - 2,
    (-MCW * 6) + 2,
    (-MCW * 6) + 3,
    (-MCW * 5) - 5,
    (-MCW * 5) - 4,
    (-MCW * 5) + 4,
    (-MCW * 5) + 5,
    (-MCW * 4) - 5,
    (-MCW * 4) + 5,
    (-MCW * 3) - 6,
    (-MCW * 3) + 6,
    (-MCW * 2) - 6,
    (-MCW * 2) + 6,
    (-MCW * 1) - 7,
    (-MCW * 1) + 7,
    -7,
    7,
    (MCW * 1) - 7,
    (MCW * 1) + 7,
    (MCW * 2) - 6,
    (MCW * 2) + 6,
    (MCW * 3) - 6,
    (MCW * 3) + 6,
    (MCW * 4) - 5,
    (MCW * 4) + 5,
    (MCW * 5) - 5,
    (MCW * 5) - 4,
    (MCW * 5) + 4,
    (MCW * 5) + 5,
    (MCW * 6) - 3,
    (MCW * 6) - 2,
    (MCW * 6) + 2,
    (MCW * 6) + 3,
    (MCW * 7) - 1,
    (MCW * 7) + 0,
    (MCW * 7) + 1,
    /* 8  */ (-MCW * 8) - 1,
    (-MCW * 8) + 0,
    (-MCW * 8) + 1,
    (-MCW * 7) - 3,
    (-MCW * 7) - 2,
    (-MCW * 7) + 2,
    (-MCW * 7) + 3,
    (-MCW * 6) - 5,
    (-MCW * 6) - 4,
    (-MCW * 6) + 4,
    (-MCW * 6) + 5,
    (-MCW * 5) - 6,
    (-MCW * 5) + 6,
    (-MCW * 4) - 6,
    (-MCW * 4) + 6,
    (-MCW * 3) - 7,
    (-MCW * 3) + 7,
    (-MCW * 2) - 7,
    (-MCW * 2) + 7,
    (-MCW * 1) - 8,
    (-MCW * 1) + 8,
    -8,
    8,
    (MCW * 1) - 8,
    (MCW * 1) + 8,
    (MCW * 2) - 7,
    (MCW * 2) + 7,
    (MCW * 3) - 7,
    (MCW * 3) + 7,
    (MCW * 4) - 6,
    (MCW * 4) + 6,
    (MCW * 5) - 6,
    (MCW * 5) + 6,
    (MCW * 6) - 5,
    (MCW * 6) - 4,
    (MCW * 6) + 4,
    (MCW * 6) + 5,
    (MCW * 7) - 3,
    (MCW * 7) - 2,
    (MCW * 7) + 2,
    (MCW * 7) + 3,
    (MCW * 8) - 1,
    (MCW * 8) + 0,
    (MCW * 8) + 1,
    /* 9  */ (-MCW * 9) - 1,
    (-MCW * 9) + 0,
    (-MCW * 9) + 1,
    (-MCW * 8) - 3,
    (-MCW * 8) - 2,
    (-MCW * 8) + 2,
    (-MCW * 8) + 3,
    (-MCW * 7) - 5,
    (-MCW * 7) - 4,
    (-MCW * 7) + 4,
    (-MCW * 7) + 5,
    (-MCW * 6) - 6,
    (-MCW * 6) + 6,
    (-MCW * 5) - 7,
    (-MCW * 5) + 7,
    (-MCW * 4) - 7,
    (-MCW * 4) + 7,
    (-MCW * 3) - 8,
    (-MCW * 3) + 8,
    (-MCW * 2) - 8,
    (-MCW * 2) + 8,
    (-MCW * 1) - 9,
    (-MCW * 1) + 9,
    -9,
    9,
    (MCW * 1) - 9,
    (MCW * 1) + 9,
    (MCW * 2) - 8,
    (MCW * 2) + 8,
    (MCW * 3) - 8,
    (MCW * 3) + 8,
    (MCW * 4) - 7,
    (MCW * 4) + 7,
    (MCW * 5) - 7,
    (MCW * 5) + 7,
    (MCW * 6) - 6,
    (MCW * 6) + 6,
    (MCW * 7) - 5,
    (MCW * 7) - 4,
    (MCW * 7) + 4,
    (MCW * 7) + 5,
    (MCW * 8) - 3,
    (MCW * 8) - 2,
    (MCW * 8) + 2,
    (MCW * 8) + 3,
    (MCW * 9) - 1,
    (MCW * 9) + 0,
    (MCW * 9) + 1,
    /* 10 */ (-MCW * 10) - 1,
    (-MCW * 10) + 0,
    (-MCW * 10) + 1,
    (-MCW * 9) - 3,
    (-MCW * 9) - 2,
    (-MCW * 9) + 2,
    (-MCW * 9) + 3,
    (-MCW * 8) - 5,
    (-MCW * 8) - 4,
    (-MCW * 8) + 4,
    (-MCW * 8) + 5,
    (-MCW * 7) - 7,
    (-MCW * 7) - 6,
    (-MCW * 7) + 6,
    (-MCW * 7) + 7,
    (-MCW * 6) - 7,
    (-MCW * 6) + 7,
    (-MCW * 5) - 8,
    (-MCW * 5) + 8,
    (-MCW * 4) - 8,
    (-MCW * 4) + 8,
    (-MCW * 3) - 9,
    (-MCW * 3) + 9,
    (-MCW * 2) - 9,
    (-MCW * 2) + 9,
    (-MCW * 1) - 10,
    (-MCW * 1) + 10,
    -10,
    10,
    (MCW * 1) - 10,
    (MCW * 1) + 10,
    (MCW * 2) - 9,
    (MCW * 2) + 9,
    (MCW * 3) - 9,
    (MCW * 3) + 9,
    (MCW * 4) - 8,
    (MCW * 4) + 8,
    (MCW * 5) - 8,
    (MCW * 5) + 8,
    (MCW * 6) - 7,
    (MCW * 6) + 7,
    (MCW * 7) - 7,
    (MCW * 7) - 6,
    (MCW * 7) + 6,
    (MCW * 7) + 7,
    (MCW * 8) - 5,
    (MCW * 8) - 4,
    (MCW * 8) + 4,
    (MCW * 8) + 5,
    (MCW * 9) - 3,
    (MCW * 9) - 2,
    (MCW * 9) + 2,
    (MCW * 9) + 3,
    (MCW * 10) - 1,
    (MCW * 10) + 0,
    (MCW * 10) + 1,
};

const int MapClass::RadiusCount[11] = {1,   9,   21,  37,  61, 89,
                                       121, 161, 205, 253, 309};

/***********************************************************************************************
 * MapClass::One_Time -- Performs special one time initializations for the map.
 **
 *                                                                                             *
 *    This routine is used by the game initialization function in order to
 *perform any one     * time initializations required for the map. This includes
 *allocation of the map and       * setting up its default dimensions. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This routine MUST be called once and only once. *
 *                                                                                             *
 * HISTORY: * 05/31/1994 JLB : Created. * 12/01/1994 BR : Added CellTriggers
 *initialization                                         *
 *=============================================================================================*/
void MapClass::One_Time() {
  GScreenClass::One_Time();

  XSize = MAP_CELL_W;
  YSize = MAP_CELL_H;
  Size = XSize * YSize;

  /*
  **	Allocate the cell array.
  */
  Alloc_Cells();
}

/***********************************************************************************************
 * MapClass::Init_Clear -- clears the map & buffers to a known state *
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 03/17/1995 BRR : Created. *
 *=============================================================================================*/
void MapClass::Init_Clear() {
  GScreenClass::Init_Clear();
  Init_Cells();
  scenario_area_.reset();
  TiberiumScan = Cell{};
  TiberiumGrowthCount = 0;
  TiberiumGrowthExcess = 0;
  TiberiumSpreadCount = 0;
  TiberiumSpreadExcess = 0;
  for (int index = 0; index < std::ssize(Crates); index++) {
    base::At(Crates, index).Init();
  }
}

/***********************************************************************************************
 * MapClass::Alloc_Cells -- allocates the cell array *
 *                                                                                             *
 * Called during One_Time to size the constructed cell array. Saved games
 *reuse that array and initialize its cells before restoring their fields. *
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 03/17/1995 BRR : Created. *
 *=============================================================================================*/
// A new vector rather than resize(): a cell cannot be moved, since its ID is
// its position in the array. Init_Cells() rebuilds every cell afterwards.
void MapClass::Alloc_Cells() {
  cells_ = std::vector<CellClass>(base::ToSize(Size));
}

/***********************************************************************************************
 * MapClass::Free_Cells -- frees the cell array *
 *                                                                                             *
 * Releases the cell array when the map no longer needs its storage. *
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 03/17/1995 BRR : Created. *
 *=============================================================================================*/
void MapClass::Free_Cells() { cells_.clear(); }

/***********************************************************************************************
 * MapClass::Init_Cells -- Initializes the cell array to a fresh state. *
 *                                                                                             *
 * This routine is used by Init_Clear to set the cells to a known state; it's
 *also used by     * the Load_Game routine to init all cells before loading a
 *set of cells from disk, so it      * needs to be called separately from the
 *other Init_xxx() routines.                           *
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 03/17/1995 BRR : Created. *
 *=============================================================================================*/
void MapClass::Init_Cells() {
  TotalValue = 0;
  for (int index = 0; index < MAP_CELL_TOTAL; index++) {
    new (&base::At(cells_, index)) CellClass;
  }
}

/***********************************************************************************************
 * MapClass::Set_Map_Dimensions -- Set map dimensions. *
 *                                                                                             *
 *    This routine is used to set the legal limits and position of the * map as
 *it relates to the overall map array. Typically, this is * called by the
 *scenario loading code.                                                     *
 *                                                                                             *
 * INPUT:   x,y   -- The X and Y coordinate of the "upper left" corner * of the
 *map.                                                               *
 *                                                                                             *
 *          w,h   -- The width and height of the legal map. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/14/1994 JLB : Created. *
 *=============================================================================================*/
void MapClass::Set_Map_Dimensions(int x, int y, int w, int h) {
  MapCellX = x;
  MapCellY = y;
  MapCellWidth = w;
  MapCellHeight = h;
}

void MapClass::ToggleWidenedArea() {
  constexpr base::Rect kWholeMap{1, 1, MAP_CELL_W - 2, MAP_CELL_H - 2};
  // Not the radar's version, which also moves the radar.
  const auto set_area = [this](const base::Rect& area) {
    MapClass::Set_Map_Dimensions(area.x(), area.y(), area.width(),
                                 area.height());
  };
  const base::Rect area{MapCellX, MapCellY, MapCellWidth, MapCellHeight};
  // The scenario editor can resize a map that is widened. Its new area is then
  // the one to come back to.
  if (area != kWholeMap) {
    scenario_area_ = area;
    set_area(kWholeMap);
  } else if (scenario_area_.has_value()) {
    set_area(*scenario_area_);
    scenario_area_.reset();
  }
}

/***********************************************************************************************
 * MapClass::Sight_From -- Mark as visible the cells within a specified radius.
 **
 *                                                                                             *
 *    This routine is used to reveal the cells around a specific location. *
 *    Typically, as a unit moves or is deployed, this routine will be * called.
 *Since it deals with MANY cells, it needs to be extremely * fast. *
 *                                                                                             *
 * INPUT:   cell     -- The coordinate that the sighting originates from. *
 *                                                                                             *
 *          sightrange-- The distance in cells that sighting extends. *
 *                                                                                             *
 *          incremental-- Is this an incremental sighting. In other * words, has
 *this function been called before where                      * the center
 *coordinate is no more than one cell                         * distant from the
 *last time?                                            *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/19/1992 JLB : Created. * 03/08/1994 JLB : Updated to use sight
 *table and incremental flag.                         * 05/18/1994 JLB :
 *Converted to member function.                                            *
 *=============================================================================================*/
void MapClass::Sight_From(Cell cell, int sightrange, HouseClass* house,
                          bool incremental) {
  /*
  **	Units that are off-map cannot sight.
  */
  if (!In_Radar(cell)) {
    return;
  }
  if (!sightrange || sightrange > 10) {
    return;
  }

  /*
  **	Determine logical cell coordinate for center scan point.
  */
  const int xx = cell.x();  // Center cell X coordinate (bounds checking).

  /*
  **	Incremental scans only scan the outer rings. Full scans
  **	scan all internal cells as well.
  */
  int count = base::At(
      RadiusCount, sightrange);  // Counter for number of offsets to process.
  std::span<const int> ptr(RadiusOffset);  // Offset pointer.
  if (incremental && (sightrange > 2)) {
    ptr = ptr.subspan(base::ToSize(base::At(RadiusCount, sightrange - 3)));
    count -= base::At(RadiusCount, sightrange - 3);
  }

  /*
  **	Process all offsets required for the desired scan.
  */
  while (count--) {
    const Cell newcell =
        cell.Offset(base::ConsumeFront(ptr));  // New cell with offset.

    /*
    **	Determine if the map edge has been wrapped. If so,
    **	then don't process the cell.
    */
    if (static_cast<unsigned>(newcell.index()) >= MAP_CELL_TOTAL) {
      continue;
    }
    int xdiff =
        newcell.x() - xx;  // New cell's X coordinate distance from center.
    xdiff = std::abs(xdiff);
    if (xdiff > sightrange) {
      continue;
    }
    if (Distance(newcell.Center(), cell.Center()) >
        sightrange * game::kCellWidthLeptons) {
      continue;
    }

    /*
    **	Map the cell. For incremental scans, then update
    **	adjacent cells as well. For full scans, just update
    **	the cell itself.
    */
    if (!(*this).at(newcell).IsMapped) {
      TheMap().Map_Cell(newcell, house);
    }
  }
}

/***********************************************************************************************
 * MapClass::Jam_From -- Mark as jammed the cells within a specified radius. *
 *                                                                                             *
 *    This routine is used to jam the cells around a specific location. *
 *    Typically, as a gap generator structure is created, this routine will be *
 *    called. Since it deals with MANY cells, it needs to be extremely * fast. *
 *                                                                                             *
 * INPUT:   cell     -- The coordinate that the jamming originates from. *
 *                                                                                             *
 *          jamrange -- The distance in cells that jamming extends. *
 *                                                                                             *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/09/1995 BWG : Created. *
 *=============================================================================================*/
void MapClass::Jam_From(Cell cell, int jamrange, HouseClass* house) {
  /*
  **	Units that are off-map cannot jam.
  */
  if (!jamrange || jamrange > TheRules().GapShroudRadius) {
    return;
  }

  /*
  **	Determine logical cell coordinate for center scan point.
  */
  const int xx = cell.x();  // Center cell X coordinate (bounds checking).

  /*
  **	Incremental scans only scan the outer rings. Full scans
  **	scan all internal cells as well.
  */
  int count = base::At(RadiusCount,
                       jamrange);  // Counter for number of offsets to process.
  std::span<const int> ptr(RadiusOffset);  // Offset pointer.

  /*
  **	Process all offsets required for the desired scan.
  */
  while (count--) {
    const Cell newcell =
        cell.Offset(base::ConsumeFront(ptr));  // New cell with offset.

    /*
    **	Determine if the map edge has been wrapped. If so,
    **	then don't process the cell.
    */
    if (static_cast<unsigned>(newcell.index()) >= MAP_CELL_TOTAL) {
      continue;
    }
    int xdiff =
        newcell.x() - xx;  // New cell's X coordinate distance from center.
    xdiff = std::abs(xdiff);
    if (xdiff > jamrange) {
      continue;
    }
    if (Distance(newcell.Center(), cell.Center()) >
        jamrange * game::kCellWidthLeptons) {
      continue;
    }

    /*
    **	Jam the cell. For incremental scans, then update
    **	adjacent cells as well. For full scans, just update
    **	the cell itself.
    */
    TheMap().Jam_Cell(newcell, house /*KO, false*/);
  }

  //	PlayerPtr->IsToLook = true;
  if (!house->IsPlayerControl) {
    MapEditClass::Constrained_Look(
        cell.Center(), TheRules().GapShroudRadius * game::kCellWidthLeptons);
  }
}

/***********************************************************************************************
 * MapClass::UnJam_From -- Remove jamming on the cells within a specified
 *radius.              *
 *                                                                                             *
 *    This routine is used to jam the cells around a specific location. *
 *    Typically, as a gap generator structure is created, this routine will be *
 *    called. Since it deals with MANY cells, it needs to be extremely * fast. *
 *                                                                                             *
 * INPUT:   cell     -- The coordinate that the jamming originates from. *
 *                                                                                             *
 *          jamrange -- The distance in cells that jamming extends. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/09/1995 BWG : Created. *
 *=============================================================================================*/
void MapClass::UnJam_From(Cell cell, int jamrange, HouseClass* house) {
  /*
  **	Units that are off-map cannot jam.
  */
  if (!jamrange || jamrange > TheRules().GapShroudRadius) {
    return;
  }

  /*
  **	Determine logical cell coordinate for center scan point.
  */
  const int xx = cell.x();  // Center cell X coordinate (bounds checking).

  /*
  **	Incremental scans only scan the outer rings. Full scans
  **	scan all internal cells as well.
  */
  int count = base::At(RadiusCount,
                       jamrange);  // Counter for number of offsets to process.
  std::span<const int> ptr(RadiusOffset);  // Offset pointer.

  /*
  **	Process all offsets required for the desired scan.
  */
  while (count--) {
    const Cell newcell =
        cell.Offset(base::ConsumeFront(ptr));  // New cell with offset.

    /*
    **	Determine if the map edge has been wrapped. If so,
    **	then don't process the cell.
    */
    if (static_cast<unsigned>(newcell.index()) >= MAP_CELL_TOTAL) {
      continue;
    }
    int xdiff =
        newcell.x() - xx;  // New cell's X coordinate distance from center.
    xdiff = std::abs(xdiff);
    if (xdiff > jamrange) {
      continue;
    }
    if (Distance(newcell.Center(), cell.Center()) >
        jamrange * game::kCellWidthLeptons) {
      continue;
    }

    /*
    **	Jam the cell. For incremental scans, then update
    **	adjacent cells as well. For full scans, just update
    **	the cell itself.
    */
    TheMap().UnJam_Cell(newcell, house);
  }
}

/***********************************************************************************************
 * MapClass::In_Radar -- Is specified cell in the radar map? *
 *                                                                                             *
 *    This determines if the specified cell can be within the navigable * bounds
 *of the map. Technically, this means, any cell that can be * scanned by radar.
 *If a cell returns false from this function, then                       * the
 *player could never move to or pass over this cell. *
 *                                                                                             *
 * INPUT:   cell  -- The cell to examine. *
 *                                                                                             *
 * OUTPUT:  bool; Is this cell possible to be displayed on radar? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/07/1992 JLB : Created. * 04/30/1994 JLB : Converted to member
 *function.                                            * 05/01/1994 JLB :
 *Speeded up.                                                              *
 *=============================================================================================*/
bool MapClass::In_Radar(Cell cell) const {
  /*
  **	If the cell value is WAY out of range, then it obviously can't be part
  *of the game *	playfield.
  */
  if (cell.index() < 0 || cell.index() >= MAP_CELL_TOTAL) {
    return false;
  }
  return base::Rect{MapCellX, MapCellY, MapCellWidth, MapCellHeight}.Contains(
      cell.x(), cell.y());
}

/***********************************************************************************************
 * MapClass::Place_Down -- Places the specified object onto the map. *
 *                                                                                             *
 *    This routine is used to place an object onto the map. It updates the
 *"occupier" of the   * cells that this object covers. The cells are determined
 *from the Occupy_List function    * provided by the object. Only one cell can
 *have an occupier and this routine is the only  * place that sets this
 *condition.                                                          *
 *                                                                                             *
 * INPUT:   cell     -- The cell to base object occupation around. *
 *                                                                                             *
 *          object   -- The object to place onto the map. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/31/1994 JLB : Created. *
 *=============================================================================================*/
void MapClass::Place_Down(Cell cell, ObjectClass* object) {
  if (!object) {
    return;
  }

  if (object->Class_Of().IsFootprint &&
      object->In_Which_Layer() == LAYER_GROUND) {
    int16_t xlist[32];
    List_Copy(object->Occupy_List(), std::ssize(xlist), xlist);
    std::span<const int16_t> list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Occupy_Down(object);
        (*this).at(newcell).Recalc_Attributes();
        (*this).at(newcell).Redraw_Objects();
      }
    }

    List_Copy(object->Overlap_List(), std::ssize(xlist), xlist);
    list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Overlap_Down(object);
        (*this).at(newcell).Redraw_Objects();
      }
    }
  }
}

/***********************************************************************************************
 * MapClass::Pick_Up -- Removes specified object from the map. *
 *                                                                                             *
 *    The object specified is removed from the map by this routine. This will
 *remove the       * occupation flag for all the cells that the object covers.
 *The cells that are covered     * are determined from the Occupy_List function.
 **
 *                                                                                             *
 * INPUT:   cell     -- The cell that the object is centered about. *
 *                                                                                             *
 *          object   -- Pointer to the object that will be removed. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/31/1994 JLB : Created. *
 *=============================================================================================*/
void MapClass::Pick_Up(Cell cell, ObjectClass* object) {
  if (!object) {
    return;
  }

  if (object->Class_Of().IsFootprint &&
      object->In_Which_Layer() == LAYER_GROUND) {
    int16_t xlist[32];
    List_Copy(object->Occupy_List(), std::ssize(xlist), xlist);
    std::span<const int16_t> list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Occupy_Up(object);
        (*this).at(newcell).Recalc_Attributes();
        (*this).at(newcell).Redraw_Objects();
      }
    }

    List_Copy(object->Overlap_List(), std::ssize(xlist), xlist);
    list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Overlap_Up(object);
        (*this).at(newcell).Redraw_Objects();
      }
    }
  }
}

/***********************************************************************************************
 * MapClass::Overlap_Down -- computes & marks object's overlap cells *
 *                                                                                             *
 * This routine is just like Place_Down, but it doesn't mark the cell's
 *Occupier.              * This routine is used to implement MARK_OVERLAP_DOWN,
 *which is useful for changing           * an object's render size, but not its
 *logical size (ie when it's selected or an              * animation is attached
 *to it).                                                               *
 *                                                                                             *
 * INPUT: * cell -- The cell to base object overlap around. * object   -- The
 *object to place onto the map.                                            *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 07/12/1995 BRR : Created. *
 *=============================================================================================*/
void MapClass::Overlap_Down(Cell cell, ObjectClass* object) {
  if (!object) {
    return;
  }

  if (object->Class_Of().IsFootprint &&
      object->In_Which_Layer() == LAYER_GROUND) {
    int16_t xlist[32];
    List_Copy(object->Overlap_List(), std::ssize(xlist), xlist);
    std::span<const int16_t> list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Overlap_Down(object);
        (*this).at(newcell).Redraw_Objects();
      }
    }
  }
}

/***********************************************************************************************
 * MapClass::Overlap_Up -- Computes & clears object's overlap cells *
 *                                                                                             *
 * This routine is just like Pick_Up, but it doesn't mark the cell's Occupier. *
 * This routine is used to implement MARK_OVERLAP_UP, which is useful for
 *changing             * an object's render size, but not its logical size (ie
 *when it's selected or an              * animation is attached to it). *
 *                                                                                             *
 * INPUT: * cell -- The cell to base object overlap around. * object   -- The
 *object to place onto the map.                                            *
 *                                                                                             *
 * OUTPUT: * none. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 07/12/1995 BRR : Created. *
 *=============================================================================================*/
void MapClass::Overlap_Up(Cell cell, ObjectClass* object) {
  if (!object) {
    return;
  }

  if (object->Class_Of().IsFootprint &&
      object->In_Which_Layer() == LAYER_GROUND) {
    int16_t xlist[32];
    List_Copy(object->Overlap_List(), std::ssize(xlist), xlist);
    std::span<const int16_t> list = xlist;
    while (list.front() != kRefreshEol) {
      const Cell newcell = cell.Offset(base::ConsumeFront(list));
      if (static_cast<unsigned>(newcell.index()) < MAP_CELL_TOTAL) {
        (*this).at(newcell).Overlap_Up(object);
        (*this).at(newcell).Redraw_Objects();
      }
    }
  }
}

/***********************************************************************************************
 * MapClass::Overpass -- Performs any final cleanup to a freshly constructed
 *map.              *
 *                                                                                             *
 *    This routine will clean up anything necessary with the presumption that
 *the map has      * been freshly created. Such things to clean up include
 *various tiberium concentrations.   *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the total credit value of the tiberium on the map. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/19/1994 JLB : Created. * 02/13/1995 JLB : Returns total
 *tiberium worth.                                            * 02/15/1995 JLB :
 *Optimal scan.                                                            *
 *=============================================================================================*/
int32_t MapClass::Overpass() {
  int32_t value = 0;

  /*
  **	Smooth out Tiberium. Cells that are not surrounded by other tiberium
  **	will be reduced in density.
  */
  for (int y = 0; y < MapCellHeight; y++) {
    for (int x = 0; x < MapCellWidth; x++) {
      const Cell cell =
          Cell::FromIndex(((MapCellY + y) * MAP_CELL_W) + (MapCellX + x));
      value += (*this).at(cell).Tiberium_Adjust(true);
      (*this).at(cell).Recalc_Attributes();
    }
  }
  return value;
}

/***********************************************************************************************
 * MapClass::Write_Binary -- Pipes the map template data to the destination
 *specified.         *
 *                                                                                             *
 *    This stores the template data from the map to the output pipe specified.
 *The template    * data consists of the template type number and template icon
 *number for every cell on     * the map. The output is organized in such a way
 *so as to get maximum compression.         *
 *                                                                                             *
 * INPUT:   pipe  -- Reference to the output pipe that will receive the map
 *template data.     *
 *                                                                                             *
 * OUTPUT:  bool; Did every byte reach the end of the pipe? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/03/1996 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Write_Binary(ByteSink& pipe) {
  LcwSink comp(CodecMode::kCompress, pipe);

  for (int i = 0; i < MAP_CELL_TOTAL; i++) {
    comp.WriteObject(base::At(cells_, i).TType);
  }

  for (int i = 0; i < MAP_CELL_TOTAL; i++) {
    comp.WriteObject(base::At(cells_, i).TIcon);
  }

  return comp.Finish();
}

/***********************************************************************************************
 * MapClass::Read_Binary -- Reads the binary data from the straw specified. *
 *                                                                                             *
 *    This routine will retrieve the map template data from the straw specified.
 **
 *                                                                                             *
 * INPUT:   straw -- Reference to the straw that will supply the map template
 *data.            *
 *                                                                                             *
 * OUTPUT:  bool; Was the template data retrieved? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/03/1996 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Read_Binary(ByteSource& straw) {
  LcwSource decomp(CodecMode::kDecompress, straw);

  switch (TheWorld().new_ini_format()) {
    default:
      for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
        const Cell cell = Cell::FromIndex(cell_index);
        decomp.ReadObject((*this).at(cell).TType);
      }
      for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
        const Cell cell = Cell::FromIndex(cell_index);
        decomp.ReadObject((*this).at(cell).TIcon);
        (*this).at(cell).Recalc_Attributes();
      }
      break;

    case 0:
    case 1:
    case 2:
      for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
        const Cell cell = Cell::FromIndex(cell_index);
        decomp.ReadObject((*this).at(cell).TType);
        decomp.ReadObject((*this).at(cell).TIcon);
        (*this).at(cell).Recalc_Attributes();
      }
      break;
  }
  return true;
}

/***********************************************************************************************
 * MapClass::Logic -- Handles map related logic functions. *
 *                                                                                             *
 *    Manages tiberium growth and spread. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/11/1995 JLB : Created. * 07/09/1995 JLB : Handles two
 *directional scan.                                            * 08/01/1995 JLB
 *: Gives stronger weight to blossom trees.                                  *
 *=============================================================================================*/
void MapClass::Logic() {
  /*
  **	Crate regeneration is handled here.
  */
  if (TheSession().Type != GAME_NORMAL && TheSession().Options.Goodies) {
    /*
    **	Find any crate that has expired and then regenerate it at a new
    **	spot.
    */
    for (int index = 0; index < std::ssize(Crates); index++) {
      if (base::At(Crates, index).Is_Expired()) {
        base::At(Crates, index).Remove_It();
        Place_Random_Crate();
      }
    }
  }

  /*
  **	Bail early if there is no allowed growth or spread of Tiberium.
  */
  if (!TheRules().IsTGrowth && !TheRules().IsTSpread) {
    return;
  }

  /*
  **	Scan another block of the map in order to accumulate the potential
  **	Tiberium cells that can grow or spread.
  */
  int subcount = MAP_CELL_TOTAL / (TheRules().GrowthRate * kTicksPerMinute);
  subcount = std::max(subcount, 1);
  int index = 0;
  for (index = TiberiumScan.index(); index < MAP_CELL_TOTAL; index++) {
    const Cell cell = Cell::FromIndex(index);
    if (In_Radar(cell)) {
      const CellClass* ptr = &(*this).at(cell);

      /*
      **	Tiberium cells can grow.
      */
      if (ptr->Can_Tiberium_Grow()) {
        /*
        **	Either replace an existing recorded cell value or add the new
        *cell value to *	the list.
        */
        if (RandomPick(0, TiberiumGrowthExcess) <= TiberiumGrowthCount) {
          if (TiberiumGrowthCount < std::ssize(TiberiumGrowth)) {
            base::At(TiberiumGrowth, TiberiumGrowthCount++) = cell;
          } else {
            base::At(TiberiumGrowth, RandomPick(0, TiberiumGrowthCount - 1)) =
                cell;
          }
        }
        TiberiumGrowthExcess++;
      }

      /*
      **	Heavy Tiberium growth can spread.
      */
      if (ptr->Can_Tiberium_Spread()) {
        /*
        **	Either replace an existing recorded cell value or add the new
        *cell value to *	the list.
        */
        if (RandomPick(0, TiberiumSpreadExcess) <= TiberiumSpreadCount) {
          if (TiberiumSpreadCount < std::ssize(TiberiumSpread)) {
            base::At(TiberiumSpread, TiberiumSpreadCount++) = cell;
          } else {
            base::At(TiberiumSpread, RandomPick(0, TiberiumSpreadCount - 1)) =
                cell;
          }
        }
        TiberiumSpreadExcess++;
      }
    }

    subcount--;
    if (subcount == 0) {
      break;
    }
  }
  TiberiumScan = Cell::FromIndex(index);

  /*
  **	When the entire map has been processed, proceed with tiberium (ore)
  *growth *	and spread action.
  */
  if (TiberiumScan.index() >= MAP_CELL_TOTAL) {
    TiberiumScan = Cell{};

    /*
    **	Growth logic.
    */
    if (TiberiumGrowthCount) {
      for (int i = 0; i < TiberiumGrowthCount; i++) {
        const Cell cell = base::At(TiberiumGrowth, i);
        CellClass* newcell = &(*this).at(cell);
        newcell->Grow_Tiberium();
      }
    }
    TiberiumGrowthCount = 0;
    TiberiumGrowthExcess = 0;

    /*
    **	Spread logic.
    */
    if (TiberiumSpreadCount) {
      for (int i = 0; i < TiberiumSpreadCount; i++) {
        TheMap().at(base::At(TiberiumSpread, i)).Spread_Tiberium();
      }
    }
    TiberiumSpreadCount = 0;
    TiberiumSpreadExcess = 0;
  }
}

/***********************************************************************************************
 * MapClass::Cell_Region -- Determines the region from a specified cell number.
 **
 *                                                                                             *
 *    Use this routine to determine what region a particular cell lies in. *
 *                                                                                             *
 * INPUT:   cell  -- The cell number to examine. *
 *                                                                                             *
 * OUTPUT:  Returns with the region that the specified cell occupies. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/15/1995 JLB : Created. *
 *=============================================================================================*/
int MapClass::Cell_Region(Cell cell) {
  return (cell.x() / kRegionWidth) + 1 +
         (((cell.y() / kRegionHeight) + 1) * kMapRegionWidth);
}

/***************************************************************************
 * MapClass::Cell_Threat -- Gets a houses threat value for a cell          *
 *                                                                         *
 * INPUT:   Cell        cell    - the cell number to check                 *
 *            HouseType house   - the house to check                       *
 *                                                                         *
 * OUTPUT:                                                                 *
 *                                                                         *
 * WARNINGS:                                                               *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/25/1995 PWG : Created.                                             *
 *=========================================================================*/
int64_t MapClass::Cell_Threat(Cell cell, HousesType house) {
  int64_t threat = HouseClass::As_Pointer(house)->RegionThreatAt(
      MapEditClass::Cell_Region(TheMap().at(cell).Cell_Number()));
  if (!threat && TheMap().at(cell).IsVisible) {
    threat = 1;
  }
  return threat;
}

/***********************************************************************************************
 * MapClass::Place_Random_Crate -- Places a crate at random location on map. *
 *                                                                                             *
 *    This routine will place a crate at a random location on the map. This
 *routine will only  * make a limited number of attempts to place and if
 *unsuccessful, it will not place any.   *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Was a crate successfully placed? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Place_Random_Crate() {
  /*
  **	Find a crate index that is free for assignment. If there are
  **	no free slots, then return with failure to place crate.
  */
  int crateindex = 0;
  for (crateindex = 0; crateindex < std::ssize(Crates); crateindex++) {
    if (!base::At(Crates, crateindex).Is_Valid()) {
      break;
    }
  }
  if (crateindex == std::ssize(Crates)) {
    return false;
  }

  /*
  **	Give a good effort to scan for and place a crate down on the map.
  */
  for (int index = 0; index < 1000; index++) {
    const Cell cell = MapEditClass::Pick_Random_Location();

    if (base::At(Crates, crateindex).Create_Crate(cell)) {
      return true;
    }
  }
  return false;
}

/***********************************************************************************************
 * MapClass::Remove_Crate -- Remove a crate from the specified cell. *
 *                                                                                             *
 *    This will examine the cell and remove any crates there. *
 *                                                                                             *
 * INPUT:   cell  -- The cell to examine for crates and remove from. *
 *                                                                                             *
 * OUTPUT:  bool; Was a crate found at the location specified and was it
 *removed?              *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/26/1996 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Remove_Crate(Cell cell) {
  if (TheSession().Type != GAME_NORMAL) {
    for (int index = 0; index < std::ssize(Crates); index++) {
      if (base::At(Crates, index).Is_Here(cell)) {
        return base::At(Crates, index).Remove_It();
      }
    }
  }

  //	if (Session.Type == GAME_NORMAL) {
  CellClass* cellptr = &(*this).at(cell);
  if (cellptr->Overlay != OVERLAY_NONE &&
      OverlayTypeClass::As_Reference(cellptr->Overlay).IsCrate) {
    cellptr->Overlay = OVERLAY_NONE;
    cellptr->OverlayData = 0;
    return true;
  }
  //	} else {
  //		for (int index = 0; index < std::ssize(Crates); index++) {
  //			if (Crates[index].Is_Here(cell)) {
  //				return(Crates[index].Remove_It());
  //			}
  //		}
  //	}
  return false;
}

/***************************************************************************
 * MapClass::Validate -- validates every cell on the map                   *
 *                                                                         *
 * This is a debugging routine, designed to detect memory trashers that    *
 * alter the map.  This routine is slow, but thorough.                     *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      true = map is OK, false = an error was found                       *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   07/08/1995 BRR : Created.                                             *
 *=========================================================================*/
bool MapClass::Validate() {
  unsigned char map[13 * 8];

  /*
  **	Check every cell on the map, even those that aren't displayed,
  **	in the hopes of detecting a memory trasher.
  */
  for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
    const Cell cell = Cell::FromIndex(cell_index);
    /*
    **	Validate Template & Icon data
    */
    const TemplateType ttype = (*this).at(cell).TType;
    if (static_cast<int>(ttype) >=
            static_cast<int>(magic_enum::enum_count<TemplateType>()) &&
        ttype != TEMPLATE_NONE) {
      return false;
    }

    /*
    **	To validate the icon value, we have to get a copy of the template's
    **	"icon map"; this map will have 0xff's in spots where there is no
    **	icon.  If the icon value is out of range or points to an invalid spot,
    **	return an error.
    */
    if (ttype != TEMPLATE_NONE) {
      const TemplateTypeClass* tclass = &TemplateTypeClass::As_Reference(ttype);
      const unsigned char ticon = (*this).at(cell).TIcon;
      base::CopyBytes(base::ObjectBytes(map),
                      std::as_bytes(Get_Icon_Set_Map(tclass->Get_Image_Data(),
                                                     IconSetLayout::kRedAlert)),
                      tclass->Width * tclass->Height);
      if (ticon >= tclass->Width * tclass->Height ||
          base::At(map, ticon) == 0xff) {
        return false;
      }
    }

    /*
    **	Validate Overlay
    */
    const OverlayType overlay = (*this).at(cell).Overlay;
    if (overlay < OVERLAY_NONE ||
        static_cast<int>(overlay) >=
            static_cast<int>(magic_enum::enum_count<OverlayType>())) {
      return false;
    }

    /*
    **	Validate Smudge
    */
    const SmudgeType smudge = (*this).at(cell).Smudge;
    if (smudge < SMUDGE_NONE ||
        static_cast<int>(smudge) >=
            static_cast<int>(magic_enum::enum_count<SmudgeType>())) {
      return false;
    }

    /*
    **	Validate LandType
    */
    const LandType land = (*this).at(cell).Land_Type();
    if (land < LAND_CLEAR ||
        static_cast<int>(land) >=
            static_cast<int>(magic_enum::enum_count<LandType>())) {
      return false;
    }

    /*
    **	Validate Occupier
    */
    ObjectClass* obj = (*this).at(cell).Cell_Occupier();
    if (obj && (obj->IsInLimbo ||
                static_cast<unsigned int>(
                    Cell::Containing(obj->Coord).index()) >= MAP_CELL_TOTAL)) {
      return false;
    }

    /*
    **	Validate Overlappers
    */
    for (int i = 0; i < std::ssize((*this).at(cell).CellClass::Overlappers);
         i++) {
      obj = base::At((*this).at(cell).Overlappers, i);
      if (obj && (obj->IsInLimbo || static_cast<unsigned int>(
                                        Cell::Containing(obj->Coord).index()) >=
                                        MAP_CELL_TOTAL)) {
        return false;
      }
    }
  }

  return true;
}

/***********************************************************************************************
 * MapClass::Close_Object -- Finds a clickable close object to the specified
 *coordinate.       *
 *                                                                                             *
 *    This routine is used by the mouse input processing code to find a
 *clickable object       * close to coordinate specified. This is for targeting
 *as well as selection determination. *
 *                                                                                             *
 * INPUT:   coord -- The coordinate to scan for close object from. *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to an object that is nearby the specified
 *coordinate.       *
 *                                                                                             *
 * WARNINGS:   There could be a cloaked object at the location, but it won't be
 *considered     * if it is not owned by the player. *
 *                                                                                             *
 * HISTORY: * 08/20/1995 JLB : Created. *
 *=============================================================================================*/
ObjectClass* MapClass::Close_Object(Coordinate coord) const {
  ObjectClass* object = nullptr;
  int distance = 0;
  const Cell cell = Cell::Containing(coord);

  /*
  **	Scan through current and adjacent cells, looking for the
  **	closest object (within reason) to the specified coordinate.
  */
  static const int _offsets[] = {0,
                                 -1,
                                 1,
                                 -MAP_CELL_W,
                                 MAP_CELL_W,
                                 MAP_CELL_W - 1,
                                 MAP_CELL_W + 1,
                                 -(MAP_CELL_W - 1),
                                 -(MAP_CELL_W + 1)};
  for (const int _offset : _offsets) {
    /*
    **	Examine the cell for close object. Make sure that the cell actually is a
    **	legal one.
    */
    const Cell newcell = cell.Offset(_offset);
    if (In_Radar(newcell)) {
      /*
      **	Search through all objects that occupy this cell and then
      **	find the closest object. Check against any previously found
      *object *	to ensure that it is actually closer.
      */
      ObjectClass* o = (*this).at(newcell).Cell_Occupier();
      while (o != nullptr) {
        /*
        **	Special case check to ignore cloaked object if not owned by the
        *player.
        */
        if (!o->Is_Techno() || dynamic_cast<TechnoClass*>(o)->IsOwnedByPlayer ||
            dynamic_cast<TechnoClass*>(o)->Cloak != game::CLOAKED) {
          int d = -1;
          if (o->What_Am_I() == RTTI_BUILDING) {
            d = Distance(coord, newcell.Center());
            if (d > 0x00B5) {
              d = -1;
            }
          } else {
            d = Distance(coord, o->Center_Coord());
          }
          if (d >= 0 && (!object || d < distance)) {
            distance = d;
            object = o;
          }
        }
        o = o->Next;
      }
    }
  }

  /*
  **	Only return the object if it is within 1/4 cell distance from the
  *specified *	coordinate.
  */
  if (object && distance > 0xB5) {
    object = nullptr;
  }
  return object;
}

/***********************************************************************************************
 * MapClass::Zone_Reset -- Resets all zone numbers to match the map. *
 *                                                                                             *
 *    This routine will rescan the map and fill in the zone values for each of
 *the cells.      * All cells that are contiguous are given the same zone
 *number.                            *
 *                                                                                             *
 * INPUT:   method   -- The method to recalculate the zones upon. If 1 then
 *recalc non         * crushable zone. If 2 then recalc crushable zone. If 3,
 *then            * recalc both zones. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This is a time consuming routine. Call it as infrequently as
 *possible. It must  * be called whenever something that would affect
 *contiguousness occurs. Example:  * when a bridge is built or destroyed. *
 *                                                                                             *
 * HISTORY: * 09/22/1995 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Zone_Reset(uint32_t method) {
  /*
  **	Zero out all zones to a null state.
  */
  for (int index = 0; index < MAP_CELL_TOTAL; index++) {
    if (method & kZoneFlagNormal) {
      base::At(cells_, index).Zones.at(MZONE_NORMAL) = 0;
    }
    if (method & kZoneFlagCrusher) {
      base::At(cells_, index).Zones.at(MZONE_CRUSHER) = 0;
    }
    if (method & kZoneFlagDestroyer) {
      base::At(cells_, index).Zones.at(MZONE_DESTROYER) = 0;
    }
    if (method & kZoneFlagWater) {
      base::At(cells_, index).Zones.at(MZONE_WATER) = 0;
    }
  }

  /*
  **	Normal zone recalculation.
  */
  if (method & kZoneFlagNormal) {
    int zone = 1;  // Starting zone number.
    for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
      const Cell cell = Cell::FromIndex(cell_index);
      if (Zone_Span(cell, zone, MZONE_NORMAL)) {
        zone++;
      }
    }
  }

  /*
  **	Crushable wall recalculation.
  */
  if (method & kZoneFlagCrusher) {
    int zone = 1;  // Starting zone number.
    for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
      const Cell cell = Cell::FromIndex(cell_index);
      if (Zone_Span(cell, zone, MZONE_CRUSHER)) {
        zone++;
      }
    }
  }

  /*
  **	Wall destroyer zone recalculation.
  */
  if (method & kZoneFlagDestroyer) {
    int zone = 1;  // Starting zone number.
    for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
      const Cell cell = Cell::FromIndex(cell_index);
      if (Zone_Span(cell, zone, MZONE_DESTROYER)) {
        zone++;
      }
    }
  }

  /*
  **	Water based zone recalcuation.
  */
  if (method & kZoneFlagWater) {
    int zone = 1;  // Starting zone number.
    for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
      const Cell cell = Cell::FromIndex(cell_index);
      if (Zone_Span(cell, zone, MZONE_WATER)) {
        zone++;
      }
    }
  }

  return false;
}

/***********************************************************************************************
 * MapClass::Zone_Span -- Flood fills the specified zone from the cell origin. *
 *                                                                                             *
 *    This routine is used to fill a zone value into the map. The map is "flood
 *filled" from   * the cell specified. All adjacent (8 connected) and generally
 *passable terrain cells are  * given the zone number specified. This routine
 *checks for legality before filling         * occurs. The routine is safe to
 *call even if the legality of the cell is unknown at the   * time of the call.
 **
 *                                                                                             *
 * INPUT:   cell  -- The cell to begin filling from. *
 *                                                                                             *
 *          zone  -- The zone number to assign to all adjacent cells. *
 *                                                                                             *
 *          check -- The zone type to check against. *
 *                                                                                             *
 * OUTPUT:  Returns with the number of cells marked by this routine. *
 *                                                                                             *
 * WARNINGS:   This routine is slow and recursive. Only use when necessary. *
 *                                                                                             *
 * HISTORY: * 09/25/1995 JLB : Created. * 10/05/1996 JLB : Examines crushable
 *walls.                                                *
 *=============================================================================================*/
int MapClass::Zone_Span(Cell cell, int zone, MZoneType check) {
  int filled = 0;
  int xbegin = cell.x();
  int xend = xbegin;
  const int y = cell.y();

  /*
  **	Perform some preliminary legality checks. If the cell specified
  **	is illegal, then no further processing is necessary.
  */
  if (y < MapCellY || y >= MapCellY + MapCellHeight || xbegin < MapCellX ||
      xbegin >= MapCellX + MapCellWidth) {
    return 0;
  }

  /*
  **	Find the full extent of the current span by first scanning leftward
  **	until a boundary is reached.
  */
  for (; xbegin >= MapCellX; xbegin--) {
    const CellClass* cellptr = &(*this).at(Cell::FromXY(xbegin, y));
    if (cellptr->Zones.at(check) != 0 ||
        !cellptr->Is_Clear_To_Move(
            check == MZONE_WATER ? SPEED_FLOAT : SPEED_TRACK, true, true, -1,
            check)) {
      /*
      **	Special short circuit code to bail from this entire routine if
      **	it was called for a cell that is not a legal candidate for
      **	zone marking. This eliminates redundant processing and allows
      *this *	routine to be called for illegal cells without causing an error.
      */
      if (xbegin == cell.x()) {
        return 0;
      }

      /*
      **	Otherwise break out of the left scan since a boundary was
      *discovered.
      */
      xbegin++;
      break;
    }
  }
  xbegin = std::max(xbegin, MapCellX);

  /*
  **	Scan rightward until a boundary is reached. This will then define the
  **	extent of the current span.
  */
  for (; xend < MapCellX + MapCellWidth; xend++) {
    const CellClass* cellptr = &(*this).at(Cell::FromXY(xend, y));
    if (cellptr->Zones.at(check) != 0 ||
        !cellptr->Is_Clear_To_Move(
            check == MZONE_WATER ? SPEED_FLOAT : SPEED_TRACK, true, true, -1,
            check)) {
      xend--;
      break;
    }
  }
  xend = std::min(xend, MapCellX + MapCellWidth - 1);

  /*
  **	At this point we know the bounds of the current span. Fill in the zone
  *values *	for the entire span.
  */
  for (int x = xbegin; x <= xend; x++) {
    (*this).at(Cell::FromXY(x, y)).Zones.at(check) =
        static_cast<unsigned char>(zone);
    filled++;
  }

  /*
  **	Now scan the upper and lower shadow rows. If any of these rows contain
  **	candidate cells, then recursively call the span process for them. Take
  **	note that the adjacent span scanning starts one cell wider on each
  **	end of the scan. This is necessary because diagonals are considered
  **	adjacent.
  */
  for (int x = xbegin - 1; x <= xend; x++) {
    filled += Zone_Span(Cell::FromXY(x, y - 1), zone, check);
    filled += Zone_Span(Cell::FromXY(x, y + 1), zone, check);
  }
  return filled;
}

/***********************************************************************************************
 * MapClass::Nearby_Location -- Finds a generally clear location near a
 *specified cell.        *
 *                                                                                             *
 *    This routine is used to find a location that probably will be ok to move
 *to that is      * located as close as possible to the specified cell. The
 *computer uses this when it has   * determined the ideal location for an
 *object, but then needs to give a valid movement     * destination to a unit. *
 *                                                                                             *
 * INPUT:   cell  -- The cell that scanning should radiate out from. *
 *                                                                                             *
 *          zone  -- The zone that must be matched to find a legal location
 *(value of -1 means * any zone will do). *
 *                                                                                             *
 *                                                                                             *
 *          check -- The type of zone to check against. Only valid if a zone
 *value is given.   *
 *                                                                                             *
 * OUTPUT:  Returns with the cell that is generally clear (legal to move to)
 *that is close     * to the specified cell. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/05/1995 JLB : Created. *
 *=============================================================================================*/
Cell MapClass::Nearby_Location(Cell cell, SpeedType speed, int zone,
                               MZoneType check) const {
  Cell topten[10];
  int count = 0;
  const int xx = cell.x();
  const int yy = cell.y();

  /*
  **	Determine the limits of the scanning in the four directions so that
  **	it won't scan past the edge of the world.
  */
  const int left = xx - MapCellX;
  const int right = MapCellWidth - left - 1;
  const int top = yy - MapCellY;
  const int bottom = MapCellHeight - top - 1;

  /*
  **	Radiate outward from the specified location, looking for the closest
  **	location that is generally clear.
  */
  for (int radius = 0; radius < MAP_CELL_W / 2; radius++) {
    Cell newcell{};
    const CellClass* cellptr = nullptr;

    /*
    **	Scan the top and bottom rows of the "box".
    */
    for (int x = -radius; x <= radius; x++) {
      if (x >= -left && radius <= top) {
        newcell = Cell::FromXY(xx + x, yy - radius);
        cellptr = &TheMap().at(newcell);
        if (TheMap().In_Radar(newcell) &&
            cellptr->Is_Clear_To_Move(speed, false, false, zone, check)) {
          base::At(topten, count++) = newcell;
        }
      }
      if (count == std::ssize(topten)) {
        break;
      }

      if (x <= right && radius <= bottom) {
        newcell = Cell::FromXY(xx + x, yy + radius);
        cellptr = &TheMap().at(newcell);
        if (TheMap().In_Radar(newcell) &&
            cellptr->Is_Clear_To_Move(speed, false, false, zone, check)) {
          base::At(topten, count++) = newcell;
        }
      }
      if (count == std::ssize(topten)) {
        break;
      }
    }

    if (count == std::ssize(topten)) {
      break;
    }

    /*
    **	Scan the left and right columns of the "box".
    */
    for (int y = -(radius - 1); y <= radius - 1; y++) {
      if (y >= -top && radius <= left) {
        newcell = Cell::FromXY(xx - radius, yy + y);
        cellptr = &TheMap().at(newcell);
        if (TheMap().In_Radar(newcell) &&
            cellptr->Is_Clear_To_Move(speed, false, false, zone, check)) {
          base::At(topten, count++) = newcell;
        }
      }
      if (count == std::ssize(topten)) {
        break;
      }

      if (y <= bottom && radius <= right) {
        newcell = Cell::FromXY(xx + radius, yy + y);
        cellptr = &TheMap().at(newcell);
        if (TheMap().In_Radar(newcell) &&
            cellptr->Is_Clear_To_Move(speed, false, false, zone, check)) {
          base::At(topten, count++) = newcell;
        }
      }
      if (count == std::ssize(topten)) {
        break;
      }
    }

    if (count > 0) {
      break;
    }
  }

  if (count > 0) {
    return base::At(topten, game::CurrentFrame() % count);
  }
  return Cell{};
}

/***********************************************************************************************
 * MapClass::Base_Region -- Finds the owner and base zone for specified cell. *
 *                                                                                             *
 *    This routine is used to determine what base the specified cell is close to
 *and what      * zone of that base the cell lies in. This routine is
 *particularly useful in letting the   * computer know when the player targets a
 *destination near a computer's base.              *
 *                                                                                             *
 * INPUT:   cell     -- The cell that is to be checked. *
 *                                                                                             *
 *          house    -- Reference to the house type number. This value will be
 *set if a base   * was found nearby the specified cell. *
 *                                                                                             *
 *          zone     -- The zone that the cell is located in IF the cell is near
 *a base.       *
 *                                                                                             *
 *                                                                                             *
 * OUTPUT:  Was a base near the specified cell found? If not, then the 'house'
 *and 'zone'      * reference values are left in an undefined state and the
 *return value will be       * false. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/05/1995 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Base_Region(Cell cell, HousesType& house, ZoneType& zone) const {
  if (static_cast<unsigned>(cell.index()) < MAP_CELL_TOTAL && In_Radar(cell)) {
    for (const HousesType candidate : magic_enum::enum_values<HousesType>()) {
      const HouseClass* h = HouseClass::As_Pointer(candidate);

      if (h && h->IsActive && !h->IsDefeated && h->Center) {
        zone = h->Which_Zone(cell);
        if (zone != ZONE_NONE) {
          house = candidate;
          return true;
        }
      }
    }
  }
  return false;
}

/***********************************************************************************************
 * MapClass::Destroy_Bridge_At -- Destroyes the bridge at location specified. *
 *                                                                                             *
 *    This routine will destroy the bridge at the location specified. *
 *                                                                                             *
 * INPUT:   cell  -- A cell that can uniquely identify the bridge. *
 *                                                                                             *
 * OUTPUT:  bool; Was the bridge destroyed? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool MapClass::Destroy_Bridge_At(Cell cell) {
  if (In_Radar(cell) && !TheSpecialFlags().capture_the_flag) {
    const CellClass* cellptr = &(*this).at(cell);
    TemplateType ttype = cellptr->TType;

    if (ttype == TEMPLATE_BRIDGE1 || ttype == TEMPLATE_BRIDGE2) {
      const int icon = cellptr->TIcon;
      const int w = TemplateTypeClass::As_Reference(ttype).Width;
      const int h = TemplateTypeClass::As_Reference(ttype).Height;

      cell = cell.Offset(-(icon % w));
      cell = cell.Offset(-(MAP_CELL_W * (icon / w)));

      if (ttype == TEMPLATE_BRIDGE1) {
        base::NewPooled<TemplateClass>(TEMPLATE_BRIDGE1H, cell);
      } else {
        base::NewPooled<TemplateClass>(TEMPLATE_BRIDGE2H, cell);
      }

      base::NewPooled<AnimClass>(
          ANIM_NAPALM3, cell.Offset((w / 2) + (h / 2 * MAP_CELL_W)).Center());
    }

    if (ttype == TEMPLATE_BRIDGE1H || ttype == TEMPLATE_BRIDGE2H) {
      const int icon = cellptr->TIcon;
      const int bridge_w = TemplateTypeClass::As_Reference(ttype).Width;
      const int bridge_h = TemplateTypeClass::As_Reference(ttype).Height;

      cell = cell.Offset(-(icon % bridge_w));
      cell = cell.Offset(-(MAP_CELL_W * (icon / bridge_w)));

      if (ttype == TEMPLATE_BRIDGE1H) {
        base::NewPooled<TemplateClass>(TEMPLATE_BRIDGE1D, cell);
      } else {
        base::NewPooled<TemplateClass>(TEMPLATE_BRIDGE2D, cell);
      }

      TheScenario().set_bridge_count(TheScenario().bridge_count() - 1);
      TheScenario().set_bridge_changed(true);
      base::NewPooled<AnimClass>(
          ANIM_NAPALM3,
          cell.Offset((bridge_w / 2) + (bridge_h / 2 * MAP_CELL_W)).Center());
      TheMap().Zone_Reset(kZoneFlagAll);

      /*
      ** Now, loop through all the bridge cells and find anyone standing
      ** on a destroyed part (which is now river), and nuke them.
      */
      for (int y = 0; y < bridge_h; y++) {
        for (int x = 0; x < bridge_w; x++) {
          const CellClass* bridge_cell = &(*this).at(cell);
          if (bridge_cell->TType == ttype) {
            /*
            **	Any unit that is firing on the bridge at this location, will
            *stop *	firing because the bridge has been destroyed.
            */
            Detach_This_From_All(Target::FromCell(cell), true);

            ObjectClass* obj = bridge_cell->Cell_Occupier();
            while (obj != nullptr) {
              ObjectClass* next = obj->Next;
              if (obj->Is_Techno()) {
                int damage = obj->Strength;
                obj->Take_Damage(damage, 0, WARHEAD_HE, nullptr, true);
              }
              obj = next;
            }
          }
          cell = cell.Offset(1);
        }
        cell = cell.Offset(MAP_CELL_W - bridge_w);
      }
      Shake_The_Screen(3);

      return true;
    }
    /*
     ** All this code is for the multi-part bridges.
     */
    if (ttype >= TEMPLATE_BRIDGE_1A && ttype <= TEMPLATE_BRIDGE_3E) {
      const int icon = cellptr->TIcon;
      const int w = TemplateTypeClass::As_Reference(ttype).Width;
      const int h = TemplateTypeClass::As_Reference(ttype).Height;

      cell = cell.Offset(-(icon % w));
      cell = cell.Offset(-(MAP_CELL_W * (icon / w)));
      const TemplateType damaged_type = ttype;
      if (damaged_type == TEMPLATE_BRIDGE_1A ||
          damaged_type == TEMPLATE_BRIDGE_1B ||
          damaged_type == TEMPLATE_BRIDGE_2A ||
          damaged_type == TEMPLATE_BRIDGE_2B ||
          damaged_type == TEMPLATE_BRIDGE_3A ||
          damaged_type == TEMPLATE_BRIDGE_3B) {
        ttype++;
        base::NewPooled<TemplateClass>(ttype, cell);
      }

      /*
      ** If we were a middle piece that just got blown up, update the
      ** adjoining pieces to make sure they're shaped properly.
      */
      if (ttype == TEMPLATE_BRIDGE_3C) {
        // check the template below us, at x-1, y+1
        Cell cell2 = cell.Offset(MAP_CELL_W - 1);
        const CellClass* celptr = &(*this).at(cell2);
        if (celptr->TType == TEMPLATE_BRIDGE_3C) {
          // It was also destroyed.  Update us and it.
          base::NewPooled<TemplateClass>(
              static_cast<TemplateType>(TEMPLATE_BRIDGE_3D), cell);
          base::NewPooled<TemplateClass>(
              static_cast<TemplateType>(TEMPLATE_BRIDGE_3E), cell2);
        }

        // Now check the template above us, at x+1, y-1.
        cell2 = cell.Offset(-(MAP_CELL_W - 1));
        celptr = &(*this).at(cell2);
        if (celptr->TType == TEMPLATE_BRIDGE_3C) {
          if (cellptr->TType == TEMPLATE_BRIDGE_3D) {
            // if we're already one-sided, turn us to all water
            base::NewPooled<TemplateClass>(
                static_cast<TemplateType>(TEMPLATE_BRIDGE_3F), cell);
          } else {
            base::NewPooled<TemplateClass>(
                static_cast<TemplateType>(TEMPLATE_BRIDGE_3E), cell);
          }
          base::NewPooled<TemplateClass>(
              static_cast<TemplateType>(TEMPLATE_BRIDGE_3D), cell2);
        }
        TheMap().Zone_Reset(kZoneFlagAll);
      }

      /*
      ** If we're an end bridge piece, update the adjoining piece to
      ** be the proper shape.
      */
      if (cellptr->TType == TEMPLATE_BRIDGE_1C) {
        TheScenario().set_bridge_count(TheScenario().bridge_count() - 1);
        TheScenario().set_bridge_changed(true);

        // Point to the template below us, x-1, y+2
        const Cell cell2 = cell.Offset((MAP_CELL_W * 2) - 1);
        const TemplateType bridge_type = (*this).at(cell2).TType;
        if (bridge_type == TEMPLATE_BRIDGE_3A ||
            bridge_type == TEMPLATE_BRIDGE_3B ||
            bridge_type == TEMPLATE_BRIDGE_3C) {
          base::NewPooled<TemplateClass>(
              static_cast<TemplateType>(TEMPLATE_BRIDGE_3E), cell2);
        } else if (bridge_type == TEMPLATE_BRIDGE_3D) {
          base::NewPooled<TemplateClass>(
              static_cast<TemplateType>(TEMPLATE_BRIDGE_3F), cell2);
        }
      } else {
        if (cellptr->TType == TEMPLATE_BRIDGE_2C) {
          // Point to the template above us, x+2, y-1
          const Cell cell2 = cell.Offset(-(MAP_CELL_W - 2));
          const TemplateType bridge_type = (*this).at(cell2).TType;
          if (bridge_type == TEMPLATE_BRIDGE_3A ||
              bridge_type == TEMPLATE_BRIDGE_3B ||
              bridge_type == TEMPLATE_BRIDGE_3C) {
            base::NewPooled<TemplateClass>(
                static_cast<TemplateType>(TEMPLATE_BRIDGE_3D), cell2);
          } else if (bridge_type == TEMPLATE_BRIDGE_3E) {
            base::NewPooled<TemplateClass>(
                static_cast<TemplateType>(TEMPLATE_BRIDGE_3F), cell2);
          }
        }
      }
      if (cellptr->TType == TEMPLATE_BRIDGE_1C ||
          cellptr->TType == TEMPLATE_BRIDGE_2C ||
          (cellptr->TType >= TEMPLATE_BRIDGE_3C &&
           cellptr->TType <= TEMPLATE_BRIDGE_3E)) {
        int tdata = 0;
        for (int y = 0; y < h; y++) {
          for (int x = 0; x < w; x++) {
            const CellClass* ptr = &(*this).at(cell.Offset(x));
            if (ptr->TType == cellptr->TType ||
                ptr->Land_Type() == LAND_RIVER ||
                ptr->Land_Type() == LAND_WATER) {
              Detach_This_From_All(Target::FromCell(cell.Offset(tdata)), true);

              ObjectClass* obj = ptr->Cell_Occupier();
              while (obj != nullptr) {
                ObjectClass* next = obj->Next;
                if (obj->Is_Techno()) {
                  int damage = obj->Strength;
                  obj->Take_Damage(damage, 0, WARHEAD_HE, nullptr, true);
                }
                obj = next;
              }
            }
            tdata++;
          }
          cell = cell.Offset(MAP_CELL_W);
        }
        Shake_The_Screen(3);
        TheMap().Zone_Reset(kZoneFlagAll);
        return true;
      }
      Shake_The_Screen(3);
    }
  }
  return false;
}

/***********************************************************************************************
 * MapClass::Detach -- Remove specified object from map references. *
 *                                                                                             *
 *    This routine will take the object (represented by a target value) and
 *remove all         * references to it from the map. Typically, this is used to
 *remove trigger reference.      *
 *                                                                                             *
 * INPUT:   target   -- The target object to remove from the map. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/28/1996 JLB : Created. *
 *=============================================================================================*/
void MapClass::Detach(Target target, bool /*unused*/) {
  /*
  **	Remove this trigger from the map zone/line tracking list.
  */
  if (target.kind() == RTTI_TRIGGER) {
    EraseTrigger(TheWorld().map_triggers(), TheWorld().map_trigger_id(),
                 target.AsTrigger());

    /*
    **	Loop through all cells; remove any reference to this trigger
    */
    for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
      const Cell cell = Cell::FromIndex(cell_index);
      if ((*this).at(cell).Trigger == target.AsTrigger()) {
        (*this).at(cell).Trigger = nullptr;
      }
    }
  }
}

/***********************************************************************************************
 * MapClass::Intact_Bridge_Count -- Determine the number of intact bridges. *
 *                                                                                             *
 *    This will examine the entire map and return the number of bridges that are
 *intact. An    * intact bridge is one that units can travel over. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of intact bridges on the map. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/28/1996 JLB : Created. *
 *=============================================================================================*/
int MapClass::Intact_Bridge_Count() const {
  /*
  **	Count all non-destroyed bridges on the map.
  */
  int count = 0;
  for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
    const Cell cell = Cell::FromIndex(cell_index);
    const TemplateType bridge_type = (*this).at(cell).TType;
    if ((bridge_type == TEMPLATE_BRIDGE1 || bridge_type == TEMPLATE_BRIDGE1H ||
         bridge_type == TEMPLATE_BRIDGE2 || bridge_type == TEMPLATE_BRIDGE2H ||
         bridge_type == TEMPLATE_BRIDGE_1A ||
         bridge_type == TEMPLATE_BRIDGE_1B) &&
        (*this).at(cell).TIcon == 6) {
      count++;
    }
  }

  return count;
}

/***********************************************************************************************
 * MapClass::Pick_Random_Location -- Picks a random location on the map. *
 *                                                                                             *
 *    This routine will pick a random location on the map. It performs no
 *legality checking    * other than forcing the cell to be on the map proper. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a cell that is within the map. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/25/1996 JLB : Created. *
 *=============================================================================================*/
Cell MapClass::Pick_Random_Location() {
  const int x = TheMap().MapCellX + RandomPick(0, TheMap().MapCellWidth - 1);
  const int y = TheMap().MapCellY + RandomPick(0, TheMap().MapCellHeight - 1);

  return Cell::FromXY(x, y);
}

/***********************************************************************************************
 * MapClass::Shroud_The_Map -- cover the whole map in darkness (usually from
 *blackout crate)	  *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a cell that is within the map. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/19/1996 BWG : Created. *
 *=============================================================================================*/
void MapClass::Shroud_The_Map() {
  for (int cell_index = 0; cell_index < MAP_CELL_TOTAL; ++cell_index) {
    const Cell cell = Cell::FromIndex(cell_index);
    CellClass* cellptr = &TheMap().at(cell);
    if (cellptr->IsMapped || cellptr->IsVisible) {
      cellptr->Redraw_Objects();
      /*
      ** BG: remove "ring of darkness" around edge of map.
      */
      const int x = cell.x();
      const int y = cell.y();
      if (x >= TheMap().MapCellX &&
          x < TheMap().MapCellX + TheMap().MapCellWidth &&
          y >= TheMap().MapCellY &&
          y < TheMap().MapCellY + TheMap().MapCellHeight) {
        cellptr->IsMapped = false;
        cellptr->IsVisible = false;
      }
    }
  }
  for (int obj_index = 0;
       obj_index < DisplayClass::Layer.at(LAYER_GROUND).Count(); obj_index++) {
    ObjectClass* layer_object =
        DisplayClass::Layer.at(LAYER_GROUND).at(obj_index);
    if (layer_object && layer_object->Is_Techno() &&
        dynamic_cast<TechnoClass*>(layer_object)->House == ThePlayer()) {
      layer_object->Look();
    }
  }
  Flag_To_Redraw(true);
}

}  // namespace ra
