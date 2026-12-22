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

/* $Header:   F:\projects\c&c\vcs\code\debug.cpv   2.17   16 Oct 1995 16:49:18
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : DEBUG.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : September 10, 1993 *
 *                                                                                             *
 *                  Last Update : July 5, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:
 *   Debug_Key -- Debug mode keyboard processing.
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/debug/debug.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <optional>

#include "absl/log/log.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "engine/audio/audio_mixer.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/ai/team.h"  // IWYU pragma: keep (DeletePooled needs TeamClass complete)
#include "td/assets/palette.h"
#include "td/assets/screen.h"
#include "td/core/const.h"
#include "td/core/coord.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/core/object_heaps.h"
#include "td/debug/debug_state.h"
#include "td/editor/mapedit.h"
#include "td/map/gscreen.h"
#include "td/map/map.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/objects/aircraft.h"
#include "td/objects/anim.h"
#include "td/objects/building.h"
#include "td/objects/combat.h"
#include "td/objects/house.h"
#include "td/objects/object.h"
#include "td/objects/techno.h"
#include "td/objects/type.h"
#include "td/screens/ending.h"

namespace td {

using enum engine::window::KeyNumber;

/***********************************************************************************************
 * Debug_Key -- Debug mode keyboard processing. *
 *                                                                                             *
 *    If debugging is enabled, then this routine will be called for every
 *keystroke that the   * game doesn't recognize. These extra keys usually
 *perform some debugging function.        *
 *                                                                                             *
 * INPUT:   input -- The key code that was pressed. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/07/1992 JLB : Created. *
 *=============================================================================================*/
void Debug_Key(unsigned input) {
  // The scenario's own playable area, in cells, while Alt+Z has it widened.
  static std::optional<base::Rect> scenario_area;

  if (!input || input & KN_BUTTON) {
    return;
  }

  /*
  **	Processing of normal keystrokes.
  */
  if (TheDebugState().developer_mode()) {
    switch (input) {
      /*
      ** Start saving off screens
      */
      case Ctrl(KN_K):
        ScreenRecording = true;
        break;

      case KN_K:
        /*
        ** time to create a screen shot using the PCX code (if it works)
        */
        {
          PixelBuffer temp_page(
              TheScreen().visible_view().width(),
              TheScreen().visible_view().height(), {},
              static_cast<int32_t>(TheScreen().visible_view().width()) *
                  TheScreen().visible_view().height());
          char filename[30];

          TheScreen().visible_view().BlitTo(temp_page.view());
          for (int lp = 0; lp < 99; lp++) {
            if (lp < 10) {
              absl::SNPrintF(filename, sizeof(filename), "scrsht0%d.pcx", lp);
            } else {
              absl::SNPrintF(filename, sizeof(filename), "scrsht%d.pcx", lp);
            }
            if (!std::filesystem::exists(filename)) {
              break;
            }
          }

          if (!engine::gfx::WritePcxFile(filename, temp_page.view(),
                                         CurrentPalette)) {
            DLOG(WARNING) << "Cannot write screenshot " << filename;
          }
          // Map.Place_Random_Crate();
        }
        break;

      case KN_P:
        game::TheKeyboard().Clear();
        while (!game::TheKeyboard().Peek()) {
          engine::audio::TheAudio().PumpStreams();
        }
        game::TheKeyboard().Clear();
        break;

      case KN_O: {
        auto* air = base::NewPooled<AircraftClass>(AIRCRAFT_ORCA,
                                                   ThePlayer()->Class->House);
        if (air) {
          air->Altitude = 0;
          if (!air->Unlimbo(TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                                    game::TheMouse().y()),
                            game::Direction::kNorth)) {
            // Left in limbo it would hold its slot for the rest of the mission.
            base::DeletePooled(air);
          }
        }
      } break;

      case Alt(KN_B): {
        TheDebugState().set_instant_build(!TheDebugState().instant_build());
      } break;
      case KN_B: {
        auto* air = base::NewPooled<AircraftClass>(AIRCRAFT_HELICOPTER,
                                                   ThePlayer()->Class->House);
        if (air) {
          air->Altitude = 0;
          if (!air->Unlimbo(TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                                    game::TheMouse().y()),
                            game::Direction::kNorth)) {
            // Left in limbo it would hold its slot for the rest of the mission.
            base::DeletePooled(air);
          }
        }
      } break;

      case KN_T: {
        auto* air = base::NewPooled<AircraftClass>(AIRCRAFT_TRANSPORT,
                                                   ThePlayer()->Class->House);
        if (air) {
          air->Altitude = 0;
          if (!air->Unlimbo(TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                                    game::TheMouse().y()),
                            game::Direction::kNorth)) {
            // Left in limbo it would hold its slot for the rest of the mission.
            base::DeletePooled(air);
          }
        }
      } break;

      case KN_GRAVE:
        base::NewPooled<AnimClass>(
            ANIM_ART_EXP1, TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                                   game::TheMouse().y()));
        Explosion_Damage(
            TheMap().Pixel_To_Coord(game::TheMouse().x(), game::TheMouse().y()),
            250, nullptr, WARHEAD_HE);
        break;

      case KN_Z:
        GDI_Ending();
        break;

      case KN_C:
        TheDebugState().set_build_anything(!TheDebugState().build_anything());
        ThePlayer()->IsRecalcNeeded = true;
        ThePlayer()->Add_Nuke_Piece();
        ThePlayer()->Add_Nuke_Piece();
        ThePlayer()->Add_Nuke_Piece();

        /*
        **	This placement might affect any prerequisite requirements for
        *construction *	lists. Update the buildable options accordingly.
        */
        if (!TheWorld().scenario_init()) {
          TheMap().Recalc();
          for (int index = 0; index < TheObjectHeaps().building().Count();
               index++) {
            TheObjectHeaps().building().ActiveAt(index)->Update_Buildables();
          }
        }
        break;

      // Widens the playable area to the whole map less its one-cell border, or
      // puts the scenario's own area back.
      case Alt(KN_Z): {
        constexpr base::Rect kWholeMap{1, 1, MAP_CELL_W - 2, MAP_CELL_H - 2};
        const base::Rect area{TheMap().MapCellX, TheMap().MapCellY,
                              TheMap().MapCellWidth, TheMap().MapCellHeight};
        // Looking at the area rather than only at scenario_area keeps an area
        // widened in one mission from being put back in the next.
        if (area != kWholeMap) {
          scenario_area = area;
          TheMap().MapClass::Set_Map_Dimensions(kWholeMap.x(), kWholeMap.y(),
                                                kWholeMap.width(),
                                                kWholeMap.height());
        } else if (scenario_area.has_value()) {
          TheMap().MapClass::Set_Map_Dimensions(
              scenario_area->x(), scenario_area->y(), scenario_area->width(),
              scenario_area->height());
          scenario_area.reset();
        }
        break;
      }

