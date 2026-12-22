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

/* $Header: /CounterStrike/VESSEL.CPP 1     3/03/97 10:26a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : VESSEL.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 03/13/96 *
 *                                                                                             *
 *                  Last Update : July 31, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * VesselClass::AI -- Handles the AI processing for vessel
 *   objects. * VesselClass::Assign_Destination -- Assign a destination for this
 *   vessel. * VesselClass::Can_Enter_Cell -- Determines if the vessel can enter
 *   the cell specified. * VesselClass::Can_Fire -- Determines if this vessel
 * can fire its weapon. * VesselClass::Is_Allowed_To_Recloak -- Can the vessel
 *   recloak now? * VesselClass::Class_Of -- Fetches a reference to the vessel's
 *   class data. * VesselClass::Combat_AI -- Handles firing and target selection
 *   for the vessel. * VesselClass::Draw_It -- Draws the vessel. *
 *   VesselClass::Edge_Of_World_AI -- Determine if vessel is off the edge of the
 *   world. * VesselClass::Enter_Idle_Mode -- Causes the vessel to enter its
 *   default idle mode. * VesselClass::Fire_Coord -- Fetches the coordinate the
 *   firing originates from. * VesselClass::Greatest_Threat -- Determines the
 *   greatest threat (best target) for the vesse* VesselClass::Init --
 * Initialize the vessel heap system. * VesselClass::Mission_Retreat -- Perform
 * the retreat mission. * VesselClass::Overlap_List -- Fetches the overlap list
 * for this vessel object. * VesselClass::Per_Cell_Process -- Performs once-per-
 *   cell action. * VesselClass::Read_INI -- Read the vessel data from the INI
 *   database. * VesselClass::Repair_AI -- Process any self-repair required of
 *   this vessel. * VesselClass::Rotation_AI -- Handles turret and body rotation
 *   for this vessel. * VesselClass::Shape_Number -- Calculates the shape number
 *   for the ship body. * VesselClass::Start_Driver -- Starts the vessel by
 *   reserving the location it is moving to. * VesselClass::Take_Damage --
 * Assign damage to the vessel. * VesselClass::VesselClass -- Constructor for
 * vessel class objects. * VesselClass::What_Action -- Determines action to
 * perform on specified cell. * VesselClass::Write_INI -- Write all vessel
 * scenario data to the INI database. * VesselClass::~VesselClass -- Destructor
 * for vessel objects. * operator delete -- Deletes a vessel's memory block. *
 * operator new -- Allocates a vessel object memory block. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/objects/vessel.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "absl/log/check.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/enum_array.h"
#include "base/fixed.h"
#include "base/flags.h"
#include "base/pooled.h"
#include "base/strings/number_parse.h"
#include "base/strings/tokenizer.h"
#include "base/types.h"
#include "engine/file/ini_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/core/cell_size.h"
#include "game/core/game_clock.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/occupy_flags.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/team.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_type.h"
#include "ra/assets/audio.h"
#include "ra/core/cell_offset_list.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/core/type_heaps.h"
#include "ra/data/rules.h"
#include "ra/editor/mapedit.h"
#include "ra/map/gscreen.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/anim.h"
#include "ra/objects/building.h"
#include "ra/objects/cell.h"
#include "ra/objects/drive.h"
#include "ra/objects/foot.h"
#include "ra/objects/house.h"
#include "ra/objects/mission.h"
#include "ra/objects/object.h"
#include "ra/objects/radio.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/weapon.h"
#include "ra/startup/game_state.h"

namespace ra {

namespace {

// The LST's door is shapes 0-4 of its art, a stage every five game frames.
constexpr int kLstDoorFrames = 5;
constexpr int kLstDoorRate = 5;

}  // namespace

VesselClass::VesselClass() {
  door() = game::Door(kLstDoorFrames, kLstDoorRate);
}

/***********************************************************************************************
 * VesselClass::VesselClass -- Constructor for vessel class objects. *
 *                                                                                             *
 *    This is the normal constructor for vessel class objects. It will set up a
 *vessel that    * is valid excepting that it won't be placed on the map. *
 *                                                                                             *
 * INPUT:   classid  -- The type of vessel this will be. *
 *                                                                                             *
 *          house    -- The owner of this vessel. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
VesselClass::VesselClass(VesselType classid, HousesType house)
    : DriveClass(RTTI_VESSEL, TheObjectHeaps().vessel().SlotIndexOf(this),
                 house),
      Class(TheTypeHeaps().vessel().ActiveAt(static_cast<int>(classid))),
      SecondaryFacing(PrimaryFacing) {
  door() = game::Door(kLstDoorFrames, kLstDoorRate);
  House->Tracking_Add(this);

  /*
  **	The ammo member is actually part of the techno class, but must be
  *initialized *	manually here because this is where we first have access
  *to the class pointer.
  */
  Ammo = Class->MaxAmmo;

  /*
  **	For two shooters, clear out the second shot flag -- it will be set the
  *first time *	the object fires. For non two shooters, set the flag since it
  *will never be cleared *	and the second shot flag tells the system that
  *normal rearm times apply -- this is *	what is desired for non two
  *shooters.
  */
  IsSecondShot = !Class->Is_Two_Shooter();
  Strength = Class->MaxStrength;

  /*
  **	The techno class cloakabilty flag is set according to the type
  **	class cloakability flag.
  */
  IsCloakable = Class->IsCloakable;

  /*
  ** Keep count of the number of units created.
  */
  //	if (Session.Type == GAME_INTERNET) {
  //		House->UnitTotals->Increment((int)classid);
  //	}
}

/***********************************************************************************************
 * VesselClass::~VesselClass -- Destructor for vessel objects. *
 *                                                                                             *
 *    The destructor will destroy the vessel and ensure that it is properly
 *removed from the   * game engine. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
VesselClass::~VesselClass() {
  if (TheGameState().active() && Class != nullptr) {
    /*
    **	Remove this member from any team it may be associated with. This must
    *occur at the *	top most level of the inheritance hierarchy because it
    *may call virtual functions.
    */
    if (Team != nullptr) {
      Team->Remove(this);
      Team = nullptr;
    }

    House->Tracking_Remove(this);

    /*
    **	If there are any cargo members, delete them.
    */
    while (cargo().Is_Something_Attached()) {
      base::DeletePooled(cargo().Detach_Object());
    }

    Limbo();
  }
  ID = -1;
}

/***********************************************************************************************
 * operator new -- Allocates a vessel object memory block. *
 *                                                                                             *
 *    This routine is used to allocate a block of memory from the vessel heap.
 *If there is     * no more space in the heap, then this routine will return
 *NULL.                           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the pointer to the allocated block of memory. *
 *                                                                                             *
 * WARNINGS:   This routine could return NULL. *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
void* VesselClass::operator new(std::size_t /*unused*/) noexcept {
  void* ptr = TheObjectHeaps().vessel().Allocate();
  if (ptr != nullptr) {
    static_cast<VesselClass*>(ptr)->IsActive = true;
  }
  return ptr;
}

/***********************************************************************************************
 * operator delete -- Deletes a vessel's memory block. *
 *                                                                                             *
 *    This overloaded delete operator will return the vessel's memory back to
 *the pool of      * memory used for vessel allocation. *
 *                                                                                             *
 * INPUT:   ptr   -- Pointer to the vessel's memory block. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::operator delete(void* ptr) {
  if (ptr != nullptr) {
    DCHECK(static_cast<VesselClass*>(ptr)->IsActive);
    static_cast<VesselClass*>(ptr)->IsActive = false;
  }
  TheObjectHeaps().vessel().Free(static_cast<VesselClass*>(ptr));
}

/***********************************************************************************************
 * VesselClass::Class_Of -- Fetches a reference to the vessel's class data. *
 *                                                                                             *
 *    This routine will return with a reference to the static class data for
 *this vessel.      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a reference to the class data structure associated with
 *this vessel.  *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
const ObjectTypeClass& VesselClass::Class_Of() const {
  DCHECK(IsActive);

  return *Class;
}

/***********************************************************************************************
 * VesselClass::Can_Enter_Cell -- Determines if the vessel can enter the cell
 *specified.       *
 *                                                                                             *
 *    This routine is used by find path and other movement logic to determine if
 *this          * vessel can enter the cell specified. *
 *                                                                                             *
 * INPUT:   cell  -- The cell to check this vessel against. *
 *                                                                                             *
 * OUTPUT:  Returns with the movement restriction associated with movement into
 *this object.   *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
game::MoveType VesselClass::Can_Enter_Cell(Cell cell,
                                           game::Facing /*from*/) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (static_cast<unsigned>(cell.index()) >= MAP_CELL_TOTAL) {
    return game::MOVE_NO;
  }

  const CellClass* cellptr = &TheMap().at(cell);

  /*
  **	Moving off the edge of the map is not allowed unless
  **	this is a loaner vehicle.
  */
  if (!TheWorld().scenario_init() && !TheMap().In_Radar(cell) &&
      !Is_Allowed_To_Leave_Map()) {
    return game::MOVE_NO;
  }

  game::MoveType retval = game::MOVE_OK;

  /*
  **	If there is blocking terrain (such as ice), then the vessel
  **	can't move there.
  */
  if (cellptr->Cell_Terrain() != nullptr) {
    return game::MOVE_NO;
  }

  /*
  **	If the cell is out and out impassable because of underlying terrain,
  *then *	return this immutable fact.
  */
  if (TheRules().ground().at(cellptr->Land_Type()).Cost.at(Class->Speed) == 0) {
    return game::MOVE_NO;
  }

  /*
  **	If some allied object has reserved the cell, then consider the cell
  **	as blocked by a moving object.
  */
  if (cellptr->Flag.any()) {
    if (cellptr->Flag.Has(game::Occupant::kBuilding)) {
      return game::MOVE_NO;
    }

    const TechnoClass* techno = cellptr->Cell_Techno();
    if (techno != nullptr && techno->Cloak == game::CLOAKED &&
        !House->Is_Ally(techno)) {
      return game::MOVE_CLOAK;
    }

    /*
    **	If reserved by a vehicle, then consider this blocked terrain.
    */
    if (cellptr->Flag.Has(game::Occupant::kVehicle)) {
      retval = game::MOVE_MOVING_BLOCK;
    }
  }

  /*
  **	Return with the most severe reason why this cell would be impassable.
  */
  return retval;
}

