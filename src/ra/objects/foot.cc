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

/* $Header: /CounterStrike/FOOT.CPP 2     3/06/97 1:46p Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : FOOT.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : April 22, 1994 *
 *                                                                                             *
 *                  Last Update : October 5, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * FootClass::AI -- Handle general movement AI. *
 *   FootClass::Active_Click_With -- Initiates attack or move according to
 * target clicked on. * FootClass::Active_Click_With -- Performs action as a
 * result of left mouse click. * FootClass::Adjust_Dest -- Adjust candidate
 * movement cell to account for formation. * FootClass::Approach_Target -- Sets
 * the navigation computer to approach target object. *
 *   FootClass::Assign_Destination -- Assigns specified destination to NavCom. *
 *   FootClass::Basic_Path -- Finds the basic path for a ground object. *
 *   FootClass::Body_Facing -- Set the body rotation/facing. *
 *   FootClass::Can_Demolish -- Checks to see if this object can be sold back. *
 *   FootClass::Can_Enter_Cell -- Checks to see if the object can enter cell
 *   specified. * FootClass::Clear_Navigation_List -- Clears out the navigation
 *   queue. * FootClass::Death_Announcement -- Announces the death of a unit. *
 *   FootClass::Detach -- Detaches a target from tracking systems. *
 *   FootClass::Detach_All -- Removes this object from the game system. *
 *   FootClass::Enters_Building -- When unit enters a building for some reason.
 * * FootClass::FootClass -- Normal constructor for the foot class object. *
 *   FootClass::Greatest_Threat -- Fetches the greatest threat to this object. *
 *   FootClass::Handle_Navigation_List -- Processes the navigation queue. *
 *   FootClass::Is_Allowed_To_Leave_Map -- Checks to see if it can leave the map
 *   and the game. * FootClass::Is_On_Priority_Mission -- Checks to see if this
 *   object should be given priority* FootClass::Is_Recruitable -- Determine if
 *   this object is recruitable as a team members. * FootClass::Likely_Coord --
 *   Fetches the coordinate the object will be at shortly. * FootClass::Mark --
 *   Unit interface to map rendering system. * FootClass::Mission_Attack -- AI
 *   for heading towards and firing upon target. * FootClass::Mission_Capture --
 *   Handles the capture mission. * FootClass::Mission_Enter -- Enter
 *   (cooperatively) mission handler. * FootClass::Mission_Guard_Area -- Causes
 *   unit to guard an area about twice weapon range. * FootClass::Mission_Hunt
 * -- Handles the default hunt order. * FootClass::Mission_Move -- AI process
 * for moving a vehicle to its destination. * FootClass::Mission_Retreat --
 * Handle reatreat from map mission for mobile objects. *
 *   FootClass::Offload_Tiberium_Bail -- Fetches the Tiberium to offload per
 *   step. * FootClass::Override_Mission -- temporarily overrides a units
 * mission
 *   * FootClass::Per_Cell_Process -- Perform action based on once-per-cell
 *   condition. * FootClass::Queue_Navigation_List -- Add a target to the
 * objects navigation list. * FootClass::Receive_Message -- Movement related
 * radio messages are handled here. * FootClass::Rescue_Mission -- Calls this
 * unit to the rescue. * FootClass::Restore_Mission -- Restores an overridden
 * mission * FootClass::Sell_Back -- Causes this object to be sold back. *
 *   FootClass::Set_Speed -- Initiate unit movement physics. * FootClass::Sort_Y
 *   -- Determine the sort coordinate for foot class objects. *
 *   FootClass::Start_Driver -- This starts the driver heading to the
 * destination desired. * FootClass::Stop_Driver -- This routine clears the
 * driving state of the object. * FootClass::Stun -- Prepares a ground
 * travelling object for removal. * FootClass::Take_Damage -- Handles taking
 * damage to this object. * FootClass::Unlimbo -- Unlimbos object and performs
 * special fixups. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/objects/foot.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>

#include "absl/log/check.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "engine/window/hardware_cursor.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/mph.h"
#include "game/ui/input.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/team.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/assets/audio.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/core/target.h"
#include "ra/data/rules.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/event.h"
#include "ra/net/network.h"
#include "ra/objects/building.h"
#include "ra/objects/cell.h"
#include "ra/objects/infantry.h"
#include "ra/objects/mission.h"
#include "ra/objects/object.h"
#include "ra/objects/radio.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/startup/game_state.h"

namespace ra {

/***********************************************************************************************
 * FootClass::FootClass -- Default constructor for foot class objects. *
 *                                                                                             *
 *    This is the default constructor for FootClass objects. It sets the foot
 *class values to  * their default starting settings. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/23/1994 JLB : Created. *
 *=============================================================================================*/
FootClass::FootClass(RTTIType rtti, int id, HousesType house)
    : TechnoClass(rtti, id, house),
      IsScanLimited(false),
      IsInitiated(false),
      IsNewNavCom(false),
      IsPlanningToLook(false),
      IsDeploying(false),
      IsFiring(false),
      IsRotating(false),
      IsDriving(false),
      IsUnloading(false),
      IsFormationMove(false),
      IsNavQueueLoop(false),
      IsScattering(false),
      Speed(0),
      SpeedBias(1),
      XFormOffset(kNoFormationOffset),
      YFormOffset(kNoFormationOffset),
      NavCom(Target{}),
      SuspendedNavCom(Target{}),
      Group(kNoGroup),
      Member(nullptr),
      PathThreshhold(game::MOVE_CLOAK),
      PathDelay(0),
      TryTryAgain(kPathRetry),
      BaseAttackTimer(0),
      FormationSpeed(SPEED_FOOT),
      FormationMaxSpeed(game::kMphImmobile),
      HeadToCoord() {
  Path[0] = game::Facing::kNone;
  for (int index = 0; index < std::ssize(NavQueue); index++) {
    base::At(NavQueue, index) = Target{};
  }
}

/***********************************************************************************************
 * FootClass::Set_Speed -- Initiate unit movement physics. *
 *                                                                                             *
 *    This routine is used to set a unit's velocity control structure. * The
 *game will then process the unit's movement during the momentum * physics
 *calculation. *
 *                                                                                             *
 * INPUT:   unit  -- Pointer to the unit to alter. *
 *                                                                                             *
 *          speed -- Throttle setting (0=stop, 255=full throttle). *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/07/1992 JLB : Created. * 09/24/1993 JLB : Revised for faster
 *speed.                                                * 04/02/1994 JLB :
 *Revised for new system.                                                  *
 *   04/15/1994 JLB : Converted to member function. * 07/21/1994 JLB :
 *Simplified.                                                              *
 *=============================================================================================*/
void FootClass::Set_Speed(int speed) {
  DCHECK(IsActive);

  Speed = static_cast<int>(static_cast<uint32_t>(speed) & 0xFFU);
}

/***********************************************************************************************
 * FootClass::Mark -- Unit interface to map rendering system. *
 *                                                                                             *
 *    This routine is the interface function for units as they relate to * the
 *map rendering system. Whenever a unit's imagery changes, this * function is
 *called.                                                                      *
 *                                                                                             *
 * INPUT:   mark  -- Type of image change (MARK_UP, _DOWN, _CHANGE) * MARK_UP --
 *Unit is removed.                                                    *
 *             MARK_CHANGE -- Unit alters image but doesn't move. * MARK_DOWN --
 *Unit is overlaid onto existing icons.                              *
 *                                                                                             *
 * OUTPUT:  bool; Did the marking operation succeed? Failure could be the result
 *of marking    * down when it is already down, or visa versa. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/14/1991 JLB : Created. * 04/15/1994 JLB : Converted to member
 *function.                                            * 12/23/1994 JLB :
 *Performs low level check before processing.                              *
 *=============================================================================================*/
