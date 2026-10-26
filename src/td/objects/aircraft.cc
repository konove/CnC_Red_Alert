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

/* $Header:   F:\projects\c&c\vcs\code\aircraft.cpv   2.12   19 Jun 1995
 * 09:27:22   JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : AIRCRAFT.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : July 22, 1994 *
 *                                                                                             *
 *                  Last Update : August 13, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * AircraftClass::AI -- Processes the normal non-graphic AI for the
 *aircraft.                * AircraftClass::Active_Click_With -- Handles
 *clicking over specified cell.                 *
 *   AircraftClass::Active_Click_With -- Handles clicking over specified object.
 ** AircraftClass::AircraftClass -- The constructor for aircraft objects. *
 *   AircraftClass::As_Target -- Returns aircraft as a target number. *
 *   AircraftClass::Can_Enter_Cell -- Determines if the aircraft can land at
 *this location.    * AircraftClass::Cell_Seems_Ok -- Checks to see if a cell is
 *good to enter.                 * AircraftClass::Desired_Load_Dir -- Determines
 *where passengers should line up.            * AircraftClass::Draw_It --
 *Renders an aircraft object at the location specified.           *
 *   AircraftClass::Enter_Idle_Mode -- Gives the aircraft an appropriate
 *mission.              * AircraftClass::Exit_Object -- Unloads passenger from
 *aircraft.                            * AircraftClass::Fire_At -- Handles
 *firing a projectile from an aircraft.                   *
 *   AircraftClass::Fire_Coord -- Calculates the point of origin for a bullet. *
 *   AircraftClass::Fire_Direction -- Determines the direction of fire. *
 *   AircraftClass::Good_Fire_Location -- Searches for and finds a good spot to
 *fire from.     * AircraftClass::Good_LZ -- Locates a good spot ot land. *
 *   AircraftClass::In_Which_Layer -- Determine which render layer the aircraft
 *lies.          * AircraftClass::Init -- Initialize the aircraft system to an
 *empty state.                  * AircraftClass::Is_LZ_Clear -- Determines if
 *landing zone is free for landing.             * AircraftClass::Mark -- Flags
 *cells under the aircraft so that they will be redrawn.       *
 *   AircraftClass::Mission_Attack -- Handles the attack mission for aircraft. *
 *   AircraftClass::Mission_Enter -- Control aircraft to fly to the helipad or
 *repair center.  * AircraftClass::Mission_Guard -- Handles aircraft in guard
 *mode.                           * AircraftClass::Mission_Guard_Area -- Handles
 *the aircraft guard area logic.               * AircraftClass::Mission_Hunt --
 *Maintains hunt AI for the aircraft.                        *
 *   AircraftClass::Mission_Move -- Handles movement mission. *
 *   AircraftClass::Mission_Retreat -- Handles the aircraft logic for leaving
 *the battlefield. * AircraftClass::Mission_Unload -- Handles unloading cargo. *
 *   AircraftClass::New_LZ -- Find a good landing zone. *
 *   AircraftClass::Overlap_List -- Returns with list of cells the aircraft
 *overlaps.          * AircraftClass::Pip_Count -- Returns the number of
 *"objects" in aircraft.                  * AircraftClass::Player_Assign_Mission
 *-- Handles player input to assign a mission.         * AircraftClass::Pose_Dir
 *-- Fetches the natural landing facing.                            *
 *   AircraftClass::Process_Fly_To -- Handles state machine for flying to
 *destination.         * AircraftClass::Process_Landing -- Landing process state
 *machine handler.                  * AircraftClass::Process_Take_Off -- State
 *machine support for taking off.                  * AircraftClass::Read_INI --
 *Reads aircraft object data from an INI file.                   *
 *   AircraftClass::Rearm_Delay -- Returns the delay between shots for this
 *aircraft.          * AircraftClass::Receive_Message -- Handles receipt of
 *radio messages.                      * AircraftClass::Response_Attack -- Gives
 *audio response to attack order.                   *
 *   AircraftClass::Response_Move -- Gives audio response to move request. *
 *   AircraftClass::Response_Select -- Gives audio response when selected. *
 *   AircraftClass::Scatter -- Causes the aircraft to move away a bit. *
 *   AircraftClass::Set_Speed -- Sets the speed for the aircraft. *
 *   AircraftClass::Sort_Y -- Figures the sorting coordinate. *
 *   AircraftClass::Take_Damage -- Applies damage to the aircraft. *
 *   AircraftClass::Threat_Range -- Returns with a range to scan for targets. *
 *   AircraftClass::Unlimbo -- Removes an aircraft from the limbo state. *
 *   AircraftClass::What_Action -- Determines what action to perform. *
 *   AircraftClass::What_Action -- Determines what action to perform. *
 *   AircraftClass::Write_INI -- Writes the current aircraft objects to an INI
 *file.           * AircraftClass::operator delete -- Deletes the aircraft
 *object.                            * AircraftClass::operator new -- Allocates
 *a new aircraft object from the pool              *
 *   AircraftClass::~AircraftClass -- Destructor for aircraft object. *
 *   AircraftClass::Validate -- validates aircraft pointer
 **
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/objects/aircraft.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/cardinal.h"
#include "base/enum_array.h"
#include "base/pooled.h"
#include "base/strings/number_parse.h"
#include "base/strings/tokenizer.h"
#include "base/trig.h"
#include "engine/file/ini_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/platform/timer.h"
#include "game/core/cell_size.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/heading.h"
#include "game/sim/mph.h"
#include "magic_enum/magic_enum.hpp"
#include "td/ai/team.h"
#include "td/assets/audio.h"
#include "td/core/config.h"
#include "td/core/const.h"
#include "td/core/coord.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/core/object_heaps.h"
#include "td/core/rand.h"
#include "td/editor/mapedit.h"
#include "td/map/mouse.h"
#include "td/map/world.h"
#include "td/net/queue.h"
#include "td/net/session.h"
#include "td/objects/anim.h"
#include "td/objects/building.h"
#include "td/objects/bullet.h"
#include "td/objects/cell.h"
#include "td/objects/fly.h"
#include "td/objects/foot.h"
#include "td/objects/house.h"
#include "td/objects/infantry.h"
#include "td/objects/mission.h"
#include "td/objects/object.h"
#include "td/objects/radio.h"
#include "td/objects/techno.h"
#include "td/objects/type.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"

namespace td {

namespace {

// A transport's door opens and closes over three frames, a stage every five
// game frames.
constexpr int kDoorFrames = 3;
constexpr int kDoorRate = 5;

}  // namespace

using engine::gfx::ShapeFlags;

/*
** This contains the value of the Virtual Function Table Pointer
*/

/***********************************************************************************************
 * AircraftClass::Validate -- validates aircraft pointer
 **
 *                                                                                             *
 * INPUT: * none.
 **
 *                                                                                             *
 * OUTPUT: * 1 = ok, 0 = error
 **
 *                                                                                             *
 * WARNINGS: * none.
 **
 *                                                                                             *
 * HISTORY: * 08/09/1995 BRR : Created. *
 *=============================================================================================*/
int AircraftClass::Validate() const {
  if constexpr (config::kCheatKeysEnabled) {
    const int num = TheObjectHeaps().aircraft().SlotIndexOf(this);
    if (num < 0 || num >= kAircraftMax) {
      Validate_Error("AIRCRAFT");
    }
    return 1;
  } else {
    return 1;
  }
}

/***********************************************************************************************
 * AircraftClass::As_Target -- Returns aircraft as a target number. *
 *                                                                                             *
 *    This routine will convert the aircraft into a target number. This target
 *number can      * then be assigned to a targeting or navigation computer. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the aircraft as a target number. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/24/1994 JLB : Created. *
 *=============================================================================================*/
Target AircraftClass::As_Target() const {
  Validate();
  return Target::Make(KIND_AIRCRAFT,
                      TheObjectHeaps().aircraft().SlotIndexOf(this));
}

/***********************************************************************************************
 * AircraftClass::operator new -- Allocates a new aircraft object from the pool
 **
 *                                                                                             *
 *    This routine will allocate an aircraft object from the free aircraft
 *object pool. If     * there are no free object available, then this routine
 *will fail (return NULL).           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the allocate aircraft object or NULL if
 *none were        * available. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void* AircraftClass::operator new(std::size_t /*unused*/) noexcept {
  void* ptr = TheObjectHeaps().aircraft().Allocate();
  if (ptr) {
    static_cast<AircraftClass*>(ptr)->IsActive = true;
  }
  return ptr;
}

/***********************************************************************************************
 * AircraftClass::operator delete -- Deletes the aircraft object. *
 *                                                                                             *
 *    This routine will return the aircraft object back to the free aircraft
 *object pool.      *
 *                                                                                             *
 * INPUT:   ptr   -- Pointer to the aircraft object to delete. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::operator delete(void* ptr) {
  if (ptr) {
    static_cast<AircraftClass*>(ptr)->IsActive = false;
  }
  TheObjectHeaps().aircraft().Free(static_cast<AircraftClass*>(ptr));
}

AircraftClass::AircraftClass() {
  IsActive = true;
  door() = game::Door(kDoorFrames);
}

/***********************************************************************************************
 * AircraftClass::AircraftClass -- The constructor for aircraft objects. *
 *                                                                                             *
 *    This routine is the constructor for aircraft objects. An aircraft object
 *can be          * created and possibly placed into the game system by this
 *routine.                        *
 *                                                                                             *
 * INPUT:   classid  -- The type of aircraft to create. *
 *                                                                                             *
 *          house    -- The owner of this aircraft. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
AircraftClass::AircraftClass(AircraftType classid, HousesType house)
    : FootClass(house),
      Class(&AircraftTypeClass::As_Reference(classid)),
      SecondaryFacing(PrimaryFacing) {
  door() = game::Door(kDoorFrames);
  /*
  **	For two shooters, clear out the second shot flag -- it will be set the
  *first time *	the object fires. For non two shooters, set the flag since it
  *will never be cleared *	and the second shot flag tells the system that
  *normal rearm times apply -- this is *	what is desired for non two
  *shooters.
  */
  IsSecondShot = Class->IsTwoShooter == 0;
  Ammo = Class->MaxAmmo;

  Strength = Class->MaxStrength;
  NavCom = Target{};

  /*
  ** Keep count of the number of units created. Dont track cargo planes as they
  *are created
  ** automatically, not bought.
  */
  if (classid != AIRCRAFT_CARGO && TheSession().type() == GAME_INTERNET) {
    ++House->AircraftTotals.at(classid);
  }
}