/***********************************************************************************************
 * VesselClass::Shape_Number -- Calculates the shape number for the ship body. *
 *                                                                                             *
 *    This routine will return with the shape number to use for the ship's body.
 **
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the shape number to use for the ship's body when
 *drawing.             *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/31/1996 JLB : Created. *
 *=============================================================================================*/
int VesselClass::Shape_Number() const {
  /*
  **	For eight facing units, adjust the facing number accordingly.
  */
  int shapenum = base::At(BodyShape, static_cast<base::ssize>(game::BodyFrame16(
                                         PrimaryFacing.current())) *
                                         2) /
                 2;

  /*
  **	Special case code for transport. The north/south facing is in frame
  **	0. The east/west facing is in frame 3.
  */
  if (*this == VESSEL_TRANSPORT) {
    shapenum = 0;
  }
  if (*this == VESSEL_CARRIER) {
    shapenum = 0;
  }
  /*
  **	Door opening and closing animation stage check.
  */
  if (!door().IsClosed()) {
    shapenum = door().Frame();
  }

  return shapenum;
}

/***********************************************************************************************
 * VesselClass::Draw_It -- Draws the vessel. *
 *                                                                                             *
 *    Draws the vessel on the tactical display. This routine is called by the
 *map rendering    * process to display the vessel. *
 *                                                                                             *
 * INPUT:   x,y   -- The pixel coordinate to draw this vessel at. *
 *                                                                                             *
 *          window-- The window to base clipping and coordinates upon when
 *drawing.            *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/14/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Draw_It(PixelView& view, int x, int y,
                          WindowNumberType window) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  /*
  **	Verify the legality of the unit class.
  */
  auto shapefile = Get_Image_Data();
  if (shapefile.empty()) {
    return;
  }

  /*
  **	If drawing of this unit is not explicitly prohibited, then proceed
  **	with the render process.
  */
  if (Visual_Character() != game::VISUAL_HIDDEN) {
    const game::Direction rotation = game::Direction::kNorth;
    const int scale = 0x0100;

    /*
    **	Actually perform the draw. Overlay an optional shimmer effect as
    *necessary.
    */
    Techno_Draw_Object(view, shapefile, Shape_Number(), x, y, window, rotation,
                       scale);

    /*
    **	If there is a turret, then it must be rendered as well. This may include
    **	firing animation if required.
    */
    if (Class->IsTurretEquipped) {
      int xx = x;
      int yy = y;

      /*
      **	Determine which turret shape to use. This depends on if there
      **	is any firing animation in progress.
      */
      int shapenum = 0;
      auto turdir =
          game::Direction(game::BodyFrame16(PrimaryFacing.current()) * 16);

      switch (Class->Type) {
        case VESSEL_CA:
          shapefile = TechnoTypeClass::TurretShapes;
          shapenum =
              base::At(BodyShape, game::BodyFrame32(SecondaryFacing.current()));
          Class->Turret_Adjust(turdir, xx, yy);
          Techno_Draw_Object(view, shapefile, shapenum, xx, yy, window);
          xx = x;
          yy = y;
          turdir = game::Direction(game::BodyFrame16(PrimaryFacing.current() +
                                                     game::Direction::kSouth) *
                                   16);
          Class->Turret_Adjust(turdir, xx, yy);
          break;

        case VESSEL_DD:
          shapefile = TechnoTypeClass::SamShapes;
          shapenum =
              base::At(BodyShape, game::BodyFrame32(SecondaryFacing.current()));
          Class->Turret_Adjust(turdir, xx, yy);
          break;

        case VESSEL_PT:
          shapefile = TechnoTypeClass::MGunShapes;
          shapenum =
              base::At(BodyShape, game::BodyFrame32(SecondaryFacing.current()));
          Class->Turret_Adjust(turdir, xx, yy);
          break;

        case VesselType::VESSEL_NONE:
        case VesselType::VESSEL_SS:
        case VesselType::VESSEL_TRANSPORT:
        case VesselType::VESSEL_MISSILESUB:
        case VesselType::VESSEL_CARRIER:
        default:
          shapenum =
              base::At(BodyShape, game::BodyFrame32(SecondaryFacing.current()));
          Class->Turret_Adjust(turdir, xx, yy);
          break;
      }

      /*
      **	Actually perform the draw. Overlay an optional shimmer effect as
      *necessary.
      */
      Techno_Draw_Object(view, shapefile, shapenum, xx, yy, window);
    }
  }

  DriveClass::Draw_It(view, x, y, window);

  /*
  ** Patch so the transport will draw its passengers on top of itself.
  */
  if (!door().IsClosed() && IsTethered && radio().InContact() &&
      !Contact_With_Whom()->IsInLimbo) {
    DCHECK(Contact_With_Whom()->IsActive);
    Contact_With_Whom()->Render(view, true);
  }
}

/***********************************************************************************************
 * VesselClass::Overlap_List -- Fetches the overlap list for this vessel object.
 **
 *                                                                                             *
 *    This routine will fetch the overlap list for this vessel type. It takes
 *into             * consideration any movement the vessel may be doing. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the overlap list for this vessel. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/20/1996 JLB : Created. *
 *=============================================================================================*/
CellOffsetList VesselClass::Overlap_List(bool /*redraw*/) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  CellOffsetList offsets = CellOffsetsUnder(Coord, 56);
  // The object's own cell is in its occupy list.
  offsets.erase(offsets.begin());
  return offsets;
}

/***********************************************************************************************
 * VesselClass::AI -- Handles the AI processing for vessel objects. *
 *                                                                                             *
 *    This routine is called once for each vessel object during each main game
 *loop. All       * normal AI processing is handled here. This includes
 *dispatching and maintaining any      * processing that is specific to vessel
 *objects.                                           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/20/1996 JLB : Created. * 07/16/1996 JLB : Prefers anti-sub
 *weapons if firing on subs.                              *
 *=============================================================================================*/
void VesselClass::AI() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (mission_state().current() == MISSION_NONE &&
      mission_state().queued() == MISSION_NONE) {
    Enter_Idle_Mode();
  }

  /*
  **	HACK ALERT:
  **	If the ship finds itself in a hunt order but it has no weapons, then
  *tell it *	to sail off the map instead.
  */
  if (mission_state().current() == MISSION_HUNT && !Is_Weapon_Equipped()) {
    Assign_Mission(MISSION_RETREAT);
  }

  /*
  **	Act on new orders if the unit is at a good position to do so.
  */
  if (!IsDriving && door().IsClosed() /*Mission != MISSION_UNLOAD*/) {
    Commence();
  }

#ifndef CLIPDRAW
  if (TheMap().In_View(Cell::Containing(Center_Coord())) &&
      Visual_Character() != game::VISUAL_HIDDEN &&
      Visual_Character() != game::VISUAL_NORMAL) {
    Mark(MARK_CHANGE);
  }