bool FootClass::Mark(MarkType mark) {
  DCHECK(IsActive);

  if (TechnoClass::Mark(mark)) {
    //		short list[32];
    const Cell cell = Cell::Containing(Coord);

    if (In_Which_Layer() != LAYER_GROUND &&
        (mark == MARK_UP || mark == MARK_DOWN)) {
      mark = MARK_CHANGE;
    }

    /*
    **	Inform the map of the refresh, occupation, and overlap
    **	request.
    */
    switch (mark) {
      case MARK_UP:
        TheMap().Pick_Up(cell, this);
        break;

      case MARK_DOWN:
        TheMap().Place_Down(cell, this);
        break;

      case MARK_CHANGE_REDRAW:
        TheMap().Refresh_Cells(cell, Overlap_List(true));
        TheMap().Refresh_Cells(cell, Occupy_List());
        break;

      case MarkType::MARK_CHANGE:
      case MarkType::MARK_OVERLAP_DOWN:
      case MarkType::MARK_OVERLAP_UP:
      default:
        TheMap().Refresh_Cells(cell, Overlap_List());
        TheMap().Refresh_Cells(cell, Occupy_List());
        break;
    }
    return true;
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Basic_Path -- Finds the basic path for a ground object. *
 *                                                                                             *
 *    This is a common routine used by both infantry and other ground travelling
 *units. It     * will fill in the unit's basic path to the NavCom destination.
 **
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was a path found? A failure to find a path means either the
 *target cannot    * be found or the terrain prohibits the unit's movement. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/17/1994 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Basic_Path() {
  DCHECK(IsActive);

  PathType* path = nullptr;  // Pointer to path control structure.
  bool skip_path = false;

  Path[0] = game::Facing::kNone;

  if (NavCom) {
    Cell cell = NavCom.AsCell();

    /*
    **	When the navigation computer is set to a location that is impassible,
    *then *	find a nearby cell that can be entered and try to head toward
    *that instead. *	EXCEPT when that cell is very close -- then just bail.
    */
    const int dist = Distance(NavCom);
    const int checkdist = Team != nullptr ? TheRules().StrayDistance
                                          : TheRules().CloseEnoughDistance;
    if (Can_Enter_Cell(cell) > game::MOVE_CLOAK && dist > checkdist) {
      const Cell cell2 = TheMap().Nearby_Location(
          cell, Techno_Type_Class()->Speed,
          TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone),
          Techno_Type_Class()->MZone);
      if (cell2.index() != 0 &&
          ra::Distance(cell.Center(), cell2.Center()) < dist) {
        cell = cell2;
      }
    }

    if (What_Am_I() == RTTI_INFANTRY) {
      const Cell mycell = Cell::Containing(Center_Coord());
      ObjectClass* obj = TheMap().at(mycell).Cell_Occupier();
      while (obj) {
        if (obj != this && obj->What_Am_I() == RTTI_INFANTRY) {
          auto* inf = dynamic_cast<InfantryClass*>(obj);
          if (inf->NavCom == NavCom && inf->Path[0] != game::Facing::kNone) {
            if (Cell::Containing(inf->Head_To_Coord()) ==
                Cell::Containing(inf->Coord)) {
              base::CopyBytes(std::as_writable_bytes(std::span(Path)),
                              std::as_bytes(std::span(inf->Path).subspan(1)),
                              sizeof(Path) - sizeof(Path[0]));
            } else {
              base::CopyBytes(std::as_writable_bytes(std::span(Path)),
                              std::as_bytes(std::span(inf->Path)),
                              sizeof(Path));
            }
            if (Path[0] != game::Facing::kNone) {
              skip_path = true;
            }
            break;
          }
        }
        obj = obj->Next;
      }
    }

    if (!skip_path) {
      Mark(MARK_UP);
      Path[0] = game::Facing::kNone;  // Probably not necessary, but...

      /*
      **	Try to find a path to the destination. If a failure occurs, then
      *keep trying *	with greater determination until either a complete
      *failure occurs, or a decent *	path was found.
      */
      bool found1 = false;  // Found a best path yet?
      PathType path1{};
      game::Facing workpath1[200];  // Staging area for path list.
      //			Facing	workpath2[200];	// Staging area
      // for path list.
      game::MoveType maxtype = game::MOVE_TEMP;
      if (!House->IsHuman) {
        maxtype = game::MOVE_TEMP;
        //				maxtype = MOVE_DESTROYABLE;
      } else {
        /*
        **	For simple movement missions by the human player, then don't
        **	consider friendly units as passable if close to the destination.
        **	This will prevent a human controlled unit from just sitting next
        **	to a destination just because there is another friendly unit
        **	occupying the destination location.
        */
        if (mission_state().current() == MISSION_MOVE &&
            Distance(NavCom) < TheRules().CloseEnoughDistance) {
          maxtype = game::MOVE_DESTROYABLE;
        }
      }

      /*
      **	Try to find a path to the destination. If there is a path
      **	failure, then try a more severe path method until the
      **	maximum severity is reached.
      */
      for (;;) {
        path =
            Find_Path(cell, workpath1, sizeof(workpath1), PathThreshhold);
        if (path && path->Cost) {
          path1 = *path;
          found1 = true;
          break;
        }

        /*
        **	A valid path was not found. Try the next greater path severity
        **	level if the severity can be increased. If not, then consider
        *this *	a total failure.
        */
        PathThreshhold++;
        if (PathThreshhold > maxtype) {
          break;
        }
      }

      /*
      **	If a good path was found, then record it in the object's path
      **	list.
      */
      if (found1) {
        base::CopyBytes(base::ObjectBytes(Path), base::ObjectBytes(workpath1),
               base::ToSize(std::min(path->Length, static_cast<int>(sizeof(Path)))));
      }

      Mark(MARK_DOWN);
    }

    PathDelay.Set(TheRules().PathDelay * kTicksPerMinute);
    if (Path[0] != game::Facing::kNone) {
      return true;
    }

    /*
    **	If a basic path couldn't be determined, then abort the navigation
    *process.
    */
    Stop_Driver();
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Mission_Move -- AI process for moving a vehicle to its
 *destination.              *
 *                                                                                             *
 *    This simple AI script handles moving the vehicle to its desired
 *destination. Since       * simple movement is handled directly by the engine,
 *this routine merely waits until       * the unit has reached its destination,
 *and then causes the unit to enter idle mode.       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/18/1994 JLB : Created. * 10/02/1996 JLB : Player controlled or
 *human owned units don't scan for targets.           *
 *=============================================================================================*/
int FootClass::Mission_Move() {
  DCHECK(IsActive);

  if (!NavCom && !IsDriving && mission_state().queued() == MISSION_NONE) {
    Enter_Idle_Mode();
    return 1;
  }
  //	if (!TarCom && !House->IsPlayerControl && !House->IsHuman)
  //{
  if (!TarCom && !House->IsPlayerControl && !House->IsHuman &&
      (Team == nullptr || !Team->type()->is_suicide())) {
    Target_Something_Nearby(THREAT_RANGE);
  }
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Mission_Capture -- Handles the capture mission. *
 *                                                                                             *
 *    Capture missions are nearly the same as normal movement missions. The only
 *difference    * is that the final destination is handled in a special way so
 *that it is not marked as    * impassable. This allows the object (usually
 *infantry) the ability to walk onto the       * object and thus capture it. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game ticks to delay before calling this
 *routine.        *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/19/1995 JLB : Created. *
 *=============================================================================================*/
int FootClass::Mission_Capture() {
  DCHECK(IsActive);

  /*
  **	If there is a valid TarCom but the NavCom isn't set, then set the NavCom
  *accordingly.
  */
  if (TarCom.kind() == RTTI_BUILDING && !NavCom &&
      What_Am_I() == RTTI_INFANTRY &&
      dynamic_cast<InfantryClass*>(this)->Class->IsBomber) {
    Assign_Destination(TarCom);
  }

  if (!NavCom /*&& !radio().InContact()*/) {
    Enter_Idle_Mode();
    if (TheMap().at(Center_Coord()).Cell_Building()) {
      Scatter(Coordinate{}, true);
    }
  }
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Mission_Attack -- AI for heading towards and firing upon target. *
 *                                                                                             *
 *    This AI routine handles heading to within range of the target and then
 *firing upon       * it until it is destroyed. If the target is destroyed, then
 *the unit will change          * missions to match its "idle mode" of operation
 *(usually guarding).                       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/18/1994 JLB : Created. *
 *=============================================================================================*/
int FootClass::Mission_Attack() {
  DCHECK(IsActive);
  if (TarCom) {
    Approach_Target();
  } else {
    Enter_Idle_Mode();
  }
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Mission_Guard -- Handles the AI for guarding in place. *
 *                                                                                             *
 *    Units that are performing stationary guard duty use this AI process. They
 *will sit       * still and target any enemies that get within range. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/18/1994 JLB : Created. *
 *=============================================================================================*/
int FootClass::Mission_Guard() {
  DCHECK(IsActive);

  if (!Target_Something_Nearby(THREAT_RANGE)) {
    Random_Animate();
  }

  int dtime =
      TheRules().mission_control().at(mission_state().current()).Normal_Delay();
  if (What_Am_I() == RTTI_VESSEL) {
    switch (dynamic_cast<VesselClass*>(this)->Class->Type) {
      case VESSEL_DD:
      case VESSEL_PT:
        dtime = TheRules()
                    .mission_control()
                    .at(mission_state().current())
                    .AA_Delay();
        break;

      case VESSEL_CA:
        dtime *= 2;
        break;

      case VesselType::VESSEL_NONE:
      case VesselType::VESSEL_SS:
      case VesselType::VESSEL_TRANSPORT:
      case VesselType::VESSEL_MISSILESUB:
      case VesselType::VESSEL_CARRIER:
      default:
        break;
    }
  }
  if (What_Am_I() == RTTI_INFANTRY) {
    /*
    **	If this is a bomber type infantry and the current target is a building,
    *then go into *	sabotage mode if not already.
    */
    if (!House->IsHuman && TarCom.kind() == RTTI_BUILDING &&
        dynamic_cast<InfantryClass*>(this)->Class->IsBomber &&
        mission_state().current() != MISSION_SABOTAGE) {
      Assign_Mission(MISSION_SABOTAGE);
    }

    switch (dynamic_cast<InfantryClass*>(this)->Class->Type) {
      case INFANTRY_E1:
      case INFANTRY_E3:
        dtime = TheRules()
                    .mission_control()
                    .at(mission_state().current())
                    .AA_Delay();
        break;

      case InfantryType::INFANTRY_NONE:
      case InfantryType::INFANTRY_E2:
      case InfantryType::INFANTRY_E4:
      case InfantryType::INFANTRY_RENOVATOR:
      case InfantryType::INFANTRY_TANYA:
      case InfantryType::INFANTRY_SPY:
      case InfantryType::INFANTRY_THIEF:
      case InfantryType::INFANTRY_MEDIC:
      case InfantryType::INFANTRY_GENERAL:
      case InfantryType::INFANTRY_DOG:
      case InfantryType::INFANTRY_C1:
      case InfantryType::INFANTRY_C2:
      case InfantryType::INFANTRY_C3:
      case InfantryType::INFANTRY_C4:
      case InfantryType::INFANTRY_C5:
      case InfantryType::INFANTRY_C6:
      case InfantryType::INFANTRY_C7:
      case InfantryType::INFANTRY_C8:
      case InfantryType::INFANTRY_C9:
      case InfantryType::INFANTRY_C10:
      case InfantryType::INFANTRY_EINSTEIN:
      case InfantryType::INFANTRY_DELPHI:
      case InfantryType::INFANTRY_CHAN:
      case InfantryType::INFANTRY_SHOCK:
      case InfantryType::INFANTRY_MECHANIC:
      default:
        break;
    }
  }

  const int arm_remaining = static_cast<int>(Arm.Remaining());
  return arm_remaining != 0 ? arm_remaining : dtime + RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Mission_Hunt -- Handles the default hunt order. *
 *                                                                                             *
 *    This routine is the default hunt order for game objects. It handles
 *searching for a      * nearby object and heading toward it. The act of
 *targeting will cause it to attack        * the target it selects. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the game tick delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/17/1994 JLB : Created. *
 *=============================================================================================*/
int FootClass::Mission_Hunt() {
  DCHECK(IsActive);
  if (!Target_Something_Nearby(THREAT_NORMAL)) {
    Random_Animate();
  } else {
    if (What_Am_I() == RTTI_INFANTRY &&
        (dynamic_cast<const InfantryTypeClass&>(Class_Of()).Type ==
             INFANTRY_RENOVATOR ||
         dynamic_cast<const InfantryTypeClass&>(Class_Of()).Type ==
             INFANTRY_THIEF)) {
      Assign_Destination(TarCom);
      Assign_Mission(MISSION_CAPTURE);
    } else {
      if (What_Am_I() == RTTI_INFANTRY &&
          dynamic_cast<InfantryClass*>(this)->Class->IsBomber &&
          TarCom.kind() == RTTI_BUILDING) {
        Assign_Destination(TarCom);
        Assign_Mission(MISSION_SABOTAGE);
      } else {
        Approach_Target();
      }
    }
  }
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Stop_Driver -- This routine clears the driving state of the
 *object.              *
 *                                                                                             *
 *    This is the counterpart routine to the Start_Driver function. It clears
 *the driving      * status flags and destination coordinate record. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was driving stopped? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/17/1994 JLB : Created. * 12/12/1994 JLB : Greatly simplified. *
 *=============================================================================================*/
bool FootClass::Stop_Driver() {
  DCHECK(IsActive);

  if (HeadToCoord) {
    HeadToCoord = Coordinate{};
    Set_Speed(0);
    IsDriving = false;
    return true;
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Start_Driver -- This starts the driver heading to the destination
 *desired.       *
 *                                                                                             *
 *    Before a unit can move it must be started by this routine. This routine
 *handles          * reserving the cell and setting the driving flag. *
 *                                                                                             *
 * INPUT:   headto   -- The coordinate of the immediate drive destination. This
 *is one cell    * away from the unit's current location. *
 *                                                                                             *
 * OUTPUT:  bool; Was driving initiated? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/17/1994 JLB : Created. * 12/12/1994 JLB : Uses simple spot
 *index finder.                                           *
 *=============================================================================================*/
bool FootClass::Start_Driver(Coordinate& headto) {
  DCHECK(IsActive);

  Stop_Driver();
  if (headto) {
    HeadToCoord = headto;
    IsDriving = true;

    /*
    **	Check for crate goodie finder here.
    */
    if (TheMap().at(headto).Goodie_Check(this)) {
      return true;
    }
    if (!IsActive) {
      return false;
    }

    HeadToCoord = Coordinate{};
    IsDriving = false;
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Sort_Y -- Determine the sort coordinate for foot class objects. *
 *                                                                                             *
 *    This routine will determine the sort coordinate for foot class object.
 *This coordinate   * is usually the coordinate of the object. The exception is
 *if the object is tethered.     * In this case (presumes offloading to the
 *north), the sorting coordinate is adjusted      * so that the object will be
 *drawn on top of the transport unit.                           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate to use for sorting. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/17/1994 JLB : Created. * 11/04/1994 JLB : Sort value is
 *different when unloading from aircraft.                    *
 *=============================================================================================*/
Coordinate FootClass::Sort_Y() const {
  DCHECK(IsActive);

  if (IsUnloading) {
    return Coord + Coordinate::FromLeptons(0, 0x100);
  }
  if (radio().InContact() && IsTethered &&
      Contact_With_Whom()->What_Am_I() == RTTI_UNIT) {
    return Coord + Coordinate::FromLeptons(0, 0x100);
  }
  return Coord + Coordinate::FromLeptons(0, 0x30);
}

/***********************************************************************************************
 * FootClass::Stun -- Prepares a ground travelling object for removal. *
 *                                                                                             *
 *    This routine clears the units' navigation computer in preparation for
 *removal from the   * game. This is probably called as a result of unit
 *destruction in combat. Clearing the    * navigation computer ensures that the
 *normal AI process won't start it moving again while * the object is undergoing
 *any death animations.                                           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/23/1994 JLB : Created. *
 *=============================================================================================*/
void FootClass::Stun() {
  DCHECK(IsActive);

  Assign_Destination(Target{});
  Path[0] = game::Facing::kNone;
  Stop_Driver();
  TechnoClass::Stun();
}

/***********************************************************************************************
 * FootClass::Approach_Target -- Sets the navigation computer to approach target
 *object.       *
 *                                                                                             *
 *    This routine will set the navigation computer to approach the target
 *indicated by the    * targeting computer. It is through this function that the
 *unit nears the target so        * that weapon firing may occur. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/31/1994 JLB : Created. * 12/13/1994 JLB : Made part of
 *TechnoClass.                                                * 12/22/1994 JLB :
 *Enhanced search algorithm.                                               *
 *   05/20/1995 JLB : Always approaches if the object is off the map. *
 *=============================================================================================*/
void FootClass::Approach_Target() {
  DCHECK(IsActive);

  /*
  **	Determine that if there is an existing target it is still legal
  **	and within range.
  */
  if (TarCom) {
    const int primary = What_Weapon_Should_I_Use(TarCom);

    /*
    **	If the target is too far away then head toward it.
    */
    int maxrange = Weapon_Range(primary);
    //		int maxrange = max(Weapon_Range(0), Weapon_Range(1));

    if (!NavCom && (!In_Range(TarCom, primary) || !IsLocked)) {
      //		if (!NavCom && (Distance(TarCom) >
      // maxrange || !IsLocked)) {

      /*
      ** If the object that we are attacking is a building adjust the unit's
      ** max range so that people can stand far away from the buildings and
      ** hit them.
      */
      const BuildingClass* obj = TarCom.AsBuilding();
      if (obj) {
        maxrange += (obj->Class->Width() + obj->Class->Height()) * (0x100 / 4);
      }

      /*
      ** Adjust the max range of an infantry unit for where he is standing
      ** in the room.
      */
      maxrange -= 0x00B7;
      maxrange = std::max(maxrange, 0);

      const Coordinate tcoord = TarCom.AsCoordinate();
      Coordinate trycoord{};
      const Cell tcell = Cell::Containing(tcoord);
      Cell trycell = tcell;
      const game::Direction dir = ra::DirectionBetween(tcoord, Center_Coord());
      bool found = false;

      /*
      **	Sweep through the cells between the target and the unit, looking
      *for *	a cell that the unit can enter but which is also within weapon
      *range *	of the target. If after a reasonable search, no appropriate cell
      *could *	be found, then the target will be assigned as the movement
      *destination *	and let "the chips fall where they may."
      */
      for (int range = maxrange; range > 0x0080; range -= 0x0100) {
        static const int _angles[] = {0,  8,   -8, 16,  -16, 24, -24,
                                      32, -32, 48, -48, 64,  -64};

        for (const int _angle : _angles) {
          trycoord =
              Coord_Move(tcoord, dir + _angle, static_cast<uint16_t>(range));

          if (ra::Distance(trycoord, tcoord) < range) {
            trycell = Cell::Containing(trycoord);
            if (TheMap().In_Radar(trycell) &&
                TheMap().at(trycell).Is_Clear_To_Move(
                    Techno_Type_Class()->Speed, false, false,
                    TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone),
                    Techno_Type_Class()->MZone)) {
              //						if
              //(Can_Enter_Cell(trycell) <= MOVE_CLOAK && Map.In_Radar(trycell))
              //{
              found = true;
              break;
            }
          }
        }
        if (found) {
          break;
        }
      }

      /*
      **	If a suitable intermediate location was found, then head toward
      *it. *	Otherwise, head toward the enemy unit directly.
      */
      if (found) {
        Assign_Destination(Target::FromCell(trycell));
      } else {
        trycell = TheMap().Nearby_Location(
            trycell, Techno_Type_Class()->Speed,
            TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone),
            Techno_Type_Class()->MZone);
        Assign_Destination(Target::FromCell(trycell));
        //				Assign_Destination(TarCom);
      }
    }
  }
}

/***********************************************************************************************
 * FootClass::Mission_Guard_Area -- Causes unit to guard an area about twice
 *weapon range.     *
 *                                                                                             *
 *    This mission routine causes the unit to scan for targets out to twice its
 *weapon range   * from the home point. If a target was found, then it will be
 *attacked. The unit will      * chase the target until it gets up to to its
 *weapon range from the home position.         * In that case, it will return to
 *home position and start scanning for another target.     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with time delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/23/1994 JLB : Created. * 07/27/1995 JLB : Greatly simplified. *
 *=============================================================================================*/
int FootClass::Mission_Guard_Area() {
  DCHECK(IsActive);

  if (What_Am_I() == RTTI_UNIT &&
      dynamic_cast<UnitClass*>(this)->Class->IsToHarvest) {
    Assign_Mission(MISSION_HARVEST);
    return 1 + RandomPick(1, 10);
  }

  /*
  **	Ensure that the archive target is valid.
  */
  if (!ArchiveTarget) {
    ArchiveTarget = Target::FromCoordinate(Coord);
  }

  /*
  **	If this is a bomber type infantry and the current target is a building,
  *then go into *	sabotage mode if not already.
  */
  if (!House->IsHuman && What_Am_I() == RTTI_INFANTRY &&
      TarCom.kind() == RTTI_BUILDING &&
      dynamic_cast<InfantryClass*>(this)->Class->IsBomber &&
      mission_state().current() != MISSION_SABOTAGE) {
    Assign_Mission(MISSION_SABOTAGE);
    return 1;
  }

  /*
  **	Make sure that the unit has not strayed too far from the home position.
  **	If it has, then race back to it.
  */
  const int maxrange = Threat_Range(1) / 2;

  if (!IsFiring && !NavCom && Distance(ArchiveTarget) > maxrange) {
    Assign_Target(Target{});
    Assign_Destination(ArchiveTarget);
  }

  if (!TarCom) {
    const Coordinate old = Coord;
    Coord = ArchiveTarget.AsCoordinate();
    Target_Something_Nearby(THREAT_AREA);
    Coord = old;
    if (TarCom) {
      return 1;
    }
    Random_Animate();
  } else {
    Approach_Target();
  }

  int dtime =
      TheRules().mission_control().at(mission_state().current()).Normal_Delay();
  if (What_Am_I() == RTTI_AIRCRAFT) {
    dtime *= 2;
  }
  return dtime + RandomPick(1, 5);
}

/***********************************************************************************************
 * FootClass::Unlimbo -- Unlimbos object and performs special fixups. *
 *                                                                                             *
 *    This routine will make sure that the home position for the foot class
 *object gets        * reset. This is necessary since the home position may
 *change depending on the unit's      * transition between limbo and non-limbo
 *condition.                                        *
 *                                                                                             *
 * INPUT:   coord    -- The coordinate to unlimbo the unit at. *
 *                                                                                             *
 *          dir      -- The initial direction to give the unit. *
 *                                                                                             *
 * OUTPUT:  bool; Was the unit unlimboed successfully? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/23/1994 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Unlimbo(Coordinate coord, game::Direction dir) {
  DCHECK(IsActive);

  /*
  **	Try to unlimbo the unit.
  */
  if (TechnoClass::Unlimbo(coord, dir)) {
    /*
    **	Mobile units are always revealed to the house that owns them.
    */
    Revealed(House);

    /*
    **	Start in a still (non-moving) state.
    */
    Path[0] = game::Facing::kNone;
    return true;
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Take_Damage -- Handles taking damage to this object. *
 *                                                                                             *
 *    This routine intercepts the damage assigned to this object and if this
 *object is         * a member of a team, it informs the team that the damage
 *has occurred. The team may       * change it's priority or action based on
 *this event.                                      *
 *                                                                                             *
 * INPUT:   damage      -- The damage points inflicted on the unit. *
 *                                                                                             *
 *          distance    -- The distance from the point of damage to the unit
 *itself.           *
 *                                                                                             *
 *          warhead     -- The type of damage that is inflicted. *
 *                                                                                             *
 *          source      -- The perpetrator of the damage. By knowing who caused
 *the damage,    * the team know's who to "get even with". *
 *                                                                                             *
 * OUTPUT:  Returns with the result type of the damage. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/30/1994 JLB : Created. *
 *=============================================================================================*/
game::ResultType FootClass::Take_Damage(int& damage, int distance,
                                        WarheadType warhead,
                                        TechnoClass* source, bool forced) {
  DCHECK(IsActive);

  const game::ResultType result =
      TechnoClass::Take_Damage(damage, distance, warhead, source, forced);

  if (result != game::RESULT_NONE && Team) {
    Team->ReactToDamage(result, source);

  } else {
    if (result != game::RESULT_DESTROYED && result != game::RESULT_NONE) {
      /*
      **	Determine if the target that is currently being attacked has a
      *weapon that can *	do harm to a ground based unit. This information
      *is needed so that an appropriate *	response will occur when damage
      *is taken.
      */
      //			bool tweap = false;
      //			if (TarCom.AsTechno()) {
      //				tweap =
      //(TarCom.AsTechno()->Techno_Type_Class()->PrimaryWeapon != nullptr);
      //			}

      /*
      **	This ensures that if a unit is in sticky mode, then it will snap
      *out of *	it when it takes damage.
      */
      if (source != nullptr &&
          TheRules()
              .mission_control()
              .at(mission_state().current())
              .IsNoThreat &&
          !TheRules()
               .mission_control()
               .at(mission_state().current())
               .IsZombie) {
        Enter_Idle_Mode();
      }

      /*
      **	If this object is not part of a team and it can retaliate for
      *the damage, then have *	it try to do so. This prevents it from just
      *sitting there and taking damage.
      */
      if (source != nullptr && Is_Allowed_To_Retaliate(source)) {
        const int primary = What_Weapon_Should_I_Use(source->As_Target());
        if (In_Range(source, primary) || !House->IsHuman) {
          Assign_Target(source->As_Target());
        }

        if (mission_state().current() == MISSION_AMBUSH) {
          Assign_Mission(MISSION_HUNT);
        }

        /*
        **	Simple retaliation cannot occur because the source of the damage
        **	is too far away. If scatter logic is enabled, then scatter now.
        */
        if (!TarCom && !NavCom && TheRules().IsScatter) {
          Scatter(Coordinate{}, true);
        }

      } else {
        /*
        **	If this object isn't doing anything important, then scatter.
        */
        if ((TheRules()
                 .mission_control()
                 .at(mission_state().current())
                 .IsScatter &&
             !IsTethered && !IsDriving && !TarCom && !NavCom &&
             What_Am_I() != RTTI_AIRCRAFT && What_Am_I() != RTTI_VESSEL) &&
            (!House->IsHuman || TheRules().IsScatter)) {
          Scatter(Coordinate{}, true);
        }
      }
    }
  }
  return result;
}

/***********************************************************************************************
 * FootClass::Active_Click_With -- Initiates attack or move according to target
 *clicked on.    *
 *                                                                                             *
 *    At this level, the object is known to have the ability to attack or move
 *to the          * target specified (in theory). Perform the attack or move as
 *indicated.                   *
 *                                                                                             *
 * INPUT:   target   -- The target clicked upon that will precipitate action. *
 *                                                                                             *
 * OUTPUT:  Returns with the type of action performed. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/06/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Active_Click_With(ActionType action, ObjectClass* object) {
  DCHECK(IsActive);
  DCHECK(object != nullptr);

  switch (action) {
    case ACTION_GUARD_AREA:
      if (Can_Player_Fire() && Can_Player_Move()) {
        if (What_Am_I() == RTTI_INFANTRY &&
            dynamic_cast<InfantryClass*>(this)->Class->IsBomber &&
            object->What_Am_I() == RTTI_BUILDING && !House->Is_Ally(object)) {
          Player_Assign_Mission(MISSION_SABOTAGE, Target{},
                                object->As_Target());
        } else {
          Player_Assign_Mission(MISSION_GUARD_AREA, object->As_Target());
        }
      }
      break;

    case ACTION_SELF:
      Player_Assign_Mission(MISSION_UNLOAD);
      break;

    case ACTION_ATTACK:
      if (Can_Player_Fire()) {
        Player_Assign_Mission(MISSION_ATTACK, object->As_Target());
      }
      break;

    case ACTION_ENTER:
      if (Can_Player_Move() && object && object->Is_Techno() /*&& !((RadioClass *)object)->radio().InContact()*/) {
        Player_Assign_Mission(MISSION_ENTER, Target{}, object->As_Target());
      }
      break;

    case ACTION_CAPTURE:
      if (Can_Player_Move()) {
        Player_Assign_Mission(MISSION_CAPTURE, Target{}, object->As_Target());
      }
      break;

    case ACTION_SABOTAGE:
      if (Can_Player_Move()) {
        Player_Assign_Mission(MISSION_SABOTAGE, Target{}, object->As_Target());
      }
      break;

    case ACTION_NOMOVE:
    case ACTION_MOVE:
      if (Can_Player_Move()) {
        Target targ = object->As_Target();

        /*
        **	If the destination object is not the same zone, then pick a
        *nearby location.
        */
        if (object->What_Am_I() != RTTI_AIRCRAFT &&
            Techno_Type_Class()->Speed != SPEED_WINGED &&
            TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone) !=
                TheMap()
                    .at(object->Center_Coord())
                    .Zones.at(Techno_Type_Class()->MZone)) {
          targ = Target::FromCell(TheMap().Nearby_Location(
              Cell::Containing(object->Center_Coord()),
              Techno_Type_Class()->Speed,
              TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone),
              Techno_Type_Class()->MZone));
        }

        // No target, only a destination.
        // NOLINTNEXTLINE(readability-suspicious-call-argument)
        Player_Assign_Mission(MISSION_MOVE, Target{}, targ);
      }
      break;

    case ActionType::ACTION_NONE:
    case ActionType::ACTION_HARVEST:
    case ActionType::ACTION_SELECT:
    case ActionType::ACTION_TOGGLE_SELECT:
    case ActionType::ACTION_REPAIR:
    case ActionType::ACTION_SELL:
    case ActionType::ACTION_SELL_UNIT:
    case ActionType::ACTION_NO_SELL:
    case ActionType::ACTION_NO_REPAIR:
    case ActionType::ACTION_PARA_BOMB:
    case ActionType::ACTION_PARA_INFANTRY:
    case ActionType::ACTION_PARA_SABOTEUR:
    case ActionType::ACTION_NUKE_BOMB:
    case ActionType::ACTION_AIR_STRIKE:
    case ActionType::ACTION_CHRONOSPHERE:
    case ActionType::ACTION_CHRONO2:
    case ActionType::ACTION_IRON_CURTAIN:
    case ActionType::ACTION_SPY_MISSION:
    case ActionType::ACTION_HEAL:
    case ActionType::ACTION_DAMAGE:
    case ActionType::ACTION_GREPAIR:
    case ActionType::ACTION_NO_DEPLOY:
    case ActionType::ACTION_NO_ENTER:
    case ActionType::ACTION_NO_GREPAIR:
    default:
      break;
  }
}

/***********************************************************************************************
 * FootClass::Active_Click_With -- Performs action as a result of left mouse
 *click.            *
 *                                                                                             *
 *    This routine performs the action requested when the left mouse button was
 *clicked over   * a cell. Typically, this is just a move command. *
 *                                                                                             *
 * INPUT:   action   -- The predetermined action that should occur. *
 *                                                                                             *
 *          cell     -- The cell number that the action should occur at. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/19/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Active_Click_With(ActionType action, Cell cell) {
  DCHECK(IsActive);

  action = What_Action(cell);
  switch (action) {
    case ACTION_HARVEST:
      Player_Assign_Mission(MISSION_HARVEST, Target{}, Target::FromCell(cell));
      break;

    case ACTION_MOVE:
      if (TheGameState().allow_voice()) {
        const Coordinate coord =
            TheMap().Pixel_To_Coord(game::TheMouse().x(), game::TheMouse().y());
        TheNetwork().out_list().Add(
            EventClass(ANIM_MOVE_FLASH, ThePlayer()->Class->House, coord));
      }
      [[fallthrough]];

    case ACTION_NOMOVE:
      if (What_Am_I() != RTTI_AIRCRAFT || TheMap().at(cell).IsVisible) {
        /*
        ** Find the closest same-zoned cell to where the unit currently is.
        ** This will allow the unit to come as close to the destination cell
        ** as is reasonably possible, when clicking on an impassable cell
        ** (as is likely when clicking in the shroud.)  It looks for the
        ** nearest cell using an expanding-radius box, and ignores cells
        ** off the edge of the map.
        */
        const CellClass* cellptr =
            &TheMap().at(Target::FromCoordinate(Center_Coord()).AsCell());
        if (What_Am_I() != RTTI_AIRCRAFT) {
          if (Can_Enter_Cell(Cell::Containing(Center_Coord())) ==
              game::MOVE_OK) {
            cell = TheMap().Nearby_Location(
                cell, Techno_Type_Class()->Speed,
                cellptr->Zones.at(Techno_Type_Class()->MZone),
                Techno_Type_Class()->MZone);
          } else {
            cell = TheMap().Nearby_Location(cell, Techno_Type_Class()->Speed);
          }
        }

        Player_Assign_Mission(MISSION_MOVE, Target{}, Target::FromCell(cell));
      }
      break;

    case ACTION_ATTACK:
      Player_Assign_Mission(MISSION_ATTACK, Target::FromCell(cell));
      break;

    /*
    ** Engineer attempting to capture bridge to repair it
    */
    case ACTION_CAPTURE:
      if (Can_Player_Move()) {
        Player_Assign_Mission(MISSION_CAPTURE, Target{},
                              Target::FromCell(cell));
      }
      break;

    case ACTION_SABOTAGE:
      Player_Assign_Mission(MISSION_SABOTAGE, Target{}, Target::FromCell(cell));
      break;
    case ActionType::ACTION_NONE:
    case ActionType::ACTION_ENTER:
    case ActionType::ACTION_SELF:
    case ActionType::ACTION_SELECT:
    case ActionType::ACTION_TOGGLE_SELECT:
    case ActionType::ACTION_REPAIR:
    case ActionType::ACTION_SELL:
    case ActionType::ACTION_SELL_UNIT:
    case ActionType::ACTION_NO_SELL:
    case ActionType::ACTION_NO_REPAIR:
    case ActionType::ACTION_PARA_BOMB:
    case ActionType::ACTION_PARA_INFANTRY:
    case ActionType::ACTION_PARA_SABOTEUR:
    case ActionType::ACTION_NUKE_BOMB:
    case ActionType::ACTION_AIR_STRIKE:
    case ActionType::ACTION_CHRONOSPHERE:
    case ActionType::ACTION_CHRONO2:
    case ActionType::ACTION_IRON_CURTAIN:
    case ActionType::ACTION_SPY_MISSION:
    case ActionType::ACTION_GUARD_AREA:
    case ActionType::ACTION_HEAL:
    case ActionType::ACTION_DAMAGE:
    case ActionType::ACTION_GREPAIR:
    case ActionType::ACTION_NO_DEPLOY:
    case ActionType::ACTION_NO_ENTER:
    case ActionType::ACTION_NO_GREPAIR:
    default:
      break;
  }
}

/***********************************************************************************************
 * FootClass::Per_Cell_Process -- Perform action based on once-per-cell
 *condition.             *
 *                                                                                             *
 *    This routine is called as this object moves from cell to cell. When the
 *center of the    * cell is reached, check to see if any trigger should be
 *sprung. For moving units, reduce  * the path to the distance to the target.
 *This forces path recalculation in an effort to   * avoid units passing each
 *other.                                                          *
 *                                                                                             *
 * INPUT:   why   -- Specifies the circumstances under which this routine was
 *called.          *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/08/1995 JLB : Created. * 07/08/1995 JLB : Handles generic enter
 *trigger event.                                     * 07/16/1995 JLB : If next
 *to a scanner and cloaked, then shimmer.                          *
 *=============================================================================================*/
bool FootClass::Per_Cell_Process(PCPType why) {
  DCHECK(IsActive);

  if (why == PCP_END) {
    IsScattering = false;

    /*
    **	Clear any unloading flag if necessary.
    */
    IsUnloading = false;

    /*
    **	If adjacent to an enemy techno that has the ability to reveal a sub,
    **	then shimmer the cloaked object.
    */
    if (Cloak == game::CLOAKED) {
      for (const game::Facing face : magic_enum::enum_values<game::Facing>()) {
        const Cell cell = AdjacentCell(Cell::Containing(Coord), face);

        if (TheMap().In_Radar(cell)) {
          const TechnoClass* techno = TheMap().at(cell).Cell_Techno();

          if (techno && !techno->House->Is_Ally(this) &&
              techno->Techno_Type_Class()->IsScanner) {
            Do_Shimmer();
            break;
          }
        }
      }
    }

    /*
    **	Shorten the path if the target is now within weapon range of this
    **	unit and this unit is on an attack type mission.
    */
    if (TarCom && (What_Am_I() != RTTI_INFANTRY ||
                   !dynamic_cast<InfantryClass*>(this)->Class->IsDog)) {
      const int primary = What_Weapon_Should_I_Use(TarCom);
      bool inrange = In_Range(TarCom, primary);
      const TechnoClass* techno = TarCom.AsTechno();
      if (techno != nullptr && techno->Is_Foot()) {
        inrange = In_Range(
            dynamic_cast<const FootClass*>(techno)->Likely_Coord(), primary);
      }

      if ((mission_state().current() == MISSION_RESCUE ||
           mission_state().current() == MISSION_GUARD_AREA ||
           mission_state().current() == MISSION_ATTACK ||
           mission_state().current() == MISSION_HUNT) &&
          inrange) {
        Assign_Destination(Target{});
        Path[0] = game::Facing::kNone;
      }
    }

    /*
    **	Trigger event associated with the player entering the cell.
    */
    if (Cloak != game::CLOAKED) {
      TriggerInstance* trigger = TheMap().at(Coord).Trigger;
      if (trigger != nullptr) {
        trigger->Spring(TriggerEventType::kPlayerEntered, this,
                        Cell::Containing(Coord));
        if (!IsActive) {
          return true;
        }
      }

      /*
      **	Check for horizontal trigger crossing.
      */
      const int x = Cell::Containing(Coord).x();
      const int y = Cell::Containing(Coord).y();
      for (int index = 0; index < TheMap().MapCellWidth; index++) {
        trigger =
            TheMap().at(Cell::FromXY(index + TheMap().MapCellX, y)).Trigger;
        if ((trigger != nullptr) &&
            (trigger->type()->event1().type() ==
                 TriggerEventType::kCrossHorizontal ||
             (trigger->type()->event_control() != MultiStyle::kOnly &&
              trigger->type()->event2().type() ==
                  TriggerEventType::kCrossHorizontal))) {
          trigger->Spring(TriggerEventType::kCrossHorizontal, this,
                          Cell::Containing(Coord));
          if (!IsActive) {
            return true;
          }
        }
      }

      /*
      **	Check for vertical trigger crossing.
      */
      for (int index = 0; index < TheMap().MapCellHeight; index++) {
        trigger =
            TheMap().at(Cell::FromXY(x, index + TheMap().MapCellY)).Trigger;
        if ((trigger != nullptr) &&
            (trigger->type()->event1().type() ==
                 TriggerEventType::kCrossVertical ||
             (trigger->type()->event_control() != MultiStyle::kOnly &&
              trigger->type()->event2().type() ==
                  TriggerEventType::kCrossVertical))) {
          trigger->Spring(TriggerEventType::kCrossVertical, this,
                          Cell::Containing(Coord));
          if (!IsActive) {
            return true;
          }
        }
      }

      /*
      **	Check for zone entry trigger events.
      */
      for (TheWorld().map_trigger_id() = 0;
           TheWorld().map_trigger_id() < std::ssize(TheWorld().map_triggers());
           TheWorld().map_trigger_id()++) {
        trigger =
            base::At(TheWorld().map_triggers(), TheWorld().map_trigger_id());
        if ((trigger->type()->event1().type() ==
                 TriggerEventType::kEntersZone ||
             (trigger->type()->event_control() != MultiStyle::kOnly &&
              trigger->type()->event2().type() ==
                  TriggerEventType::kEntersZone)) &&
            (TheMap()
                 .at(trigger->cell())
                 .Zones.at(Techno_Type_Class()->MZone) ==
             TheMap().at(Coord).Zones.at(Techno_Type_Class()->MZone))) {
          trigger->Spring(TriggerEventType::kEntersZone, this,
                          Cell::Containing(Coord));
          if (!IsActive) {
            return true;
          }
        }
      }

      /*
      **	If any of these triggers cause this unit to be destroyed, then
      **	stop all further processing for this unit.
      */
      if (!IsActive) {
        return true;
      }
    }
  }

  return TechnoClass::Per_Cell_Process(why);
}

/***************************************************************************
 * FootClass::Override_Mission -- temporarily overrides a units mission    *
 *                                                                         *
 *                                                                         *
 *                                                                         *
 * INPUT:		MissionType mission - the mission we want to override *
 *					Target	   tarcom  - the new target we
 *want to override		* Target		navcom  - the new
 *navigation point to override	*
 *                                                                         *
 * OUTPUT:		none *
 *                                                                         *
 * WARNINGS:   If a mission is already overridden, the current mission is  *
 *					just re-assigned.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   04/28/1995 PWG : Created.                                             *
 *=========================================================================*/
void FootClass::Override_Mission(MissionType mission, Target tarcom,
                                 Target navcom) {
  DCHECK(IsActive);

  SuspendedNavCom = NavCom;
  TechnoClass::Override_Mission(mission, tarcom, navcom);

  Assign_Destination(navcom);
}

/***************************************************************************
 * FootClass::Restore_Mission -- Restores an overridden mission            *
 *                                                                         *
 * INPUT:		none *
 *                                                                         *
 * OUTPUT:     none                                                        *
 *                                                                         *
 * WARNINGS:   none                                                        *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/28/1995 PWG : Created.                                             *
 *=========================================================================*/
bool FootClass::Restore_Mission() {
  DCHECK(IsActive);

  if (TechnoClass::Restore_Mission()) {
    Assign_Destination(SuspendedNavCom);
    return true;
  }
  return false;
}

/***********************************************************************************************
 * FootClass::Receive_Message -- Movement related radio messages are handled
 *here.             *
 *                                                                                             *
 *    This routine handles radio message that are related to movement. These are
 *used for      * complex coordinated maneuvers. *
 *                                                                                             *
 * INPUT:   from     -- Pointer to the originator of this radio message. *
 *                                                                                             *
 *          message  -- The radio message that is being received. *
 *                                                                                             *
 *          param    -- The optional parameter (could be a movement
 *destination).              *
 *                                                                                             *
 * OUTPUT:  Returns with the radio response appropriate to the message received.
 *Usually the   * response is RADIO_ROGER. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/14/1995 JLB : Created. *
 *=============================================================================================*/
RadioMessageType FootClass::Receive_Message(TechnoClass* from,
                                            RadioMessageType message,
                                            int32_t& param) {
  DCHECK(IsActive);

  switch (message) {
    /*
    **	Answers if this object is located on top of a service depot.
    */
    case RADIO_ON_DEPOT:
      if (TheMap().at(Center_Coord()).Cell_Building() != nullptr) {
        const BuildingClass* building =
            TheMap().at(Center_Coord()).Cell_Building();
        if (*building == STRUCT_REPAIR) {
          return RADIO_ROGER;
        }
      }
      return RADIO_NEGATIVE;

    /*
    **	Intercept the repair request and if this object is moving, then no
    *repair *	is possible.
    */
    case RADIO_REPAIR:
      if (NavCom) {
        return RADIO_NEGATIVE;
      }
      break;

    /*
    **	Something bad has happened to the object in contact with. Abort any
    *coordinated *	activity with this object. Basically, ... run away! Run
    *away!
    */
    case RADIO_RUN_AWAY:
      if (radio().InContact() && (NavCom == Contact_With_Whom()->As_Target())) {
        Assign_Destination(Target{});
      }

      if (mission_state().current() == MISSION_SLEEP) {
        Assign_Mission(MISSION_GUARD);
        Commence();
      }
      if (mission_state().current() == MISSION_ENTER) {
        Assign_Mission(MISSION_GUARD);
      }
      if (!IsRotating && !NavCom) {
        Scatter(Coordinate{}, true, true);
      }
      break;

    /*
    **	Checks to see if this unit needs to move somewhere. If it is already in
    *motion, *	then it doesn't need further movement instructions.
    */
    case RADIO_NEED_TO_MOVE:
      param = NavCom.packed();
      if (!NavCom) {
        return RADIO_ROGER;
      }
      return RADIO_NEGATIVE;

    /*
    **	Radio request to move to location specified. Typically this is used
    **	for complex loading and unloading missions.
    */
    case RADIO_MOVE_HERE:
      if (NavCom != Target::FromPacked(param)) {
        if (Target::FromCell(Cell::Containing(Coord)) ==
            Target::FromPacked(param)) {
          return RADIO_YEA_NOW_WHAT;
        }
        if (mission_state().current() == MISSION_GUARD &&
            mission_state().queued() == MISSION_NONE) {
          Assign_Mission(MISSION_MOVE);
        }
        Assign_Destination(Target::FromPacked(param));
        mission_state().ShortenTimer();
      }
      return RADIO_ROGER;

    /*
    ** Requests if this unit is trying to cooperatively load up. Typically, this
    *occurs *	for passengers and when vehicles need to be repaired.
    */
    case RADIO_TRYING_TO_LOAD:
      if (mission_state().current() == MISSION_ENTER ||
          mission_state().queued() == MISSION_ENTER) {
        TechnoClass::Receive_Message(from, message, param);
        return RADIO_ROGER;
      }
      break;
    case RadioMessageType::RADIO_STATIC:
    case RadioMessageType::RADIO_ROGER:
    case RadioMessageType::RADIO_HELLO:
    case RadioMessageType::RADIO_OVER_OUT:
    case RadioMessageType::RADIO_PICK_UP:
    case RadioMessageType::RADIO_ATTACH:
    case RadioMessageType::RADIO_DELIVERY:
    case RadioMessageType::RADIO_HOLD_STILL:
    case RadioMessageType::RADIO_UNLOADED:
    case RadioMessageType::RADIO_UNLOAD:
    case RadioMessageType::RADIO_NEGATIVE:
    case RadioMessageType::RADIO_BUILDING:
    case RadioMessageType::RADIO_COMPLETE:
    case RadioMessageType::RADIO_REDRAW:
    case RadioMessageType::RADIO_DOCKING:
    case RadioMessageType::RADIO_CAN_LOAD:
    case RadioMessageType::RADIO_ARE_REFINERY:
    case RadioMessageType::RADIO_YEA_NOW_WHAT:
    case RadioMessageType::RADIO_IM_IN:
    case RadioMessageType::RADIO_BACKUP_NOW:
    case RadioMessageType::RADIO_TETHER:
    case RadioMessageType::RADIO_UNTETHER:
    case RadioMessageType::RADIO_PREPARED:
    case RadioMessageType::RADIO_ATTACK_THIS:
    case RadioMessageType::RADIO_RELOAD:
    case RadioMessageType::RADIO_CANT:
    case RadioMessageType::RADIO_ALL_DONE:
    case RadioMessageType::RADIO_NEED_REPAIR:
    default:
      break;
  }
  return TechnoClass::Receive_Message(from, message, param);
}

/***********************************************************************************************
 * FootClass::Mission_Enter -- Enter (cooperatively) mission handler. *
 *                                                                                             *
 *    This mission handler will cooperatively coordinate the object to maneuver
 *into the       * object it is in radio contact with. This is used by infantry
 *when they wish to load      * into an APC as well as by vehicles when they
 *wish to enter a repair facility.            *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the number of game ticks before this routine should be
 *called again.       *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/15/1995 JLB : Created. * 09/22/1995 JLB : Modified to handle
 *the "on hold" condition.                              *
 *=============================================================================================*/
int FootClass::Mission_Enter() {
  DCHECK(IsActive);

  /*
  **	Find out who to coordinate with. If in radio contact, then this the
  *transporter is *	defined. If not in radio contact, then try the archive
  *target value to see if that *	is suitable.
  */
  TechnoClass* contact = Contact_With_Whom();
  if (contact == nullptr) {
    contact = ArchiveTarget.AsTechno();
  }

  /*
  **	If in contact, then let the transporter handle the movement
  *coordination.
  */
  if (contact != nullptr) {
    /*
    **	If the transport says to "bug off", then abort the enter mission. The
    *transport may *	likely say all is 'ok' with the "RADIO ROGER", then try
    *again later.
    */
    if (Transmit_Message(RADIO_DOCKING, contact) != RADIO_ROGER &&
        !IsTethered) {
      Transmit_Message(RADIO_OVER_OUT);
      Enter_Idle_Mode();
    }

  } else {
    /*
    **	Since there is no potential object to enter, then abort this
    **	mission with some default standby mission.
    */
    Enter_Idle_Mode();
  }

  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

/***********************************************************************************************
 * FootClass::Assign_Destination -- Assigns specified destination to NavCom. *
 *                                                                                             *
 *    This routine will assign the specified target to the navigation computer.
 *No legality    * checks are performed. *
 *                                                                                             *
 * INPUT:   target   -- The target value to assign to the navigation computer. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Assign_Destination(Target target) {
  DCHECK(IsActive);

  NavCom = target;

  /*
  **	Presume that the easiest path is tried first. As the findpath proceeds,
  *when *	a failure occurs, this threshhold will be increased until path
  *failure *	cannot be prevent. At this point, all movement should cease.
  */
  PathThreshhold = game::MOVE_CLOAK;
}

/***********************************************************************************************
 * FootClass::Detach_All -- Removes this object from the game system. *
 *                                                                                             *
 *    This routine will remove this object from the game system. This routine is
 *called when   * this object is about to be deleted. All other objects should
 *no longer reference this    * object in that case. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Detach_All(bool all) {
  DCHECK(IsActive);

  if (Team && !TheWorld().scenario_init()) {
    Team->Remove(this);
    Team = nullptr;
  }

  TechnoClass::Detach_All(all);
}

/***********************************************************************************************
 * FootClass::Rescue_Mission -- Calls this unit to the rescue. *
 *                                                                                             *
 *    This routine is called when the house determines that it should attack the
 *specified     * target. This routine will determine if it can attack the
 *target specified and if so,     * the amount of power it can throw at it. This
 *returned power value is used to allow       * intelligent distribution of
 *retaliation.                                                 *
 *                                                                                             *
 * INPUT:   target   -- The target that this object just might be assigned to
 *attack and thus  * how much power it can bring to bear should be returned. *
 *                                                                                             *
 * OUTPUT:  Returns with the amount of power that this object can bring to bear
 *against the    * potential target specified. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. *
 *=============================================================================================*/
int FootClass::Rescue_Mission(Target tarcom) {
  DCHECK(IsActive);

  /*
  **	If the target specified is not legal, then it cannot be attacked. Always
  *return *	zero in this case.
  */
  if (!tarcom) {
    return 0;
  }

  /*
  ** If the unit is already assigned to destroy the tarcom then we need
  ** to return a negative value which tells the computer to lower the
  ** desired threat rating.
  */
  if (TarCom == tarcom) {
    return -Risk();
  }

  /*
  ** If the unit is currently attacking a target that has a weapon then we
  ** cannot abandon it as it will destroy us if we return to base.
  */
  if (TarCom) {
    const TechnoClass* techno = TarCom.AsTechno();
    if (techno != nullptr && techno->Is_Weapon_Equipped()) {
      return 0;
    }
  }

  /*
  ** If the unit is in a harvest mission or is currently attacking
  ** something, or is not very effective, then it will be of no help
  ** at all.
  */
  if (Team != nullptr || mission_state().current() == MISSION_HARVEST ||
      !Risk()) {
    return 0;
  }

  /*
  ** Find the distance to the target modified by the range.  If the
  ** the distance is 0, then things are ok.
  */
  const int dist = Distance(tarcom) - Weapon_Range(0);
  int threat = Risk() * 1024;
  int speed = -1;
  if (dist > 0) {
    /*
    ** Next we need to figure out how fast the unit moves because this
    ** decreases the distance penalty.
    */
    speed = std::max(Techno_Type_Class()->MaxSpeed, 1);

    const int ratio = speed > 0 ? std::max(dist / speed, 1) : 1;

    /*
    ** Finally modify the threat by the distance the unit is away.
    */
    threat = std::max(threat / ratio, 1);
  }
  return threat;
}

/***********************************************************************************************
 * FootClass::Death_Announcement -- Announces the death of a unit. *
 *                                                                                             *
 *    This routine is called when a unit (infantry, vehicle, or aircraft) is
 *destroyed.        *
 *                                                                                             *
 * INPUT:   source   -- The perpetrator of this death. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/01/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Death_Announcement(const TechnoClass* /*source*/) const {
  DCHECK(IsActive);

  if (IsOwnedByPlayer) {
    if (What_Am_I() == RTTI_VESSEL) {
      Speak(VOX_SHIP_LOST);
    } else {
      Speak(VOX_UNIT_LOST);
    }
  }
}

/***********************************************************************************************
 * FootClass::Greatest_Threat -- Fetches the greatest threat to this object. *
 *                                                                                             *
 *    This routine will return with the greatest threat (best target) for this
 *object. For     * movable ground object, they won't automatically return ANY
 *target if this object is      * cloaked. Otherwise, cloaking is relatively
 *useless.                                      *
 *                                                                                             *
 * INPUT:   method   -- The request method (bit flags) to use when scanning for
 *a target.      *
 *                                                                                             *
 * OUTPUT:  Returns with the best target to attack. If there is no target that
 *qualifies, then * Target{} is returned. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. * 07/10/1996 JLB : Handles scan range
 *limitation.                                           *
 *=============================================================================================*/
Target FootClass::Greatest_Threat(ThreatType method)  // const
{
  DCHECK(IsActive);

  /*
  **	If the scan is forced to be limited, then limit the scan now.
  */
  if (IsScanLimited) {
    method = method & ~THREAT_AREA;
    method = method | THREAT_RANGE;
  }

  /*
  **	If this object can cloak, then it won't select a target automatically.
  */
  if (House->IsHuman && IsCloakable &&
      mission_state().current() == MISSION_GUARD) {
    return Target{};
  }

  if (!base::Any(method & (THREAT_INFANTRY | THREAT_VEHICLES |
                           THREAT_BUILDINGS | THREAT_TIBERIUM | THREAT_BOATS |
                           THREAT_CIVILIANS | THREAT_POWER | THREAT_FAKES |
                           THREAT_FACTORIES | THREAT_BASE_DEFENSE))) {
    if (What_Am_I() != RTTI_VESSEL) {
      method = method | kThreatGround;
    } else {
      method = method | THREAT_BOATS | kThreatGround;
    }
  }

  /*
  **	Perform the search for the target.
  */
  const Target target = TechnoClass::Greatest_Threat(method);

  /*
  **	If no target could be located and this object is under scan range
  **	restrictions, then this restriction must be lifted now.
  */
  if (IsScanLimited && target == Target{}) {
    IsScanLimited = false;
  }

  /*
  **	Return with final target found.
  */
  return target;
}

/***********************************************************************************************
 * FootClass::Detach -- Detaches a target from tracking systems. *
 *                                                                                             *
 *    This routine will detach the specified target from the tracking systems of
 *this object.  * It will be removed from the navigation computer and any queued
 *mission record.           *
 *                                                                                             *
 * INPUT:   target   -- The target to be removed from this object. *
 *                                                                                             *
 *          all      -- Is the unit really about to be eliminated? If this is
 *true then even   * friendly contact (i.e., radio) must be eliminated. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/18/1995 JLB : Created. * 07/24/1996 JLB : Removes target from
 *NavQueue list.                                       *
 *=============================================================================================*/
void FootClass::Detach(Target target, bool all) {
  DCHECK(IsActive);

  TechnoClass::Detach(target, all);

  if (ArchiveTarget == target) {
    ArchiveTarget = Target{};
  }

  if (SuspendedNavCom == target) {
    SuspendedNavCom = Target{};
    mission_state().set_suspended(MISSION_NONE);
  }

  /*
  **	If the navigation computer is assigned to the target, then the
  *navigation *	computer must be cleared.
  */
  if (NavCom == target) {
    NavCom = Target{};
    Path[0] = game::Facing::kNone;
    Restore_Mission();
  }

  /*
  **	Remove the target from the NavQueue list as well.
  */
  for (int index = 0; index < std::ssize(NavQueue); index++) {
    if (base::At(NavQueue, index) == target) {
      base::At(NavQueue, index) = Target{};
      if (index < std::ssize(NavQueue) - 1) {
        base::MoveBytes(std::as_writable_bytes(base::Suffix(NavQueue, index)),
                std::as_bytes(base::Suffix(NavQueue, index + 1)),
                base::ToSize(std::ssize(NavQueue) - index - 1) *
                    sizeof(NavQueue[0]));
        index--;
      }
    }
  }

  /*
  **	If targeting the specified object and this unit is obviously heading
  **	toward the target to get within range, then abort the path.
  */
  if (TarCom == target && House->IsHuman) {
    Path[0] = game::Facing::kNone;
  }
}

/***********************************************************************************************
 * FootClass::Offload_Tiberium_Bail -- Fetches the Tiberium to offload per step.
 **
 *                                                                                             *
 *    This routine is called when a packet/package/bail of Tiberium needs to be
 *offloaded      * from the object. This function is overridden for those
 *objects that can contain          * Tiberium. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of credits offloaded from the object. *
 *                                                                                             *
 * WARNINGS:   This routine must be called multiple times in order to completely
 *offload the   * Tiberium. When this routine return 0, all Tiberium has been
 *offloaded.          *
 *                                                                                             *
 * HISTORY: * 07/19/1995 JLB : Created. *
 *=============================================================================================*/
int FootClass::Offload_Tiberium_Bail() {
  DCHECK(IsActive);

  return 0;
}

/***********************************************************************************************
 * FootClass::Can_Enter_Cell -- Checks to see if the object can enter cell
 *specified.          *
 *                                                                                             *
 *    This routine examines the specified cell to see if the object can enter
 *it. This         * function is to be overridden for objects that could have
 *the possibility of not being    * allowed to enter the cell. Typical objects
 *at the FootClass level always return          * MOVE_OK. *
 *                                                                                             *
 * INPUT:   cell     -- The cell to examine. *
 *                                                                                             *
 *          facing   -- The direction that this cell might be entered from. *
 *                                                                                             *
 * OUTPUT:  Returns with the move check result type. This will be MOVE_OK if
 *there is not      * blockage. There are various other values that represent
 *other blockage types.      * The value returned will indicated the most severe
 *reason why entry into the cell   * is blocked. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/19/1995 JLB : Created. *
 *=============================================================================================*/
game::MoveType FootClass::Can_Enter_Cell(Cell /*unused*/,
                                         game::Facing /*unused*/) const {
  DCHECK(IsActive);

  return game::MOVE_OK;
}

/***********************************************************************************************
 * FootClass::Can_Demolish -- Checks to see if this object can be sold back. *
 *                                                                                             *
 *    This routine determines if it is legal to sell the object back. A foot
 *class object can  * only be sold back if it is sitting on a repair bay. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Was the object successfully sold back? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/13/1995 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Can_Demolish() const {
  DCHECK(IsActive);

  switch (What_Am_I()) {
    case RTTI_UNIT:
    case RTTI_VESSEL:
    case RTTI_AIRCRAFT:
      if (radio().InContact() &&
          Contact_With_Whom()->What_Am_I() == RTTI_BUILDING &&
          *dynamic_cast<BuildingClass*>(Contact_With_Whom()) == STRUCT_REPAIR &&
          Distance(Contact_With_Whom()) < 0x0080) {
        return true;
      }
      break;

    case RTTIType::RTTI_NONE:
    case RTTIType::RTTI_AIRCRAFTTYPE:
    case RTTIType::RTTI_ANIM:
    case RTTIType::RTTI_ANIMTYPE:
    case RTTIType::RTTI_BUILDING:
    case RTTIType::RTTI_BUILDINGTYPE:
    case RTTIType::RTTI_BULLET:
    case RTTIType::RTTI_BULLETTYPE:
    case RTTIType::RTTI_CELL:
    case RTTIType::RTTI_FACTORY:
    case RTTIType::RTTI_HOUSE:
    case RTTIType::RTTI_HOUSETYPE:
    case RTTIType::RTTI_INFANTRY:
    case RTTIType::RTTI_INFANTRYTYPE:
    case RTTIType::RTTI_OVERLAY:
    case RTTIType::RTTI_OVERLAYTYPE:
    case RTTIType::RTTI_SMUDGE:
    case RTTIType::RTTI_SMUDGETYPE:
    case RTTIType::RTTI_SPECIAL:
    case RTTIType::RTTI_TEAM:
    case RTTIType::RTTI_TEAMTYPE:
    case RTTIType::RTTI_TEMPLATE:
    case RTTIType::RTTI_TEMPLATETYPE:
    case RTTIType::RTTI_TERRAIN:
    case RTTIType::RTTI_TERRAINTYPE:
    case RTTIType::RTTI_TRIGGER:
    case RTTIType::RTTI_TRIGGERTYPE:
    case RTTIType::RTTI_UNITTYPE:
    case RTTIType::RTTI_VESSELTYPE:
    default:
      break;
  }
  return TechnoClass::Can_Demolish();
}

/***********************************************************************************************
 * FootClass::Sell_Back -- Causes this object to be sold back. *
 *                                                                                             *
 *    When an object is sold back, a certain amount of money is refunded to the
 *owner and then * the object is removed from the game system. *
 *                                                                                             *
 * INPUT:   control  -- The action to perform. The only supported action is "1",
 *which means   * to sell back. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/13/1995 JLB : Created. *
 *=============================================================================================*/
void FootClass::Sell_Back(int control) {
  DCHECK(IsActive);

  if (control != 0) {
    if (House == ThePlayer()) {
      Speak(VOX_UNIT_SOLD);
      PlaySoundEffect(VOC_CASHTURN);
    }
    House->Refund_Money(Refund_Amount());
    Stun();
    Limbo();
    delete this;
  }
}

/***********************************************************************************************
 * FootClass::Likely_Coord -- Fetches the coordinate the object will be at
 *shortly.            *
 *                                                                                             *
 *    This routine comes in handy when determining where a travelling object
 *will be at        * when considering the amount of time it would take for a
 *normal unit to travel one cell.  * Using this information, an intelligent
 *"approach target" logic can be employed.          *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate the object is at or soon will be. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/13/1995 JLB : Created. *
 *=============================================================================================*/
Coordinate FootClass::Likely_Coord() const {
  DCHECK(IsActive);

  if (Head_To_Coord()) {
    return Head_To_Coord();
  }
  return Target_Coord();
}

/***********************************************************************************************
 * FootClass::Adjust_Dest -- Adjust candidate movement cell to account for
 *formation.          *
 *                                                                                             *
 *    This routine modify the specified cell if the unit is part of a formation.
 *The           * adjustment will take into consideration the formation relative
 *offset from the           * (presumed) center cell specified. *
 *                                                                                             *
 * INPUT:   cell  -- The cell to presume as the desired center point of the
 *formation.         *
 *                                                                                             *
 * OUTPUT:  Returns with the cell that should be used as the actual destination.
 *If this       * object is part of a formation, then the cell location will be
 *appropriately        * adjusted. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/11/1996 JLB : Created. *
 *=============================================================================================*/
Cell FootClass::Adjust_Dest(Cell cell) const {
  DCHECK(IsActive);

  if (IsFormationMove) {
    const int xdest = cell.x();
    const int ydest = cell.y();

    const int newx = std::clamp(XFormOffset + xdest, TheMap().MapCellX,
                                TheMap().MapCellX + TheMap().MapCellWidth - 1);
    const int newy = std::clamp(YFormOffset + ydest, TheMap().MapCellY,
                                TheMap().MapCellY + TheMap().MapCellHeight - 1);

    cell = Cell::FromXY(newx, newy);
  }
  return cell;
}

/***********************************************************************************************
 * FootClass::Handle_Navigation_List -- Processes the navigation queue. *
 *                                                                                             *
 *    This routine will process the navigation queue. If the queue is present
 *and valid and    * there is currently no navigation target assigned to this
 *object, then the first entry    * of the queue will be assigned. The remaining
 *entries will move down. If the queue is     * to be processed as a circular
 *list, then the first entry is appended to the end.         *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This routine might end up assigning a movement destination. *
 *                                                                                             *
 * HISTORY: * 07/18/1996 JLB : Created. *
 *=============================================================================================*/
void FootClass::Handle_Navigation_List() {
  /*
  **	The navigation queue only needs to be processed if there is
  **	currently no navigation target for this object.
  */
  if (!NavCom) {
    const Target target = NavQueue[0];

    /*
    **	Check to see if the navigation queue even exists and
    **	has at least one valid entry. If it does, then process it by
    **	assigning the object's NavCom to the first entry on the list.
    */
    if (target) {
      Assign_Destination(target);
      base::MoveBytes(std::as_writable_bytes(base::Suffix(NavQueue, 0)),
                      std::as_bytes(base::Suffix(NavQueue, 1)),
                      sizeof(NavQueue) - sizeof(NavQueue[0]));
      base::At(NavQueue, std::ssize(NavQueue) - 1) = Target{};

      /*
      **	If the navigation queue is to loop (indefinately), then append
      *the *	target value from the first part to the end of the queue.
      */
      if (IsNavQueueLoop) {
        for (int index = 0; index < std::ssize(NavQueue); index++) {
          if (base::At(NavQueue, index) == Target{}) {
            base::At(NavQueue, index) = target;
            break;
          }
        }
      }
    }
  }
}

/***********************************************************************************************
 * FootClass::Queue_Navigation_List -- Add a target to the objects navigation
 *list.            *
 *                                                                                             *
 *    This routine will append the destination target to the object's NavQueue
 *list. After     * doing so, if the object is not doing anything important,
 *then it will be started on      * that destination. This is functionally the
 *same as Assign_Destination, but it stores     * the target to the NavQueue
 *first.                                                        *
 *                                                                                             *
 * INPUT:   target   -- The movement target destination to append the queue. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   The queue is of finite size and any queue requests that would
 *exceed that size  * are ignored. If there are no queue entries pending and the
 *unit is not          * otherwise occupied, then the queue target might be
 *carried directly into the    * NavCom. *
 *                                                                                             *
 * HISTORY: * 07/18/1996 JLB : Created. *
 *=============================================================================================*/
void FootClass::Queue_Navigation_List(Target target) {
  if (target) {
    int count = 0;
    for (count = 0; count < std::ssize(NavQueue); count++) {
      if (!base::At(NavQueue, count)) {
        break;
      }
    }

    /*
    **	If the target is this object itself, then this indicates that the
    **	queue list is to be processed as a loop. Otherwise, just tack the
    **	navigation target to the end of the list.
    */
    if (target == As_Target() && count > 0) {
      IsNavQueueLoop = true;
    } else {
      if (count == 0) {
        IsNavQueueLoop = false;
      }
      if (count < std::ssize(NavQueue)) {
        base::At(NavQueue, count) = target;
      }
    }

    /*
    **	If this object isn't doing anything, then start acting on the
    **	navigation queue now.
    */
    if (!NavCom && mission_state().current() == MISSION_GUARD) {
      Enter_Idle_Mode();
    }
  }
}

/***********************************************************************************************
 * FootClass::Clear_Navigation_List -- Clears out the navigation queue. *
 *                                                                                             *
 *    This routine will clear out any values in the navigation queue. This is
 *the preferred    * way of aborting a navigation queue for a unit. If the unit
 *is already travelling, it     * won't be interrupted by this routine. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This will clear the navigation list but not the navigation
 *computer. Thus a     * unit will still travel to its current immediate
 *destination.                    *
 *                                                                                             *
 * HISTORY: * 07/30/1996 JLB : Created. *
 *=============================================================================================*/
void FootClass::Clear_Navigation_List() {
  for (int index = 0; index < std::ssize(NavQueue); index++) {
    base::At(NavQueue, index) = Target{};
  }
}

/***********************************************************************************************
 * FootClass::Is_Allowed_To_Leave_Map -- Checks to see if it can leave the map
 *and the game.   *
 *                                                                                             *
 *    This routine will determine if this object has permission to leave the map
 *and thus      * leave the game. Typical objects with this permission are
 *transports used to drop of      * reinforcements. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Does this object have permission to travel off the map edge
 *and leave the    * game? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/05/1996 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Is_Allowed_To_Leave_Map() const {
  /*
  **	If the unit hasn't entered the map yet, then don't allow leave the game.
  */
  if (!IsLocked) {
    return false;
  }

  /*
  **	A unit that isn't marked as a loaner is a gift to the player. Such
  *objects can never *	leave the map unless they are part of a team that gives
  *it special permision.
  */
  if (!IsALoaner && mission_state().current() != MISSION_RETREAT &&
      (Team == nullptr || !Team->IsLeavingMap())) {
    return false;
  }

  return true;
}