/***********************************************************************************************
 * AircraftClass::Unlimbo -- Removes an aircraft from the limbo state. *
 *                                                                                             *
 *    This routine is used to transition the aircraft from the limbo to the non
 *limbo state.   * It occurs when the aircraft is placed on the map for whatever
 *reason. When it is         * unlimboed, only then will normal game processing
 *recognize it.                           *
 *                                                                                             *
 * INPUT:   coord -- The coordinate that the aircraft should appear at. *
 *                                                                                             *
 *          dir   -- The direction it should start facing. *
 *                                                                                             *
 *				strength (optional) -- sets initial strength
 **
 *                                                                                             *
 *				mission (optional) -- sets initial mission
 **
 *                                                                                             *
 * OUTPUT:  bool; Was the aircraft unlimboed successfully? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Unlimbo(Coordinate coord, game::Direction dir) {
  Validate();
  if (FootClass::Unlimbo(coord, dir)) {
    /*
    **	Ensure that the owning house knows about the
    **	new object.
    */
    House->AScan |= ScanBit(static_cast<int>(Class->Type));
    House->ActiveAScan |= ScanBit(static_cast<int>(Class->Type));

    /*
    **	Forces the body of the helicopter to face the correct direction.
    */
    SecondaryFacing.SnapTo(dir);

    /*
    **	Start rotor animation.
    */
    animation().SetFramesPerStage(1);
    animation().set_stage(0);

    /*
    **	Presume it starts in flight?
    */
    if (Altitude == kFlightLevel) {
      Set_Speed(0xFF);
    } else {
      Set_Speed(0);
    }
    return true;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Draw_It -- Renders an aircraft object at the location
 *specified.             *
 *                                                                                             *
 *    This routine is used to display the aircraft object at the coordinates
 *specified.        * The tactical map display uses this routine for all
 *aircraft rendering.                   *
 *                                                                                             *
 * INPUT:   x,y      -- The coordinates to render the aircraft at. *
 *                                                                                             *
 *          window   -- The window that the coordinates are based upon. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Draw_It(PixelView& view, int x, int y,
                            WindowNumberType window) {
  Validate();
  int shapenum = 0;
  const int facing = game::BodyFrame32(SecondaryFacing.current());

  /*
  **	Verify the legality of the unit class.
  */
  const auto shapefile =
      Class->Get_Image_Data();  // Working shape file pointer.
  if (shapefile.empty()) {
    return;
  }
  shapenum = base::At(BodyShape, facing);

  /*
  **	The orca attack helicopter uses a special shape set when it is
  *travelling *	forward above a certain speed.
  */
  if (*this == AIRCRAFT_ORCA && flight_.Get_Speed() >= game::kMphMediumFast) {
    shapenum += 32;
  }

  /*
  **	If there is a door on this aircraft (Chinook), then adjust the
  **	shape number to match the door open state.
  */
  if (!door().IsClosed()) {
    shapenum = 32 + door().Frame();
  }

  /*
  **	Helicopters that are flying have a "bobbing" effect.
  */
  int jitter = 0;
  if (Altitude == kFlightLevel && !Class->IsFixedWing) {
    static const int _jitter[] = {0, 0, 0, 0, 1,  1,  1,  0,
                                  0, 0, 0, 0, -1, -1, -1, 0};
    jitter = base::At(_jitter, Jitter % 16);
  }

  /*
  **	Special manual shadow draw code.
  */
  if (Visual_Character() <= game::VISUAL_DARKEN) {
    CC_Draw_Shape(view, shapefile, shapenum, x + 1, y + 2, window,
                  ShapeFlags::kShadow | ShapeFlags::kCentered);
  }

  /*
  **	Actually draw the root body of the unit.
  */
  Techno_Draw_Object(view, shapefile, shapenum, x, y - Altitude + jitter,
                     window);
  // CC_Draw_Shape(shapefile, shapenum, x, (y-Altitude)+jitter, window,
  // ShapeFlags::kFading|ShapeFlags::kCentered|ShapeFlags::kGhost,
  // House->Remap_Table(IsBlushing, true), Map.UnitShadow);

  /*
  **	Draw rotor effects. The rotor art can be either generic or custom.
  *Custom rotor *	art has a different rotor set for each facing. Rotor
  *shapes occur after the first *	32 shapes of the helicopter body.
  */
  if (Class->IsRotorEquipped) {
    ShapeFlags flags = ShapeFlags::kCentered;

    /*
    **	The rotor shape number depends on whether the helicopter is idling
    **	or not. A landed helicopter uses slow moving "idling" blades.
    */
    if (Altitude == 0) {
      shapenum = (animation().stage() % 8) + 4;
      flags = flags | ShapeFlags::kGhost;
    } else {
      shapenum = animation().stage() % 4;
      flags = flags | ShapeFlags::kShadow;
    }

    if (*this == AIRCRAFT_TRANSPORT) {
      const base::EnumArray<game::Facing, int> _stretch = {8, 9, 10, 9,
                                                           8, 9, 10, 9};

      /*
      **	Dual rotors offset along flight axis.
      */
      auto xx = static_cast<int16_t>(x);
      auto yy = static_cast<int16_t>(y - Altitude);
      const game::Facing face = game::NearestFacing(SecondaryFacing.current());
      base::MovePoint(xx, yy,
                      static_cast<uint8_t>(SecondaryFacing.current().value()),
                      static_cast<int16_t>(_stretch.at(face)));
      CC_Draw_Shape(view, AircraftTypeClass::RRotorData, shapenum, xx, yy - 2,
                    window, flags, {}, MouseClass::UnitShadow);

      base::MovePoint(
          xx, yy,
          static_cast<uint8_t>(
              (SecondaryFacing.current() + game::Direction::kSouth).value()),
          static_cast<int16_t>(_stretch.at(face) * 2));
      CC_Draw_Shape(view, AircraftTypeClass::LRotorData, shapenum, xx, yy - 2,
                    window, flags, {}, MouseClass::UnitShadow);

    } else {
      /*
      **	Single rotor centered about shape.
      */
      CC_Draw_Shape(view, AircraftTypeClass::RRotorData, shapenum, x,
                    y - Altitude - 2, window, flags, {},
                    MouseClass::UnitShadow);
    }
  }

  FootClass::Draw_It(view, x, y - Altitude, window);
}

/***********************************************************************************************
 * AircraftClass::Read_INI -- Reads aircraft object data from an INI file. *
 *                                                                                             *
 *    This routine is used to read the aircraft object data from the INI file
 *buffer           * specified. This is used by the scenario loader code to
 *interpret the INI file and        * create the specified objects therein. *
 *                                                                                             *
 * INPUT:   ini      -- The parsed scenario INI file. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Read_INI(const engine::file::IniFile& ini) {
  for (const auto& [key, value] : ini.Entries(INI_Name())) {
    base::Tokenizer tokens(value);
    const HousesType inhouse =
        HouseTypeClass::From_Name(tokens.Next());  // Unit house.
    if (inhouse != HOUSE_NONE) {
      const AircraftType classid =
          AircraftTypeClass::From_Name(tokens.Next());  // Unit class.

      if (classid != AIRCRAFT_NONE) {
        auto* air = base::NewPooled<AircraftClass>(
            classid, inhouse);  // Working unit pointer.
        if (air) {

          /*
          **	Read the raw data.
          */
          const int strength = base::ParseIntegerOr<int>(tokens.Next(), 0);
          const Coordinate coord =
              Cell::FromIndex(base::ParseIntegerOr<int16_t>(tokens.Next(), 0))
                  .Center();
          const auto dir =
              game::Direction(base::ParseIntegerOr<int>(tokens.Next(), 0));

          if (!TheMap().In_Radar(Cell::Containing(coord))) {
            base::DeletePooled(air);
          } else {
            air->Strength = static_cast<int16_t>(
                base::FixedToCardinal(air->Class->MaxStrength, strength));
            if (air->Unlimbo(coord, dir)) {
              air->Assign_Mission(
                  MissionClass::Mission_From_Name(tokens.Next()));
            } else {
              base::DeletePooled(air);
            }
          }
        }
      }
    }
  }
}

/***********************************************************************************************
 * AircraftClass::Write_INI -- Writes the current aircraft objects to an INI
 *file.             *
 *                                                                                             *
 *    This routine is used to output the current list of aircraft objects to the
 *INI file      * buffer specified. It is typically used by the scenario editor.
 **
 *                                                                                             *
 * INPUT:   ini   -- The INI database to write into.                        *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Write_INI(engine::file::IniFile& ini) {
  char uname[10];
  char buf[128];

  /*
  **	First, clear out all existing unit data from the ini file.
  */
  ini.Clear(INI_Name());

  /*
  **	Write the unit data out.
  */
  for (int index = 0; index < TheObjectHeaps().aircraft().Count(); index++) {
    AircraftClass* unit = TheObjectHeaps().aircraft().ActiveAt(index);
    if (!unit->IsInLimbo) {
      absl::SNPrintF(uname, 10, "%03d", index);
      absl::SNPrintF(buf, 128, "%s,%s,%d,%u,%d,%s", unit->House->Class->IniName,
                     unit->Class->IniName, unit->Health_Ratio(),
                     Cell::Containing(unit->Coord).index(),
                     unit->PrimaryFacing.current().value(),
                     // Read_INI() queues the scenario's mission behind the
                     // move an aircraft enters the map with, so the queue is
                     // where an aircraft just read keeps it.
                     MissionClass::Mission_Name(
                         unit->mission_state().queued() != MISSION_NONE
                             ? unit->mission_state().queued()
                             : unit->mission_state().current()));
      ini.PutString(INI_Name(), uname, buf);
    }
  }
}

/***********************************************************************************************
 * AircraftClass::Mission_Hunt -- Maintains hunt AI for the aircraft. *
 *                                                                                             *
 *    Hunt AI consists of finding a target and attacking it. If there is no
 *target assigned    * and this unit doesn't automatically hunt for more
 *targets, then it will change           * mission to a more passive (land and
 *await further orders) type.                          *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of ticks before calling this routine again.
 **
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Hunt() {
  Validate();
  if (Class->IsFixedWing) {
    constexpr int kLookForTarget = 0;
    constexpr int kFlyToTarget = 1;
    constexpr int kDropBombs = 2;
    switch (mission_state().step()) {
      /*
      **	Acquiring target stage.
      */
      case kLookForTarget:
        if (TarCom) {
          mission_state().set_step(kFlyToTarget);
          return 1;
        }
        Assign_Target(Greatest_Threat(THREAT_NORMAL));

        /*
        **	If there is no target, then this aircraft should just do its
        *normal thing.
        */
        if (!TarCom) {
          Enter_Idle_Mode();
        }
        break;

      /*
      **	Homing in on target stage.
      */
      case kFlyToTarget:
        if (TarCom) {
          IsHoming = true;
          if (!PrimaryFacing.IsRotating()) {
            PrimaryFacing.set_desired(DirectionTo(TarCom));
          }
          if (Distance(TarCom) < 0x0380) {
            IsHoming = false;
            mission_state().set_step(kDropBombs);
            return 1;
          }
        } else {
          mission_state().set_step(kLookForTarget);
        }
        break;

      /*
      **	Dropping a stream of bombs phase.
      */
      case kDropBombs:
        if (!Ammo) {
          AttacksRemaining--;
          if (!AttacksRemaining) {
            Assign_Mission(MISSION_RETREAT);
            Commence();
          } else {
            Ammo = Class->MaxAmmo;
            mission_state().set_step(kLookForTarget);
          }
        }
        if (!TarCom) {
          mission_state().set_step(kLookForTarget);
        } else {
          Fire_At(TarCom, 0);
          TheMap().at(TarCom.AsCell()).Incoming(Coord, true);
          return 5;
        }
        break;
      default:
        break;
    }
  } else {
    if (!Ammo) {
      Enter_Idle_Mode();
    } else {
      Assign_Mission(MISSION_ATTACK);
      return 1;
    }
  }
  return kTicksPerSecond;
}

/***********************************************************************************************
 * AircraftClass::AI -- Processes the normal non-graphic AI for the aircraft. *
 *                                                                                             *
 *    This handles the non-graphic AI processing for the aircraft. This usually
 *entails        * maintenance and other AI functions. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::AI() {
  Validate();
  /*
  **	A Mission change can always occur if the aircraft is landed or flying.
  */
  if (!IsLanding && !IsTakingOff) {
    Commence();
  }

  FootClass::AI();

  /*
  **	A Mission change can always occur if the aircraft is landed or flying.
  */
  if (!IsLanding && !IsTakingOff) {
    Commence();
  }

  /*
  **	Handle any body rotation at this time. Body rotation can occur even if
  *the *	flying object is not actually moving.
  */
  if (PrimaryFacing.IsRotating() && PrimaryFacing.Turn(Class->ROT)) {
    Mark();
  }

  if (Class->IsFixedWing) {
    SecondaryFacing = PrimaryFacing;
  }
  if (SecondaryFacing.IsRotating() && SecondaryFacing.Turn(Class->ROT)) {
    Mark();
  }

  if (flight_.Physics(Coord, PrimaryFacing.current()) != IMPACT_NONE) {
    Mark();
  }

  // A flying helicopter bobs one step per game frame. The step is saved, so it
  // advances here rather than in Draw_It(), where it would count repaints.
  if (Altitude == kFlightLevel && !Class->IsFixedWing) {
    Jitter++;
    Mark();
  }

  /*
  **	Perform sighting every so often as controlled by the sight timer.
  */
  if (IsOwnedByPlayer && Class->SightRange && SightTimer.IsFinished()) {
    TheMap().Sight_From(Cell::Containing(Coord), Class->SightRange, false);
    SightTimer.Set(kTicksPerSecond);
  }

  /*
  **	Handle landing and taking off logic. Helicopters are prime users of this
  *technique. The *	aircraft will either gain or lose altitude as
  *appropriate. As the aircraft transitions *	between flying level and ground
  *level, it will be moved into the appropriate render *	layer.
  */
  if (door().IsClosed() && (IsLanding || IsTakingOff)) {
    Mark();
    const LayerType layer = In_Which_Layer();

    if (IsLanding) {
      if (Altitude) {
        Altitude--;
      }
      if (!Altitude) {
        IsLanding = false;
        Set_Speed(0);
        if ((NavCom && NavCom.AsTechno() == Contact_With_Whom()) &&
            (radio().InContact() &&
             Transmit_Message(RADIO_IM_IN) != RADIO_ROGER)) {
          Scatter(Coordinate{}, true);
        }
      }
    }
    if (IsTakingOff) {
      Altitude++;
      if (Altitude >= kFlightLevel) {
        Altitude = kFlightLevel;
        IsTakingOff = false;
      }
    }

    /*
    **	Make adjustments for altitude by moving from one layer to another as
    **	necessary.
    */
    if (layer != In_Which_Layer()) {
      /*
      **	When the aircraft is about to enter the ground layer, perform on
      *last *	check to see if it is legal to enter that location. If not, then
      **	start the take off process. Let the normal logic handle this
      **	change of plans.
      */
      bool ok = true;
      if ((In_Which_Layer() == LAYER_GROUND) &&
          (!Is_LZ_Clear(Target::FromCellIndex(Cell::Containing(Coord))))) {
        IsTakingOff = true;
        Altitude++;
        ok = false;
      }

      if (ok) {
        /*
        **	If landing in a cell that already contains an object, then
        **	the landing attempt must be aborted.
        */
        MapEditClass::Remove(this, layer);
        MapEditClass::Submit(this, In_Which_Layer());

        /*
        **	When the aircraft is close to the ground, it should exist as a
        *ground object. *	This aspect is controlled by the Place_Down and
        *Pick_Up functions.
        */
        if (In_Which_Layer() == LAYER_GROUND) {
          Assign_Destination(Target{});  // Clear the navcom.
          Transmit_Message(RADIO_TETHER);
          TheMap().Place_Down(Cell::Containing(Coord), this);
          if (IsOwnedByPlayer) {
            TheMap().Sight_From(Cell::Containing(Coord), 1, false);
          }
        } else {
          Transmit_Message(RADIO_UNTETHER);
          TheMap().Pick_Up(Cell::Containing(Coord), this);

          /*
          **	If the navigation computer is not attached to the object this
          **	aircraft is in radio contact with, then assume that radio
          **	contact is now superfluous. Break radio contact.
          */
          if (radio().InContact() && NavCom &&
              NavCom != Contact_With_Whom()->As_Target()) {
            Transmit_Message(RADIO_OVER_OUT);
          }
        }
      }
    }
  }

  /*
  **	Always flag the map draw process to occur if there is an aircraft in the
  *view. *	This ensures that it will be rendered even if there is nothing
  *else that flagged *	the map to be redrawn.
  */
  if (TheMap().In_View(Cell::Containing(Coord))) {
    TheMap().Flag_To_Redraw(false);
    TheMap().IsDisplayToRedraw = true;
  }

  /*
  **	When aircraft leave the edge of the map, they might get destroyed. This
  *occurs if the *	aircraft is a non-player produced unit and it has
  *completed its mission. A transport *	helicopter that has already delivered
  *reinforcements is a good example of this.
  */
  if (!TheMap().In_Radar(Cell::Containing(Coord))) {
    if (mission_state().current() == MISSION_RETREAT) {
      // Check to see if there are any civilians aboard. If so, then flag the
      // house that the civilian evacuation trigger event has been fulfilled.
      while (cargo().Is_Something_Attached()) {
        FootClass* obj = cargo().Detach_Object();
        if (obj->What_Am_I() == RTTI_INFANTRY &&
            dynamic_cast<InfantryClass*>(obj)->Class->IsCivilian &&
            !dynamic_cast<InfantryClass*>(obj)->IsTechnician) {
          House->IsCivEvacuated = true;
        }

        /*
        **	Transport planes that leave can only be because they carry
        *purchased *	equipment and must be have their cost refunded.
        */
        if (*this == AIRCRAFT_CARGO) {
          House->Refund_Money(obj->Class_Of().Cost_Of());
        }
        base::DeletePooled(obj);
      }
      Stun();
      delete this;
      return;
    }
  } else {
    IsLocked = true;
    //		House->NewAScan |= (1L << Class->Type);

#ifdef NEVER
    /*
    **	Transport helicopters must ensure that their passengers are properly
    **	considered "alive" by setting the appropriate scan bits.
    */
    const FootClass* foot = cargo().Attached_Object();
    while (foot) {
      switch (foot->What_Am_I()) {
        case RTTI_UNIT:
          House->NewUScan |= (1L << ((const UnitTypeClass&)Class_Of()).Type);
          break;

        case RTTI_INFANTRY:
          House->NewIScan |=
              (1L << ((const InfantryTypeClass&)Class_Of()).Type);
          break;
      }

      foot = (const FootClass*)foot->Next;
    }
#endif
  }
}