#endif

  // Re-stock the ammo of any on-board helicopters on an aircraft carrier.
  if (*this == VESSEL_CARRIER && cargo().How_Many()) {
    if (MoebiusCountDown.IsFinished()) {
      MoebiusCountDown.Set(TheRules().ReloadRate * kTicksPerMinute);
      ObjectClass* obj = cargo().Attached_Object();
      while (obj) {
        int32_t bogus = 0;
        dynamic_cast<AircraftClass*>(obj)->Receive_Message(this, RADIO_RELOAD,
                                                           bogus);
        obj = obj->Next;
      }
    }
  }
  /*
  **	Process base class AI routine. If as a result of this, the vessel gets
  **	destroyed, then detect this fact and bail early.
  */
  DriveClass::AI();
  if (!IsActive) {
    return;
  }

  /*
  **	Handle body and turret rotation.
  */
  Rotation_AI();

  /*
  **	Handle any combat processing required.
  */
  Combat_AI();

  /*
  **	Delete this unit if it finds itself off the edge of the map and it is in
  **	guard or other static mission mode.
  */
  if (Edge_Of_World_AI()) {
    return;
  }

  if ((Class->Max_Passengers() > 0) &&
      (!door().IsClosed() && mission_state().current() != MISSION_UNLOAD &&
       Transmit_Message(RADIO_TRYING_TO_LOAD) != RADIO_ROGER &&
       DoorShutCountDown.IsFinished()))
  /*
  **	Double check that there is a passenger that is trying to load or unload.
  **	If not, then close the door.
  */
  {
    LST_Close_Door();
  }

  /*
  **	Don't start a new mission unless the vehicle is in the center of
  **	a cell (not driving) and the door (if any) is closed.
  */
  if (!IsDriving && door().IsClosed() /*&& Mission != MISSION_UNLOAD*/) {
    Commence();
  }

  /*
  ** Do a step of repair here, if appropriate.
  */
  Repair_AI();
}

/***********************************************************************************************
 * VesselClass::Per_Cell_Process -- Performs once-per-cell action. *
 *                                                                                             *
 *    This routine is called when the vessel travels one cell. It handles any
 *processes that   * must occur on a per-cell basis. *
 *                                                                                             *
 * INPUT:   why   -- Specifies the circumstances under which this routine was
 *called.          *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/19/1996 JLB : Created. *
 *=============================================================================================*/
bool VesselClass::Per_Cell_Process(PCPType why) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (why == PCP_END) {
    /*
    **	The unit performs looking around at this time. If the
    **	unit moved further than one square during the last track
    **	move, don't do an incremental look. Do a full look around
    **	instead.
    */
    Look(!IsPlanningToLook);
    IsPlanningToLook = false;

    if (IsToSelfRepair) {
      for (const game::Facing face : magic_enum::enum_values<game::Facing>()) {
        const Cell cell = Cell::Containing(AdjacentCell(Center_Coord(), face));
        const BuildingClass* whom = TheMap().at(cell).Cell_Building();
        if (whom != nullptr &&
            (*whom == STRUCT_SHIP_YARD || *whom == STRUCT_SUB_PEN)) {
          if (IsOwnedByPlayer) {
            Speak(VOX_REPAIRING);
          }
          IsSelfRepairing = true;
          IsToSelfRepair = false;
          break;
        }
      }
    }

    /*
    **	If this is a loaner unit and is is off the edge of the
    **	map, then it gets eliminated.
    */
    if (Edge_Of_World_AI()) {
      return true;
    }
  }

  if (!IsActive) {
    return true;
  }
  return DriveClass::Per_Cell_Process(why);
}

/***********************************************************************************************
 * VesselClass::What_Action -- Determines what action would occur if clicked on
 *object.        *
 *                                                                                             *
 *    Use this function to determine what action would likely occur if the
 *specified object    * were clicked on while this unit was selected as current.
 *This function controls, not     * only the action to perform, but indirectly
 *controls the cursor shape to use as well.     *
 *                                                                                             *
 * INPUT:   object   -- The object that to check for against "this" object. *
 *                                                                                             *
 * OUTPUT:  Returns with the default action to perform. If no clear action can
 *be determined,  * then ACTION_NONE is returned. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 04/16/1996 BWG : Created. *
 *=============================================================================================*/
ActionType VesselClass::What_Action(ObjectClass* object) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  ActionType action = DriveClass::What_Action(object);

  if (action == ACTION_SELF) {
    if (Class->Max_Passengers() == 0 || !cargo().How_Many()) {
      action = ACTION_NONE;
    } else {
      // check to see if the transporter can unload.
      bool found = false;
      if (*this != VESSEL_CARRIER) {
        for (const game::Facing face :
             magic_enum::enum_values<game::Facing>()) {
          if (found) {
            break;
          }
          const Cell cellnum = AdjacentCell(Cell::Containing(Coord), face);
          const CellClass* cell = &TheMap().at(cellnum);
          if (!TheMap().In_Radar(cellnum) ||
              TheRules().ground().at(cell->Land_Type()).Cost.at(SPEED_FOOT) ==
                  0 ||
              cell->Flag.Has(game::Occupant::kBuilding) ||
              cell->Flag.Has(game::Occupant::kVehicle) ||
              cell->Flag.Has(game::Occupant::kMonolith) ||
              cell->Flag.AllSpots()) {
          } else {
            found = true;
          }
        }
      }
      if (!found) {
        action = ACTION_NONE;
      }
    }
  }

  /*
  **	Special return to friendly repair factory action.
  */
  if (House->IsPlayerControl && action == ACTION_SELECT &&
      object->What_Am_I() == RTTI_BUILDING) {
    const auto* building = dynamic_cast<const BuildingClass*>(object);

    if (building->Class->ToBuild == RTTI_VESSELTYPE &&
        building->House->Is_Ally(this)) {
      action = ACTION_ENTER;
    }
  }
  if (action == ACTION_ATTACK && object->What_Am_I() == RTTI_VESSEL &&
      (*this == VESSEL_MISSILESUB || *this == VESSEL_CA)) {
    action = ACTION_NOMOVE;
  }
  /*
  **	If it doesn't know what to do with the object, then just
  **	say it can't move there.
  */
  if (action == ACTION_NONE) {
    action = ACTION_NOMOVE;
  }

  return action;
}

/***********************************************************************************************
 * VesselClass::Active_Click_With -- Intercepts the active click to see if
 *deployment is possib*
 *                                                                                             *
 *    This routine intercepts the active click operation. It check to see if
 *this is a self    * deployment request (MCV's have this ability). If it is,
 *then the object is initiated     * to self deploy. In the other cases, it
 *passes the operation down to the lower            * classes for processing. *
 *                                                                                             *
 * INPUT:   action   -- The action requested of the unit. *
 *                                                                                             *
 *          object   -- The object that the mouse pointer is over. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 04/16/1996 BWG : Created. *
 *=============================================================================================*/
void VesselClass::Active_Click_With(ActionType action, ObjectClass* object) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  //	if (action != What_Action(object)) {
  action = What_Action(object);
  if (action == ACTION_ENTER) {
    action = ACTION_MOVE;
    // BRR 10/18/96 IsToSelfRepair = true;
  } else {
    //				action = ACTION_NONE;
  }
  //	}
  //	if (action == ACTION_ENTER) {
  // BRR 10/18/96 IsToSelfRepair = true;
  //		action = ACTION_MOVE;
  //	} else {
  //		if (action != ACTION_NONE) {
  // BRR 10/18/96 IsSelfRepairing = IsToSelfRepair = false;
  //		}
  //	}

  DriveClass::Active_Click_With(action, object);
}

/***********************************************************************************************
 * VesselClass::Active_Click_With -- Performs specified action on specified
 *cell.              *
 *                                                                                             *
 *    This routine is called when the mouse has been clicked over a cell and
 *this unit must    * now respond. Notice that this is merely a placeholder
 *function that exists because there * is another function of the same name that
 *needs to be overloaded. C++ has scoping        * restrictions when there are
 *two identically named functions that are overridden in       * different
 *classes -- it handles it badly, hence the existence of this routine. *
 *                                                                                             *
 * INPUT:   action   -- The action to perform on the cell specified. *
 *                                                                                             *
 *          cell     -- The cell that the action is to be performed on. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 04/16/1996 BWG : Created. *
 *=============================================================================================*/
void VesselClass::Active_Click_With(ActionType action, Cell cell) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  // BRR 10/18/96 IsToSelfRepair = false;
  //	if (action != ACTION_NONE) {
  // BRR 10/18/96 IsSelfRepairing = false;
  //	}
  DriveClass::Active_Click_With(action, cell);
}

/***********************************************************************************************
 * VesselClass::Take_Damage -- Assign damage to the vessel. *
 *                                                                                             *
 *    This routine is called to apply damage to this vessel. The amount and type
 *of damage     * to apply is passed as parameters. This routine could end up
 *destroying the vessel.       *
 *                                                                                             *
 * INPUT:   damage   -- Reference to the amount of damage to apply to this
 *vessel. The damage  * value will be adjusted so that the actual damage applied
 *will be       * stored into this variable for possible subsequent examination.
 **
 *                                                                                             *
 *          distance -- The distance from the center of the damage to the vessel
 *itself.       *
 *                                                                                             *
 *          warhead  -- The warhead type of damage to apply. *
 *                                                                                             *
 *          source   -- The perpetrator of this damage. Knowing who was
 *responsible allows     * retaliation logic. *
 *                                                                                             *
 *          forced   -- Is this damage forced upon the vessel by some
 *supernatural means?      *
 *                                                                                             *
 * OUTPUT:  Returns with the result of the damage applied. This enumeration
 *indicates the      * general effect of the damage. Examine this return value
 *to see if the vessel       * has been destroyed. *
 *                                                                                             *
 * WARNINGS:   The vessel could be destroyed by the call to this routine! *
 *                                                                                             *
 * HISTORY: * 05/13/1996 JLB : Created. *
 *=============================================================================================*/