/***********************************************************************************************
 * FootClass::Is_Recruitable -- Determine if this object is recruitable as a
 *team members.     *
 *                                                                                             *
 *    This will examine this object to determine if it is suitable as a team
 *recruit. Some     * objects are disqualified if they are otherwise premptively
 *occupied.                     *
 *                                                                                             *
 * INPUT:   house -- Pointer to the house that is trying to recruit this object.
 **
 *                                                                                             *
 * OUTPUT:  bool; Is this object suitable for recruitment by a team. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/14/1996 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Is_Recruitable(const HouseClass* house) const {
  /*
  **	If not of the correct house presuasion, then recruitment is not allowed.
  */
  if (house != nullptr && house != House) {
    return false;
  }

  /*
  **	If the object is not a playing member of the game, then don't consider
  *it available.
  */
  if (IsInLimbo) {
    return false;
  }

  /*
  **	If it is already part of another team, then it is not available for
  **	general recruitment.
  */
  if (Team != nullptr) {
    return false;
  }

  /*
  **	If it is currently in a mission the precludes recruitment into a team,
  *then *	return with this information.
  */
  if (!MissionClass::Is_Recruitable_Mission(mission_state().current())) {
    return false;
  }

  /*
  **	It was not disqualified for general team recruitment, so return that
  **	it is available.
  */
  return true;
}