/***********************************************************************************************
 * AircraftClass::Mark -- Flags cells under the aircraft so that they will be
 *redrawn.         *
 *                                                                                             *
 *    This routine is used to flag the cells under the aircraft so that those
 *cells will       * be redrawn during the next map drawing process. This is a
 *necessary step whenever the    * aircraft moves or changes shape. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Mark(MarkType mark) {
  Validate();
  if (FootClass::Mark(mark)) {
    TheMap().Refresh_Cells(Cell::Containing(Coord), Occupy_List());
    TheMap().Refresh_Cells(Cell::Containing(Coord), Overlap_List());
    return true;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Overlap_List -- Returns with list of cells the aircraft
 *overlaps.            *
 *                                                                                             *
 *    When aircraft are flying, they can overlap quite a number of cells. These
 *cells can      * be determined from the coordinate where the aircraft is
 *centered and the size of the     * aircraft's shape. Landed aircraft are a
 *special case and are usually much smaller        * than when flying. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to a cell offset list that specifies all
 *cells that         * the aircraft overlaps given the aircraft's current state.
 **
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
std::span<const int16_t> AircraftClass::Overlap_List() const {
  Validate();
  static const int16_t _list[] = {-(MAP_CELL_W - 1),
                                  -MAP_CELL_W,
                                  -(MAP_CELL_W + 1),
                                  -1,
                                  0,
                                  1,
                                  (MAP_CELL_W - 1),
                                  MAP_CELL_W,
                                  (MAP_CELL_W + 1),
                                  -((MAP_CELL_W * 2) - 1),
                                  -(MAP_CELL_W * 2),
                                  -((MAP_CELL_W * 2) + 1),
                                  -((MAP_CELL_W * 3) - 1),
                                  -(MAP_CELL_W * 3),
                                  -((MAP_CELL_W * 3) + 1),
                                  REFRESH_EOL};

  if (Altitude) {
    return _list;
    // return Coord_Spillage_List(Coord, 25);
  }
  return Class->Overlap_List();
}

/***********************************************************************************************
 * AircraftClass::Init -- Initialize the aircraft system to an empty state. *
 *                                                                                             *
 *    This routine is used to clear out the aircraft allocation system. It is
 *called in        * preparation for a scenario load or save game load. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/24/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Init() { TheObjectHeaps().aircraft().FreeAll(); }

/***********************************************************************************************
 * AircraftClass::Mission_Unload -- Handles unloading cargo. *
 *                                                                                             *
 *    This function is used to handle finding, heading toward, landing, and
 *unloading the      * cargo from the aircraft. Once unloading of cargo has
 *occurred, then the aircraft follows * a different mission. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the number of game ticks to delay before calling this
 *function again.      *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/31/94   JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Unload() {
  Validate();
  if (Class->IsFixedWing) {
    constexpr int kPickAirstrip = 0;
    constexpr int kFlyToAirstrip = 1;
    constexpr int kBugOut = 2;

    switch (mission_state().step()) {
      /*
      **	Find a suitable airfield to land at.
      */
      case kPickAirstrip:
        if (!NavCom || !radio().InContact()) {
          BuildingClass* building = Find_Docking_Bay(STRUCT_AIRSTRIP, false);
          if (building &&
              (Transmit_Message(RADIO_HELLO, building) == RADIO_ROGER)) {
            Set_Speed(0xFF);
            Assign_Destination(building->As_Target());
            if (Team) {
              Team->Target = NavCom;
            }
            mission_state().set_step(kFlyToAirstrip);
          }

          /*
          **	If a suitable airfield could not be found, then just randomly
          *change *	direction and then try again later.
          */
          if (mission_state().step() == kPickAirstrip) {
            /*
            **	If there are no more airstrips, regardless of busy state, then
            **	abort this transport plane completely.
            */
            if (!(House->ActiveBScan & kStructFlagAirstrip)) {
              Assign_Mission(MISSION_RETREAT);
            }

            /*
            **	Pick a new direction and fly off.
            */
            PrimaryFacing.set_desired(
                Random_Pick(game::Direction::kNorth, kMaxRandomDirection));
            SecondaryFacing.set_desired(PrimaryFacing.desired());
            return kTicksPerSecond * 3;
          }
        } else {
          mission_state().set_step(kFlyToAirstrip);
        }
        break;

      /*
      **	Home in on target. When close enough, drop the cargo.
      */
      case kFlyToAirstrip:
        if (!NavCom || !radio().InContact()) {
          mission_state().set_step(kPickAirstrip);
        } else {
          /*
          **	If, for some reason, there is no cargo, then don't stick around.
          */
          if (!cargo().Is_Something_Attached()) {
            mission_state().set_step(kBugOut);
            return 1;
          }

          if (!PrimaryFacing.IsRotating()) {
            PrimaryFacing.set_desired(
                DirectionTo(NavCom.AsMovementCoordinate()));
          }
          SecondaryFacing.set_desired(PrimaryFacing.desired());

          const int navdist = Distance(NavCom.AsMovementCoordinate());
          Altitude = kFlightLevel;
          if (navdist < 0x0600) {
            Altitude = base::FixedToCardinal(
                kFlightLevel, base::CardinalToFixed(0x0600, navdist));
          }

          if (navdist < 0x0080) {
            FootClass* unit = cargo().Detach_Object();

            if (unit) {
              const Cell cell = Contact_With_Whom()->Find_Exit_Cell(unit);
              if (cell.index() != 0) {
                TheWorld().scenario_init()++;
                if (!unit->Unlimbo(cell.Center())) {
                  cargo().Attach(unit);
                } else {
                  /*
                  **	Cargo planes announce reinforcements when they unload
                  **	their cargo.
                  */
                  if (*this == AIRCRAFT_CARGO && House == ThePlayer()) {
                    Speak(VOX_REINFORCEMENTS);
                  }
                  unit->IsALoaner = false;
                  unit->IsLocked = true;
                  unit->Scatter(Coordinate{}, true);
                }
                TheWorld().scenario_init()--;

                Transmit_Message(RADIO_OVER_OUT);
                Assign_Target(Target{});
              } else {
                cargo().Attach(unit);
              }
              mission_state().set_step(kBugOut);
            } else {
              mission_state().set_step(kBugOut);
            }
          }
          return 1;
        }
        break;

      /*
      **	All cargo unloaded, head off the map.
      */
      case kBugOut:
        Assign_Mission(MISSION_RETREAT);
        return 1;
      default:
        break;
    }

  } else {
    constexpr int kSearchForLz = 0;
    constexpr int kFlyToLz = 1;
    constexpr int kLandOnLz = 2;
    constexpr int kUnloadPassengers = 3;
    constexpr int kTakeOff = 4;

    switch (mission_state().step()) {
      // Search for an appropriate destination spot if one isn't already
      // assigned.
      case kSearchForLz:
        if (Altitude == 0 && (NavCom || Coord == NavCom.AsCoordinate())) {
          mission_state().set_step(kUnloadPassengers);
        } else {
          if (!Is_LZ_Clear(NavCom)) {
            Assign_Destination(New_LZ(Target::FromCellIndex(
                base::At(TheWorld().waypoint(), kWayptReinf))));
          } else {
            if (Altitude == kFlightLevel) {
              mission_state().set_step(kFlyToLz);
            } else {
              mission_state().set_step(kTakeOff);
            }
          }
        }
        break;

      /*
      **	Fly to destination.
      */
      case kFlyToLz: {
        if (Is_LZ_Clear(NavCom)) {
          const int distance = Process_Fly_To(true);

          if (distance < 0x0100) {
            SecondaryFacing.set_desired(Pose_Dir());

            if (distance < 0x0010) {
              mission_state().set_step(kLandOnLz);
            }
            return 1;
          }
          SecondaryFacing.set_desired(PrimaryFacing.desired());
          return 5;
        }
        mission_state().set_step(kSearchForLz);
        break;
      }
      /*
      **	Landing phase. Just delay until landing is complete. At that
      *time, *	transition to the unloading phase.
      */
      case kLandOnLz:
        if (IsTakingOff) {
          mission_state().set_step(kTakeOff);
        } else {
          if (Process_Landing()) {
            mission_state().set_step(kUnloadPassengers);
          }
        }
        return 1;

      /*
      **	Hold while unloading passengers. When passengers are unloaded
      *the order for this *	transport gets changed to MISSION_RETREAT.
      */
      case kUnloadPassengers:
        if (!IsTethered) {
          if (cargo().Is_Something_Attached()) {
            FootClass* unit = cargo().Detach_Object();

            /*
            **	First thing is to lift the transport off of the map so that the
            *unlimbo *	process for the passengers is more likely to succeed.
            */
            TheMap().Pick_Up(Cell::Containing(Coord), this);

            if (!Exit_Object(unit)) {
              base::DeletePooled(unit);
            }

            /*
            **	Restore the transport back down on the map.
            */
            TheMap().Place_Down(Cell::Containing(Coord), this);

            if (!cargo().Is_Something_Attached()) {
              Enter_Idle_Mode();
            }

          } else {
            Enter_Idle_Mode();
          }
        }
        break;

      /*
      **	Aircraft is now taking off. Once the aircraft reaches flying
      *altitude then it *	will either take off or look for another landing
      *spot to try again.
      */
      case kTakeOff: {
        if (Process_Take_Off()) {
          if (cargo().Is_Something_Attached()) {
            mission_state().set_step(kSearchForLz);

            /*
            **	Break off radio contact with the helipad it is taking off from.
            */
            if (radio().InContact() &&
                TheMap().at(Cell::Containing(Coord)).Cell_Building() ==
                    Contact_With_Whom()) {
              Transmit_Message(RADIO_OVER_OUT);
            }
          } else {
            Enter_Idle_Mode();
          }
        }
        return 1;
      }
      default:
        break;
    }
  }
  return 10;
}