game::ResultType VesselClass::Take_Damage(int& damage, int distance,
                                          WarheadType warhead,
                                          TechnoClass* source, bool forced) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  game::ResultType res = game::RESULT_NONE;

  /*
  **	In order for a this to be damaged, it must either be a unit
  **	with a crew or a sandworm.
  */
  res = FootClass::Take_Damage(damage, distance, warhead, source, forced);

  if (res == game::RESULT_DESTROYED) {
    Death_Announcement(source);
    if (Class->Explosion != ANIM_NONE) {
      const AnimType anim = Class->Explosion;

      base::NewPooled<AnimClass>(anim, Coord);

      /*
      **	Very strong units that have an explosion will also rock the
      **	screen when they are destroyed.
      */
      if (Class->MaxStrength > 400) {
        Shake_The_Screen(Class->MaxStrength / 150);
      }
    }

    /*
    **	Possibly have the crew member run away.
    */
    Mark(MARK_UP);
    while (cargo().Is_Something_Attached()) {
      FootClass* object = cargo().Detach_Object();

      /*
      **	Only infantry can run from a destroyed vehicle. Even then, it is
      *not a sure *	thing.
      */
      object->Record_The_Kill(source);
      base::DeletePooled(object);
    }

    /*
    **	Finally, delete the vehicle.
    */
    delete this;

  } else {
    /*
    **	When damaged and below half strength, start smoking if
    **	it isn't already smoking (and it's not a submarine).
    */
    if (Health_Ratio() <= TheRules().ConditionYellow && !IsAnimAttached &&
        *this != VESSEL_SS && *this != VESSEL_MISSILESUB) {
      auto* anim = base::NewPooled<AnimClass>(ANIM_SMOKE_M,
                                              Coord + CoordFromPixels(0, -8));
      if (anim != nullptr) {
        anim->Attach_To(this);
      }
    }
  }
  return res;
}

/***********************************************************************************************
 * VesselClass::Can_Fire -- Determines if this vessel can fire its weapon. *
 *                                                                                             *
 *    This routine is used to determine if this vessel can fire its weapon at
 *the target       * specified. *
 *                                                                                             *
 * INPUT:   target   -- The target candidate to determine if firing upon is
 *valid.             *
 *                                                                                             *
 *          which    -- Which weapon to use when considering the candidate as a
 *potential      * target. *
 *                                                                                             *
 * OUTPUT:  Returns with the fire error type. This enum indicates if the vessel
 *and fire. If   * it can't fire, then the enum indicates why. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/13/1996 JLB : Created. *
 *=============================================================================================*/
game::FireErrorType VesselClass::Can_Fire(Target target, int which) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  int diff = 0;

  if (*this == VESSEL_CARRIER) {
    if (!cargo().How_Many() || Arm.HasTimeLeft()) {
      return game::FIRE_REARM;
    }
    return game::FIRE_OK;
  }
  const game::FireErrorType fire = DriveClass::Can_Fire(target, which);
  if (fire == game::FIRE_OK || fire == game::FIRE_CLOAKED) {
    // An active vessel always has its type, and TechnoClass::Can_Fire returns
    // FIRE_CANT when the selected weapon is absent, so reaching FIRE_OK or
    // FIRE_CLOAKED guarantees both exist.
    CHECK_NE(Class, nullptr);
    const WeaponTypeClass* weapon =
        which == 0 ? Class->PrimaryWeapon : Class->SecondaryWeapon;
    CHECK(weapon != nullptr);

    /*
    **	Ensure that a torpedo will never be fired upon a non naval target.
    ** Unless that non-naval target is a naval building (sub pen/ship yard)
    */
    bool isseatarget = target.kind() == RTTI_VESSEL;
    bool isbridgetarget = false;
    if (weapon->Bullet->IsSubSurface) {
      isbridgetarget =
          target.kind() == RTTI_CELL;  // enable shooting at bridges
      isseatarget |= isbridgetarget;
    }
    const BuildingClass* bldg = target.AsBuilding();
    if (bldg != nullptr && bldg->Class->Speed == SPEED_FLOAT) {
      isseatarget = true;
    }

    const game::Direction dir =
        DirectionTo(target);  // The facing to impart upon the projectile.

    if (weapon->Bullet->IsSubSurface) {
      if (!isseatarget && target.is_object()) {
        return game::FIRE_CANT;
      }

      /*
      ** If it's a torpedo, let's check line-of-sight to make sure that
      ** there's only water squares between us and the target.
      */
      const ObjectClass* obj = target.AsObject();
      Coordinate coord = Center_Coord();
      if (obj != nullptr) {
        int totaldist = ra::Distance(coord, obj->Center_Coord());
        while (totaldist > game::kCellWidthLeptons) {
          coord = MoveCoordinate(coord, dir, game::kCellWidthLeptons);
          if ((TheMap().at(coord).Land_Type() != LAND_WATER) &&
              (!isbridgetarget)) {
            return game::FIRE_RANGE;
          }

          /*
          ** Check for friendly boats in the way.
          */
          const TechnoClass* tech = TheMap().at(coord).Cell_Techno();
          if (tech != nullptr && tech != this && House->Is_Ally(tech)) {
            return game::FIRE_RANGE;
          }
          totaldist -= game::kCellWidthLeptons;
        }
      }
    }

    /*
    **	Depth charges are only good against submarines.
    */
    if (weapon->Bullet->IsAntiSub) {
      if (!isseatarget) {
        return game::FIRE_CANT;
      }
      if (target.kind() == RTTI_VESSEL && *target.AsVessel() != VESSEL_SS &&
          *target.AsVessel() != VESSEL_MISSILESUB) {
        if (target.kind() != RTTI_VESSEL || !weapon->Bullet->IsSubSurface) {
          return game::FIRE_CANT;
        }
      }
    } else {
      if (target.kind() == RTTI_VESSEL &&
          (*target.AsVessel() == VESSEL_SS ||
           *target.AsVessel() == VESSEL_MISSILESUB)) {
        return game::FIRE_CANT;
      }
    }

    /*
    **	If this unit cannot fire while moving, then bail.
    */
    if (!Class->IsTurretEquipped && NavCom) {
      return game::FIRE_MOVING;
    }

    /*
    **	If the turret is rotating and the projectile isn't a homing type, then
    **	firing must be delayed until the rotation stops.
    */
    if (!IsFiring && IsRotating && weapon->Bullet->ROT == 0) {
      return game::FIRE_ROTATING;
    }

    /*
    **	Determine if the turret facing isn't too far off of facing the target.
    */
    if (Class->IsTurretEquipped) {
      diff = game::ShortestTurn(SecondaryFacing.current(), dir);
    } else {
      diff = game::ShortestTurn(PrimaryFacing.current(), dir);
    }
    diff = std::abs(diff);

    if (weapon->Bullet->ROT != 0) {
      diff /= 4;
    }
    if (diff > 8) {
      return game::FIRE_FACING;
    }
  }
  return fire;
}

/***********************************************************************************************
 * VesselClass::Fire_Coord -- Fetches the coordinate the firing originates from.
 **
 *                                                                                             *
 *    This routine is called to determine the coordinate that a fired projectile
 *will          * originate from. *
 *                                                                                             *
 * INPUT:   which -- Which weapon is this query directed at? *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate where a projectile would appear if it
 *were fired.      *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/13/1996 JLB : Created. *
 *=============================================================================================*/
Coordinate VesselClass::Fire_Coord(int which) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  // One return of the named coordinate, so it is never copied (-Wnrvo).
  Coordinate coord = Center_Coord();

  if (*this == VESSEL_CA) {
    if (IsSecondShot) {
      coord = MoveCoordinate(
          coord, PrimaryFacing.current() + game::Direction::kSouth, 0x0100);
    } else {
      coord = MoveCoordinate(coord, PrimaryFacing.current(), 0x0100);
    }
    coord = MoveCoordinate(coord, game::Direction::kNorth, 0x0030);
    coord = MoveCoordinate(coord, Turret_Facing(), 0x0040);
  } else if (*this == VESSEL_PT) {
    coord = MoveCoordinate(coord, PrimaryFacing.current(), 0x0080);
    coord = MoveCoordinate(coord, game::Direction::kNorth, 0x0020);
    coord = MoveCoordinate(coord, Turret_Facing(), 0x0010);
  } else {
    coord = DriveClass::Fire_Coord(which);
  }
  return coord;
}