/***********************************************************************************************
 * FootClass::AI -- Handle general movement AI. *
 *                                                                                             *
 *    This basically just sees if this object is within weapon range of the
 *target and if      * so, it will stop movement so that firing may commence.
 *This prevents the occasional      * case of an attacker driving right up to
 *the defender before firing.                      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/17/1996 JLB : Created. *
 *=============================================================================================*/
void FootClass::AI() {
  TechnoClass::AI();

// FootClass::Per_Cell_Process does this function already.
}

/***********************************************************************************************
 * FootClass::Is_On_Priority_Mission -- Checks to see if this object should be
 *given priority. *
 *                                                                                             *
 *    Some objects are on an important mission that must succeed. If the object
 *is on such     * a mission, then it will be more aggressive in its movement
 *action.                       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Is this object on a priority mission? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/30/1996 JLB : Created. *
 *=============================================================================================*/
bool FootClass::Is_On_Priority_Mission() const {
  return mission_state().current() == MISSION_ENTER;
}

/***********************************************************************************************
 * FootClass::Mission_Retreat -- Handle reatreat from map mission for mobile
 *objects.          *
 *                                                                                             *
 *    This will try to make this mobile object leave the map. It does this by
 *assigning a      * movement destination that is located off the edge of the
 *map.                            *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this
 *routine        * again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/05/1996 JLB : Created. *
 *=============================================================================================*/