/***********************************************************************************************
 * AircraftClass::Is_LZ_Clear -- Determines if landing zone is free for landing.
 **
 *                                                                                             *
 *    This routine examines the landing zone (as specified by the target
 *parameter) in order   * to determine if it is free to be landed upon. Call
 *this routine when it is necessary     * to double check this. Typically this
 *occurs right before a helicopter lands and also     * when determining the
 *landing zone in the first place.                                    *
 *                                                                                             *
 * INPUT:   target   -- The target that is the "landing zone". *
 *                                                                                             *
 * OUTPUT:  bool; Is the landing zone clear for landing? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/31/94   JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Is_LZ_Clear(Target target) const {
  Validate();
  if (!target) {
    return false;
  }
  const Cell cell = target.AsCell();
  if (!TheMap().In_Radar(cell)) {
    return false;
  }

  const ObjectClass* object = TheMap().at(cell).Cell_Object();
  if (object) {
    if (object == this) {
      return true;
    }

    if (radio().InContact() && Contact_With_Whom() == object) {
      return true;
    }
    return false;
  }

  if (!TheMap().at(cell).Is_Generally_Clear()) {
    return false;
  }

  return true;
}

/***********************************************************************************************
 * AircraftClass::In_Which_Layer -- Determine which render layer the aircraft
 *lies.            *
 *                                                                                             *
 *    This routine is used to figure out which rendering layer the aircraft is
 *located in.     * It can be determined from the aircraft's height. The layer
 *value is used to handle the   * display sequence. Objects in lower layers
 *appear beneath objects in higher layers.       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns the layer that the aircraft is currently located in. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/01/1994 JLB : Created. *
 *=============================================================================================*/
LayerType AircraftClass::In_Which_Layer() const {
  Validate();
  if (Class->IsFixedWing) {
    return LAYER_TOP;
  }

  if (Altitude < kFlightLevel - (kFlightLevel / 3)) {
    return LAYER_GROUND;
  }
  return LAYER_TOP;
}

/***********************************************************************************************
 * AircraftClass::Sort_Y -- Figures the sorting coordinate. *
 *                                                                                             *
 *    This routine is used to determine the coordinate to use for sorting the
 *aircraft. This   * sorting value is used when the aircraft is on the ground.
 *At that time the aircraft      * must be rendered in proper relationship to
 *the other ground objects.                     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate to use when sorting the aircraft with
 *other ground     * objects. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/02/1994 JLB : Created. *
 *=============================================================================================*/
Coordinate AircraftClass::Sort_Y() const {
  Validate();
  return Coord + Coordinate::FromLeptons(0, 0x80);
}

/***********************************************************************************************
 * AircraftClass::Mission_Retreat -- Handles the aircraft logic for leaving the
 *battlefield.   *
 *                                                                                             *
 *    This mission will be followed when the aircraft decides that it is time to
 *leave the     * battle. Typically, this occurs when a loaner transport has
 *dropped off its load or when  * an attack air vehicle has expended its
 *ordinance.                                        *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game ticks to delay before calling this
 *routine again.  *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/19/1995 JLB : Created. * 08/13/1995 JLB : Handles aircraft
 *altitude gain after takeoff logic.                      *
 *=============================================================================================*/
int AircraftClass::Mission_Retreat() {
  Validate();
  if (Class->IsFixedWing) {
    if (Class->IsFixedWing && Altitude < kFlightLevel) {
      Altitude++;
      return 3;
    }
    return kTicksPerSecond * 10;
  }

  constexpr int kTakeOff = 0;
  constexpr int kFaceMapEdge = 1;
  constexpr int kKeepFlying = 2;
  switch (mission_state().step()) {
    /*
    **	Take off if landed.
    */
    case kTakeOff:
      if (Process_Take_Off()) {
        mission_state().set_step(kFaceMapEdge);
      }
      return 1;

    /*
    **	Set facing and speed toward the friendly map edge.
    */
    case kFaceMapEdge:
      Set_Speed(0xFF);

      /*
      **	Take advantage of the fact that the source map edge enumerations
      *happen to *	occur in a clockwise order and are the first four
      *enumerations of the map *	edge default for the house. If this
      *value is masked and then shifted, a *	normalized direction value
      *results. Use this value to head the aircraft *	toward the "friendly"
      *map edge.
      */
      PrimaryFacing.set_desired(
          game::DirectionOf(game::AsFacing(static_cast<int>(House->Edge) * 2)));
      SecondaryFacing.set_desired(PrimaryFacing.desired());
      mission_state().set_step(kKeepFlying);
      break;

    /*
    **	Just do nothing since we are headed toward the map edge. When the
    **	edge is reached, the aircraft should be automatically eliminated.
    */
    case kKeepFlying:
    default:
      break;
  }
  return kTicksPerSecond;
}

/***********************************************************************************************
 * AircraftClass::Exit_Object -- Unloads passenger from aircraft. *
 *                                                                                             *
 *    This routine is called when the aircraft is to unload a passenger. The
 *passenger must    * be able to move under its own power. Typical situation is
 *when a transport helicopter    * is to unload an infantry unit. *
 *                                                                                             *
 * INPUT:   unit  -- Pointer to the unit that is to be unloaded from this
 *aircraft.            *
 *                                                                                             *
 * OUTPUT:  bool; Was the unit unloaded successfully? *
 *                                                                                             *
 * WARNINGS:   The unload process is merely started by this routine. Radio
 *contact is          * established with the unloading unit and when the unit is
 *clear of the aircraft  * the radio contact will be broken and then the
 *aircraft is free to pursue        * other. *
 *                                                                                             *
 * HISTORY: * 01/10/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Exit_Object(TechnoClass* unit) {
  Validate();
  static const base::EnumArray<game::Facing, game::Facing> _toface = {
      game::Facing::kSouth,     game::Facing::kSouthWest,
      game::Facing::kSouthEast, game::Facing::kNorthWest,
      game::Facing::kNorthEast, game::Facing::kNorth,
      game::Facing::kWest,      game::Facing::kEast};
  Cell cell{};

  /*
  **	Find a free cell to drop the unit off at.
  */
  game::Facing face = game::Facing::kNorth;
  for (const game::Facing candidate : magic_enum::enum_values<game::Facing>()) {
    face = candidate;
    cell = Adjacent_Cell(Cell::Containing(Coord), _toface.at(face));
    if (unit->Can_Enter_Cell(cell) == game::MOVE_OK) {
      break;
    }
  }

  // Should perform a check here to see if no cell could be found.

  /*
  **	If the passenger can be placed on the map, then start it moving toward
  *the *	destination cell and establish radio contact with the transport.
  *This is used *	to make sure that the transport waits until the
  *passenger is clear before *	unloading the next passenger or taking off.
  */
  if (unit->Unlimbo(Coord, game::DirectionOf(_toface.at(face)))) {
    unit->Assign_Mission(MISSION_MOVE);
    unit->Assign_Destination(Target::FromCellIndex(cell));
    if (Transmit_Message(RADIO_HELLO, unit) == RADIO_ROGER) {
      Transmit_Message(RADIO_UNLOAD);
    }
    return 1;
  }
  return 0;
}

/***********************************************************************************************
 * AircraftClass::Fire_At -- Handles firing a projectile from an aircraft. *
 *                                                                                             *
 *    Sometimes, aircraft firing needs special handling. Example: for napalm
 *bombs, the        * bomb travels forward at nearly the speed of the delivery
 *aircraft, not necessarily the   * default speed defined in the BulletTypeClass
 *structure.                                  *
 *                                                                                             *
 * INPUT:   target   -- The target that the projectile is heading for. *
 *                                                                                             *
 *          which    -- Which weapon to use in the attack. 0=primary,
 *1=secondary.             *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the bullet that was created as a result of
 *this attack.  *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/19/1995 JLB : Created. *
 *=============================================================================================*/
BulletClass* AircraftClass::Fire_At(Target target, int which) {
  Validate();
  BulletClass* bullet = FootClass::Fire_At(target, which);

  if (bullet) {
    /*
    **	Play the sound effect associated with this weapon.
    */
    const WeaponTypeClass* weapon = which == 0 ? &Weapons.at(Class->Primary)
                                               : &Weapons.at(Class->Secondary);
    Sound_Effect(weapon->Sound, Coord);

    /*
    **	Falling bullets move at a speed proportionate to the delivery craft.
    */
    if (bullet->Class->IsDropping) {
      bullet->flight().Set_Speed(40, bullet->Class->MaxSpeed);
    }
  }
  return bullet;
}

/***********************************************************************************************
 * AircraftClass::Take_Damage -- Applies damage to the aircraft. *
 *                                                                                             *
 *    This routine is used to apply damage to the specified aircraft. This is
 *where any        * special crash animation will be initiated. *
 *                                                                                             *
 * INPUT:   damage   -- Reference to the damage that will be applied to the
 *aircraft.          * This value will be filled in with the actual damage that
 *was           * applied. *
 *                                                                                             *
 *          distance -- Distance from the source of the explosion to this
 *aircraft.            *
 *                                                                                             *
 *          warhead  -- The warhead type that the damage occurs from. *
 *                                                                                             *
 *          source   -- Pointer to the originator of the damage. This can be
 *used so that      * proper "thank you" can be delivered. *
 *                                                                                             *
 * OUTPUT:  Returns with the result of the damage as it affects this aircraft. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/26/1995 JLB : Created. *
 *=============================================================================================*/
game::ResultType AircraftClass::Take_Damage(int& damage, int distance,
                                            WarheadType warhead,
                                            TechnoClass* source) {
  Validate();
  game::ResultType res = game::RESULT_NONE;

  /*
  **	Flying aircraft take half damage.
  */
  if (Altitude) {
    damage /= 2;
  }

  /*
  **	In order for a this to be damaged, it must either be a unit
  **	with a crew or a sandworm.
  */
  res = FootClass::Take_Damage(damage, distance, warhead, source);

  switch (res) {
    case game::RESULT_DESTROYED:
      Kill_Cargo(source);
      Death_Announcement();
      base::NewPooled<AnimClass>(ANIM_FBALL1, Target_Coord());
      delete this;
      break;

    case game::ResultType::RESULT_NONE:
    case game::ResultType::RESULT_LIGHT:
    case game::ResultType::RESULT_MAJOR:
    default:
    case game::RESULT_HALF:
      break;
  }

  return res;
}

/***********************************************************************************************
 * AircraftClass::Mission_Move -- Handles movement mission. *
 *                                                                                             *
 *    This state machine routine is used when an aircraft (usually helicopter)
 *is to move      * from one location to another. It will handle any necessary
 *take off and landing this     * may require. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames that should elapse before
 *this routine      * is called again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Move() {
  Validate();
  if (Class->IsFixedWing) {
    /*
    **	Force aircraft in movement mission into a retreat
    **	mission so that it leaves the map.
    */
    if (*this == AIRCRAFT_A10) {
      Assign_Mission(MISSION_RETREAT);
      Commence();
      return 1;
    }

    constexpr int kFlyToAirstrip = 0;
    constexpr int kBugOut = 1;
    switch (mission_state().step()) {
      /*
      **	Home in on target. When close enough, drop the cargo.
      */
      case kFlyToAirstrip:
        if (!NavCom || !radio().InContact()) {
          return kTicksPerSecond;
        }
        /*
        **	If, for some reason, there is no cargo, then don't stick around.
        */
        if (!cargo().Is_Something_Attached()) {
          mission_state().set_step(kBugOut);
          return 1;
        }

        if (!PrimaryFacing.IsRotating()) {
          PrimaryFacing.set_desired(DirectionTo(NavCom));
        }
        SecondaryFacing.set_desired(PrimaryFacing.desired());
        if (Distance(NavCom) < 0x0080) {
          FootClass* unit = cargo().Detach_Object();

          if (unit) {
            TheWorld().scenario_init()++;
            if (!unit->Unlimbo(Contact_With_Whom()->Coord.Snapped())) {
              cargo().Attach(unit);
            }
            TheWorld().scenario_init()--;

            Transmit_Message(RADIO_OVER_OUT);
            Assign_Target(Target{});
          }
          mission_state().set_step(kBugOut);
        }
        return 1;

      case kBugOut:
        return kTicksPerSecond;
      default:
        break;
    }
    return 5;
  }

  constexpr int kValidateLz = 0;
  constexpr int kTakeOff = 1;
  constexpr int kFlyToLz = 2;
  constexpr int kLand = 3;
  switch (mission_state().step()) {
    /*
    **	Double check and change LZ if necessary.
    */
    case kValidateLz:
      if (!NavCom) {
        Enter_Idle_Mode();
      } else {
        if (!Is_LZ_Clear(NavCom) || !Cell_Seems_Ok(NavCom.AsCell())) {
          Assign_Destination(New_LZ(NavCom));
        } else {
          mission_state().set_step(kTakeOff);
        }
      }
      break;

    /*
    **	Take off if necessary.
    */
    case kTakeOff:
      if (!NavCom) {
        mission_state().set_step(kValidateLz);
      } else {
        if (Process_Take_Off()) {
          /*
          **	After takeoff is complete, break radio contact with any helipad
          *that this *	helicopter is taking off from.
          */
          if (radio().InContact() &&
              TheMap().at(Cell::Containing(Coord)).Cell_Building() ==
                  Contact_With_Whom()) {
            Transmit_Message(RADIO_OVER_OUT);
          }

          mission_state().set_step(kFlyToLz);
        }
        return 1;
      }
      break;

    /*
    **	Fly toward target.
    */
    case kFlyToLz:
      if (Is_LZ_Clear(NavCom)) {
        const int distance = Process_Fly_To(true);

        if (distance < 0x0080) {
          if (TarCom) {
            SecondaryFacing.set_desired(DirectionTo(TarCom));
          } else {
            SecondaryFacing.set_desired(Pose_Dir());
          }

          if (distance < 0x0010) {
            mission_state().set_step(kLand);
          }
          return 1;
        }

        SecondaryFacing.set_desired(
            td::DirectionBetween(Fire_Coord(0), NavCom.AsCoordinate()));
      } else {
        Assign_Destination(New_LZ(NavCom));
        if (!NavCom) {
          mission_state().set_step(kLand);
        }
      }
      return 1;

    /*
    **	Land on target.
    */
    case kLand:
      if (IsTakingOff) {
        Assign_Destination(New_LZ(NavCom));
        mission_state().set_step(kTakeOff);
      }
      if (Process_Landing() && (mission_state().queued() == MISSION_NONE)) {
        Enter_Idle_Mode();
      }

      return 1;
    default:
      break;
  }

  return kTicksPerSecond;
}