#ifdef NEVER
      case KN_G:
        HouseClass::As_Pointer(HOUSE_GOOD)
            ->Flag_Attach(TheMap().Click_Cell_Calc(game::TheMouse().x(),
                                                   game::TheMouse().y()));
        break;

      case KN_N:
        HouseClass::As_Pointer(HOUSE_BAD)->Flag_Attach(TheMap().Click_Cell_Calc(
            game::TheMouse().x(), game::TheMouse().y()));
        break;
#endif

      case KN_R:
        if (std::ssize(TheWorld().current_object())) {
          dynamic_cast<TechnoClass*>(base::At(TheWorld().current_object(), 0))
              ->IsCloakable = true;
        }
        break;

      case Alt(KN_W):
        ThePlayer()->Flag_To_Win();
        break;

      case Alt(KN_L):
        ThePlayer()->Flag_To_Lose();
        break;

      case KN_F:
        TheDebugState().set_trace_path_search(
            !TheDebugState().trace_path_search());
        break;

      case KN_DELETE:
        if (std::ssize(TheWorld().current_object())) {
          TheMap().Recalc();
          // CurrentObject[0]->Detach_All();
          base::DeletePooled(base::At(TheWorld().current_object(), 0));
        }
        break;

      case KN_D:
        if (TheObjectHeaps().team().Count() > 0) {
          base::DeletePooled(TheObjectHeaps().team().ActiveAt(0));
        }
        break;

      case Shift(KN_DELETE):
        if (std::ssize(TheWorld().current_object())) {
          TheMap().Recalc();
          int damage = 50;
          base::At(TheWorld().current_object(), 0)
              ->Take_Damage(damage, 0, WARHEAD_SA);
        }
        break;

      case KN_INSERT:
        if (std::ssize(TheWorld().current_object())) {
          TheMap().PendingObject =
              &base::At(TheWorld().current_object(), 0)->Class_Of();
          if (TheMap().PendingObject) {
            TheMap().PendingHouse =
                base::At(TheWorld().current_object(), 0)->Owner();
            TheMap().PendingObjectPtr = TheMap().PendingObject->Create_One_Of(
                HouseClass::As_Pointer(TheMap().PendingHouse));
            if (TheMap().PendingObjectPtr) {
              TheMap().Set_Cursor_Pos();
              TheMap().Set_Cursor_Shape(TheMap().PendingObject->Occupy_List());
            }
          }
        }
        break;