/***********************************************************************************************
 * VesselClass::Init -- Initialize the vessel heap system. *
 *                                                                                             *
 *    This routine is used to clear out the vessel heap. It is called whenever a
 *scenario is   * being initialized prior to scenario or saved game loading. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   All vessel objects are invalid after this routine is called. *
 *                                                                                             *
 * HISTORY: * 05/13/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Init() { TheObjectHeaps().vessel().FreeAll(); }

/***********************************************************************************************
 * VesselClass::Greatest_Threat -- Determines the greatest threat (best target)
 *for the vessel *
 *                                                                                             *
 *    This routine is used by ships to determine what target they should go
 *after.             *
 *                                                                                             *
 * INPUT:   threat   -- The threat type that this ship should go after (as
 *determined by the   * team mission or general self defense principles). *
 *                                                                                             *
 * OUTPUT:  Returns with the target that this ship should attack. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/13/1996 JLB : Created. *
 *=============================================================================================*/
Target VesselClass::Greatest_Threat(ThreatType threat)  // const
{
  if (*this == VESSEL_SS) {
    threat = threat & static_cast<ThreatType>(THREAT_RANGE | THREAT_AREA);
    threat = threat | THREAT_BOATS;

    // BG: get subs to attack buildings also.
    threat = threat | THREAT_BUILDINGS;
    threat = threat | THREAT_FACTORIES;
  } else {
    if (!base::Any(threat &
                   (kThreatGround | THREAT_POWER | THREAT_FACTORIES |
                    THREAT_TIBERIUM | THREAT_BASE_DEFENSE | THREAT_BOATS))) {
      if (Class->PrimaryWeapon != nullptr) {
        threat = threat | Class->PrimaryWeapon->Allowed_Threats();
      }

      if (Class->SecondaryWeapon != nullptr) {
        threat = threat | Class->SecondaryWeapon->Allowed_Threats();
      }

      //			threat = threat | kThreatGround | THREAT_BOATS;
    }

    // Cruisers can never hit infantry anyway, so take 'em out of the list
    // of possible targets.
    if (*this == VESSEL_CA) {
      threat = threat & ~THREAT_INFANTRY;
    }
  }
  if (*this == VESSEL_CARRIER) {
    return Target{};
  }
  return FootClass::Greatest_Threat(threat);
}

/***********************************************************************************************
 * VesselClass::Enter_Idle_Mode -- Causes the vessel to enter its default idle
 *mode.           *
 *                                                                                             *
 *    This routine is called when the vessel is finished with what it is doing,
 *but the next   * action is not known. This routine will determine what is the
 *appropriate course of       * action for this vessel and then start it doing
 *that.                                     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Enter_Idle_Mode(bool /*initial*/) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  MissionType order = MISSION_GUARD;

  /*
  **	A movement mission without a NavCom would be pointless to have a radio
  *contact since *	no radio coordination occurs on a just a simple movement
  *mission.
  */
  if (mission_state().current() == MISSION_MOVE && !NavCom) {
    Transmit_Message(RADIO_OVER_OUT);
  }

  Handle_Navigation_List();
  if (NavCom) {
    order = MISSION_MOVE;
  } else {
    if (Class->PrimaryWeapon == nullptr) {
      if (IsALoaner && Class->Max_Passengers() > 0 &&
          cargo().Is_Something_Attached() && !Team) {
        order = MISSION_UNLOAD;
      } else {
        order = MISSION_GUARD;
        Assign_Target(Target{});
        Assign_Destination(Target{});
      }

    } else {
      if (mission_state().current() == MISSION_GUARD ||
          mission_state().current() == MISSION_GUARD_AREA ||
          (mission_state().current() != MISSION_NONE &&
           (TheRules()
                .mission_control()
                .at(mission_state().current())
                .IsParalyzed ||
            TheRules()
                .mission_control()
                .at(mission_state().current())
                .IsZombie))) {
        return;
      }

      if (House->IsHuman || Team != nullptr) {
        order = MISSION_GUARD;
      } else {
        if (House->IQ < TheRules().IQGuardArea) {
          order = MISSION_GUARD;
        } else {
          order = MISSION_GUARD_AREA;
        }
      }
    }
  }
  Assign_Mission(order);
}

/***********************************************************************************************
 * VesselClass::Receive_Message -- Handles receiving a radio message. *
 *                                                                                             *
 *    This is the handler function for when a vessel receives a radio * message.
 *Typical use of this is when a unit unloads from a lst * class so that clearing
 *of the transport is successful.                                   *
 *                                                                                             *
 * INPUT:   from     -- Pointer to the originator of the message. *
 *                                                                                             *
 *          message  -- The radio message received. *
 *                                                                                             *
 *          param    -- Reference to an optional parameter the might be needed
 *to return       * information back to the originator of the message. *
 *                                                                                             *
 * OUTPUT:  Returns with the radio message response. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/31/1996 BWG : Created. *
 *=============================================================================================*/
RadioMessageType VesselClass::Receive_Message(TechnoClass* from,
                                              RadioMessageType message,
                                              int32_t& param) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  switch (message) {
    /*
    **	Asks if the passenger can load on this transport.
    */
    case RADIO_CAN_LOAD:
      if (Class->Max_Passengers() == 0 || from == nullptr ||
          !House->Is_Ally(from->Owner())) {
        return RADIO_STATIC;
      }
      if (cargo().How_Many() < Class->Max_Passengers()) {
        if (*this == VESSEL_CARRIER && from->What_Am_I() == RTTI_AIRCRAFT) {
          return RADIO_ROGER;
        }
        /*
        ** Before saying "Sure, come on board", make sure we're adjacent to
        ** the shore.
        */
        Cell cell{};
        Desired_Load_Dir(from, cell);
        if (cell.index() != 0) {
          return RADIO_ROGER;
        }
      }
      return RADIO_NEGATIVE;

    /*
    **	This message is sent by the passenger when it determines that it has
    **	entered the transport.
    */
    case RADIO_IM_IN:
      if (*this != VESSEL_CARRIER) {
        if (cargo().How_Many() == Class->Max_Passengers()) {
          LST_Close_Door();
        } else {
          DoorShutCountDown.Set(kTicksPerSecond);
        }
      }
      return RADIO_ATTACH;

    /*
    **	Docking maintenance message received. Check to see if new orders should
    *be given *	to the impatient unit.
    */
    case RADIO_DOCKING:

      /*
      **	If this transport is moving, then always abort the docking
      *request.
      */
      if (IsDriving || NavCom) {
        return RADIO_NEGATIVE;
      }

      /*
      **	Check for the case of a docking message arriving from a unit
      *that does not *	have formal radio contact established. This might be a
      *unit that is standing *	by. If this transport is free to proceed with
      *normal docking operation, then *	establish formal contact now. If the
      *transport is completely full, then break *	off contact. In all
      *other cases, just tell the pending unit to stand by.
      */
      if (Contact_With_Whom() != from) {
        /*
        **	Can't ever load up so tell the passenger to bug off.
        */
        if (cargo().How_Many() >= Class->Max_Passengers()) {
          return RADIO_NEGATIVE;
        }

        /*
        **	Establish contact and let the loading process proceed normally.
        */
        if (!radio().InContact()) {
          param = Target{}.packed();
          Transmit_Message(RADIO_HELLO, from);
          Transmit_Message(RADIO_MOVE_HERE, param);
          return RADIO_ROGER;
        }
        /*
         **	This causes the potential passenger to think that all is ok and
         *to *	hold on for a bit.
         */
        return RADIO_ROGER;
      }

      /*
      **
      */
      if (Class->Max_Passengers() > 0 && *this == VESSEL_TRANSPORT &&
          cargo().How_Many() < Class->Max_Passengers()) {
        DriveClass::Receive_Message(from, message, param);

        //				if (!IsDriving && !IsRotating &&
        //! IsTethered) {
        /*
        **	If the potential passenger needs someplace to go, then figure
        *out a good *	spot and tell it to go.
        */
        if ((!IsDriving && !IsRotating) &&
            (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER)) {
          Cell cell{};
          Desired_Load_Dir(from, cell);

          /*
          **	If no adjacent free cells are detected, then passenger loading
          **	cannot occur. Break radio contact.
          */
          if (cell.index() == 0) {
            Transmit_Message(RADIO_OVER_OUT, from);
          } else {
            param = Target::FromCell(cell).packed();

            /*
            **	If it is now facing the correct direction, then open the
            **	transport doors. Close the doors if the transport is
            *full or needs *	to rotate.
            */
            if (!door().IsOpen()) {
              LST_Open_Door();
            }

            /*
            **	Tell the potential passenger where it should go. If the
            *passenger is *	already at the staging location, then tell it to
            *move onto the transport *	directly.
            */
            if ((Transmit_Message(RADIO_MOVE_HERE, param, from) ==
                 RADIO_YEA_NOW_WHAT) &&
                door().IsOpen()) {
              param = As_Target().packed();
              Transmit_Message(RADIO_TETHER);
              if (Transmit_Message(RADIO_MOVE_HERE, param, from) !=
                  RADIO_ROGER) {
                Transmit_Message(RADIO_OVER_OUT, from);
              } else {
                Contact_With_Whom()->Unselect();
              }
            }
          }
        }

        return RADIO_ROGER;
      }
      if (Class->Max_Passengers() > 0 && *this == VESSEL_CARRIER &&
          cargo().How_Many() < Class->Max_Passengers()) {
        // FootClass::Receive_Message has no RADIO_DOCKING case and would only
        // forward this on, so the carrier asks TechnoClass directly.
        // NOLINTNEXTLINE(bugprone-parent-virtual-call)
        TechnoClass::Receive_Message(from, message, param);
        /*
        **	Establish contact with the object if this building isn't already
        *in contact *	with another.
        */
        if (!radio().InContact()) {
          Transmit_Message(RADIO_HELLO, from);
        }
        if (Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
          param = As_Target().packed();
          if (Transmit_Message(RADIO_MOVE_HERE, param) == RADIO_YEA_NOW_WHAT) {
            Transmit_Message(RADIO_TETHER);
          }
        }
        return RADIO_ROGER;
      }
      break;

    /*
    **	When this message is received, it means that the other object
    **	has already turned its radio off. Turn this radio off as well.
    */
    case RADIO_OVER_OUT:
      if (mission_state().current() == MISSION_RETURN) {
        Assign_Mission(MISSION_GUARD);
      }
      DriveClass::Receive_Message(from, message, param);
      return RADIO_ROGER;
    case RadioMessageType::RADIO_STATIC:
    case RadioMessageType::RADIO_ROGER:
    case RadioMessageType::RADIO_HELLO:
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
    case RadioMessageType::RADIO_ARE_REFINERY:
    case RadioMessageType::RADIO_TRYING_TO_LOAD:
    case RadioMessageType::RADIO_MOVE_HERE:
    case RadioMessageType::RADIO_NEED_TO_MOVE:
    case RadioMessageType::RADIO_YEA_NOW_WHAT:
    case RadioMessageType::RADIO_BACKUP_NOW:
    case RadioMessageType::RADIO_RUN_AWAY:
    case RadioMessageType::RADIO_TETHER:
    case RadioMessageType::RADIO_UNTETHER:
    case RadioMessageType::RADIO_REPAIR:
    case RadioMessageType::RADIO_PREPARED:
    case RadioMessageType::RADIO_ATTACK_THIS:
    case RadioMessageType::RADIO_RELOAD:
    case RadioMessageType::RADIO_CANT:
    case RadioMessageType::RADIO_ALL_DONE:
    case RadioMessageType::RADIO_NEED_REPAIR:
    case RadioMessageType::RADIO_ON_DEPOT:
    default:
      break;
  }
  return DriveClass::Receive_Message(from, message, param);
}