/***********************************************************************************************
 * AircraftClass::Enter_Idle_Mode -- Gives the aircraft an appropriate mission.
 **
 *                                                                                             *
 *    Use this routine when the mission for the aircraft is in doubt. This
 *routine will find   * an appropriate mission for the aircraft and dispatch it.
 **
 *                                                                                             *
 * INPUT:   initial  -- Is this called when the unit just leaves a factory or is
 *initially     * or is initially placed on the map? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/05/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Enter_Idle_Mode(bool /*initial*/) {
  Validate();
  MissionType mission = MISSION_GUARD;
  if (In_Which_Layer() == LAYER_GROUND) {
    if (IsALoaner) {
      if (cargo().Is_Something_Attached()) {
        mission = MISSION_UNLOAD;
      } else {
        if (Team) {
          Team->Remove(this);
        }
        mission = MISSION_RETREAT;
      }
    } else {
#ifdef NEVER
      if (radio().InContact() &&
          Contact_With_Whom() ==
              TheMap()[Cell::Containing(Coord)].Cell_Techno()) {
        Transmit_Message(RADIO_IM_IN);
      }
#endif
      Assign_Destination(Target{});
      Assign_Target(Target{});
      mission = MISSION_GUARD;
    }
  } else {
    if (cargo().Is_Something_Attached()) {
      if (IsALoaner) {
        if (Team) {
          mission = MISSION_GUARD;
        } else {
          mission = MISSION_UNLOAD;
          Assign_Destination(Good_LZ());
        }
      } else {
        Assign_Destination(Good_LZ());
        mission = MISSION_MOVE;
      }
    } else {
      /*
      **	If this transport is a loaner and part of a team, then remove it
      *from *	the team it is attached to.
      */
      if (IsALoaner && Team) {
        Team->Remove(this);
      }

      if (Class->Primary != WEAPON_NONE) {
        /*
        **	Weapon equipped helicopters that run out of ammo and were
        **	brought in as reinforcements will leave the map.
        */
        if (Ammo == 0 && !House->IsHuman && IsALoaner) {
          mission = MISSION_RETREAT;
        } else {
          /*
          **	Normal aircraft try to find a good landing spot to rest.
          */
          BuildingClass* building = Find_Docking_Bay(STRUCT_HELIPAD, false);
          Assign_Destination(Target{});
          if (building &&
              Transmit_Message(RADIO_HELLO, building) == RADIO_ROGER) {
            mission = MISSION_ENTER;
          } else {
            Assign_Destination(Good_LZ());
            mission = MISSION_MOVE;
          }
        }
      } else {
        if (Team) {
          return;
        }

        Assign_Destination(Good_LZ());
        mission = MISSION_MOVE;
      }
    }
  }
  Assign_Mission(mission);
  Commence();
}

/***********************************************************************************************
 * AircraftClass::Process_Fly_To -- Handles state machine for flying to
 *destination.           *
 *                                                                                             *
 *    This support routine is used when the helicopter is to fly to the
 *destination. It can    * optionally slow the helicopter down as it approaches
 *the destination.                    *
 *                                                                                             *
 * INPUT:   slowdown -- Should the aircraft be slowed down when it approaches
 *the dest?        *
 *                                                                                             *
 * OUTPUT:  Returns with the distance remaining between the aircraft and the
 *destination.      *
 *                                                                                             *
 * WARNINGS:   Because the aircraft can be move at a fast speed, the distance to
 *target value  * will probably never be zero. The likely case will be that the
 *aircraft          * overshoots the target. *
 *                                                                                             *
 * HISTORY: * 06/14/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Process_Fly_To(bool slowdown) {
  Validate();
  Coordinate coord{};
  if (NavCom.kind() == KIND_BUILDING) {
    coord = NavCom.AsBuilding()->Docking_Coord();
  } else {
    coord = NavCom.AsCoordinate();
  }
  int distance = Distance(coord);

  PrimaryFacing.set_desired(DirectionTo(coord));

  if (slowdown) {
    int speed = std::min(distance, 0x0300);
    speed = std::clamp(speed / 3, 0x0020, 0x00FF);
    if (std::cmp_not_equal(Speed, speed)) {
      Set_Speed(speed);
    }
  }

  if (distance < 0x0010) {
    if (slowdown) {
      Set_Speed(0);
    }
    distance = 0;
  }
  return distance;
}

/***********************************************************************************************
 * AircraftClass::Active_Click_With -- Handles clicking over specified object. *
 *                                                                                             *
 *    This routine is used when the player clicks over the speicifed object. It
 *will assign    * the appropriate mission to the aircraft. *
 *                                                                                             *
 * INPUT:   action   -- The action that was nominally determined by the
 *What_Action function.  *
 *                                                                                             *
 *          object   -- The object over which the mouse was clicked. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This routine will alter the game sequence and causes an event
 *packet to be      * propogated to all connected machines. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Active_Click_With(ActionType action, ObjectClass* object) {
  Validate();
  switch (action) {
    case ACTION_ENTER:
      Player_Assign_Mission(MISSION_ENTER, Target{}, object->As_Target());
      break;

    case ACTION_SELF:
      Player_Assign_Mission(MISSION_UNLOAD, Target{}, Target{});
      break;

    case ActionType::ACTION_NONE:
    case ActionType::ACTION_MOVE:
    case ActionType::ACTION_NOMOVE:
    case ActionType::ACTION_ATTACK:
    case ActionType::ACTION_HARVEST:
    case ActionType::ACTION_SELECT:
    case ActionType::ACTION_TOGGLE_SELECT:
    case ActionType::ACTION_CAPTURE:
    case ActionType::ACTION_REPAIR:
    case ActionType::ACTION_SELL:
    case ActionType::ACTION_SELL_UNIT:
    case ActionType::ACTION_NO_SELL:
    case ActionType::ACTION_NO_REPAIR:
    case ActionType::ACTION_SABOTAGE:
    case ActionType::ACTION_ION:
    case ActionType::ACTION_NUKE_BOMB:
    case ActionType::ACTION_AIR_STRIKE:
    case ActionType::ACTION_GUARD_AREA:
    case ActionType::ACTION_COUNT:
    default:
      break;
  }
  FootClass::Active_Click_With(action, object);
}

/***********************************************************************************************
 * AircraftClass::Active_Click_With -- Handles clicking over specified cell. *
 *                                                                                             *
 *    This routine is used when the player clicks the mouse of the specified
 *cell. It will     * assign the appropriate mission to the aircraft. *
 *                                                                                             *
 * INPUT:   action   -- The action nominally determined by What_Action(). *
 *                                                                                             *
 *          cell     -- The cell over which the mouse was clicked. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This routine will affect the game sequence and causes an event
 *object to be     * propogated to all connected machines. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Active_Click_With(ActionType action, Cell cell) {
  Validate();
#ifdef NEVER
  switch (action) {
    case ACTION_MOVE:
      if (TheMap()[cell].IsVisible) {
        Player_Assign_Mission(MISSION_MOVE, Target{},
                              Target::FromCellIndex(cell));
      }
      break;

    case ACTION_NOMOVE:
      break;

    case ACTION_ATTACK:
      Player_Assign_Mission(MISSION_ATTACK, Target::FromCellIndex(cell));
      break;
  }
#endif
  FootClass::Active_Click_With(action, cell);
}

/***********************************************************************************************
 * AircraftClass::Player_Assign_Mission -- Handles player input to assign a
 *mission.           *
 *                                                                                             *
 *    This routine is called as a result of player input with the intent to
 *change the         * mission of the aircraft. *
 *                                                                                             *
 * INPUT:   mission  -- The mission requested of the aircraft. *
 *                                                                                             *
 *          target   -- The value to assign to the aircraft's targeting
 *computer.              *
 *                                                                                             *
 *          dest.    -- The value to assign to the aircraft's navigation
 *computer.             *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   The mission specified will be executed at an indeterminate future
 *game frame.   * This is controlled by net/modem propogation delay. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Player_Assign_Mission(MissionType mission, Target target,
                                          Target destination) {
  Validate();
  if (TheGameState().allow_voice()) {
    if (mission == MISSION_ATTACK) {
      Response_Attack();
    } else {
      Response_Move();
    }
  }
  Queue_Mission(As_Target(), mission, target, destination);
}

// AircraftClass::What_Action -- Determines what action to perform.
//
// This routine is used to determine what action will likely be performed if the
// mouse were clicked over the object specified. The display system calls this
// routine to control the mouse shape.
//
// INPUT:   target   -- Pointer to the object that the mouse is currently over.
//
// OUTPUT:  Returns with the action that will occur if the mouse were clicked
// over the object specified.
ActionType AircraftClass::What_Action(ObjectClass* target) {
  Validate();
  ActionType action = FootClass::What_Action(target);

  if (action == ACTION_SELF && !cargo().How_Many()) {
    action = ACTION_NONE;
  }

  if (action == ACTION_ATTACK && Class->Primary == WEAPON_NONE) {
    action = ACTION_NONE;
  }

  if (IsOwnedByPlayer && House->Is_Ally(target) &&
      target->What_Am_I() == RTTI_BUILDING &&
      this->Transmit_Message(
          RADIO_CAN_LOAD, dynamic_cast<TechnoClass*>(target)) == RADIO_ROGER) {
    action = ACTION_ENTER;
  }

  return action;
}

/***********************************************************************************************
 * AircraftClass::What_Action -- Determines what action to perform. *
 *                                                                                             *
 *    This routine will determine what action would occur if the mouse were
 *clicked over the   * cell specified. The display system calls this routine to
 *determine what mouse shape      * to use. *
 *                                                                                             *
 * INPUT:   cell  -- The cell over which the mouse is currently positioned. *
 *                                                                                             *
 * OUTPUT:  Returns with the action that will be performed if the mouse were
 *clicked at the    * specified cell location. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
ActionType AircraftClass::What_Action(Cell cell) const {
  Validate();
  ActionType action = FootClass::What_Action(cell);

  if (action == ACTION_MOVE && TheSession().type() == GAME_NORMAL &&
      !TheMap().at(cell).IsVisible) {
    action = ACTION_NOMOVE;
  }

  if (action == ACTION_ATTACK && Class->Primary == WEAPON_NONE) {
    action = ACTION_NONE;
  }
  return action;
}

/***********************************************************************************************
 * AircraftClass::Pose_Dir -- Fetches the natural landing facing. *
 *                                                                                             *
 *    Use this routine to get the desired facing the aircraft should assume when
 *landing.      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the normal default facing the aircraft should have when
 *landed.       *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
game::Direction AircraftClass::Pose_Dir() const {
  Validate();
  if (*this == AIRCRAFT_TRANSPORT) {
    return game::Direction::kNorth;
  }
  return game::Direction::kNorthEast;
}

/***********************************************************************************************
 * AircraftClass::Mission_Attack -- Handles the attack mission for aircraft. *
 *                                                                                             *
 *    This routine is the state machine that handles the attack mission for
 *aircraft. It will  * handling homing in on and firing on the target in the
 *aircraft's targeting computer.     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game ticks to pass before this routine
 *must be called   * again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Attack() {
  Validate();
  if (Class->IsFixedWing) {
    Assign_Mission(MISSION_HUNT);
    return 1;
  }

  constexpr int kValidateAz = 0;
  constexpr int kPickAttackLocation = 1;
  constexpr int kTakeOff = 2;
  constexpr int kFlyToPosition = 3;
  constexpr int kFireAtTarget = 4;
  constexpr int kFireAtTarget2 = 5;
  constexpr int kReturnToBase = 6;
  switch (mission_state().step()) {
    /*
    **	Double check target and validate the attack zone.
    */
    case kValidateAz:
      if (!TarCom) {
        mission_state().set_step(kReturnToBase);
      } else {
        mission_state().set_step(kPickAttackLocation);
      }
      break;

    /*
    **	Pick a good location to attack from.
    */
    case kPickAttackLocation:
      if (!TarCom) {
        mission_state().set_step(kReturnToBase);
      } else {
        Assign_Destination(Good_Fire_Location(TarCom));
        if (NavCom) {
          mission_state().set_step(kTakeOff);
        } else {
          mission_state().set_step(kReturnToBase);
        }
      }
      break;

    /*
    **	Take off (if necessary).
    */
    case kTakeOff:
      if (!TarCom) {
        mission_state().set_step(kReturnToBase);
      } else {
        if (Process_Take_Off()) {
          mission_state().set_step(kFlyToPosition);

          /*
          **	Break off radio contact with the helipad it is taking off from.
          */
          if (radio().InContact() &&
              TheMap().at(Cell::Containing(Coord)).Cell_Building() ==
                  Contact_With_Whom()) {
            Transmit_Message(RADIO_OVER_OUT);
          }

          /*
          **	Start flying toward the destination by skewing at first.
          **	As the flight progresses, the body will rotate to face
          **	the direction of travel.
          */
          PrimaryFacing.SnapTo(DirectionTo(NavCom));
        }
        return 1;
      }
      break;

    /*
    **	Fly to attack location.
    */
    case kFlyToPosition:
      if (TarCom) {
        /*
        **	If the navcom was cleared mysteriously, then try to pick
        **	a new attack location. This is a likely event if the player
        **	clicks on a new target while in flight to an existing target.
        */
        if (!NavCom) {
          mission_state().set_step(kPickAttackLocation);
          return 1;
        }

        const int distance = Process_Fly_To(true);

        if (distance < 0x0200) {
          SecondaryFacing.set_desired(DirectionTo(TarCom));

          if (distance < 0x0010) {
            mission_state().set_step(kFireAtTarget);
            Assign_Destination(Target{});
          }
        } else {
          SecondaryFacing.set_desired(
              td::DirectionBetween(Fire_Coord(0), NavCom.AsCoordinate()));
          return 1;
        }
      } else {
        mission_state().set_step(kReturnToBase);
      }
      return 1;

    /*
    **	Fire at the target.
    */
    case kFireAtTarget:
      if (!TarCom) {
        mission_state().set_step(kReturnToBase);
        return 1;
      }

      PrimaryFacing.set_desired(DirectionTo(TarCom));
      SecondaryFacing.set_desired(DirectionTo(TarCom));
      switch (Can_Fire(TarCom, 0)) {
        case game::FIRE_CLOAKED:
          Do_Uncloak();
          break;

        case game::FIRE_OK:
          Fire_At(TarCom, 0);
          TheMap().at(TarCom.AsCell()).Incoming(Coord, true);
          mission_state().set_step(kFireAtTarget2);
          break;

        case game::FireErrorType::FIRE_AMMO:
        case game::FireErrorType::FIRE_FACING:
        case game::FireErrorType::FIRE_REARM:
        case game::FireErrorType::FIRE_ROTATING:
        case game::FireErrorType::FIRE_ILLEGAL:
        case game::FireErrorType::FIRE_CANT:
        case game::FireErrorType::FIRE_MOVING:
        case game::FireErrorType::FIRE_RANGE:
        case game::FireErrorType::FIRE_BUSY:
        default:
          if (!Ammo) {
            mission_state().set_step(kReturnToBase);
          } else {
            mission_state().set_step(kFireAtTarget2);
          }
          break;
      }
      return 1;

    /*
    **	Fire at the target.
    */
    case kFireAtTarget2:
      if (!TarCom) {
        mission_state().set_step(kReturnToBase);
        return 1;
      }

      PrimaryFacing.set_desired(DirectionTo(TarCom));
      SecondaryFacing.set_desired(DirectionTo(TarCom));
      switch (Can_Fire(TarCom, 0)) {
        case game::FIRE_CLOAKED:
          Do_Uncloak();
          break;

        case game::FIRE_REARM:
          break;

        case game::FIRE_OK:
          Fire_At(TarCom, 0);
          TheMap().at(TarCom.AsCell()).Incoming(Coord, true);

          if (Ammo) {
            mission_state().set_step(kPickAttackLocation);
          } else {
            mission_state().set_step(kReturnToBase);
          }
          break;

        case game::FireErrorType::FIRE_AMMO:
        case game::FireErrorType::FIRE_FACING:
        case game::FireErrorType::FIRE_ROTATING:
        case game::FireErrorType::FIRE_ILLEGAL:
        case game::FireErrorType::FIRE_CANT:
        case game::FireErrorType::FIRE_MOVING:
        case game::FireErrorType::FIRE_RANGE:
        case game::FireErrorType::FIRE_BUSY:
        default:
          if (!Ammo) {
            mission_state().set_step(kReturnToBase);
          } else {
            mission_state().set_step(kPickAttackLocation);
          }
          break;
      }
      break;

    /*
    **	Fly back to landing spot.
    */
    case kReturnToBase:
      Assign_Destination(Target{});
      Enter_Idle_Mode();
      break;
    default:
      break;
  }

  return kTicksPerSecond / 2;
}