int FootClass::Mission_Retreat() {
  DCHECK(IsActive);

  constexpr int kFindEdge = 0;
  constexpr int kTravelling = 1;

  switch (mission_state().step()) {
    /*
    **	Find a suitable edge to travel to and then assign destination there.
    */
    case kFindEdge:
      if (NavCom) {
        mission_state().set_step(kTravelling);
      } else {
        Cell cell{};

        /*
        **	If this is part of a team, then pick the edge where the team as
        *likely *	entered from.
        */
        if (Team != nullptr && Team->type()->origin() != -1) {
          cell = TheMap().Calculated_Cell(
              House->Control.Edge, Team->type()->origin(),
              Cell::Containing(Center_Coord()), Techno_Type_Class()->Speed);
        }

        /*
        **	If an edge hasn't been found, then try to find one that is not
        *based on any *	team information.
        */
        if (cell.index() == 0) {
          cell = TheMap().Calculated_Cell(House->Control.Edge, -1,
                                          Cell::Containing(Center_Coord()),
                                          Techno_Type_Class()->Speed);
        }

        DCHECK(cell.index() == 0);  // An edge cell must be found!

        Assign_Destination(Target::FromCell(cell));
        mission_state().set_step(kTravelling);
      }
      break;

    /*
    **	While travelling, monitor that all is proceeding according to plan.
    */
    case kTravelling:
      if (!NavCom) {
        mission_state().set_step(kFindEdge);
      }
      break;
    default:
      break;
  }

  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
}

}  // namespace ra
