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

/* $Header: /CounterStrike/RADAR.H 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : RADAR.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 12/15/94 *
 *                                                                                             *
 *                  Last Update : December 15, 1994 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_MAP_RADAR_H_
#define CNC_RED_ALERT_RA_MAP_RADAR_H_

#include <cstddef>
#include <cstdint>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "ra/core/defines.h"
#include "ra/map/display.h"
#include "ra/objects/house.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

// Where a screen position falls on the radar; see RadarClass::Click_In_Radar().
struct RadarClick {
  enum class Area {
    kOutside,  // Off the radar frame, or the radar is not shown.
    kBorder,   // Inside the radar frame but not over the map.
    kMap,      // Over the map.
  };

  Area area = Area::kOutside;
  base::Point cell;  // The cell's x/y when area is kMap, else (0, 0).
};

class RadarClass : public DisplayClass {
 public:
  // Resets transient UI state after loading, preserving saved game state.
  void ResetTransientUiState() override;

  // Saved-game state; defined in iomap.cc.
  template <class Archive>
  void Serialize(Archive& ar);

  RadarClass();

  /*
  **	The dimensions and coordinates of the radar map.
  */
  int RadX = 0;
  int RadOffX = 0;
  int RadY = 0;
  int RadOffY = 0;
  int RadWidth = 0;
  int RadHeight = 0;
  int RadIWidth = 0;
  int RadIHeight = 0;
  int RadPWidth = 0;
  int RadPHeight = 0;

  /*
  ** Initialization
  */
  void One_Time() override;    // One-time inits
  void Init_Clear() override;  // Clears all to known state

  void Flag_Cell(Cell cell) override;
  bool Map_Cell(Cell cell, HouseClass* house) override;
  virtual bool Jam_Cell(Cell cell, HouseClass* house);
  virtual bool UnJam_Cell(Cell cell, HouseClass* house);
  [[nodiscard]] Cell Click_Cell_Calc(int x, int y) const override;
  void AI(engine::window::InputEvent& event, int x, int y) override;
  void Draw_It(PixelView& view, bool forced = false) override;
  void Refresh_Cells(Cell cell, std::span<const int16_t> list) override;
  void Set_Map_Dimensions(int x, int y, int w, int h) override;
  void Set_Tactical_Position(Coordinate coord) override;
  void Zoom_Mode(Cell cell);
  // Rates the screen position against the radar: kOutside when the radar is
  // not shown or the position is outside its frame, kBorder inside the frame
  // but off the map, and kMap, with the cell's x/y, over the map.
  [[nodiscard]] RadarClick Click_In_Radar(base::Point position) const;
  void Cell_XY_To_Radar_Pixel(int cellx, int celly, int& x, int& y) const;

  [[nodiscard]] bool Is_Zoomable() const;
  void Set_Radar_Position(Cell cell);
  [[nodiscard]] Cell Radar_Position() const;
  bool Radar_Activate(int control);
  void Plot_Radar_Pixel(PixelView& view, Cell cell);
  void Radar_Pixel(Cell cell);
  void Coord_To_Radar_Pixel(Coordinate coord, int& x, int& y);
  void Cursor_Cell(PixelView& view, Cell cell, bool value);
  void Mark_Radar(PixelView& view, int x1, int y1, int x2, int y2, bool value,
                  int barlen);
  void Radar_Cursor(PixelView& view, bool forced = false);
  void Render_Terrain(PixelView& view, Cell cell, int x, int y, int size) const;
  [[nodiscard]] bool Cell_On_Radar(Cell cell) const;
  static void Render_Infantry(PixelView& view, Cell cell, int x, int y,
                              int size);
  void Render_Overlay(PixelView& view, Cell cell, int x, int y, int size);
  void Radar_Anim(PixelView& view);
  [[nodiscard]] bool Is_Radar_Active() const;
  [[nodiscard]] bool Is_Radar_Existing() const;

  /*
  ** Toggles player names on & off
  */
  void Player_Names(bool on);
  [[nodiscard]] int Is_Player_Names() const { return IsPlayerNames; }
  [[nodiscard]] bool Spying_On_House() const { return IsHouseSpy; }
  void Draw_Names(PixelView& view) const;
  bool Draw_House_Info(PixelView& view);
  [[nodiscard]] int Is_Zoomed() const { return IsZoomed; }
  [[nodiscard]] bool Get_Jammed() const;
  void Set_Jammed(bool jam) { IsRadarJammed = jam; }
  bool Spy_Next_House();
  void Activate_Pulse();

 protected:
  /*
  **	Radar map constant values.
  */
  static constexpr int kRadarActivatedFrame = 22;
  static constexpr int kMaxRadarFrames = 41;

  // If the radar map must be completely redrawn, then this flag will be true.
  // Typical causes of this would be when the radar first appears, or when the
  // screen has been damaged.
  bool IsRadarToRedraw : 1 {false};
  bool RadarCursorRedraw : 1 {false};

  /*
  **	If the radar map is visible then this flag is true.
  */
  bool DoesRadarExist : 1 {false};
  bool IsRadarActive : 1 {false};
  bool IsRadarActivating : 1 {false};
  bool IsRadarDeactivating : 1 {false};
  bool IsRadarJammed : 1 {false};

  /*
  ** Flag to tell whether sonar pulse should be displayed on radar map
  */
  bool IsPulseActive : 1 {false};
  int RadarPulseFrame{0};

  /*
  ** Special radar frame is set when a new location is selected on the
  ** radar map.  It counts down through the special radar cursors until
  ** either the radar cursor becomes normal or the radar cursor is moved
  ** again.
  */
  int SpecialRadarFrame{0};
  int RadarAnimFrame{0};

  static std::span<const std::byte> RadarAnim;
  static std::span<const std::byte> RadarPulse;
  static std::span<const std::byte> RadarFrame;

  /*
  **	This gadget class is used for capturing input to the tactical map. All
  *mouse input *	will be routed through this gadget.
  */
  class RTacticalClass : public game::Gadget {
   public:
    RTacticalClass() noexcept
        : game::Gadget(base::Rect{},
                       InputFlags::kLeftPress | InputFlags::kLeftRelease |
                           InputFlags::kLeftHeld | InputFlags::kLeftUp |
                           InputFlags::kRightPress,
                       true) {}

   protected:
    bool Action(InputFlags flags, engine::window::KeyNumber& key,
                base::Point event_position) override;
    friend class RadarClass;
  };
  friend class RTacticalClass;

  /*
  **	This is the "button" that tracks all input to the tactical map.
  ** It must be available to derived classes, for Save/Load purposes.
  */
  static RTacticalClass RadarButton;

 private:
  /*
  **	The current radar position as the upper left corner cell for the
  **	radar map display. The width and height is controlled by the
  **	actual dimensions of the radar map display box (in pixels).
  */
  int RadarX{0};
  int RadarY{0};
  int RadarCellWidth{0};
  int RadarCellHeight{0};
  int RadarCell{0};

  /*
  **	This is the origin (pixel offsets) for the upper left corner
  **	of the radar map within the full radar map area of the screen.
  **	This is biased so that the radar map, when smaller than full
  **	size will appear centered.
  */
  int BaseX{0};
  int BaseY{0};

  int RadarWidth{0};
  int RadarHeight{0};

  /*
  **	If the radar map is in zoom mode, then this value will be true.
  */
  bool IsZoomed : 1 {true};

  /*
  ** This flag is true if the radar map is in its special show-the-player
  ** names mode.
  */
  bool IsPlayerNames : 1 {false};

  /*
  ** This flag is true if the radar map is in its special show-the-units
  ** of-another-house mode.
  */
  bool IsHouseSpy : 1 {false};

  /*
  **	This is the zoom factor to use. This value is the number of pixels wide
  **	each cell will occupy on the radar map. Completely zoomed out would be a
  **	value of 1.
  */
  int ZoomFactor{0};

  /*
  ** If we're spying on a house's radar facility, this field shows the
  ** name of the house we're spying on.
  */
  HousesType SpyingOn{HOUSE_SPAIN};

  /*
  **	This is the list of radar pixels that need to be updated. Only a partial
  **	list is maintained for maximum speed.
  */
  int PixelPtr{0};
  static constexpr int kPixelstack = 400;
  Cell PixelStack[kPixelstack]{};
};

extern template void RadarClass::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void RadarClass::Serialize<ArchiveReader>(ArchiveReader&);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_MAP_RADAR_H_