/***********************************************************************************************
 * AircraftClass::New_LZ -- Find a good landing zone. *
 *                                                                                             *
 *    Use this routine to locate a good landing zone that is nearby the location
 *specified.    * By using this routine it is possible to assign the same
 *landing zone to several          * aircraft and they will land nearby without
 *conflict.                                     *
 *                                                                                             *
 * INPUT:   oldlz -- Target value of desired landing zone (usually a cell target
 *value).       *
 *                                                                                             *
 * OUTPUT:  Returns with the new good landing zone. It might be the same value
 *passed in.      *
 *                                                                                             *
 * WARNINGS:   The landing zone might be a goodly distance away from the ideal
 *if there is     * extensive blocking terrain in the vicinity. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
Target AircraftClass::New_LZ(Target oldlz) const {
  Validate();
  if (oldlz && (!Is_LZ_Clear(oldlz) || !Cell_Seems_Ok(oldlz.AsCell()))) {
    const Coordinate coord = oldlz.AsCoordinate();

    /*
    **	Scan outward in a series of concentric rings up to certain distance
    **	in cells.
    */
    for (int radius = 0; radius < 16; radius++) {
      const game::Facing modifier =
          Random_Pick(game::Facing::kNorth, game::Facing::kNorthWest);
      Cell lastcell = Cell::None();

      /*
      **	Perform a radius scan out from the original center location. Try
      *to *	find a cell that is allowed to be a legal LZ.
      */
      for (const game::Facing facing :
           magic_enum::enum_values<game::Facing>()) {
        const Cell newcell = Cell::Containing(Coord_Move(
            coord, game::DirectionOf(facing + modifier),
            static_cast<uint16_t>(radius * game::kCellWidthLeptons)));
        if (TheMap().In_Radar(newcell)) {
          const Target newtarget = Target::FromCellIndex(newcell);

          if (newcell != lastcell && Is_LZ_Clear(newtarget) &&
              Cell_Seems_Ok(newcell)) {
            return newtarget;
          }
          lastcell = newcell;
        }
      }
    }
  }
  return oldlz;
}

/***********************************************************************************************
 * AircraftClass::Fire_Coord -- Calculates the point of origin for a bullet. *
 *                                                                                             *
 *    This routine is used to find the exact coordinate where the bullet should
 *appear if      * fired from this object. *
 *                                                                                             *
 * INPUT:   which -- Which weapon to consider. *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate of where the projectile will appear if
 *fired.          *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/15/1995 JLB : Created. *
 *=============================================================================================*/
Coordinate AircraftClass::Fire_Coord(int /*unused*/) const {
  Validate();
  return Coord_Move(XYP_Coord(0, -Altitude) + Coord, SecondaryFacing.current(),
                    0x040);
}

Coordinate AircraftClass::Target_Coord() const {
  Validate();
  return XYP_Coord(0, -Altitude) + Coord;
}

