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

/* $Header:   F:\projects\c&c\vcs\code\map.h_v   2.19   16 Oct 1995 16:46:12
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : MAP.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : April 29, 1994 *
 *                                                                                             *
 *                  Last Update : April 29, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_TD_MAP_MAP_H_
#define CNC_RED_ALERT_TD_MAP_MAP_H_

#include <cstdint>
#include <optional>

#include "base/rect.h"
#include "td/core/defines.h"
#include "td/map/gscreen.h"
#include "td/objects/object.h"

class ArchiveReader;
class ArchiveWriter;

namespace td {

#define BIGMAP 0

class MapClass : public GScreenClass {
 public:
  // Saved gameplay state; runtime UI resources remain local.
  template <class Archive>
  void Serialize(Archive& ar);

  MapClass() = default;

  /*
  ** Initialization
  */
  void One_Time() override;    // Theater-specific inits
  void Init_Clear() override;  // Clears all to known state
  virtual void Alloc_Cells();  // Allocates buffers
  virtual void Free_Cells();   // Frees buffers
  virtual void Init_Cells();   // Frees buffers

  /*--------------------------------------------------------
  ** Main functions that deal with groupings of cells within the map or deals
  *with the cell
  ** as it relates to the map - not what the cell contains.
  */
  [[nodiscard]] ObjectClass* Close_Object(Coordinate coord) const;
  virtual void Detach(ObjectClass* /*unused*/) {}
  static int Cell_Region(Cell cell);
  static int64_t Cell_Threat(Cell cell, HousesType house);
  static int Cell_Distance(Cell cell1, Cell cell2);
  [[nodiscard]] bool In_Radar(Cell cell) const;
  void Sight_From(Cell cell, int sightrange, bool incremental = false);
  void Place_Down(Cell cell, ObjectClass* object);
  void Pick_Up(Cell cell, ObjectClass* object);
  void Overlap_Down(Cell cell, ObjectClass* object);
  void Overlap_Up(Cell cell, ObjectClass* object);
  static bool Read_Binary(const char* root, uint32_t* crc);
  static bool Write_Binary(const char* root);
  bool Place_Random_Crate();

  int32_t Overpass();

  virtual void Logic();
  virtual void Set_Map_Dimensions(int x, int y, int w, int h);
  // Widens the playable area to the whole map less its one-cell border, or puts
  // the scenario's own area back: a debug key. The radar stays where it is. The
  // scenario's area is not saved, so a game saved while widened stays so.
  void ToggleWidenedArea();

  /*
  **	File I/O.
  */

  /*
  ** Debug routine
  */
  bool Validate();

  /*
  **	This is the dimensions and position of the sub section of the global
  *map. *	It is this region that appears on the radar map and constrains
  *normal *	movement.
  */
  int MapCellX = 0;
  int MapCellY = 0;
  int MapCellWidth = 0;
  int MapCellHeight = 0;

  /*
  **	This is the total value of all harvestable Tiberium on the map.
  */
  int64_t TotalValue = 0;

 protected:
  /*
  **	These are the size dimensions of the underlying array of cell objects.
  **	This is the dimensions of the "map" that the tactical view is
  **	restricted to.
  */
  int XSize = 0;
  int YSize = 0;
  int Size = 0;

  static const int RadiusCount[11];
  static const int RadiusOffset[];

 private:
  friend class CellClass;

  // The scenario's own playable area, in cells, while ToggleWidenedArea() has
  // it widened.
  std::optional<base::Rect> scenario_area_;

  /*
  **	Tiberium growth potiential cells are recorded here.
  */
  Cell TiberiumGrowth[50]{};
  int TiberiumGrowthCount = 0;

  /*
  **	List of cells that are full enough strength that they could spread
  **	Tiberium to adjacent cells.
  */
  Cell TiberiumSpread[50]{};
  int TiberiumSpreadCount = 0;

  /*
  **	This is the current cell number in the incremental map scan process.
  */
  Cell TiberiumScan{};

  /*
  **	If the Tiberium map scan is processing forward, then this flag
  **	will be true. It alternates between forward and backward scanning
  **	in order to avoid the "Tiberium Creep".
  */
  bool IsForwardScan : 1 = false;

  static constexpr int kScanAmount = MAP_CELL_TOTAL;
};

int Terrain_Cost(Cell cell, game::Facing facing);
int Coord_Spillage_Number(Coordinate coord, int maxsize);

extern template void MapClass::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void MapClass::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace td

#endif  // CNC_RED_ALERT_TD_MAP_MAP_H_