/***********************************************************************************************
 * VesselClass::Desired_Load_Dir -- Determines the best cell and facing for
 *loading.           *
 *                                                                                             *
 *    This routine examines the unit and adjacent cells in order to find the
 *best facing       * for the transport and best staging cell for the potential
 *passengers. This location is   * modified by adjacent cell passability and
 *direction of the potential passenger.          *
 *                                                                                             *
 * INPUT:   passenger   -- Pointer to the potential passenger. *
 *                                                                                             *
 *          moveto      -- Reference to the cell number that specifies where the
 *potential     * passenger should move to first. *
 *                                                                                             *
 * OUTPUT:  Returns with the direction the transport should face before opening
 *the transport  * door. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/01/1996 BWG : Created. *
 *=============================================================================================*/
game::Direction VesselClass::Desired_Load_Dir(ObjectClass* passenger,
                                              Cell& moveto) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  /*
  **	Sweep through the adjacent cells in order to find the best candidate.
  */
  game::Facing bestdir = game::Facing::kNorth;
  int bestval = -1;
  for (const game::Facing face : magic_enum::enum_values<game::Facing>()) {
    int value = 0;
    const Cell cellnum = AdjacentCell(Cell::Containing(Coord), face);

    /*
    **	Base the initial value of the potential cell according to whether the
    *passenger is *	allowed to enter the cell. If it can't, then give such a
    *negative value to the *	cell so that it is prevented from ever choosing
    *that cell for load/unload.
    */
    if (passenger != nullptr) {
      value = passenger->Can_Enter_Cell(cellnum) == game::MOVE_OK ||
                      Cell::Containing(passenger->Coord) == cellnum
                  ? 128
                  : -128;
    } else {
      const CellClass* cell = &TheMap().at(cellnum);
      if (TheRules().ground().at(cell->Land_Type()).Cost.at(SPEED_FOOT) == 0 ||
          cell->Flag.Has(game::Occupant::kBuilding) ||
          cell->Flag.Has(game::Occupant::kVehicle) ||
          cell->Flag.Has(game::Occupant::kMonolith) || cell->Flag.AllSpots()) {
        value = -128;
      } else {
        if (cell->Cell_Techno() && !House->Is_Ally(cell->Cell_Techno())) {
          value = -128;
        } else {
          value = 128;
        }
      }
    }

    /*
    **	If the value for the potential cell is greater than the last recorded
    *potential *	value, then record this cell as the best candidate.
    */
    if (bestval == -1 || value > bestval) {
      bestval = value;
      bestdir = face;
      //		} else {
      //			ObjectClass * obj =
      // Map[cellnum].Cell_Occupier(); 			if (obj)
      // obj->Scatter(Coord, true);
    }
  }

  /*
  **	If a suitable direction was found, then return with the direction value.
  */
  moveto = Cell{};
  if (bestval > 0) {
    static constexpr base::EnumArray<game::Facing, game::Direction>
        _desired_to_actual = {
            game::Direction::kSouth,     game::Direction::kSouthWest,
            game::Direction::kNorthWest, game::Direction::kNorthWest,
            game::Direction::kNorthEast, game::Direction::kNorthEast,
            game::Direction::kNorthEast, game::Direction::kSouthEast};

    moveto = AdjacentCell(Cell::Containing(Coord), bestdir);
    return _desired_to_actual.at(bestdir);
  }
  return game::Direction::kNorth;
}

/***********************************************************************************************
 * VesselClass::LST_Open_Door -- Opens a LST door. *
 *                                                                                             *
 *    This routine will initiate opening of the doors on the LST. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/01/1996 BWG : Created. *
 *=============================================================================================*/
void VesselClass::LST_Open_Door() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (!IsDriving && !IsRotating) {
    door().Open();
  }
}

/***********************************************************************************************
 * VesselClass::LST_Close_Door -- Closes a LST door. *
 *                                                                                             *
 *    This routine will initiate closing of the LST door. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/01/1996 BWG : Created. *
 *=============================================================================================*/
void VesselClass::LST_Close_Door() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  door().Close();
}

/***********************************************************************************************
 * VesselClass::Mission_Unload -- Handles unloading cargo. *
 *                                                                                             *
 *    This is the AI control sequence for when a transport desires to unload its
 *cargo.	     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/01/1996 BWG : Created. *
 *=============================================================================================*/
