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

// File: The developers' debug keys.

#include "ra/debug/debug.h"

#include <cstdint>
#include <iterator>
#include <optional>

#include "base/array.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/assets/screen.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/random_pick.h"
#include "ra/debug/debug_state.h"
#include "ra/editor/mapedit.h"
#include "ra/map/display.h"
#include "ra/map/map.h"
#include "ra/map/vortex.h"
#include "ra/map/world.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/anim.h"
#include "ra/objects/building.h"
#include "ra/objects/cell.h"
#include "ra/objects/combat.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/super.h"
#include "ra/objects/type.h"
#include "ra/objects/weapon.h"

namespace ra {

using enum engine::window::KeyNumber;

void HandleDebugKey(const engine::window::KeyNumber key) {
  // The scenario's own playable area, in cells, while Alt+Z has it widened.
  static std::optional<base::Rect> scenario_area;

  if (!key || key & KN_BUTTON) {
    return;
  }

  if (TheDebugState().developer_mode()) {
    switch (static_cast<int>(key)) {
      // Opens the chronal vortex at the mouse, or closes the open one.
      case KN_BACKSPACE:

        if (TheWorld().chronal_vortex().Is_Active()) {
          TheWorld().chronal_vortex().Disappear();
        } else {
          const Cell cell = TheMap().DisplayClass::Click_Cell_Calc(
              game::TheMouse().x(), game::TheMouse().y());
          if (cell != Cell::None()) {
            TheWorld().chronal_vortex().Appear(cell.Center());
          }
        }
        break;

      // Records the screen to cap####.pcx files; see CaptureMotionFrame().
      case KN_J:
        TheDebugState().set_motion_capture(true);
        break;

      // Gives the player every special weapon, charged, for one use each.
      case KN_P: {
        for (const SpecialWeaponType weapon :
             magic_enum::enum_values<SpecialWeaponType>()) {
          ThePlayer()->SuperWeapon.at(weapon).Enable(true, true);
          ThePlayer()->SuperWeapon.at(weapon).Forced_Charge(true);
          TheMap().Add(RTTI_SPECIAL, static_cast<int>(weapon));
          base::At(TheMap().Column, 1).Flag_To_Redraw();
        }
      } break;

      // Flashes the power bar and the credits, to look at the effect.
      case KN_I: {
        TheMap().Flash_Power();
        TheMap().Flash_Money();
      } break;

      // Puts a Hind on the ground at the mouse, unless the cell there is
      // shrouded, blocked or off the map.
      case KN_O: {
        auto* helicopter = base::NewPooled<AircraftClass>(
            AIRCRAFT_HIND, ThePlayer()->Class->House);
        if (helicopter) {
          helicopter->Height = 0;
          if (!helicopter->Unlimbo(
                  TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                          game::TheMouse().y()),
                  game::Direction::kNorth)) {
            // Left in limbo it would count as one the house owns for the rest
            // of the mission.
            base::DeletePooled(helicopter);
          }
        }
      } break;

      // The same with a Longbow.
      case KN_B: {
        auto* helicopter = base::NewPooled<AircraftClass>(
            AIRCRAFT_LONGBOW, ThePlayer()->Class->House);
        if (helicopter) {
          helicopter->Height = 0;
          if (!helicopter->Unlimbo(
                  TheMap().Pixel_To_Coord(game::TheMouse().x(),
                                          game::TheMouse().y()),
                  game::Direction::kNorth)) {
            // Left in limbo it would count as one the house owns for the rest
            // of the mission.
            base::DeletePooled(helicopter);
          }
        }
      } break;

      // Sets off an explosion at the mouse, strong enough to destroy most
      // things, with a random warhead.
      case KN_GRAVE: {
        const WarheadType warhead = RandomPick(WARHEAD_HE, WARHEAD_FIRE);
        const Coordinate coord =
            TheMap().Pixel_To_Coord(game::TheMouse().x(), game::TheMouse().y());
        const int damage = 1000;
        base::NewPooled<AnimClass>(
            Combat_Anim(damage, warhead, TheMap().at(coord).Land_Type()),
            coord);
        Explosion_Damage(coord, damage, nullptr, warhead);
      } break;

      // Toggles whether the player can build everything.
      case KN_C:
        TheDebugState().set_build_anything(!TheDebugState().build_anything());
        ThePlayer()->IsRecalcNeeded = true;

        // Every building offers its own list of things to build, so each has to
        // look again at what the switch allows.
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

      case Alt(KN_W):
        ThePlayer()->Flag_To_Win();
        break;

      case Alt(KN_L):
        ThePlayer()->Flag_To_Lose();
        break;

      // Sells the first selected object if it is a building, or removes it.
      case KN_DELETE:
        if (std::ssize(TheWorld().current_object())) {
          TheMap().Recalc();
          if (base::At(TheWorld().current_object(), 0)->What_Am_I() ==
              RTTI_BUILDING) {
            dynamic_cast<BuildingClass*>(
                base::At(TheWorld().current_object(), 0))
                ->Sell_Back(1);
          } else {
            ObjectClass* object = base::At(TheWorld().current_object(), 0);
            object->Unselect();
            object->Limbo();
            base::DeletePooled(object);
          }
        }
        break;

      // Damages the first selected object a little.
      case Shift(KN_DELETE):
        if (std::ssize(TheWorld().current_object())) {
          TheMap().Recalc();
          int damage = 50;
          base::At(TheWorld().current_object(), 0)
              ->Take_Damage(damage, 0, WARHEAD_SA);
        }
        break;

      // Starts placing another object of the first selected object's type, for
      // the same house.
      // TODO: The object can never be placed. The click sends a PLACE event,
      // and HouseClass::Place_Object() ignores one that no factory stands
      // behind. Only a right click ends the placement, and the object then
      // stays in limbo for the rest of the mission.
      case KN_INSERT:
        if (std::ssize(TheWorld().current_object())) {
          TheMap().PendingObject =
              &base::At(TheWorld().current_object(), 0)->Class_Of();
          TheMap().PendingHouse =
              base::At(TheWorld().current_object(), 0)->Owner();
          TheMap().PendingObjectPtr = TheMap().PendingObject->Create_One_Of(
              HouseClass::As_Pointer(TheMap().PendingHouse));
          if (TheMap().PendingObjectPtr) {
            TheMap().Set_Cursor_Pos();
            TheMap().Set_Cursor_Shape(TheMap().PendingObject->Occupy_List());
          }
        }
        break;

      // Toggles drawing each cell's numbers instead of its terrain.
      case KN_V:
      case KN_F3:
        TheDebugState().set_show_cell_info(!TheDebugState().show_cell_info());
        TheMap().Flag_To_Redraw(true);
        break;

      // Draws the first selected unit's sight range as a white circle and its
      // primary weapon's range as a red one. They go straight to the visible
      // page, so they last until the map under them is redrawn.
      case KN_F7:
        if (std::ssize(TheWorld().current_object()) &&
            base::At(TheWorld().current_object(), 0)->Is_Techno()) {
          const auto& type = dynamic_cast<const TechnoTypeClass&>(
              base::At(TheWorld().current_object(), 0)->Class_Of());
          // SightRange is in cells, a weapon's Range in leptons.
          const int sight_range = type.SightRange * 256;
          int weapon_range = 0;
          if (type.PrimaryWeapon != nullptr) {
            weapon_range = type.PrimaryWeapon->Range;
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
          const Coordinate muzzle =
              base::At(TheWorld().current_object(), 0)->Fire_Coord(0);

          // Each circle is 26 chords of 10 steps of the 256-step circle. The
          // last chord overshoots north, which closes the circle.
          // A chord with an end too far off the view to have a pixel is left
          // out.
          for (int angle = 0; angle < 255; angle += 10) {
            int x = 0;
            int y = 0;
            int x1 = 0;
            int y1 = 0;
            const game::Direction from = game::Direction(angle);
            const game::Direction to = game::Direction(angle + 10);

            if (TheMap().Coord_To_Pixel(
                    Coord_Move(center, from,
                               static_cast<uint16_t>(sight_range)),
                    x, y) &&
                TheMap().Coord_To_Pixel(
                    Coord_Move(center, to, static_cast<uint16_t>(sight_range)),
                    x1, y1)) {
              view.DrawLine(x, y, x1, y1, game::kWhite);
            }
            if (TheMap().Coord_To_Pixel(
                    Coord_Move(muzzle, from,
                               static_cast<uint16_t>(weapon_range)),
                    x, y) &&
                TheMap().Coord_To_Pixel(
                    Coord_Move(muzzle, to, static_cast<uint16_t>(weapon_range)),
                    x1, y1)) {
              view.DrawLine(x, y, x1, y1, game::kRed);
            }
          }
        }
        break;

      // Toggles showing the whole map regardless of the shroud.
      case Ctrl(KN_F4):
        TheDebugState().set_unshroud(!TheDebugState().unshroud());
        TheMap().Flag_To_Redraw(true);
        break;

      default:
        break;
    }
  }
}

}  // namespace ra