/***********************************************************************************************
 * AircraftClass::Receive_Message -- Handles receipt of radio messages. *
 *                                                                                             *
 *    This routine receives all radio messages directed at this aircraft. It is
 *used to handle * all inter-object coordination. Typically, this would be for
 *transport helicopters and    * other complex landing operations required of
 *helicopters.                                *
 *                                                                                             *
 * INPUT:   from     -- The source of this radio message. *
 *                                                                                             *
 *          message  -- The message itself. *
 *                                                                                             *
 *          param    -- An optional parameter that may be used to transfer
 *additional          * data. *
 *                                                                                             *
 * OUTPUT:  Returns with the radio response from the aircraft. *
 *                                                                                             *
 * WARNINGS:   Some radio messages are handled by the base classes. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
RadioMessageType AircraftClass::Receive_Message(TechnoClass* from,
                                                RadioMessageType message,
                                                int32_t& param) {
  Validate();
  switch (message) {
    case RADIO_PREPARED:
      if (TarCom) {
        return RADIO_NEGATIVE;
      }
      if ((Altitude == 0 && Ammo == Class->MaxAmmo) ||
          (Altitude > 0 && Ammo > 0)) {
        return RADIO_ROGER;
      }
      return RADIO_NEGATIVE;

    /*
    **	Something disasterous has happened to the object in contact with. Fall
    *back *	and regroup. This means that any landing process is immediately
    *aborted.
    */
    case RADIO_RUN_AWAY:
      if (IsLanding) {
        IsLanding = false;
        IsTakingOff = true;
      }
      Scatter(Coordinate{}, true);
      break;

    /*
    **	The ground control requests that this specified landing spot be used.
    */
    case RADIO_MOVE_HERE: {
      FootClass::Receive_Message(from, message, param);
      // The radio parameter carries the target word in its low 16 bits.
      const Target where = Target::FromPacked(static_cast<uint16_t>(param));
      if (where.kind() == KIND_BUILDING) {
        if (Transmit_Message(RADIO_CAN_LOAD, where.AsTechno()) != RADIO_ROGER) {
          return RADIO_NEGATIVE;
        }
        Assign_Mission(MISSION_ENTER);
        Assign_Destination(where);
      } else {
        Assign_Mission(MISSION_MOVE);
        Assign_Destination(where);
      }
      Commence();
      return RADIO_ROGER;
    }

    /*
    **	Ground control is requesting if the aircraft requires navigation
    *direction.
    */
    case RADIO_NEED_TO_MOVE:
      FootClass::Receive_Message(from, message, param);
      if (!NavCom && !IsTakingOff && !IsLanding) {
        return RADIO_ROGER;
      }
      return RADIO_NEGATIVE;

    /*
    **	This message is sent by the passenger when it determines that it has
    **	entered the transport.
    */
    case RADIO_IM_IN:
      if (cargo().How_Many() == Class->Max_Passengers()) {
        door().Close(kDoorRate);
      }

      /*
      **	If a civilian has entered the transport, then the transport will
      *immediately *	fly off the map.
      */
      if (from->What_Am_I() == RTTI_INFANTRY &&
          dynamic_cast<InfantryClass*>(from)->Class->IsCivilian &&
          !dynamic_cast<InfantryClass*>(from)->IsTechnician) {
        Assign_Mission(MISSION_RETREAT);
      }
      return RADIO_ATTACH;

    /*
    **	Docking maintenance message received. Check to see if new orders should
    *be given *	to the impatient unit.
    */
    case RADIO_DOCKING:
      if (Class->IsTransporter &&
          cargo().How_Many() < Class->Max_Passengers()) {
        FootClass::Receive_Message(from, message, param);

        if (!IsTethered && !IsLanding && !IsTakingOff && Altitude == 0) {
          door().Open(kDoorRate);

          /*
          **	If the potential passenger needs someplace to go, then figure
          *out a good *	spot and tell it to go.
          */
          if (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER) {
            Cell cell{};
            Desired_Load_Dir(from, cell);

            /*
            **	If no adjacent free cells are detected, then passenger loading
            **	cannot occur. Break radio contact.
            */
            if (cell.index() == 0) {
              Transmit_Message(RADIO_OVER_OUT, from);
            } else {
              param = Target::FromCellIndex(cell).packed();

              /*
              **	Tell the potential passenger where it should go. If the
              *passenger is *	already at the staging location, then tell it to
              *move onto the transport *	directly.
              */
              if (Transmit_Message(RADIO_MOVE_HERE, param, from) ==
                  RADIO_YEA_NOW_WHAT) {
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
        }
        return RADIO_ROGER;
      }
      break;

    /*
    **	Asks if the passenger can load on this transport.
    */
    case RADIO_CAN_LOAD:
      if (!radio().InContact() && Class->IsTransporter &&
          cargo().How_Many() < Class->Max_Passengers() && from &&
          House->Class->House == from->Owner()) {
        return RADIO_ROGER;
      }
      return RADIO_NEGATIVE;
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
    case RadioMessageType::RADIO_ARE_REFINERY:
    case RadioMessageType::RADIO_TRYING_TO_LOAD:
    case RadioMessageType::RADIO_YEA_NOW_WHAT:
    case RadioMessageType::RADIO_BACKUP_NOW:
    case RadioMessageType::RADIO_TETHER:
    case RadioMessageType::RADIO_UNTETHER:
    case RadioMessageType::RADIO_REPAIR:
    case RadioMessageType::RADIO_ATTACK_THIS:
    case RadioMessageType::RADIO_RELOAD:
    case RadioMessageType::RADIO_KICK:
    case RadioMessageType::RADIO_PUNCH:
    case RadioMessageType::RADIO_PREPARE_TO_BOX:
    case RadioMessageType::RADIO_COUNT:
    default:
      break;
  }

  /*
  **	Let the base class take over processing this message.
  */
  return FootClass::Receive_Message(from, message, param);
}

/***********************************************************************************************
 * AircraftClass::Desired_Load_Dir -- Determines where passengers should line
 *up.              *
 *                                                                                             *
 *    This routine is used by the transport helicopter to determine the location
 *where the     * infantry passengers should line up before loading. *
 *                                                                                             *
 * INPUT:   object   -- The object that is trying to load up on this transport.
 **
 *                                                                                             *
 *                   -- Reference to the cell that the passengers should move to
 *before the    * actual load process may begin. *
 *                                                                                             *
 * OUTPUT:  Returns with the direction that the helicopter should face for the
 *load operation. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. * 07/30/1995 JLB : Revamped to scan all
 *adjacent cells.                                     *
 *=============================================================================================*/
game::Direction AircraftClass::Desired_Load_Dir(ObjectClass* object,
                                                Cell& moveto) const {
  Validate();
  const Cell center = Cell::Containing(Center_Coord());
  for (int sweep = static_cast<int>(game::Facing::kNorth);
       sweep < static_cast<int>(game::Facing::kSouth); sweep++) {
    moveto = Adjacent_Cell(center, game::Facing::kSouth + sweep);
    if (TheMap().In_Radar(moveto) &&
        (Cell::Containing(object->Center_Coord()) == moveto ||
         TheMap().at(moveto).Is_Generally_Clear())) {
      return game::Direction::kNorth;
    }

    moveto = Adjacent_Cell(center, game::Facing::kSouth - sweep);
    if (TheMap().In_Radar(moveto) &&
        (Cell::Containing(object->Center_Coord()) == moveto ||
         TheMap().at(moveto).Is_Generally_Clear())) {
      return game::Direction::kNorth;
    }
  }
  return game::Direction::kNorth;
}

/***********************************************************************************************
 * AircraftClass::Process_Take_Off -- State machine support for taking off. *
 *                                                                                             *
 *    This routine is used by the main game state machine processor. This
 *utility routine      * handles a helicopter as it transitions from landed to
 *flying state.                      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Has the helicopter reached flight level now? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Process_Take_Off() {
  Validate();
  IsLanding = false;
  IsTakingOff = true;
  switch (Altitude) {
    case 0:
      door().Close(kDoorRate);
      PrimaryFacing = SecondaryFacing;
      break;

    case kFlightLevel / 2:
      PrimaryFacing.set_desired(DirectionTo(NavCom));
      break;

    case kFlightLevel - (kFlightLevel / 3):
      SecondaryFacing.set_desired(PrimaryFacing.desired());
      Set_Speed(0x20);
      break;

    case kFlightLevel - (kFlightLevel / 5):
      Set_Speed(0x40);
      break;

    case kFlightLevel:
      Set_Speed(0xFF);
      IsTakingOff = false;
      return true;
    default:
      break;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Process_Landing -- Landing process state machine handler. *
 *                                                                                             *
 *    This is a support routine that is called by the main state machine
 *routines. This        * routine is responsible for handling the helicopter as
 *it transitions from flight to      * landing. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Has the helicopter completely landed now? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Process_Landing() {
  Validate();
  IsTakingOff = false;
  IsLanding = true;
  switch (Altitude) {
    case 0:
      IsLanding = false;
      return true;

    case kFlightLevel / 2:
      Set_Speed(0);
      break;

    case kFlightLevel:
    default:
      break;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Can_Enter_Cell -- Determines if the aircraft can land at this
 *location.      *
 *                                                                                             *
 *    This routine is used when the passability of a cell needs to be
 *determined. This is      * necessary when scanning for a location that the
 *aircraft can land.                       *
 *                                                                                             *
 * INPUT:   cell  -- The cell location to check for landing. *
 *                                                                                             *
 * OUTPUT:  Returns a value indicating if the cell is a legal landing spot or
 *not.             *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. *
 *=============================================================================================*/
game::MoveType AircraftClass::Can_Enter_Cell(Cell cell,
                                             game::Facing /*unused*/) const {
  Validate();
  if (!TheMap().In_Radar(cell)) {
    return game::MOVE_NO;
  }

  const CellClass* cellptr = &TheMap().at(cell);

  if ((!cellptr->Cell_Occupier() || !cellptr->Cell_Occupier()->Is_Techno() ||
       dynamic_cast<TechnoClass*>(cellptr->Cell_Occupier())
           ->House->Is_Ally(House) ||
       dynamic_cast<TechnoClass*>(cellptr->Cell_Occupier())->Cloak !=
           game::CLOAKED) &&
      (!cellptr->Is_Generally_Clear())) {
    return game::MOVE_NO;
  }

  if (TheSession().type() == GAME_NORMAL && IsOwnedByPlayer &&
      !cellptr->IsVisible) {
    return game::MOVE_NO;
  }

  return game::MOVE_OK;
}

/***********************************************************************************************
 * AircraftClass::Good_Fire_Location -- Searches for and finds a good spot to
 *fire from.       *
 *                                                                                             *
 *    Given the specified target, this routine will locate a good spot for the
 *aircraft to     * fire at the target. *
 *                                                                                             *
 * INPUT:   target   -- The target that is desired to be attacked. *
 *                                                                                             *
 * OUTPUT:  Returns with the target location of the place that firing should be
 *made from.     *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. * 06/14/1995 JLB : Finer resolution on
 *ring scan.                                           *
 *=============================================================================================*/
Target AircraftClass::Good_Fire_Location(Target target) const {
  Validate();
  if (target) {
    const int range = Weapon_Range(0);
    const Coordinate tcoord = target.AsCoordinate();
    Cell bestcell{};
    Cell best2cell{};
    int bestval = -1;
    int best2val = -1;

    for (int r = range - 0x0180; r > 0x0180; r -= 0x0100) {
      for (int face = 0; face < 255; face += 16) {
        const Coordinate newcoord =
            Coord_Move(tcoord, game::Direction(face), static_cast<uint16_t>(r));
        const Cell newcell = Cell::Containing(newcoord);

        if (TheMap().In_Radar(newcell) &&
            (TheSession().type() != GAME_NORMAL ||
             TheMap().at(newcell).IsVisible) &&
            Cell_Seems_Ok(newcell, true)) {
          const int dist = Distance(newcoord);
          if (bestval == -1 || dist < bestval) {
            best2val = bestval;
            best2cell = bestcell;
            bestval = dist;
            bestcell = newcell;
          }
        }
      }
      if (bestval != -1) {
        break;
      }
    }

    if (best2val == -1) {
      best2cell = bestcell;
    }

    /*
    **	If it found a good firing location, then return this location as
    **	a target value.
    */
    if (bestval != -1) {
      if (Random_Pick(0, 1) == 0) {
        return Target::FromCellIndex(bestcell);
      }
      return Target::FromCellIndex(best2cell);
    }
  }
  return Target{};
}

/***********************************************************************************************
 * AircraftClass::Cell_Seems_Ok -- Checks to see if a cell is good to enter. *
 *                                                                                             *
 *    This routine examines the navigation computers of other aircraft in order
 *to see if the  * specified cell is safe to fly to. The intent of this routine
 *is to avoid unneccessary    * mid-air collisions. *
 *                                                                                             *
 * INPUT:   cell     -- The cell to examine for clear airspace. *
 *                                                                                             *
 *          strict   -- Should the scan consider the aircraft, that is making
 *this check, a    * blocking aircraft. Typically, the aircraft itself is not
 *considered    * a blockage -- an aircraft can always exist where it is
 *currently       * located. A strict check is useful for helicopters that need
 *to move    * around at the slightest provocation. *
 *                                                                                             *
 * OUTPUT:  Is the specified cell free from airspace conflicts? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Cell_Seems_Ok(Cell cell, bool strict) const {
  Validate();
  /*
  **	Make sure that no other aircraft are heading to the selected location.
  *If they *	are, then don't consider the location as valid.
  */
  const Target astarget = Target::FromCellIndex(cell);
  for (int index = 0; index < TheObjectHeaps().aircraft().Count(); index++) {
    const AircraftClass* air = TheObjectHeaps().aircraft().ActiveAt(index);
    if ((air && (strict || air != this) && !air->IsInLimbo) &&
        (Cell::Containing(air->Coord) == cell || air->NavCom == astarget)) {
      return false;
    }
  }
  return true;
}

/***********************************************************************************************
 * AircraftClass::Pip_Count -- Returns the number of "objects" in aircraft. *
 *                                                                                             *
 *    This routine is used by the render logic to draw the little container
 *"pips". This       * corresponds to the number of passengers for a transport
 *helicopter or the number of      * shots remaining for an attack helicopter. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of "pips" to render on the aircraft. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/11/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Pip_Count() const {
  Validate();
  int retval = 0;

  if (Class->IsTransporter) {
    retval = cargo().How_Many();
  } else {
    if (Ammo) {
      retval = base::CardinalToFixed(Class->MaxAmmo, Ammo);
      retval = base::FixedToCardinal(Class->Max_Pips(), retval);
      if (!retval) {
        retval = 1;
      }
    }
  }
  return retval;
}

/***********************************************************************************************
 * AircraftClass::Mission_Enter -- Control aircraft to fly to the helipad or
 *repair center.    *
 *                                                                                             *
 *    This routine is used when the aircraft needs to fly for either rearming or
 *repairing.    * It tries to establish contact with the support building. Once
 *contact is established     * the ground controller takes care of commanding
 *the aircraft.                             *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay before this routine should be called again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. * 07/04/1995 JLB : Ground controller
 *gives orders.                                          *
 *=============================================================================================*/
int AircraftClass::Mission_Enter() {
  Validate();
  constexpr int kInitial = 0;
  constexpr int kTakeoff = 1;
  constexpr int kAltitude = 2;
  constexpr int kTravel = 3;
  constexpr int kLanding = 4;
  switch (mission_state().step()) {
    case kInitial:
      if (Altitude < kFlightLevel || IsLanding) {
        mission_state().set_step(kTakeoff);
      } else {
        mission_state().set_step(kAltitude);
      }
      break;

    case kTakeoff:
      if (Process_Take_Off()) {
        /*
        **	After takeoff is complete, break radio contact with any helipad
        *that this *	helicopter is taking off from.
        */
        if (radio().InContact() &&
            TheMap().at(Cell::Containing(Coord)).Cell_Building() ==
                Contact_With_Whom()) {
          Transmit_Message(RADIO_OVER_OUT);
        }
        mission_state().set_step(kAltitude);
      }
      break;

    case kAltitude:
      /*
      **	Establish radio contact with the building this helicopter is
      *trying *	to land at.
      */
      if (radio().InContact()) {
        mission_state().set_step(kTravel);
      } else {
        TechnoClass* tech = NavCom.AsTechno();
        if (tech && Transmit_Message(RADIO_CAN_LOAD, tech) == RADIO_ROGER) {
          Transmit_Message(RADIO_HELLO, tech);
          Transmit_Message(RADIO_DOCKING);
          mission_state().set_step(kTravel);
        } else {
          Assign_Destination(Target{});
          Enter_Idle_Mode();
        }
      }
      break;

    case kTravel:
      Transmit_Message(RADIO_DOCKING);
      if (!radio().InContact()) {
        Assign_Destination(Target{});
        Enter_Idle_Mode();
      } else {
        const int distance = Process_Fly_To(true);

        if (distance < 0x0080) {
          if (TarCom) {
            SecondaryFacing.set_desired(DirectionTo(TarCom));
          } else {
            SecondaryFacing.set_desired(Pose_Dir());
          }

          if (distance < 0x0010) {
            mission_state().set_step(kLanding);
          }
          break;
        }
        SecondaryFacing.set_desired(
            td::DirectionBetween(Fire_Coord(0), NavCom.AsCoordinate()));
        return 3;
      }
      break;

    case kLanding:
      if (IsTakingOff) {
        Assign_Destination(Target{});
        Enter_Idle_Mode();
      }
      if (Process_Landing()) {
        switch (Transmit_Message(RADIO_IM_IN)) {
          case RADIO_ROGER:
            Assign_Mission(MISSION_GUARD);
            break;

          case RADIO_ATTACH:
            Limbo();
            Contact_With_Whom()->cargo().Attach(this);
            break;

          case RadioMessageType::RADIO_STATIC:
          case RadioMessageType::RADIO_HELLO:
          case RadioMessageType::RADIO_OVER_OUT:
          case RadioMessageType::RADIO_PICK_UP:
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
          case RadioMessageType::RADIO_TRYING_TO_LOAD:
          case RadioMessageType::RADIO_MOVE_HERE:
          case RadioMessageType::RADIO_NEED_TO_MOVE:
          case RadioMessageType::RADIO_YEA_NOW_WHAT:
          case RadioMessageType::RADIO_IM_IN:
          case RadioMessageType::RADIO_BACKUP_NOW:
          case RadioMessageType::RADIO_RUN_AWAY:
          case RadioMessageType::RADIO_TETHER:
          case RadioMessageType::RADIO_UNTETHER:
          case RadioMessageType::RADIO_REPAIR:
          case RadioMessageType::RADIO_PREPARED:
          case RadioMessageType::RADIO_ATTACK_THIS:
          case RadioMessageType::RADIO_RELOAD:
          case RadioMessageType::RADIO_KICK:
          case RadioMessageType::RADIO_PUNCH:
          case RadioMessageType::RADIO_PREPARE_TO_BOX:
          case RadioMessageType::RADIO_COUNT:
          default:
            Enter_Idle_Mode();
        }
      }
      break;
    default:
      break;
  }
  return 1;
}