#ifdef NEVER
      case Shift(KN_F1):
        TheSpecialFlags().all_health_bars =
            (TheSpecialFlags().all_health_bars == false);
        TheMap().Flag_To_Redraw(true);
        break;

      case Shift(KN_F1):  // quick load/save for debugging
        if (!Save_Game(0, "Command & Conquer Save Game File")) {
          MessageDialog().Show("Error saving game!");
          ShutDownEngine();
          exit(EXIT_SUCCESS);
        }
        break;

      case Shift(KN_F2):  // quick load/save for debugging
        if (!Load_Game(0)) {
          MessageDialog().Show("Error loading game!");
          ShutDownEngine();
          exit(EXIT_SUCCESS);
        }
        break;

        // #ifdef SCENARIO_EDITOR
      case KN_F2:  // enable/disable the map editor
        Go_Editor(!TheDebugState().map_editor_active());
        break;
// #endif
#endif

#ifdef NEVER
      case Alt(KN_F3):  // quick load/save for debugging
        TheDebugState().set_show_threat(!TheDebugState().show_threat());
        TheMap().Flag_To_Redraw(true);
        break;

#endif

      case KN_F3:
        TheDebugState().set_show_cell_info(!TheDebugState().show_cell_info());
        TheMap().Flag_To_Redraw(true);
        break;

      /*
      **	Reveal entire map to player.
      */
      case KN_F4:
        if (TheSession().type() == GAME_NORMAL) {
          TheDebugState().set_unshroud(!TheDebugState().unshroud());
          TheMap().Flag_To_Redraw(true);
        }
        break;

      /*
      **	Shows sight and fire range in the form of circles emanating from
      *the currently *	selected unit. The white circle is for sight range, the
      *red circle is for *	fire range.
      */
      case KN_F7:
        if (std::ssize(TheWorld().current_object()) &&
            base::At(TheWorld().current_object(), 0)->Is_Techno()) {
          const auto& ttype = dynamic_cast<const TechnoTypeClass&>(
              base::At(TheWorld().current_object(), 0)->Class_Of());
          const int sight = ttype.SightRange * 256;
          int weapon = 0;
          if (ttype.Primary != WEAPON_NONE) {
            weapon = Weapons.at(ttype.Primary).Range;
          }
          // Coord_To_Pixel() answers relative to the map view, so draw into
          // that alone. It also keeps the circles off the tab bar.
          PixelView& screen = TheScreen().visible_view();
          PixelView view(screen.buffer(), screen.x_pos() + TheMap().TacPixelX,
                         screen.y_pos() + TheMap().TacPixelY,
                         Lepton_To_Pixel(TheMap().TacLeptonWidth),
                         Lepton_To_Pixel(TheMap().TacLeptonHeight));
          const Coordinate center =
              base::At(TheWorld().current_object(), 0)->Center_Coord();
          const Coordinate center2 =
              base::At(TheWorld().current_object(), 0)->Fire_Coord(0);

          // A chord with an end too far off the view to have a pixel is left
          // out.
          for (int r = 0; r < 255; r += 10) {
            int x = 0;
            int y = 0;
            int x1 = 0;
            int y1 = 0;
            const game::Direction r1 = game::Direction(r);
            const game::Direction r2 = game::Direction(r + 10);

            if (TheMap().Coord_To_Pixel(
                    Coord_Move(center, r1, static_cast<uint16_t>(sight)), x,
                    y) &&
                TheMap().Coord_To_Pixel(
                    Coord_Move(center, r2, static_cast<uint16_t>(sight)), x1,
                    y1)) {
              view.DrawLine(x, y, x1, y1, game::kWhite);
            }
            if (TheMap().Coord_To_Pixel(
                    Coord_Move(center2, r1, static_cast<uint16_t>(weapon)), x,
                    y) &&
                TheMap().Coord_To_Pixel(
                    Coord_Move(center2, r2, static_cast<uint16_t>(weapon)), x1,
                    y1)) {
              view.DrawLine(x, y, x1, y1, game::kRed);
            }
          }
        }
        break;

      case Ctrl(KN_F4):
        TheDebugState().set_unshroud(!TheDebugState().unshroud());
        TheMap().Flag_To_Redraw(true);
        break;

#ifdef NEVER
      case KN_F5:
        TheSpecialFlags().show_find_path =
            (TheSpecialFlags().show_find_path == false);
        // PlayerPtr->Credits += 1000;
        break;

      case Ctrl(KN_F9):
        if (HouseClass::As_Pointer(HOUSE_GOOD)) {
          (HouseClass::As_Pointer(HOUSE_GOOD))->Blowup_All();
        }
        break;

      case Ctrl(KN_F10):
        if (HouseClass::As_Pointer(HOUSE_BAD)) {
          (HouseClass::As_Pointer(HOUSE_BAD))->Blowup_All();
        }
        break;
#endif
      default:
        break;
    }
  }
}

}  // namespace td