int VesselClass::Mission_Unload() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  constexpr int kInitialCheck = 0;
  constexpr int kManeuvering = 1;
  constexpr int kOpeningDoor = 2;
  constexpr int kUnloading = 3;
  constexpr int kClosingDoor = 4;
  game::Direction dir = game::Direction::kNorth;
  Cell cell{};

  if (Class->Type == VESSEL_TRANSPORT) {
    switch (mission_state().step()) {
      case kInitialCheck:
        dir = Desired_Load_Dir(nullptr, cell);
        if (cargo().How_Many() > 0 && cell.index() != 0) {
          Do_Turn(dir);
          mission_state().set_step(kManeuvering);
          return 1;
        }
        // Don't break out if still carrying passengers.
        if (!cargo().How_Many()) {
          Assign_Mission(MISSION_GUARD);
        }
        break;

      case kManeuvering:
        if (!IsRotating) {
          LST_Open_Door();
          if (door().IsOpening()) {
            mission_state().set_step(kOpeningDoor);
            return 1;
          }
        }
        break;

      case kOpeningDoor:
        if (door().IsOpen()) {
          mission_state().set_step(kUnloading);
          return 1;
        }
        if (!door().IsOpening()) {
          mission_state().set_step(kInitialCheck);
        }
        break;

      case kUnloading:
        if (cargo().How_Many()) {
          /*
          **	Don't do anything if still in radio contact.
          */
          if (radio().InContact()) {
            return kTicksPerSecond;
          }

          FootClass* passenger = cargo().Detach_Object();

          if (passenger != nullptr) {
            const game::Direction toface =
                game::Direction::kSouth + PrimaryFacing.current();
            bool placed = false;

            for (const game::Facing face :
                 magic_enum::enum_values<game::Facing>()) {
              const game::Direction newface = toface + game::DirectionOf(face);
              const Cell newcell =
                  AdjacentCell(Cell::Containing(Coord), newface);

              if (passenger->Can_Enter_Cell(newcell) == game::MOVE_OK) {
                TheWorld().scenario_init()++;
                passenger->Unlimbo(
                    MoveCoordinate(Coord, newface, game::kCellWidthLeptons / 2),
                    newface);
                TheWorld().scenario_init()--;
                passenger->Assign_Mission(MISSION_MOVE);
                passenger->Assign_Destination(Target::FromCell(newcell));
                passenger->Commence();
                Transmit_Message(RADIO_HELLO, passenger);
                Transmit_Message(RADIO_TETHER, passenger);
                if (passenger->What_Am_I() == RTTI_UNIT) {
                  dynamic_cast<UnitClass*>(passenger)->IsToScatter = true;
                }
                placed = true;
                break;
              }
            }

            /*
            ** If the attached unit could NOT be deployed, then re-attach
            **	it and then bail out of this deploy process.
            */
            if (!placed) {
              cargo().Attach(passenger);

              /*
              **	Tell everyone around the transport to scatter.
              */
              for (const game::Facing face :
                   magic_enum::enum_values<game::Facing>()) {
                CellClass* cellptr = &TheMap().at(Coord).Adjacent_Cell(face);
                if (cellptr->Is_Clear_To_Move(SPEED_TRACK, true, true)) {
                  cellptr->Incoming(Coordinate{}, true);
                }
              }

              //								Status
              //= CLOSING_DOOR;
            }
          }
        } else {
          mission_state().set_step(kClosingDoor);
        }
        break;

      /*
      **	Close LST door in preparation for normal operation.
      */
      case kClosingDoor:
        if (door().IsOpen()) {
          LST_Close_Door();
        }
        if (door().IsClosed()) {
          if (IsALoaner) {
            Assign_Mission(MISSION_RETREAT);
          } else {
            Assign_Mission(MISSION_GUARD);
          }
        }
        break;
      default:
        break;
    }
  }
  return TheRules()
      .mission_control()
      .at(mission_state().current())
      .Normal_Delay();
}

/***********************************************************************************************
 * VesselClass::Assign_Destination -- Assign a destination for this vessel. *
 *                                                                                             *
 *    This routine is called when a destination is to be assigned to this
 *vessel.              *
 *                                                                                             *
 * INPUT:   target   -- The destination to assign to this vessel. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Assign_Destination(Target target) {
  DCHECK(IsActive);

  /*
  **	Abort early if there is anything wrong with the parameters
  **	or the unit already is assigned the specified destination.
  */
  if (target == NavCom) {
    return;
  }

  /*
  **	Transport vehicles must tell all passengers that are about to load, that
  *they *	cannot proceed. This is accomplished with a radio message to
  *this effect.
  */
  if (radio().InContact() && Class->Max_Passengers() > 0 &&
      (Contact_With_Whom()->Is_Infantry() ||
       Contact_With_Whom()->What_Am_I() == RTTI_UNIT)) {
    int32_t param = Target{}.packed();
    Transmit_Message(
        RADIO_MOVE_HERE,
        param);  // should stop objects heading toward this transport.
    Transmit_Message(RADIO_OVER_OUT);
    if (!door().IsClosed()) {
      LST_Close_Door();
    }
  }

  if (!door().IsClosed()) {
    LST_Close_Door();
  }

  DriveClass::Assign_Destination(target);
}

/***********************************************************************************************
 * VesselClass::Mission_Retreat -- Perform the retreat mission. *
 *                                                                                             *
 *    This will cause the vessel to run away from the battlefield. It searches
 *for an escape   * map edge according to the reinforcement edge specified in
 *the house.                     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before this routine
 *is called      * again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
int VesselClass::Mission_Retreat() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  constexpr int kPickRetreatPoint = 0;
  constexpr int kTravel = 1;
  switch (mission_state().step()) {
    case kPickRetreatPoint:
      IsALoaner = true;
      if (!NavCom) {
        //				Cell cell =
        // Map.Calculated_Cell(House->Control.Edge, (Team.Is_Valid()) ?
        // Team->type()->Origin : -1, -1, Class->Speed);
        const Cell cell = TheMap().Calculated_Cell(
            House->Control.Edge, Team != nullptr ? Team->type()->origin() : -1,
            Cell::Containing(Center_Coord()), Class->Speed);
        if (Team != nullptr) {
          Team->Remove(this);
        }
        Assign_Destination(Target::FromCell(cell));
      }
      mission_state().set_step(kTravel);
      return 1;

    case kTravel:
      if (!NavCom) {
        mission_state().set_step(kPickRetreatPoint);
      }
      break;

    default:
      break;
  }
  return TheRules()
      .mission_control()
      .at(mission_state().current())
      .Normal_Delay();
}

/***********************************************************************************************
 * VesselClass::Is_Allowed_To_Recloak -- Can the vessel recloak now? *
 *                                                                                             *
 *    Asking this question is part of the recloak process. If the answer is no,
 *then           * recloaking is postponed. This facilitates keeping submarines
 *visible for longer than     * they otherwise would be. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Can this vessel recloak now? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 BWG : Created. *
 *=============================================================================================*/
bool VesselClass::Is_Allowed_To_Recloak() const {
  return PulseCountDown.IsFinished();
}

/***********************************************************************************************
 * VesselClass::Read_INI -- Read the vessel data from the INI database. *
 *                                                                                             *
 *    This will read and create all vessels specified in the INI database. This
 *routine is     * called when the scenario starts. *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database to read the vessel data from.
 **
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Vessels will be created and placed on the map by this function. *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Read_INI(engine::file::IniFile& ini) {
  for (const auto& [entry, value] : ini.Entries(INI_Name())) {
    base::Tokenizer tokens(value);
    const HousesType inhouse =
        HouseTypeClass::From_Name(tokens.Next());  // Vessel house.
    if (inhouse != HOUSE_NONE) {
      const VesselType classid =
          VesselTypeClass::From_Name(tokens.Next());  // Vessel class.

      if (classid != VESSEL_NONE) {
        auto* vessel = base::NewPooled<VesselClass>(
            classid, inhouse);  // Working vessel pointer.
        if (vessel != nullptr) {
          /*
          **	Read the raw data.
          */
          const int strength = base::ParseIntegerOr<int>(tokens.Next(), 0);

          const Cell cell =
              Cell::FromIndex(base::ParseIntegerOr<int16_t>(tokens.Next(), 0));

          const Coordinate coord = cell.Center();

          const auto dir =
              game::Direction(base::ParseIntegerOr<int>(tokens.Next(), 0));
          const MissionType mission =
              MissionClass::Mission_From_Name(tokens.Next());

          vessel->Trigger = nullptr;
          TriggerType* tp = TriggerType::FromName(tokens.Next());
          if (tp != nullptr) {
            TriggerInstance* tt = FindOrMakeTrigger(tp);
            if (tt != nullptr) {
              tt->AddAttachment();
              vessel->Trigger = tt;
            }
          }

          if (vessel->Unlimbo(coord, dir)) {
            vessel->Strength = static_cast<int16_t>(vessel->Class->MaxStrength *
                                                    Fixed(strength, 256));
            if (vessel->Strength > vessel->Class->MaxStrength - 3) {
              vessel->Strength = vessel->Class->MaxStrength;
            }
            //						vessel->Strength =
            // Fixed_To_Cardinal(vessel->Class->MaxStrength, strength);
            if (TheSession().Type == GAME_NORMAL || vessel->House->IsHuman) {
              vessel->Assign_Mission(mission);
              vessel->Commence();
            } else {
              vessel->Enter_Idle_Mode();
            }

          } else {
            /*
            **	If the vessel could not be unlimboed, then this is a
            *catastrophic error *	condition. Delete the vessel.
            */
            base::DeletePooled(vessel);
          }
        }
      }
    }
  }
}

/***********************************************************************************************
 * VesselClass::Write_INI -- Write all vessel scenario data to the INI database.
 **
 *                                                                                             *
 *    This routine is used to add the vessel data (needed for scenario start) to
 *the INI       * database specified. If there was any preexisting vessel data
 *in the database, it will    * be cleared *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the ini database to store the vessel data
 *into.              *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Write_INI(engine::file::IniFile& ini) {
  /*
  **	First, clear out all existing vessel data from the ini file.
  */
  ini.Clear(INI_Name());

  /*
  **	Write the vessel data out.
  */
  for (int index = 0; index < TheObjectHeaps().vessel().Count(); index++) {
    const VesselClass* vessel = TheObjectHeaps().vessel().ActiveAt(index);
    if (vessel != nullptr && !vessel->IsInLimbo && vessel->IsActive) {
      char uname[10];
      char buf[128];

      absl::SNPrintF(uname, sizeof(uname), "%d", index);
      absl::SNPrintF(
          buf, sizeof(buf), "%s,%s,%d,%u,%d,%s,%s",
          vessel->House->Class->IniName, vessel->Class->IniName,
          vessel->Health_Ratio() * 256, Cell::Containing(vessel->Coord).index(),
          vessel->PrimaryFacing.current().value(),
          MissionClass::Mission_Name(vessel->mission_state().current()),
          vessel->Trigger != nullptr ? vessel->Trigger->type()->IniName
                                     : "None");
      ini.PutString(INI_Name(), uname, buf);
    }
  }
}