/***********************************************************************************************
 * AircraftClass::Good_LZ -- Locates a good spot ot land. *
 *                                                                                             *
 *    This routine is used when helicopters need a place to land, but there are
 *no obvious     * spots (i.e., helipad) available. It will try to land near a
 *friendly helipad or friendly * building if there are no helipads anywhere. In
 *the event that there are no friendly      * buildings anywhere on the map,
 *then just land right where it is flying.                  *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the target location where this aircraft should land.
 *This value may   * not be a clear cell, but the normal landing logic will
 *resolve that problem.       *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/12/1995 JLB : Created. *
 *=============================================================================================*/
Target AircraftClass::Good_LZ() const {
  Validate();
  /*
  **	Scan through all of the buildings and try to land near
  **	the helipad (if there is one) or the nearest friendly building.
  */
  Cell bestcell{};
  int bestdist = -1;
  for (int index = 0; index < TheObjectHeaps().building().Count(); index++) {
    const BuildingClass* building = TheObjectHeaps().building().ActiveAt(index);

    if (building && !building->IsInLimbo && building->House == House) {
      int dist = Distance(building);
      if (*building == STRUCT_HELIPAD) {
        dist /= 4;
      }
      if (bestdist == -1 || dist < bestdist) {
        bestdist = dist;
        bestcell = Cell::Containing(building->Center_Coord());
      }
    }
  }

  /*
  **	Return with the suitable location if one was found.
  */
  if (bestdist != -1) {
    return Target::FromCellIndex(bestcell);
  }

  /*
  **	No good location was found. Just try to land here.
  */
  return Target::FromCellIndex(Cell::Containing(Coord));
}

/***********************************************************************************************
 * AircraftClass::Set_Speed -- Sets the speed for the aircraft. *
 *                                                                                             *
 *    This routine will set the speed for the aircraft. The speed is specified
 *as a fraction   * of full speed. *
 *                                                                                             *
 * INPUT:   speed -- The fixed point fractional speed setting. 0x00 is stopped,
 *0xFF is full   * speed. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Set_Speed(int speed) {
  Validate();
  flight_.Set_Speed(speed, Class->MaxSpeed);
}

/***********************************************************************************************
 * AircraftClass::Fire_Direction -- Determines the direction of fire. *
 *                                                                                             *
 *    This routine will determine what direction a projectile would take if it
 *were fired      * from the aircraft. This is the direction that the aircraft's
 *body is facing.             *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the direction of projectile fire. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
game::Direction AircraftClass::Fire_Direction() const {
  Validate();
  return SecondaryFacing.current();
}

/***********************************************************************************************
 * AircraftClass::~AircraftClass -- Destructor for aircraft object. *
 *                                                                                             *
 *    This is the destructor for aircraft. It will limbo the aircraft if it
 *isn't already      * and also removes the aircraft from any team it may be
 *attached to.                       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/24/1995 JLB : Created. *
 *=============================================================================================*/
AircraftClass::~AircraftClass() {
  if (TheGameState().active() && Class) {
    /*
    **	If there are any cargo members, delete them.
    */
    while (cargo().Is_Something_Attached()) {
      base::DeletePooled(cargo().Detach_Object());
    }

    Limbo();
  }

  if (TheGameState().active() && Class && Team) {
    Team->Remove(this);
  }
}

/***********************************************************************************************
 * AircraftClass::Scatter -- Causes the aircraft to move away a bit. *
 *                                                                                             *
 *    This routine will cause the aircraft to move away from its current
 *location and then     * enter some idle mode. Typically this is called when
 *the aircraft is attacked while on    * the ground. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/08/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Scatter(Coordinate /*source*/, bool /*forced*/) {
  Validate();
  if (IsLanding || Altitude == 0) {
    IsLanding = false;
    IsTakingOff = true;
  }
  Enter_Idle_Mode();
}

/***********************************************************************************************
 * AircraftClass::Rearm_Delay -- Returns the delay between shots for this
 *aircraft.            *
 *                                                                                             *
 *    Aircraft have a faster rearm delay than their weapon would otherwise
 *indicate. This is   * necessary to give helicopters a combat edge while still
 *allowing them to share the       * weapon types used by ground units. *
 *                                                                                             *
 * INPUT:   second   -- Is this for the second shot? The second shot uses the
 *full rearm       * delay. The first shot, if part of a two shot weapon, is
 *given an       * abbreviated rearm time. *
 *                                                                                             *
 * OUTPUT:  Returns with the game frames to delay before the next shot can fire.
 **
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/10/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Rearm_Delay(bool second) const {
  Validate();
  return FootClass::Rearm_Delay(second) / 2;
}

/***********************************************************************************************
 * AircraftClass::Threat_Range -- Returns with a range to scan for targets. *
 *                                                                                             *
 *    This routine returns with the distance to scan for targets according to
 *the type of      * search requested. The search type is typically the weapon
 *(or short) range and vicinity  * distances. This is used by Guard and Guard
 *Area missions. Aircraft never consider their  * weapon range in this
 *determination since they can fly so fast, weapon range is           *
 *    meaningless. *
 *                                                                                             *
 * INPUT:   control  -- The range control parameter; * -1 = range doesn't matter
 *-- return -1 for compatability reasons.      * 0  = short range scan * 1  =
 *long range scan                                                   *
 *                                                                                             *
 * OUTPUT:  Returns with the lepton distance to use for the scan operation. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/18/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Threat_Range(int control) const {
  Validate();
  if (control == -1) {
    return -1;
  }

  int range = 20 * game::kCellWidthLeptons;
  if (control == 1) {
    range *= 2;
  }
  return range;
}

/***********************************************************************************************
 * AircraftClass::Mission_Guard -- Handles aircraft in guard mode. *
 *                                                                                             *
 *    Aircraft don't like to be in guard mode if in flight. If this situation is
 *detected,     * then figure out what the aircraft should be doing and go do
 *it.                          *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this
 *routine again. *
 *                                                                                             *
 * WARNINGS:   This routine typically calls the normal guard logic for ground
 *units.           *
 *                                                                                             *
 * HISTORY: * 07/18/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Guard() {
  Validate();
  if (Altitude == kFlightLevel) {
    /*
    **	If part of a team, then do nothing, since the team
    **	handler will take care of giving this aircraft a
    **	mission.
    */
    if (Team) {
      if (NavCom) {
        Assign_Mission(MISSION_MOVE);
      }
      return kTicksPerSecond;
    }

    if (Class->Primary == WEAPON_NONE) {
      Assign_Destination(Target::FromCellIndex(Cell::Containing(Coord)));
      Assign_Mission(MISSION_MOVE);
    } else {
      Enter_Idle_Mode();
    }
    return 1;
  }
  if (House->IsHuman) {
    return kTicksPerSecond;
  }

  /*
  **	Special case to force the GDI helicopter to be brain dead in the Nod
  **	mission where it is supposed to be captured.
  */
  if (TheSession().type() == GAME_NORMAL && TheWorld().scenario() == 7 &&
      House->Class->House == HOUSE_GOOD) {
    return kTicksPerSecond * 20;
  }

  /*
  **	If the aircraft is very badly damaged, then it will search for a
  **	repair bay first.
  */
  if (House->Available_Money() >= 100 && Health_Ratio() <= 0x0080) {
    if (!radio().InContact() ||
        (Altitude == 0 && (Contact_With_Whom()->What_Am_I() != RTTI_BUILDING ||
                           *dynamic_cast<BuildingClass*>(Contact_With_Whom()) !=
                               STRUCT_REPAIR))) {
      const BuildingClass* building = Find_Docking_Bay(STRUCT_REPAIR, true);
      if (building) {
        Assign_Destination(building->As_Target());
        Assign_Target(Target{});
        Assign_Mission(MISSION_ENTER);
        return 1;
      }
    }
  }

  /*
  **	If the aircraft cannot attack anything because of lack of ammo,
  **	abort any normal guard logic in order to look for a helipad
  **	to rearm.
  */
  if ((Ammo == 0 && Class->Primary != WEAPON_NONE) && (!radio().InContact())) {
    const BuildingClass* building = Find_Docking_Bay(STRUCT_HELIPAD, false);
    if (building) {
      Assign_Destination(building->As_Target());
      Assign_Target(Target{});
      Assign_Mission(MISSION_ENTER);
      return 1;
    }
  }
  //		return(kTicksPerSecond*3);

  /*
  **	If the aircraft already has a target, then attack it if possible.
  */
  if (TarCom) {
    Assign_Mission(MISSION_ATTACK);
    return 1;
  }

  /*
  **	Transport helicopters don't really do anything but just sit there.
  */
  if (Class->Primary == WEAPON_NONE) {
    return kTicksPerSecond * 3;
  }

  /*
  **	Computer controlled helicopters will defend themselves by bouncing
  *around *	and looking for a free helipad.
  */
  if (Altitude == 0 && !radio().InContact()) {
    Scatter(Coordinate{}, true);
    return kTicksPerSecond * 3;
  }

  return FootClass::Mission_Guard();
}

/***********************************************************************************************
 * AircraftClass::Mission_Guard_Area -- Handles the aircraft guard area logic. *
 *                                                                                             *
 *    This routine handles area guard logic for aircraft. Aircraft require
 *special handling    * for this mode since they are to guard area only if they
 *are in a position to do so.      * Otherwise they just defend themselves. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this
 *routine        * again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/10/1995 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Mission_Guard_Area() {
  Validate();
  if (Altitude == kFlightLevel) {
    Enter_Idle_Mode();
    return 1;
  }
  if (House->IsHuman) {
    return kTicksPerSecond;
  }

  if (Altitude == 0 && !radio().InContact()) {
    Scatter(Coordinate{}, true);
    return kTicksPerSecond * 3;
  }

  if (TarCom) {
    Assign_Mission(MISSION_ATTACK);
    return 1;
  }
  return FootClass::Mission_Guard_Area();
}

/***********************************************************************************************
 * AircraftClass::Response_Attack -- Gives audio response to attack order. *
 *                                                                                             *
 *    This routine is used to give an audio response to an attack order. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/10/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Response_Attack() {
  Validate();
  static const VocType _response[] = {VOC_AFFIRM, VOC_ACKNOWL, VOC_YESSIR,
                                      VOC_YESSIR, VOC_YESSIR};
  const VocType response = base::At(
      _response,
      Sim_Random_Pick(0, static_cast<int>(sizeof(_response) /
                                          sizeof(base::At(_response, 0))) -
                             1));
  if (TheGameState().allow_voice()) {
    Sound_Effect(response, Coordinate{},
                 -(TheObjectHeaps().aircraft().SlotIndexOf(this) + 1));
  }
}

/***********************************************************************************************
 * AircraftClass::Response_Move -- Gives audio response to move request. *
 *                                                                                             *
 *    This routine is used to give an audio response to movement orders. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/10/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Response_Move() {
  Validate();
  static const VocType _response[] = {VOC_MOVEOUT, VOC_MOVEOUT, VOC_MOVEOUT,
                                      VOC_ACKNOWL, VOC_AFFIRM,  VOC_AFFIRM};
  const VocType response = base::At(
      _response,
      Sim_Random_Pick(0, static_cast<int>(sizeof(_response) /
                                          sizeof(base::At(_response, 0))) -
                             1));
  if (TheGameState().allow_voice()) {
    Sound_Effect(response, Coordinate{},
                 -(TheObjectHeaps().aircraft().SlotIndexOf(this) + 1));
  }
}

/***********************************************************************************************
 * AircraftClass::Response_Select -- Gives audio response when selected. *
 *                                                                                             *
 *    This routine is called when an audio response for selection is desired. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/10/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Response_Select() {
  Validate();
  static const VocType _response[] = {VOC_VEHIC,  VOC_UNIT,   VOC_YESSIR,
                                      VOC_YESSIR, VOC_YESSIR, VOC_AWAIT};
  const VocType response = base::At(
      _response,
      Sim_Random_Pick(0, static_cast<int>(sizeof(_response) /
                                          sizeof(base::At(_response, 0))) -
                             1));
  if (TheGameState().allow_voice()) {
    Sound_Effect(response, Coordinate{},
                 -(TheObjectHeaps().aircraft().SlotIndexOf(this) + 1));
  }
}

}  // namespace td
