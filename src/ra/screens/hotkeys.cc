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

// File: Dispatches keyboard commands while the tactical map is displayed.

#include "ra/screens/hotkeys.h"

#include <array>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include "base/array.h"
#include "engine/window/keyboard.h"
#include "game/core/cell_size.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_keys.h"
#include "ra/debug/debug_state.h"
#include "ra/editor/mapedit.h"
#include "ra/map/selection.h"
#include "ra/map/world.h"
#include "ra/net/chat.h"
#include "ra/net/event.h"
#include "ra/net/network.h"
#include "ra/net/queue.h"
#include "ra/net/session.h"
#include "ra/objects/building.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/screens/goptions.h"
#include "ra/screens/special_options.h"
#include "ra/startup/game_state.h"

namespace ra {

using enum engine::window::KeyNumber;

// Records or restores one of the player's tactical-view bookmarks.
// action: 0 = jump the view back to the remembered location,
//         1 = remember the current view location.
//
// Bookmarks are stored biased by half a screen -- eight rows down and ten
// columns across from the tactical corner -- so the cell recorded is the middle
// of what the player was looking at, not its top left corner.
static void Handle_View(const int view, const int action) {
  if (view >= 0 && view < Scenario::kBookmarkCount) {
    if (action == 0) {
      TheMap().Set_Tactical_Position(TheScenario()
                                         .bookmark(view)
                                         .Offset(-(MAP_CELL_W * 8) - 10)
                                         .Center()
                                         .Whole());

      // Win95 scrolling logic cant handle just jumps in screen position so
      // redraw the lot.
      TheMap().Flag_To_Redraw(true);
    } else {
      TheScenario().set_bookmark(view, Cell::Containing(TheMap().TacticalCoord)
                                           .Offset((MAP_CELL_W * 8) + 10));
    }
  }
}

// Handles keyboard input while the tactical map is displayed.
//
// Every clause that recognizes a key sets input to KN_NONE, so a key is only
// ever acted on once no matter how many clauses could match it. Message input
// gets first refusal for that reason: a player typing chat must not also be
// commanding their units.
void Keyboard_Process(engine::window::KeyNumber& input) {
  ObjectClass* obj = nullptr;

  // Don't do anything if there is not keyboard event.
  if (input == KN_NONE) {
    return;
  }
  // For network & modem, process user input for inter-player messages.
  Message_Input(input);

  // The modifier bits are stripped from the "plain" value of the key so that
  // a comparison to KN_1, for example, holds whichever modifier is down.
  const engine::window::KeyNumber plain =
      engine::window::WithoutModifiers(input);
  // A copy: the clauses below clear input once they handle the key.
  const engine::window::KeyNumber key = input;

  if constexpr (config::kCheatKeysEnabled) {
    if (TheDebugState().developer_mode()) {
      switch (static_cast<int>(input)) {
        case Shift(KN_M):
        case Alt(KN_M):
        case Ctrl(KN_M):
          for (const HousesType house : magic_enum::enum_values<HousesType>()) {
            HouseClass::As_Pointer(house)->Refund_Money(10000);
          }
          break;

        default:
          break;
      }
    }
  }

  if constexpr (config::kCheatKeysEnabled) {
    if (TheDebugState().playtest() && input == Alt(KN_W)) {
      ThePlayer()->Blockage = 0;
      ThePlayer()->Flag_To_Win();
    }

    if (((TheDebugState().developer_mode() || TheDebugState().playtest()) &&
         plain == KN_F4) &&
        (TheSession().Type == GAME_NORMAL)) {
      TheDebugState().set_unshroud(!TheDebugState().unshroud());
      TheMap().Flag_To_Redraw(true);
      // HandleDebugKey() toggles it on Ctrl+F4, which would undo this.
      input = KN_NONE;
    }

    if (TheDebugState().developer_mode() && input == KN_SLASH) {
      if (TheSession().Type != GAME_NORMAL) {
        TheGameState().special_dialog() = SDLG_SPECIAL;
        input = KN_NONE;
      } else {
        RunSpecialOptionsDialog();
      }
    }
  }

  // Process prerecorded team selection. This will be an additive select
  // if the SHIFT key is held down. It will create the team if the
  // CTRL or ALT key is held down.
  int action = 0;
  if (HasShift(input)) {
    action = 1;
  }
  if (HasAlt(input)) {
    action = 3;
  }
  if (HasCtrl(input)) {
    action = 2;
  }

  // If the "N" key is pressed, then select the next object.
  if (key != 0 && key == TheOptions().KeyNext) {
    if (action) {
      obj = MapEditClass::Prev_Object(
          std::ssize(TheWorld().current_object())
              ? base::At(TheWorld().current_object(), 0)
              : nullptr);
    } else {
      obj = MapEditClass::Next_Object(
          std::ssize(TheWorld().current_object())
              ? base::At(TheWorld().current_object(), 0)
              : nullptr);
    }
    if (obj != nullptr) {
      Unselect_All();
      obj->Select();
      TheMap().Center_Map();
      TheMap().Flag_To_Redraw(true);
    }
    input = KN_NONE;
  }
  if (key != 0 && key == TheOptions().KeyPrevious) {
    if (action) {
      obj = MapEditClass::Next_Object(
          std::ssize(TheWorld().current_object())
              ? base::At(TheWorld().current_object(), 0)
              : nullptr);
    } else {
      obj = MapEditClass::Prev_Object(
          std::ssize(TheWorld().current_object())
              ? base::At(TheWorld().current_object(), 0)
              : nullptr);
    }
    if (obj != nullptr) {
      Unselect_All();
      obj->Select();
      TheMap().Center_Map();
      TheMap().Flag_To_Redraw(true);
    }
    input = KN_NONE;
  }

  // All selected units will go into idle mode.
  if (key != 0 && key == TheOptions().KeyStop) {
    if (std::ssize(TheWorld().current_object())) {
      for (int index = 0; index < std::ssize(TheWorld().current_object());
           index++) {
        const ObjectClass* tech = base::At(TheWorld().current_object(), index);

        if (tech != nullptr &&
            (tech->Can_Player_Move() ||
             (tech->Can_Player_Fire() && tech->What_Am_I() != RTTI_BUILDING))) {
          TheNetwork().out_list().Add(
              EventClass(EventClass::IDLE, Target::Of(tech)));
        }
      }
    }
    input = KN_NONE;
  }

  // All selected units will attempt to go into guard area mode.
  if (key != 0 && key == TheOptions().KeyGuard) {
    if (std::ssize(TheWorld().current_object())) {
      for (int index = 0; index < std::ssize(TheWorld().current_object());
           index++) {
        const ObjectClass* tech = base::At(TheWorld().current_object(), index);

        if (tech != nullptr && tech->Can_Player_Move() &&
            tech->Can_Player_Fire()) {
          TheNetwork().out_list().Add(
              EventClass(Target::Of(tech), MISSION_GUARD_AREA));
        }
      }
    }
    input = KN_NONE;
  }

  // All selected units will attempt to scatter.
  if (key != 0 && key == TheOptions().KeyScatter) {
    if (std::ssize(TheWorld().current_object())) {
      for (int index = 0; index < std::ssize(TheWorld().current_object());
           index++) {
        const ObjectClass* tech = base::At(TheWorld().current_object(), index);

        if (tech != nullptr && tech->Can_Player_Move()) {
          TheNetwork().out_list().Add(
              EventClass(EventClass::SCATTER, Target::Of(tech)));
        }
      }
    }
    input = KN_NONE;
  }

  // Center the map around the currently selected objects. If no
  // objects are selected, then fall into the home case.
  if (key != 0 &&
      (key == TheOptions().KeyHome1 || key == TheOptions().KeyHome2)) {
    if (std::ssize(TheWorld().current_object())) {
      TheMap().Center_Map();
      TheMap().Flag_To_Redraw(true);
      input = KN_NONE;
    } else {
      input = TheOptions().KeyBase;
    }
  }

  // Center the map about the construction yard or construction vehicle
  // if one is present.
  if (key != 0 && key == TheOptions().KeyBase) {
    Unselect_All();
    if (ThePlayer()->CurBuildings) {
      for (int index = 0; index < TheObjectHeaps().building().Count();
           index++) {
        BuildingClass* building = TheObjectHeaps().building().ActiveAt(index);

        if (building != nullptr && !building->IsInLimbo &&
            building->House == ThePlayer() && *building == STRUCT_CONST) {
          Unselect_All();
          building->Select();
          if (building->IsLeader) {
            break;
          }
        }
      }
    }
    if (std::ssize(TheWorld().current_object()) == 0 && ThePlayer()->CurUnits) {
      for (int index = 0; index < TheObjectHeaps().unit().Count(); index++) {
        UnitClass* unit = TheObjectHeaps().unit().ActiveAt(index);

        if (unit != nullptr && !unit->IsInLimbo && unit->House == ThePlayer() &&
            *unit == UNIT_MCV) {
          Unselect_All();
          unit->Select();
          break;
        }
      }
    }
    if (std::ssize(TheWorld().current_object())) {
      TheMap().Center_Map();
    } else {
      if (ThePlayer()->Center) {
        TheMap().Center_Map(ThePlayer()->Center);
      }
    }
    TheMap().Flag_To_Redraw(true);
    input = KN_NONE;
  }

  // Toggle the status of formation for the current team
  if (key != 0 && key == TheOptions().KeyFormation) {
    Toggle_Formation();
    input = KN_NONE;
  }

  // In multiplayer the resign key brings up the surrender dialog. Single
  // player has the mission abort in the options menu instead: surrendering
  // there would only self-destruct the base and lose the mission.
  if (key != 0 && key == TheOptions().KeyResign) {
    if (TheSession().Type != GAME_NORMAL && !TheGameState().player_loses() &&
        !ThePlayer()->IsDefeated) {
      TheGameState().special_dialog() = SDLG_SURRENDER;
    }
    input = KN_NONE;
  }

  // Handle making and breaking alliances.
  if (key != 0 && key == TheOptions().KeyAlliance) {
    if ((TheSession().Type != GAME_NORMAL ||
         TheDebugState().developer_mode()) &&
        (std::ssize(TheWorld().current_object()) && !ThePlayer()->IsDefeated) &&
        (base::At(TheWorld().current_object(), 0)->Owner() !=
         ThePlayer()->Class->House)) {
      TheNetwork().out_list().Add(EventClass(
          EventClass::ALLY,
          static_cast<int>(base::At(TheWorld().current_object(), 0)->Owner())));
    }

    input = KN_NONE;
  }

  // Select all the units on the current display. This is equivalent to
  // drag selecting the whole view.
  if (key != 0 && key == TheOptions().KeySelectView) {
    // The corners are leptons relative to the tactical view, so 0 is its top
    // left and the size below is its full extent -- a drag select of everything
    // on screen.
    TheMap().Select_These(Coordinate{},
                          Coordinate::FromLeptons(TheMap().TacLeptonWidth,
                                                  TheMap().TacLeptonHeight));
    input = KN_NONE;
  }

  // Toggles the repair state similarly to pressing the repair button.
  if (key != 0 && key == TheOptions().KeyRepair) {
    TheMap().Repair_Mode_Control(-1);
    input = KN_NONE;
  }

  // Toggles the sell state similarly to pressing the sell button.
  if (key != 0 && key == TheOptions().KeySell) {
    TheMap().Sell_Mode_Control(-1);
    input = KN_NONE;
  }

  // Toggles the map zoom mode similarly to pressing the map button.
  if (key != 0 && key == TheOptions().KeyMap) {
    TheMap().Zoom_Mode_Control();
    input = KN_NONE;
  }

  // Scrolls the sidebar up one slot.
  if (key != 0 && key == TheOptions().KeySidebarUp) {
    TheMap().Scroll(true, -1);
    input = KN_NONE;
  }

  // Scrolls the sidebar down one slot.
  if (key != 0 && key == TheOptions().KeySidebarDown) {
    TheMap().Scroll(false, -1);
    input = KN_NONE;
  }

  // Brings up the options dialog box.
  if (key != 0 &&
      (key == TheOptions().KeyOption1 || key == TheOptions().KeyOption2)) {
    TheMap().Help_Text(TXT_NONE);  // Turns off help text.
    Queue_Options();
    input = KN_NONE;
  }

  // Scrolls the tactical map in the direction specified.
  int distance = game::kCellWidthLeptons;
  if (key != 0 && key == TheOptions().KeyScrollLeft) {
    TheMap().Scroll_Map(game::Direction::kWest, distance, true);
    input = KN_NONE;
  }
  if (key != 0 && key == TheOptions().KeyScrollRight) {
    TheMap().Scroll_Map(game::Direction::kEast, distance, true);
    input = KN_NONE;
  }
  if (key != 0 && key == TheOptions().KeyScrollUp) {
    TheMap().Scroll_Map(game::Direction::kNorth, distance, true);
    input = KN_NONE;
  }
  if (key != 0 && key == TheOptions().KeyScrollDown) {
    TheMap().Scroll_Map(game::Direction::kSouth, distance, true);
    input = KN_NONE;
  }

  // Teams are handled by the 10 special team keys. The manual comparison
  // to the KN numbers is because the Windows keyboard driver can vary
  // the base code number for the key depending on the shift or alt key
  // state!
  if (input != 0 && (plain == TheOptions().KeyTeam1 || plain == KN_1)) {
    Handle_Team(0, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam2 || plain == KN_2)) {
    Handle_Team(1, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam3 || plain == KN_3)) {
    Handle_Team(2, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam4 || plain == KN_4)) {
    Handle_Team(3, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam5 || plain == KN_5)) {
    Handle_Team(4, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam6 || plain == KN_6)) {
    Handle_Team(5, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam7 || plain == KN_7)) {
    Handle_Team(6, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam8 || plain == KN_8)) {
    Handle_Team(7, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam9 || plain == KN_9)) {
    Handle_Team(8, action);
    input = KN_NONE;
  }
  if (input != 0 && (plain == TheOptions().KeyTeam10 || plain == KN_0)) {
    Handle_Team(9, action);
    input = KN_NONE;
  }

  // Handle the bookmark hotkeys.
  if (input != 0 && plain == TheOptions().KeyBookmark1 &&
      !TheDebugState().map_editor_active()) {
    Handle_View(0, action);
    input = KN_NONE;
  }
  if (input != 0 && plain == TheOptions().KeyBookmark2 &&
      !TheDebugState().map_editor_active()) {
    Handle_View(1, action);
    input = KN_NONE;
  }
  if (input != 0 && plain == TheOptions().KeyBookmark3 &&
      !TheDebugState().map_editor_active()) {
    Handle_View(2, action);
    input = KN_NONE;
  }
  if (input != 0 && plain == TheOptions().KeyBookmark4 &&
      !TheDebugState().map_editor_active()) {
    Handle_View(3, action);
    input = KN_NONE;
  }

  if constexpr (config::kCheatKeysEnabled) {
    if (input != 0 && TheDebugState().developer_mode() && !IsRelease(input)) {
      HandleDebugKey(input);
    }
  }
}

game::Facing KN_To_Facing(const engine::window::KeyNumber input) {
  switch (static_cast<int>(engine::window::WithoutModifiers(input))) {
    case KN_LEFT:
      return game::Facing::kWest;

    case KN_RIGHT:
      return game::Facing::kEast;

    case KN_UP:
      return game::Facing::kNorth;

    case KN_DOWN:
      return game::Facing::kSouth;

    case KN_UPLEFT:
      return game::Facing::kNorthWest;

    case KN_UPRIGHT:
      return game::Facing::kNorthEast;

    case KN_DOWNLEFT:
      return game::Facing::kSouthWest;

    case KN_DOWNRIGHT:
      return game::Facing::kSouthEast;

    default:
      break;
  }
  return game::Facing::kNone;
}

}  // namespace ra