/***********************************************************************************************
 * VesselClass::Start_Driver -- Starts the vessel by reserving the location it
 *is moving to.   *
 *                                                                                             *
 *    This routine is called when the vessel starts moving. It will reserve the
 *destination    * cell so that it won't be occupied by another vessel as this
 *one is travelling.           *
 *                                                                                             *
 * INPUT:   headto   -- The coordinate that will be headed to. *
 *                                                                                             *
 * OUTPUT:  bool; Was the destination location successfully marked? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/09/1996 JLB : Created. *
 *=============================================================================================*/
bool VesselClass::Start_Driver(Coordinate& headto) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (DriveClass::Start_Driver(headto) &&
      IsActive) {  // BG IsActive can be cleared by Start_Driver
    Mark_Track(headto, MARK_DOWN);
    return true;
  }
  return false;
}

/***********************************************************************************************
 * VesselClass::What_Action -- Determines action to perform on specified cell. *
 *                                                                                             *
 *    This routine will determine what action to perform if the mouse were
 *clicked over the    * cell specified.
 **
 *                                                                                             *
 * INPUT:   cell  -- The cell that the mouse might be clicked on. *
 *                                                                                             *
 * OUTPUT:  Returns with the action type that this unit will perform if the
 *mouse were         * clicked of the cell specified. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/11/1996 BWG : Created. *
 *=============================================================================================*/
ActionType VesselClass::What_Action(Cell cell) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  const ActionType action = DriveClass::What_Action(cell);
  if (action == ACTION_NOMOVE && TheMap().at(cell).Land_Type() == LAND_BEACH) {
    return ACTION_MOVE;
  }

  if (action == ACTION_NOMOVE && Class->PrimaryWeapon != nullptr &&
      Class->PrimaryWeapon->Bullet->IsSubSurface &&
      TheMap().at(cell).Is_Bridge_Here()) {
    return ACTION_ATTACK;
  }
  return action;
}

/***********************************************************************************************
 * VesselClass::Rotation_AI -- Handles turret and body rotation for this vessel.
 **
 *                                                                                             *
 *    Any turret or body rotation for this vessel will be handled by this
 *routine.             *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per vessel per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Rotation_AI() {
  if (TarCom && !IsRotating) {
    const game::Direction dir = DirectionTo(TarCom);

    if (Class->IsTurretEquipped) {
      SecondaryFacing.set_desired(dir);
    }
  }

  IsRotating = false;
  if (Class->IsTurretEquipped && SecondaryFacing.IsRotating()) {
    Mark(MARK_CHANGE_REDRAW);
    if (SecondaryFacing.Turn(Class->ROT * House->GroundspeedBias + 1)) {
      Mark(MARK_CHANGE_REDRAW);
    }

    /*
    **	If no further rotation is necessary, flag that the rotation
    **	has stopped.
    */
    IsRotating = SecondaryFacing.IsRotating();
  }
}

/***********************************************************************************************
 * VesselClass::Combat_AI -- Handles firing and target selection for the vessel.
 **
 *                                                                                             *
 *    This routine will process firing logic for the vessel. It includes
 *searching for targets * and performing any adjustments necessary to bring the
 *target to bear.                    *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per vessel per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void VesselClass::Combat_AI() {
  if (TarCom && Is_Weapon_Equipped()) {
    /*
    **	Determine which weapon can fire. First check for the primary weapon. If
    *that weapon *	cannot fire, then check any secondary weapon. If neither
    *weapon can fire, then the *	failure code returned is that from the
    *primary weapon.
    */
    const int primary = What_Weapon_Should_I_Use(TarCom);
    const game::FireErrorType ok = Can_Fire(TarCom, primary);

    switch (ok) {
      case game::FIRE_OK:
        Fire_At(TarCom, primary);
        break;

      case game::FIRE_FACING:
        if (Class->IsTurretEquipped) {
          SecondaryFacing.set_desired(DirectionTo(TarCom));
        } else {
          if (!PrimaryFacing.IsRotating()) {
            PrimaryFacing.set_desired(DirectionTo(TarCom));
          }
        }
        break;

      case game::FIRE_CLOAKED:
        Mark(MARK_OVERLAP_UP);
        IsFiring = false;
        Mark(MARK_OVERLAP_DOWN);
        Do_Uncloak();
        break;
      case game::FireErrorType::FIRE_AMMO:
      case game::FireErrorType::FIRE_REARM:
      case game::FireErrorType::FIRE_ROTATING:
      case game::FireErrorType::FIRE_ILLEGAL:
      case game::FireErrorType::FIRE_CANT:
      case game::FireErrorType::FIRE_MOVING:
      case game::FireErrorType::FIRE_RANGE:
      case game::FireErrorType::FIRE_BUSY:
      default:
        break;
    }
  }
}

/***********************************************************************************************
 * VesselClass::Edge_Of_World_AI -- Determine if vessel is off the edge of the
 *world.          *
 *                                                                                             *
 *    In addition to detecting the edge of world case, this routine will delete
 *the vessel     * if it occurs. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the vessel deleted by this routine? *
 *                                                                                             *
 * WARNINGS:   Be sure to examine the return value and if true, abort any
 *further processing   * for this vessel since it has been deleted. This routine
 *should be called once   * per vessel per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool VesselClass::Edge_Of_World_AI() {
  if (!IsDriving && !TheMap().In_Radar(Cell::Containing(Coord)) && IsLocked) {
    if (Team != nullptr) {
      Team->NoteMemberLeftMap();
    }
    Stun();
    delete this;
    return true;
  }
  return false;
}

/***********************************************************************************************
 * VesselClass::Repair_AI -- Process any self-repair required of this vessel. *
 *                                                                                             *
 *    When a vessel repairs, it does so 'by itself' and not under direct control
 *of another    * object. This self repair logic is processed here. Upon repair
 *completion of money        * exhuastion, the repair process will terminate. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Call this routine only once per vessel per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 BWG : Created. *
 *=============================================================================================*/
void VesselClass::Repair_AI() {
  if (IsSelfRepairing &&
      (game::CurrentFrame() % (kTicksPerMinute * TheRules().RepairRate) == 0)) {
    Mark(MARK_CHANGE);
    const int cost = Class->Repair_Cost();
    const int step = Class->Repair_Step();

    if (House->Available_Money() >= cost) {
      House->Spend_Money(cost);
      Strength = static_cast<int16_t>(Strength + step);
      if (std::cmp_greater_equal(Strength, Class->MaxStrength)) {
        Strength = Class->MaxStrength;
        IsSelfRepairing = IsToSelfRepair = false;
        if (IsOwnedByPlayer) {
          Speak(VOX_UNIT_REPAIRED);
        }
      }
    }
  }
}

/***********************************************************************************************
 * VesselClass::Fire_At -- Try to fire upon the target specified. *
 *                                                                                             *
 *    This routine is the auto-fire logic for the ship. It will check * to see
 *if we're an aircraft carrier, and if so, launch one of our * aircraft.  If
 *we're not an aircraft carrier, it lets the higher-level                    *
 *    Fire_At logic take over. *
 *                                                                                             *
 * INPUT:   target   -- The target to fire upon. *
 *                                                                                             *
 *          which    -- Which weapon to use when firing. 0=primary, 1=secondary.
 **
 *                                                                                             *
 * OUTPUT:  bool; Did firing occur? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 04/26/1994 JLB : Created. *
 *=============================================================================================*/
BulletClass* VesselClass::Fire_At(Target target, int which) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().vessel(), this);
  DCHECK(IsActive);

  if (*this == VESSEL_CARRIER) {
    Arm.Set(TheRules().CarrierLaunchDelay);
    FootClass* passenger = cargo().Detach_Object();
    if (passenger != nullptr) {
      TheWorld().scenario_init()++;
      passenger->Unlimbo(Center_Coord());
      TheWorld().scenario_init()--;
      passenger->Assign_Mission(MISSION_ATTACK);
      passenger->Assign_Target(TarCom);
      passenger->Commence();
      // If we've launched our last aircraft, discontinue attacking.
      if (!cargo().How_Many()) {
        Assign_Target(Target{});
      }
    }
  } else {
    return DriveClass::Fire_At(target, which);
  }
  return nullptr;
}

}  // namespace ra
