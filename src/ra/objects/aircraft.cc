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

/* $Header: /CounterStrike/AIRCRAFT.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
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
 *                  Last Update : November 2, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * AircraftClass::AI -- Processes the normal non-graphic AI for the
 *aircraft.                * AircraftClass::Active_Click_With -- Handles
 *clicking over specified cell.                 *
 *   AircraftClass::Active_Click_With -- Handles clicking over specified object.
 ** AircraftClass::AircraftClass -- The constructor for aircraft objects. *
 *   AircraftClass::Can_Enter_Cell -- Determines if the aircraft can land at
 *this location.    * AircraftClass::Can_Fire -- Checks to see if the aircraft
 *can fire.                        * AircraftClass::Cell_Seems_Ok -- Checks to
 *see if a cell is good to enter.                 *
 *   AircraftClass::Desired_Load_Dir -- Determines where passengers should line
 *up.            * AircraftClass::Draw_It -- Renders an aircraft object at the
 *location specified.           * AircraftClass::Draw_Rotors -- Draw rotor
 *blades on the aircraft.                          *
 *   AircraftClass::Edge_Of_World_AI -- Detect if aircraft has exited the map. *
 *   AircraftClass::Enter_Idle_Mode -- Gives the aircraft an appropriate
 *mission.              * AircraftClass::Exit_Object -- Unloads passenger from
 *aircraft.                            * AircraftClass::Fire_At -- Handles
 *firing a projectile from an aircraft.                   *
 *   AircraftClass::Fire_Direction -- Determines the direction of fire. *
 *   AircraftClass::Good_Fire_Location -- Searches for and finds a good spot to
 *fire from.     * AircraftClass::Good_LZ -- Locates a good spot ot land. *
 *   AircraftClass::In_Which_Layer -- Calculates the display layer of the
 *aircraft.            * AircraftClass::Init -- Initialize the aircraft system
 *to an empty state.                  * AircraftClass::Is_LZ_Clear -- Determines
 *if landing zone is free for landing.             *
 *   AircraftClass::Landing_Takeoff_AI -- Handle aircraft take off and landing
 *processing.     * AircraftClass::Look -- Aircraft will look if they are on the
 *ground always.               * AircraftClass::Mission_Attack -- Handles the
 *attack mission for aircraft.                 * AircraftClass::Mission_Enter --
 *Control aircraft to fly to the helipad or repair center.  *
 *   AircraftClass::Mission_Guard -- Handles aircraft in guard mode. *
 *   AircraftClass::Mission_Guard_Area -- Handles the aircraft guard area logic.
 ** AircraftClass::Mission_Hunt -- Maintains hunt AI for the aircraft. *
 *   AircraftClass::Mission_Move -- Handles movement mission. *
 *   AircraftClass::Mission_Retreat -- Handles the aircraft logic for leaving
 *the battlefield. * AircraftClass::Mission_Unload -- Handles unloading cargo. *
 *   AircraftClass::Movement_AI -- Handles aircraft physical movement logic. *
 *   AircraftClass::New_LZ -- Find a good landing zone. *
 *   AircraftClass::Overlap_List -- Returns with list of cells the aircraft
 *overlaps.          * AircraftClass::Paradrop_Cargo -- Drop a passenger by
 *parachute.                           * AircraftClass::Per_Cell_Process --
 *Handle the aircraft per cell process.                  *
 *   AircraftClass::Pip_Count -- Returns the number of "objects" in aircraft. *
 *   AircraftClass::Player_Assign_Mission -- Handles player input to assign a
 *mission.         * AircraftClass::Pose_Dir -- Fetches the natural landing
 *facing.                            * AircraftClass::Process_Fly_To -- Handles
 *state machine for flying to destination.         *
 *   AircraftClass::Process_Landing -- Landing process state machine handler. *
 *   AircraftClass::Process_Take_Off -- State machine support for taking off. *
 *   AircraftClass::Read_INI -- Reads aircraft object data from an INI file. *
 *   AircraftClass::Receive_Message -- Handles receipt of radio messages. *
 *   AircraftClass::Response_Attack -- Gives audio response to attack order. *
 *   AircraftClass::Response_Move -- Gives audio response to move request. *
 *   AircraftClass::Response_Select -- Gives audio response when selected. *
 *   AircraftClass::Rotation_AI -- Handle aircraft body and flight rotation. *
 *   AircraftClass::Scatter -- Causes the aircraft to move away a bit. *
 *   AircraftClass::Set_Speed -- Sets the speed for the aircraft. *
 *   AircraftClass::Shape_Number -- Fetch the shape number to use for the
 *aircraft.            * AircraftClass::Sort_Y -- Figures the sorting
 *coordinate.                                  * AircraftClass::Take_Damage --
 *Applies damage to the aircraft.                             *
 *   AircraftClass::Unlimbo -- Removes an aircraft from the limbo state. *
 *   AircraftClass::What_Action -- Determines what action to perform. *
 *   AircraftClass::What_Action -- Determines what action to perform. *
 *   AircraftClass::operator delete -- Deletes the aircraft object. *
 *   AircraftClass::operator new -- Allocates a new aircraft object from the
 *pool              * AircraftClass::~AircraftClass -- Destructor for aircraft
 *object.                          * _Counts_As_Civ_Evac -- Is the specified
 *object a candidate for civilian evac logic?       *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/objects/aircraft.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

#include "absl/log/check.h"
#include "base/array.h"
#include "base/enum_array.h"
#include "base/fixed.h"
#include "base/pooled.h"
#include "base/strings/number_parse.h"
#include "base/strings/tokenizer.h"
#include "base/trig.h"
#include "base/types.h"
#include "engine/file/ini_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "game/core/cell_size.h"
#include "game/core/game_clock.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/heading.h"
#include "game/sim/mph.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/ai/team.h"
#include "ra/ai/team_type.h"
#include "ra/assets/audio.h"
#include "ra/assets/shape_draw.h"
#include "ra/core/const.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/random_pick.h"
#include "ra/core/target.h"
#include "ra/core/type_heaps.h"
#include "ra/data/rules.h"
#include "ra/editor/mapedit.h"
#include "ra/map/display.h"
#include "ra/map/world.h"
#include "ra/net/queue.h"
#include "ra/net/session.h"
#include "ra/objects/anim.h"
#include "ra/objects/building.h"
#include "ra/objects/bullet.h"
#include "ra/objects/cell.h"
#include "ra/objects/fly.h"
#include "ra/objects/foot.h"
#include "ra/objects/house.h"
#include "ra/objects/infantry.h"
#include "ra/objects/mission.h"
#include "ra/objects/object.h"
#include "ra/objects/radio.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/vessel.h"
#include "ra/objects/weapon.h"
#include "ra/startup/game_state.h"

namespace ra {

namespace {

// A transport's door opens and closes over three frames, a stage every five
// game frames.
constexpr int kDoorFrames = 3;
constexpr int kDoorRate = 5;

}  // namespace

using engine::gfx::ShapeFlags;

/***********************************************************************************************
 * _Counts_As_Civ_Evac -- Is the specified object a candidate for civilian evac
 *logic?         *
 *                                                                                             *
 *    Examines the specified object to see if it qualifies to be a civilian
 *evacuation. This   * can only occur if it is a civilian (or Tanya) and the
 *special evacuation flag has been   * set in the scenario control structure. *
 *                                                                                             *
 * INPUT:   candidate   -- Candidate object to examine for civilian evacuation
 *legality.       *
 *                                                                                             *
 * OUTPUT:  bool; Is the specified object considered a civilian that must be
 *auto-evacuated?   *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/24/1996 JLB : Created. *
 *=============================================================================================*/
static bool Counts_As_Civ_Evac(const ObjectClass* candidate) {
  /*
  **	If the candidate pointer is missing, then return with failure code.
  */
  if (candidate == nullptr) {
    return false;
  }

  /*
  **	Only infantry objects can be considered for civilian evacuation action.
  */
  if (candidate->What_Am_I() != RTTI_INFANTRY) {
    return false;
  }

  /*
  **	Working infantry object pointer.
  */
  const auto* inf = dynamic_cast<const InfantryClass*>(candidate);

  /*
  **	Certain infantry types will always be considered a civilian evacuation
  *candidate. These *	include the special one-time infantry that appear in
  *some missions.
  */
  if (*inf == INFANTRY_EINSTEIN || *inf == INFANTRY_GENERAL ||
      *inf == INFANTRY_DELPHI || *inf == INFANTRY_CHAN) {
    return true;
  }

  /*
  **	Consider Tanya to be part of the civilian evacuation logic if the
  *scenario is *	specially flagged for this.
  */
  if (TheScenario().evacuates_civilians() && *inf == INFANTRY_TANYA) {
    return true;
  }

  /*
  **	If the infantry is not a civilian, then it isn't allowed to be a
  *civilian evacuation.
  */
  if (!inf->Class->IsCivilian) {
    return false;
  }

  /*
  **	Technicians look like civilians, but are not considered a legal
  *evacuation candidate.
  */
  if (inf->IsTechnician) {
    return false;
  }

  /*
  **	All tests pass, so return the success of the infantry as a civilian
  *evacuation candidate.
  */
  return true;
}

// Allocates a new aircraft object from the free object pool.
// Marks the allocated object as active by setting its IsActive flag to true.
// Returns nullptr if no free objects are available in the pool.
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

AircraftClass::AircraftClass() { door() = game::Door(kDoorFrames); }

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
    : FootClass(RTTI_AIRCRAFT, TheObjectHeaps().aircraft().SlotIndexOf(this),
                house),
      Class(TheTypeHeaps().aircraft().ActiveAt(static_cast<int>(classid))),
      SecondaryFacing(PrimaryFacing) {
  door() = game::Door(kDoorFrames);
  /*
  **	For two shooters, clear out the second shot flag -- it will be set the
  *first time *	the object fires. For non two shooters, set the flag since it
  *will never be cleared *	and the second shot flag tells the system that
  *normal rearm times apply -- this is *	what is desired for non two
  *shooters.
  */
  IsSecondShot = !Class->Is_Two_Shooter();
  House->Tracking_Add(this);
  Ammo = Class->MaxAmmo;
  Height = kFlightLevel;
  Strength = Class->MaxStrength;
  NavCom = Target{};

  /*
  ** Keep count of the number of units created. Dont track cargo planes as they
  *are created
  ** automatically, not bought.
  */
  //	if (/*classid != AIRCRAFT_CARGO && */ Session.Type ==
  // GAME_INTERNET) {
  // House->AircraftTotals->Increment((int)classid);
  //	}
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (FootClass::Unlimbo(coord, dir)) {
    if (*this == AIRCRAFT_BADGER ||
        (Class->PrimaryWeapon != nullptr && Class->PrimaryWeapon->IsCamera)) {
      IsALoaner = true;
    }

    /*
    **	Ensure that the owning house knows about the
    **	new object.
    */
    House->AScan |= ScanBit(static_cast<int>(Class->Type));
    House->ActiveAScan |= ScanBit(static_cast<int>(Class->Type));

    /*
    **	Hack it so that aircraft that are both passenger and cargo carrying
    **	will carry passengers at the expense of ammo.
    */
    if (cargo().Is_Something_Attached()) {
      Ammo = 0;
      Passenger = true;
    }

    /*
    **	Forces the body of the helicopter to face the correct direction.
    */
    SecondaryFacing.SnapTo(dir);

    /*
    **	Start rotor animation.
    */
    if (!Class->IsFixedWing) {
      animation().SetFramesPerStage(1);
      animation().set_stage(0);
    }

    /*
    **	When starting at flight level, then give it speed. When landed
    **	then it must be stationary.
    */
    if (Height == kFlightLevel) {
      Set_Speed(0xFF);
    } else {
      Set_Speed(0);
    }
    return true;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Shape_Number -- Fetch the shape number to use for the
 *aircraft.              *
 *                                                                                             *
 *    This will determine what shape number to use for the aircraft in its
 *current state.      * The shape number can be used for drawing or determine
 *shape rectangle size.              *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the shape number to use for the aircraft body. *
 *                                                                                             *
 * WARNINGS:   Some aircraft, particularly helicopters, require other shapes
 *attached to it.   *
 *                                                                                             *
 * HISTORY: * 07/26/1996 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Shape_Number() const {
  int shapenum = 0;

  switch (Class->Rotation) {
    case 32:
      shapenum =
          base::At(BodyShape, game::BodyFrame32(SecondaryFacing.current()));
      break;

    case 16:
      shapenum = base::At(BodyShape, static_cast<base::ssize>(game::BodyFrame16(
                                         SecondaryFacing.current())) *
                                         2) /
                 2;
      break;

    default:
      break;
  }

  /*
  **	If there is a door on this aircraft (Chinook), then adjust the
  **	shape number to match the door open state.
  */
  if (!door().IsClosed()) {
    shapenum = Class->Rotation + door().Frame();
  }

  return shapenum;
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
                            WindowNumberType window) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  /*
  **	Verify the legality of the unit class.
  */
  const auto shapefile = Get_Image_Data();
  if (shapefile.empty()) {
    return;
  }

  const int shapenum = Shape_Number();

  /*
  **	Certain aircraft use algorithmic rotation for some stages. Set the
  **	rotation value accordingly. A rotation of Direction::kNorth means no
  * rotation at all.
  */
  game::Direction rotation = game::Direction::kNorth;
  if (Class->Rotation == 16) {
    rotation = game::Direction(
        base::At(Rotation16, SecondaryFacing.current().value()));
  }

  /*
  **	Helicopters that are flying have a "bobbing" effect.
  */
  int jitter = 0;
  if (Height == kFlightLevel && flight_.Get_Speed() < 3) {
    static const int _jitter[] = {0, 0, 0, 0, 1,  1,  1,  0,
                                  0, 0, 0, 0, -1, -1, -1, 0};
    jitter = base::At(_jitter, game::CurrentFrame() % 16);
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
  Techno_Draw_Object(view, shapefile, shapenum, x, y + jitter, window,
                     rotation);

  /*
  **	If this aircraft is equipped with rotor blades, then draw them at this
  *time.
  */
  if (Class->IsRotorEquipped) {
    Draw_Rotors(view, x, y + jitter, window);
  }

  /*
  **	This draws any overlay graphics on the aircraft.
  */
  FootClass::Draw_It(view, x, y - Lepton_To_Pixel(Height), window);
}

/***********************************************************************************************
 * AircraftClass::Draw_Rotors -- Draw rotor blades on the aircraft. *
 *                                                                                             *
 *    This routine will draw rotor blades on the aircraft. It is presumed that
 *the aircraft    * has already been drawn at the X and Y pixel coordinates
 *specified.                       *
 *                                                                                             *
 * INPUT:   x,y   -- The X and Y pixel coordinates to draw the rotor blades. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1996 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Draw_Rotors(PixelView& view, int x, int y,
                                WindowNumberType window) const {
  ShapeFlags flags = ShapeFlags::kCentered;
  int shapenum = 0;

  /*
  **	The rotor shape number depends on whether the helicopter is idling
  **	or not. A landed helicopter uses slow moving "idling" blades.
  */
  if (Height == 0) {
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
    auto yy = static_cast<int16_t>(y - Lepton_To_Pixel(Height));
    const game::Facing face = game::NearestFacing(SecondaryFacing.current());
    base::MovePoint(xx, yy,
                    static_cast<uint8_t>(SecondaryFacing.current().value()),
                    static_cast<int16_t>(_stretch.at(face)));
    CC_Draw_Shape(view, AircraftTypeClass::RRotorData, shapenum, xx, yy - 2,
                  window, flags, {}, DisplayClass::UnitShadow);

    base::MovePoint(
        xx, yy,
        static_cast<uint8_t>(
            (SecondaryFacing.current() + game::Direction::kSouth).value()),
        static_cast<int16_t>(_stretch.at(face) * 2));
    CC_Draw_Shape(view, AircraftTypeClass::LRotorData, shapenum, xx, yy - 2,
                  window, flags, {}, DisplayClass::UnitShadow);

  } else {
    /*
    **	Single rotor centered about shape.
    */
    CC_Draw_Shape(view, AircraftTypeClass::RRotorData, shapenum, x,
                  y - Lepton_To_Pixel(Height) - 2, window, flags, {},
                  DisplayClass::UnitShadow);
  }
}

/***********************************************************************************************
 * AircraftClass::Read_INI -- Reads aircraft object data from an INI file. *
 *                                                                                             *
 *    This routine is used to read the aircraft object data from the INI file
 *buffer           * specified. This is used by the scenario loader code to
 *interpret the INI file and        * create the specified objects therein. *
 *                                                                                             *
 * INPUT:   buffer   -- Pointer to the INI buffer. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1994 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Read_INI(engine::file::IniFile& ini) {
  for (const auto& [entry, value] : ini.Entries(INI_Name())) {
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
          Coordinate coord{};
          int strength = 0;
          game::Direction dir = game::Direction::kNorth;

          /*
          **	Read the raw data.
          */
          std::string_view token = tokens.Next();
          if (!token.empty()) {
            strength = base::ParseIntegerOr<int>(token, 0);
          } else {
            strength = 0;
          }

          token = tokens.Next();
          if (!token.empty()) {
            coord = Cell::FromIndex(base::ParseIntegerOr<int16_t>(token, 0))
                        .Center();
          } else {
            coord = Coordinate::NoPosition();
          }

          token = tokens.Next();
          if (!token.empty()) {
            dir = game::Direction(base::ParseIntegerOr<int>(token, 0));
          } else {
            dir = game::Direction::kNorth;
          }

          if (!TheMap().In_Radar(Cell::Containing(coord))) {
            base::DeletePooled(air);
          } else {
            air->Strength = static_cast<int16_t>(air->Class->MaxStrength *
                                                 Fixed(strength, 256));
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    if (TarCom != NavCom) {
      Assign_Destination(TarCom);
    }

    constexpr int kLookForTarget = 0;
    constexpr int kTakeOff = 1;
    constexpr int kFlyToTarget = 2;
    constexpr int kDropBombs = 3;
    constexpr int kRegroup = 4;
    switch (mission_state().step()) {
      /*
      **	Acquiring target stage.
      */
      case kLookForTarget:
        if (TarCom) {
          mission_state().set_step(kTakeOff);
          return 1;
        }
        if (Team == nullptr) {
          if (TheSession().Type != GAME_NORMAL) {
            Assign_Target(Greatest_Threat(THREAT_TIBERIUM));
          }
          if (!TarCom) {
            Assign_Target(Greatest_Threat(THREAT_NORMAL));
          }

          /*
          **	If there is no target, then this aircraft should just do its
          *normal thing.
          */
          if (!TarCom && Team == nullptr) {
            Enter_Idle_Mode();
          }
        }
        break;

      /*
      **	Make the aircraft take off from the airstrip.
      */
      case kTakeOff:
        /*
        **	If the aircraft is high enough to begin its mission, then do so.
        */
        if (Process_Take_Off()) {
          IsTakingOff = false;
          Set_Speed(0xFF);

          /*
          **	After takeoff is complete, break radio contact.
          */
          if (radio().InContact()/*KO && Map[Coord].Cell_Building() == Contact_With_Whom()*/) {
            Transmit_Message(RADIO_OVER_OUT);
          }

          mission_state().set_step(kFlyToTarget);
        }
        return 1;

      /*
      **	Homing in on target stage.
      */
      case kFlyToTarget:
        switch (Can_Fire(TarCom, 0)) {
          case game::FIRE_FACING:
            /*
            **	Catch the case where it is tightly circling the target. In that
            **	case, increase the delay so that it has a chance to fly away and
            **	break the circle cycle.
            */
            if (In_Range(TarCom, 0) || Passenger) {
              return kTicksPerSecond * 2;
            }
            if (!PrimaryFacing.IsRotating() && TarCom) {
              PrimaryFacing.set_desired(DirectionTo(TarCom));
            }
            break;

          case game::FIRE_AMMO:
            mission_state().set_step(kRegroup);
            break;

          case game::FIRE_CANT:
          case game::FIRE_ILLEGAL:
            if (mission_state().current() == MISSION_ATTACK) {
              mission_state().set_step(kRegroup);
            } else {
              mission_state().set_step(kLookForTarget);
            }
            break;

          case game::FIRE_OK:
            mission_state().set_step(kDropBombs);
            return 1;

          case game::FireErrorType::FIRE_REARM:
          case game::FireErrorType::FIRE_ROTATING:
          case game::FireErrorType::FIRE_MOVING:
          case game::FireErrorType::FIRE_RANGE:
          case game::FireErrorType::FIRE_CLOAKED:
          case game::FireErrorType::FIRE_BUSY:
          default:
            if (!PrimaryFacing.IsRotating() && TarCom) {
              PrimaryFacing.set_desired(DirectionTo(TarCom));
            }
            break;
        }
        return kTicksPerSecond / 2;

      /*
      **	Dropping a stream of bombs phase.
      */
      case kDropBombs: {
        Target targ = Target{};
        switch (Can_Fire(TarCom, 0)) {
          case game::FIRE_OK:
            targ = Target::FromCoordinate(
                Coord_Move(Center_Coord(), SecondaryFacing.current(),
                           static_cast<uint16_t>(Weapon_Range(0) - 0x0200)));
            if (Class->PrimaryWeapon != nullptr) {
              if (Class->PrimaryWeapon->IsCamera) {
                mission_state().set_step(kRegroup);
              } else {
                TheMap().at(TarCom.AsCell()).Incoming(Coord, true);
              }

              /*
              **	Force the target to be the actual target if this
              *aircraft is *	equipped with homing projectile.
              */
              if (Class->PrimaryWeapon->Bullet != nullptr &&
                  Class->PrimaryWeapon->Bullet->ROT > 0) {
                targ = TarCom;
              }
            }
            Fire_At(targ, 0);
            if (Class->Is_Two_Shooter()) {
              Fire_At(targ, 0);
            }
            return static_cast<int>(Arm.Remaining());

          case game::FIRE_RANGE:
          case game::FIRE_FACING:
            mission_state().set_step(kFlyToTarget);
            return kTicksPerSecond * 4;

          case game::FIRE_ILLEGAL:
            if (mission_state().current() == MISSION_ATTACK) {
              mission_state().set_step(kRegroup);
            } else {
              mission_state().set_step(kLookForTarget);
            }
            break;

          case game::FIRE_CANT:
            mission_state().set_step(kRegroup);
            break;

          case game::FIRE_AMMO:
            AttacksRemaining--;
            mission_state().set_step(kRegroup);
            break;

          case game::FireErrorType::FIRE_REARM:
          case game::FireErrorType::FIRE_ROTATING:
          case game::FireErrorType::FIRE_MOVING:
          case game::FireErrorType::FIRE_CLOAKED:
          case game::FireErrorType::FIRE_BUSY:
          default:
            break;
        }
        return 1;
      }

      /*
      **	Pull away to regroup for possibly another attack or a retreat.
      */
      case kRegroup:
        if (Ammo == 0) {
          AttacksRemaining = 0;
          if (Team != nullptr) {
            Team->Remove(this);
          }
          Enter_Idle_Mode();
        }

        if (mission_state().current() == MISSION_ATTACK ||
            (Class->PrimaryWeapon != nullptr &&
             Class->PrimaryWeapon->IsCamera) ||
            (!AttacksRemaining && !cargo().Is_Something_Attached())) {
          if (IsALoaner) {
            if (Team) {
              Team->Remove(this);
            }
            Assign_Mission(MISSION_RETREAT);
            Commence();
          } else {
            if (Team == nullptr) {
              Enter_Idle_Mode();
            }
          }
          Commence();
        } else {
          mission_state().set_step(kLookForTarget);
        }
        break;

      default:
        break;
    }
  } else {
    if (!Ammo) {
      if (Team) {
        Team->Remove(this);
      }
      Enter_Idle_Mode();
    } else {
      if (!TarCom) {
        if (TheSession().Type != GAME_NORMAL) {
          Assign_Target(Greatest_Threat(THREAT_TIBERIUM));
        }
        if (!TarCom) {
          Assign_Target(Greatest_Threat(THREAT_NORMAL));
        }
        if (!TarCom) {
          Enter_Idle_Mode();
          return 1;
        }
      }

      Assign_Mission(MISSION_ATTACK);
      return 1;
    }
  }
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  /*
  **	A Mission change can always occur if the aircraft is landed or flying.
  */
  if (!IsLanding && !IsTakingOff) {
    Commence();
  }

  /*
  **	Perform any base class AI processing. If during this process, the
  *aircraft was *	destroyed, then detect this and bail from this AI
  *routine early.
  */
  FootClass::AI();
  if (!IsActive) {
    return;
  }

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
  Rotation_AI();

  /*
  **	Handle any aircraft movement at this time.
  */
  Movement_AI();

  /*
  **	Any aircraft that is not in the ground layer must be redrawn. This is a
  **	performance hit, but there is no other choice. The cells under an
  *aircraft *	do not know if there is an aircraft above it. Thus, it cannot
  *flag the *	aircraft to redraw. As a consequence, all aircraft must redraw.
  */
  if (In_Which_Layer() != LAYER_GROUND) {
    Mark();
  }

  /*
  **	Perform sighting every so often as controlled by the sight timer.
  */
  if (IsOwnedByPlayer && Class->SightRange && SightTimer.IsFinished()) {
    Look();
    SightTimer.Set(kTicksPerSecond);
  }

  /*
  **	Handle landing and taking off logic. Helicopters are prime users of this
  *technique. The *	aircraft will either gain or lose altitude as
  *appropriate. As the aircraft transitions *	between flying level and ground
  *level, it will be moved into the appropriate render *	layer.
  */
  if (Landing_Takeoff_AI()) {
    return;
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
  if (Edge_Of_World_AI()) {
    return;
  }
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
std::span<const int16_t> AircraftClass::Overlap_List(bool redraw) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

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
                                  kRefreshEol};

  static const int16_t _listbadger[] = {-(MAP_CELL_W - 2),
                                        -(MAP_CELL_W - 1),
                                        -MAP_CELL_W,
                                        -(MAP_CELL_W + 1),
                                        -(MAP_CELL_W + 2),
                                        -2,
                                        -1,
                                        0,
                                        1,
                                        2,
                                        (MAP_CELL_W - 2),
                                        (MAP_CELL_W - 1),
                                        MAP_CELL_W,
                                        (MAP_CELL_W + 1),
                                        (MAP_CELL_W + 2),
                                        -((MAP_CELL_W * 2) - 2),
                                        -((MAP_CELL_W * 2) - 1),
                                        -(MAP_CELL_W * 2),
                                        -((MAP_CELL_W * 2) + 1),
                                        -((MAP_CELL_W * 2) + 2),
                                        -((MAP_CELL_W * 3) - 2),
                                        -((MAP_CELL_W * 3) - 1),
                                        -(MAP_CELL_W * 3),
                                        -((MAP_CELL_W * 3) + 1),
                                        -((MAP_CELL_W * 3) + 2),
                                        kRefreshEol};

  if (redraw || Height != 0) {
    if (*this == AIRCRAFT_BADGER) {
      return _listbadger;
    }
    return _list;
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    Assign_Target(NavCom);
    return Mission_Hunt();
  }
  constexpr int kSearchForLz = 0;
  constexpr int kFlyToLz = 1;
  constexpr int kLandOnLz = 2;
  constexpr int kUnloadPassengers = 3;
  constexpr int kTakeOff = 4;

  switch (mission_state().step()) {
    /*
    **	Search for an appropriate destination spot if one isn't already
    *assigned.
    */
    case kSearchForLz:
      if (Height == 0 && (NavCom || Coord == NavCom.AsCoordinate())) {
        mission_state().set_step(kUnloadPassengers);
      } else {
        if (!Is_LZ_Clear(NavCom)) {
          const FootClass* foot = cargo().Attached_Object();
          if (foot != nullptr && foot->Team &&
              foot->Team->type()->origin() != -1) {
            Assign_Destination(Target::FromCell(
                TheScenario().waypoint(foot->Team->type()->origin())));
          } else {
            Assign_Destination(New_LZ(Target::FromCell(
                TheScenario().waypoint(Scenario::kReinforcementWaypoint))));
            if (Team != nullptr) {
              Team->AssignMissionTarget(NavCom);
            }
          }
        } else {
          if (Height == kFlightLevel) {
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
        const int distance = Process_Fly_To(true, NavCom);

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
    } break;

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
              TheMap().at(Coord).Cell_Building() == Contact_With_Whom()) {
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
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (!target) {
    return false;
  }
  const Cell cell = target.AsCell();
  if (!TheMap().In_Radar(cell)) {
    return false;
  }

  /*
  **	If the requested landing location is occupied, then only consider that
  *location *	legal if the occupying object is in radio contact with the
  *aircraft. This presumes that *	the two objects know what they are
  *doing.
  */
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

  if (!TheMap().at(cell).Is_Clear_To_Move(SPEED_TRACK, false, false)) {
    return false;
  }

  return true;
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    if (Class->IsFixedWing && Height < kFlightLevel) {
      Height += 1;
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
      PrimaryFacing.set_desired(game::Direction(static_cast<int>(
          (static_cast<uint32_t>(House->Control.Edge) & 0x03U) << 6U)));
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
  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  // Priority order for trying adjacent cells when unloading passengers.
  static constexpr game::Facing
      kUnloadPriority[magic_enum::enum_count<game::Facing>()] = {
          game::Facing::kSouth,     game::Facing::kSouthWest,
          game::Facing::kSouthEast, game::Facing::kNorthWest,
          game::Facing::kNorthEast, game::Facing::kNorth,
          game::Facing::kWest,      game::Facing::kEast};

  /*
  **	Find a free cell to drop the unit off at.
  */
  for (const auto direction : kUnloadPriority) {
    const Cell adjacent = AdjacentCell(Cell::Containing(Coord), direction);
    // If the passenger can be placed on the map, then start it moving toward
    // the destination cell and establish radio contact with the transport.
    // This is used to make sure that the transport waits until the passenger
    // is clear before unloading the next passenger or taking off.
    if ((unit->Can_Enter_Cell(adjacent) == game::MOVE_OK) &&
        unit->Unlimbo(Coord, game::DirectionOf(direction))) {
      unit->Assign_Mission(MISSION_MOVE);
      unit->Assign_Destination(Target::FromCell(adjacent));
      if (Transmit_Message(RADIO_HELLO, unit) == RADIO_ROGER) {
        Transmit_Message(RADIO_UNLOAD);
      }
      return 1;
    }
  }

  return 0;
}

/***********************************************************************************************
 * AircraftClass::Paradrop_Cargo -- Drop a passenger by parachute. *
 *                                                                                             *
 *    Call this routine when a passenger needs to be dropped off by parachute.
 *One passenger   * is offloaded by a call to this routine. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the delay time that it is safe to wait before
 *processing any further  * paradrop actions. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/26/1996 JLB : Created. *
 *=============================================================================================*/
int AircraftClass::Paradrop_Cargo() {
  FootClass* passenger = cargo().Detach_Object();
  if (passenger) {
    if (!passenger->Paradrop(Center_Coord())) {
      cargo().Attach(passenger);
    } else {
      /*
      **	Play a sound effect of the parachute opening.
      */
      PlaySoundEffectAt(VOC_CHUTE1, Coord);

      if (Team != nullptr) {
        Team->Remove(passenger);
        if (passenger->House->IsHuman) {
          Assign_Mission(MISSION_GUARD);
        } else {
          Assign_Mission(MISSION_HUNT);
        }
      }
      //			Arm = Rearm_Delay(IsSecondShot);
      Arm.Set(0);
    }
  }
  return static_cast<int>(Arm.Remaining());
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  /*
  **	Passenger aircraft will actually paradrop their cargo instead of
  **	firing their weapon.
  */
  if (cargo().Is_Something_Attached()) {
    Paradrop_Cargo();
    return nullptr;
  }

  /*
  **	If the weapon is actually a camera, then perform the "snapshot" of the
  **	ground instead of normal weapon fire.
  */
  if (Class->PrimaryWeapon != nullptr && Class->PrimaryWeapon->IsCamera) {
    if (House->Is_Ally(ThePlayer())) {
      TheMap().Sight_From(Cell::Containing(Center_Coord()), 9, House, false);
    }
    Ammo = 0;
    Arm.Set(Rearm_Delay(IsSecondShot));
    return nullptr;
  }

  BulletClass* bullet = FootClass::Fire_At(target, which);

  /*
  **	Falling bullets move at a speed proportionate to the delivery craft.
  */
  if (bullet && bullet->Class->IsDropping) {
    bullet->flight().Set_Speed(40, game::kMphMediumSlow);  // TCTC To fix.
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
                                            TechnoClass* source, bool forced) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  game::ResultType res = game::RESULT_NONE;

  /*
  **	Flying aircraft take half damage.
  */
  if (Height) {
    damage /= 2;
  }

  /*
  **	Apply the damage to the aircraft.
  */
  res = FootClass::Take_Damage(damage, distance, warhead, source, forced);

  /*
  **	Special action is performed if the aircraft is killed -- the cargo is
  *destroyed *	as well.
  */
  switch (res) {
    case game::RESULT_DESTROYED:
      Kill_Cargo(source);
      Death_Announcement();
      base::NewPooled<AnimClass>(ANIM_FBALL1, Target_Coord());

      /*
      **	Parachute a survivor if possible.
      */
      if (Class->IsCrew && PercentChance(90) &&
          TheMap()
              .at(Center_Coord())
              .Is_Clear_To_Move(SPEED_FOOT, true, false)) {
        auto* infantry =
            base::NewPooled<InfantryClass>(INFANTRY_E1, House->Class->House);
        if ((infantry != nullptr) && (!infantry->Paradrop(Center_Coord()))) {
          base::DeletePooled(infantry);
        }
      }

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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    constexpr int kTakeOff = 0;
    constexpr int kFlyTowardTarget = 1;

    switch (mission_state().step()) {
      case kTakeOff:

        /*
        **	If the aircraft is high enough to begin its mission, then do so.
        */
        if (Process_Take_Off()) {
          IsTakingOff = false;
          Set_Speed(0xFF);

          /*
          **	After takeoff is complete, break radio contact.
          */
          if (radio().InContact() &&
              TheMap().at(Coord).Cell_Building() == Contact_With_Whom()) {
            Transmit_Message(RADIO_OVER_OUT);
          }

          mission_state().set_step(kFlyTowardTarget);
        }
        return 1;

      case kFlyTowardTarget: {
        PrimaryFacing.set_desired(DirectionTo(NavCom));
        const int distance = Distance(NavCom);

        if (distance < 0x00C0) {
          MissionType mission = MISSION_GUARD;

          if (!IsALoaner) {
            /*
            **	Normal aircraft try to find a good landing spot to rest.
            */
            TechnoClass* dock = Find_Docking_Bay(Class->Building, false);
            if (!Class->IsFixedWing) {
              int dist = 0x7FFFFFFF;
              if (dock) {
                dist = Distance(dock);
              }
              for (int index = 0; index < TheObjectHeaps().vessel().Count();
                   index++) {
                VesselClass* ship = TheObjectHeaps().vessel().ActiveAt(index);
                if (ship != nullptr && *ship == VESSEL_CARRIER &&
                    !ship->IsInLimbo && ship->IsActive &&
                    ship->House == House &&
                    ship->cargo().How_Many() < ship->Class->Max_Passengers()) {
                  if (Distance(ship) < dist || !dock) {
                    dock = ship;
                    dist = Distance(ship);
                  }
                  //				break;
                }
              }
            }
            Assign_Destination(Target{});
            if (dock && (Transmit_Message(RADIO_HELLO, dock) == RADIO_ROGER ||
                         dock->What_Am_I() == RTTI_VESSEL)) {
              mission = MISSION_ENTER;
              if (dock->What_Am_I() == RTTI_VESSEL) {
                Assign_Destination(dock->As_Target());
              }
            } else {
              Assign_Destination(Good_LZ());

              /*
              ** If this aircraft has nowhere else to go, meaning that
              ** there is no airfield available, then it has to crash.
              */
              if (NavCom.kind() == RTTI_CELL) {
                if (Process_Landing()) {
                  Strength = 1;
                  Destroy();
                  return 1;
                }
                return 500;
              }
              mission = MISSION_MOVE;
            }
            Assign_Mission(mission);
            Commence();
          } else {
            if (Team == nullptr) {
              Enter_Idle_Mode();
            }
          }
          return 1;
        }
      } break;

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
          if (Team != nullptr) {
            Team->AssignMissionTarget(NavCom);
          }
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
              TheMap().at(Coord).Cell_Building() == Contact_With_Whom()) {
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
        const int distance = Process_Fly_To(true, NavCom);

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

        //				SecondaryFacing.set_desired(ra::DirectionBetween(Fire_Coord(0),
        // NavCom.AsCoordinate()));
        SecondaryFacing.set_desired(DirectionTo(NavCom));

      } else {
        Assign_Destination(New_LZ(NavCom));
        if (Team != nullptr) {
          Team->AssignMissionTarget(NavCom);
        }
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
        if (Team != nullptr) {
          Team->AssignMissionTarget(NavCom);
        }
        mission_state().set_step(kTakeOff);
      }
      if (Process_Landing() && (mission_state().queued() == MISSION_NONE)) {
        Enter_Idle_Mode();
      }

      return 1;

    default:
      break;
  }

  return TheRules()
             .mission_control()
             .at(mission_state().current())
             .Normal_Delay() +
         RandomPick(0, 2);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  MissionType mission = MISSION_GUARD;
  if (Class->IsFixedWing) {
    if (In_Which_Layer() == LAYER_GROUND) {
      if (IsALoaner) {
        mission = MISSION_RETREAT;
      } else {
        Assign_Destination(Target{});
        Assign_Target(Target{});
        mission = MISSION_GUARD;
      }
    } else {
      /*
      **	If this transport is a loaner and part of a team, then remove it
      *from *	the team it is attached to.
      */
      if (((IsALoaner && House->IsHuman) || (!House->IsHuman && !Ammo)) &&
          (Team != nullptr && Team->HasEnteredMap())) {
        Team->Remove(this);
      }

      if (Team != nullptr) {
        return;
      }

      /*
      **	Weapon equipped helicopters that run out of ammo and were
      **	brought in as reinforcements will leave the map.
      */
      if (mission_state().current() != MISSION_ATTACK && IsALoaner &&
          Ammo == 0 && Class->PrimaryWeapon != nullptr) {
        mission = MISSION_HUNT;
      } else {
        if (!IsALoaner) {
          /*
          **	Normal aircraft try to find a good landing spot to rest.
          */
          BuildingClass* building = Find_Docking_Bay(Class->Building, false);
          Assign_Destination(Target{});
          if (building != nullptr &&
              Transmit_Message(RADIO_HELLO, building) == RADIO_ROGER) {
            if (Class->IsFixedWing) {
              mission_state().set_step(
                  0);  // BG - reset the mission status to avoid landing on
                       // the ground next to the airstrip
              if (IsLanding) {
                Process_Take_Off();
              }
            }
            mission = MISSION_ENTER;
          } else {
            mission = MISSION_RETREAT;
          }
        }
      }
    }

  } else {
    if (In_Which_Layer() == LAYER_GROUND) {
      if (IsALoaner) {
        if (cargo().Is_Something_Attached()) {
          /*
          **	In the case of a computer controlled helicopter that hold
          *passengers, *	don't unload when landing. Wait for specific
          *instructions from the *	controlling team.
          */
          if (Team != nullptr) {
            //					if (Team.Is_Valid() &&
            //! House->IsHuman) {
            mission = MISSION_GUARD;
          } else {
            mission = MISSION_UNLOAD;
          }
        } else {
          mission = MISSION_RETREAT;
        }
      } else {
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
        if (((IsALoaner && House->IsHuman) || (!House->IsHuman && !Ammo)) &&
            (Team != nullptr && Team->HasEnteredMap())) {
          Team->Remove(this);
        }

        if (Class->PrimaryWeapon != nullptr) {
          /*
          **	Weapon equipped helicopters that run out of ammo and were
          **	brought in as reinforcements will leave the map.
          */
          if (IsALoaner) {
            /*
            **	If it has no ammo, then break off of the team and leave the map.
            **	If it can fight, then give it fighting orders.
            */
            if (Ammo == 0) {
              if (Team != nullptr) {
                Team->Remove(this);
              }
              mission = MISSION_RETREAT;
            } else {
              if (Team == nullptr) {
                mission = MISSION_HUNT;
              }
            }

          } else {
            /*
            **	Normal aircraft try to find a good landing spot to rest.
            */
            TechnoClass* dock = Find_Docking_Bay(Class->Building, false);
            if (!Class->IsFixedWing) {
              int dist = 0x7FFFFFFF;
              if (dock) {
                dist = Distance(dock);
              }
              for (int index = 0; index < TheObjectHeaps().vessel().Count();
                   index++) {
                VesselClass* ship = TheObjectHeaps().vessel().ActiveAt(index);
                if (ship != nullptr && *ship == VESSEL_CARRIER &&
                    !ship->IsInLimbo && ship->IsActive &&
                    ship->House == House &&
                    ship->cargo().How_Many() < ship->Class->Max_Passengers() /* && !ship->radio().InContact()*/) {
                  if (Distance(ship) < dist || !dock) {
                    dock = ship;
                    dist = Distance(ship);
                  }
                  //				break;
                }
              }
            }
            Assign_Destination(Target{});
            if (dock && (Transmit_Message(RADIO_HELLO, dock) == RADIO_ROGER ||
                         dock->What_Am_I() == RTTI_VESSEL)) {
              mission = MISSION_ENTER;
              if (dock->What_Am_I() == RTTI_VESSEL) {
                Assign_Destination(dock->As_Target());
              }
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
 * WARNINGS:   Because the aircraft can move at a fast speed, the distance to
 *target value     * will probably never be zero. The likely case will be that
 *the aircraft          * overshoots the target. *
 *                                                                                             *
 * HISTORY: * 06/14/1995 JLB : Created. * 03/05/1996 JLB : Specifies destination
 *target value.                                      *
 *=============================================================================================*/
int AircraftClass::Process_Fly_To(bool slowdown, Target dest) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    slowdown = false;
  }

  Coordinate coord{};
  if (dest.kind() == RTTI_BUILDING) {
    coord = dest.AsBuilding()->Docking_Coord();
  } else {
    coord = dest.AsCoordinate();
  }
  int distance = Distance(coord);

  PrimaryFacing.set_desired(DirectionTo(coord));

  if (slowdown) {
    int speed = std::min(distance, 0x0300);
    speed = std::clamp(speed / 3, 0x0020, 0x00FF);
    if (Speed != speed) {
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
 *packet to be      * propagated to all connected machines. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Active_Click_With(ActionType action, ObjectClass* object) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  action = What_Action(object);

  switch (action) {
    case ACTION_NOMOVE:
      return;

    case ACTION_ENTER:
      Player_Assign_Mission(MISSION_ENTER, Target{}, object->As_Target());
      break;

    case ACTION_SELF:
      Player_Assign_Mission(MISSION_UNLOAD, Target{}, Target{});
      break;

    case ActionType::ACTION_NONE:
    case ActionType::ACTION_MOVE:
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
 *object to be     * propagated to all connected machines. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Active_Click_With(ActionType action, Cell cell) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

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
 *game frame.   * This is controlled by net/modem propagation delay. *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Player_Assign_Mission(MissionType mission, Target target,
                                          Target destination) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (TheGameState().allow_voice()) {
    if (mission == MISSION_ATTACK) {
      Response_Attack();
    } else {
      Response_Move();
    }
  }
  Queue_Mission(Target::Of(this), mission, target, destination);
}

/***********************************************************************************************
 * AircraftClass::What_Action -- Determines what action to perform. *
 *                                                                                             *
 *    This routine is used to determine what action will likely be performed if
 *the mouse      * were clicked over the object specified. The display system
 *calls this routine to         * control the mouse shape. *
 *                                                                                             *
 * INPUT:   target   -- Pointer to the object that the mouse is currently over.
 **
 *                                                                                             *
 * OUTPUT:  Returns with the action that will occur if the mouse were clicked
 *over the         * object specified. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/19/1995 JLB : Created. *
 *=============================================================================================*/
ActionType AircraftClass::What_Action(ObjectClass* target) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  ActionType action = FootClass::What_Action(target);

  if (action == ACTION_SELF && !cargo().How_Many()) {
    action = ACTION_NONE;
  }

  if (action == ACTION_ATTACK && Class->PrimaryWeapon == nullptr) {
    action = ACTION_NONE;
  }

  if (House->IsPlayerControl && House->Is_Ally(target) &&
      target->What_Am_I() == RTTI_BUILDING &&
      Transmit_Message(RADIO_CAN_LOAD, dynamic_cast<TechnoClass*>(target)) ==
          RADIO_ROGER) {
    action = ACTION_ENTER;
  }
  if (!Class->IsFixedWing && House->IsPlayerControl && House->Is_Ally(target) &&
      target->What_Am_I() == RTTI_VESSEL &&
      *dynamic_cast<const VesselClass*>(target) == VESSEL_CARRIER &&
      Transmit_Message(RADIO_CAN_LOAD, dynamic_cast<TechnoClass*>(target)) ==
          RADIO_ROGER) {
    action = ACTION_ENTER;
  }

  if (Class->IsFixedWing && action == ACTION_MOVE) {
    action = ACTION_NOMOVE;
  }

  if (action == ACTION_NONE) {
    action = What_Action(Cell::Containing(target->Center_Coord()));
  }

  /*
  **	Special return to friendly repair factory action.
  */
  if (House->IsPlayerControl && action == ACTION_SELECT &&
      target->What_Am_I() == RTTI_BUILDING) {
    const auto* building = dynamic_cast<const BuildingClass*>(target);
    if (building->Class->Type == STRUCT_REPAIR &&
        !building->radio().InContact() &&
        !building->cargo().Is_Something_Attached()) {
      action = ACTION_ENTER;
    }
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  ActionType action = FootClass::What_Action(cell);

  if (action == ACTION_MOVE && TheSession().Type == GAME_NORMAL &&
      !TheMap().at(cell).IsVisible) {
    action = ACTION_NOMOVE;
  }

  if (action == ACTION_ATTACK && Class->PrimaryWeapon == nullptr) {
    action = ACTION_NONE;
  }

  if (Class->IsFixedWing && action == ACTION_MOVE) {
    action = ACTION_NOMOVE;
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
 * HISTORY: * 06/19/1995 JLB : Created. * 03/04/1996 JLB : Fixed wing aircraft
 *always face down the runway.                         *
 *=============================================================================================*/
game::Direction AircraftClass::Pose_Dir() const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (*this == AIRCRAFT_TRANSPORT) {
    return game::Direction::kNorth;
  }
  if (Class->IsFixedWing) {
    return game::Direction::kEast;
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
 * HISTORY: * 06/19/1995 JLB : Created. * 09/22/1995 JLB : Fixes brain dead
 *helicopter for Nod scen #7.                             *
 *=============================================================================================*/
int AircraftClass::Mission_Attack() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Class->IsFixedWing) {
    return Mission_Hunt();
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
              TheMap().at(Coord).Cell_Building() == Contact_With_Whom()) {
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

        const int distance = Process_Fly_To(true, NavCom);

        if (distance < 0x0200) {
          SecondaryFacing.set_desired(DirectionTo(TarCom));

          if (distance < 0x0010) {
            mission_state().set_step(kFireAtTarget);
            Assign_Destination(Target{});
          }
        } else {
          SecondaryFacing.set_desired(
              ra::DirectionBetween(Fire_Coord(0), NavCom.AsCoordinate()));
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

        case game::FIRE_REARM:
        case game::FIRE_FACING:
          break;

        case game::FireErrorType::FIRE_AMMO:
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
            mission_state().set_step(TheRules().IsCurleyShuffle
                                         ? kPickAttackLocation
                                         : kFireAtTarget);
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
            if (!In_Range(TarCom)) {
              mission_state().set_step(kPickAttackLocation);
            } else {
              mission_state().set_step(TheRules().IsCurleyShuffle
                                           ? kPickAttackLocation
                                           : kFireAtTarget);
            }
          }
          break;
      }
      break;

    /*
    **	Fly back to landing spot.
    */
    case kReturnToBase:
      /*
      **	Break off of firing at the target if there is no more
      **	point in attacking it this mission. The player will
      **	reassign a target for the next mission.
      */
      if (!Ammo && (IsALoaner || House->IsHuman)) {
        Assign_Target(Target{});
      }
      Assign_Destination(Target{});
      Enter_Idle_Mode();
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (oldlz && (!Is_LZ_Clear(oldlz) || !Cell_Seems_Ok(oldlz.AsCell()))) {
    const Coordinate coord = oldlz.AsCoordinate();

    /*
    **	Scan outward in a series of concentric rings up to certain distance
    **	in cells.
    */
    for (int radius = 0;
         radius < TheRules().LZScanRadius / game::kCellWidthLeptons; radius++) {
      const game::Facing modifier =
          RandomPick(game::Facing::kNorth, game::Facing::kNorthWest);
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
          const Target newtarget = Target::FromCell(newcell);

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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  switch (message) {
    case RADIO_PREPARED:
      if (TarCom) {
        return RADIO_NEGATIVE;
      }
      if ((Height == 0 && Ammo == Class->MaxAmmo) || (Height > 0 && Ammo > 0)) {
        return RADIO_ROGER;
      }
      return RADIO_NEGATIVE;

    /*
    **	Something disastrous has happened to the object in contact with. Fall
    *back *	and regroup. This means that any landing process is immediately
    *aborted.
    */
    case RADIO_RUN_AWAY:
      if (IsLanding) {
        IsLanding = false;
        IsTakingOff = true;
      }
      if (Class->IsFixedWing) {
        Assign_Destination(Good_LZ());
        if (!NavCom) {
          Assign_Mission(MISSION_RETREAT);
        } else {
          Assign_Mission(MISSION_MOVE);
        }
      } else {
        Scatter(Coordinate{}, true);
      }
      break;

    /*
    **	The ground control requests that this specified landing spot be used.
    */
    case RADIO_MOVE_HERE:
      FootClass::Receive_Message(from, message, param);
      if (Target::FromPacked(param).kind() == RTTI_BUILDING) {
        if (Transmit_Message(RADIO_CAN_LOAD,
                             Target::FromPacked(param).AsTechno()) !=
            RADIO_ROGER) {
          return RADIO_NEGATIVE;
        }
        Assign_Mission(MISSION_ENTER);
        Assign_Destination(Target::FromPacked(param));
      } else {
        Assign_Mission(MISSION_MOVE);
        Assign_Destination(Target::FromPacked(param));
      }
      Commence();
      return RADIO_ROGER;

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
      if (Counts_As_Civ_Evac(from)) {
        Assign_Mission(MISSION_RETREAT);
      }
      return RADIO_ATTACH;

    /*
    **	Docking maintenance message received. Check to see if new orders should
    *be given *	to the impatient unit.
    */
    case RADIO_DOCKING:
      if (Class->Max_Passengers() > 0 &&
          cargo().How_Many() < Class->Max_Passengers()) {
        FootClass::Receive_Message(from, message, param);

        if (!IsTethered && !IsLanding && !IsTakingOff && Height == 0) {
          door().Open(kDoorRate);

          /*
          **	If the potential passenger needs someplace to go, then figure
          *out a good *	spot and tell it to go.
          */
          if (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER) {
            Cell cell{};
            /*Direction dir =*/Desired_Load_Dir(from, cell);

            /*
            **	If no adjacent free cells are detected, then passenger loading
            **	cannot occur. Break radio contact.
            */
            if (cell.index() == 0) {
              Transmit_Message(RADIO_OVER_OUT, from);
            } else {
              param = Target::FromCell(cell).packed();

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
      if (Class->Max_Passengers() == 0 || from == nullptr ||
          !House->Is_Ally(from->Owner())) {
        return RADIO_STATIC;
      }
      if (/*!radio().InContact() &&*/ cargo().How_Many() <
          Class->Max_Passengers()) {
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
    case RadioMessageType::RADIO_CANT:
    case RadioMessageType::RADIO_ALL_DONE:
    case RadioMessageType::RADIO_NEED_REPAIR:
    case RadioMessageType::RADIO_ON_DEPOT:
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  const Cell center = Cell::Containing(Center_Coord());
  for (int sweep = static_cast<int>(game::Facing::kNorth);
       sweep < static_cast<int>(game::Facing::kSouth); sweep++) {
    moveto = AdjacentCell(center, game::Facing::kSouth + sweep);
    if (TheMap().In_Radar(moveto) &&
        (Cell::Containing(object->Center_Coord()) == moveto ||
         TheMap().at(moveto).Is_Clear_To_Move(SPEED_FOOT, false, false))) {
      return game::Direction::kNorth;
    }

    moveto = AdjacentCell(center, game::Facing::kSouth - sweep);
    if (TheMap().In_Radar(moveto) &&
        (Cell::Containing(object->Center_Coord()) == moveto ||
         TheMap().at(moveto).Is_Clear_To_Move(SPEED_FOOT, false, false))) {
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  IsLanding = false;
  IsTakingOff = true;

  if (Class->IsFixedWing) {
    Set_Speed(0xFF);
    if (Height == kFlightLevel) {
      return true;
    }

  } else {
    switch (Height) {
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
 * HISTORY: * 06/12/1995 JLB : Created. * 03/04/1996 JLB : Handles fixed wing
 *aircraft.                                             *
 *=============================================================================================*/
bool AircraftClass::Process_Landing() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  IsTakingOff = false;
  IsLanding = true;

  if (Class->IsFixedWing) {
    const int distance = Distance(NavCom);

    if (distance > 0x0100) {
      SecondaryFacing.set_desired(
          ra::DirectionBetween(Fire_Coord(0), NavCom.AsCoordinate()));
    }

    if (Height == 0) {
      Set_Speed(0);
      IsLanding = false;
      return true;
    }
    //				if (distance*2 > Class->LandingSpeed) {
    //					Set_Speed(Class->LandingSpeed);
    //				} else {
    //					Set_Speed(distance/2);
    //				}

    Set_Speed(Class->LandingSpeed / House->AirspeedBias);

  } else {
    switch (Height) {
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
                                             game::Facing /*from*/) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (!TheMap().In_Radar(cell)) {
    return game::MOVE_NO;
  }

  const CellClass* cellptr = &TheMap().at(cell);

  const ObjectClass* occupier = cellptr->Cell_Occupier();

  if ((occupier == nullptr || !occupier->Is_Techno() ||
       dynamic_cast<const TechnoClass*>(occupier)->House->Is_Ally(House) ||
       (dynamic_cast<const TechnoClass*>(occupier)->Cloak != game::CLOAKED &&
        TheWorld().scenario_init() == 0 &&
        (occupier->What_Am_I() != RTTI_BUILDING ||
         !dynamic_cast<const BuildingClass*>(occupier)->Class->IsInvisible))) &&
      !cellptr->Is_Clear_To_Move(SPEED_TRACK, false, false)) {
    return game::MOVE_NO;
  }

  if (TheSession().Type == GAME_NORMAL && IsOwnedByPlayer &&
      !cellptr->IsMapped) {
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
 *ring scan.                                           * 11/02/1996 JLB : Bias
 *fire position to get closer to moving objects.                      *
 *=============================================================================================*/
Target AircraftClass::Good_Fire_Location(Target target) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (target) {
    const int range = Weapon_Range(0);
    const Coordinate tcoord = target.AsCoordinate();
    Cell bestcell{};
    Cell best2cell{};
    int bestval = -1;
    int best2val = -1;

    /*
    **	Try to get closer to a target that is moving.
    */
    Coordinate altcoord{};
    if (target.is_object() && target.AsObject()->Is_Foot()) {
      const Target alttarg =
          dynamic_cast<FootClass*>(target.AsObject())->NavCom;
      if (alttarg) {
        altcoord = alttarg.AsCoordinate();
      }
    }

    for (int r = range - 0x0100; r > 0x0100; r -= 0x0100) {
      for (int face = 0; face < 255; face += 16) {
        const Coordinate newcoord =
            Coord_Move(tcoord, game::Direction(face), static_cast<uint16_t>(r));
        const Cell newcell = Cell::Containing(newcoord);

        if (TheMap().In_Radar(newcell) &&
            (TheSession().Type != GAME_NORMAL ||
             TheMap().at(newcell).IsVisible) &&
            Cell_Seems_Ok(newcell, true)) {
          int dist = 0;
          if (altcoord) {
            dist = ra::Distance(newcoord, altcoord);
          } else {
            dist = Distance(newcoord);
          }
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
      if (PercentChance(50)) {
        return Target::FromCell(bestcell);
      }
      return Target::FromCell(best2cell);
    }
  }
  return Target{};
}

/***********************************************************************************************
 * AircraftClass::Cell_Seems_Ok -- Checks to see if a cell is good to enter. *
 *                                                                                             *
 *    This routine examines the navigation computers of other aircraft in order
 *to see if the  * specified cell is safe to fly to. The intent of this routine
 *is to avoid unnecessary     * mid-air collisions. *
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  /*
  **	Make sure that no other aircraft are heading to the selected location.
  *If they *	are, then don't consider the location as valid.
  */
  const Target astarget = Target::FromCell(cell);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  int retval = 0;

  if (Class->Max_Passengers() > 0) {
    retval = cargo().How_Many();
  } else {
    if (Ammo) {
      retval = Class->Max_Pips() * Fixed(Ammo, Class->MaxAmmo);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  constexpr int kInitial = 0;
  constexpr int kTakeoff = 1;
  constexpr int kAltitude = 2;
  constexpr int kStack = 3;
  constexpr int kDownwind = 4;
  constexpr int kCrosswind = 5;
  constexpr int kTravel = 6;
  constexpr int kLanding = 7;

  /*
  **	Verify that it has a valid NavCom. If it doesn't then request one from
  *the *	building this building is trying to land upon. If that fails,
  *then enter *	idle mode.
  */
  if ((!NavCom && In_Which_Layer() != LAYER_GROUND) &&
      (Transmit_Message(RADIO_DOCKING) != RADIO_ROGER)) {
    Enter_Idle_Mode();
    return 1;
  }

  switch (mission_state().step()) {
    case kInitial:
      if (Height < kFlightLevel || IsLanding) {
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
            TheMap().at(Coord).Cell_Building() == Contact_With_Whom()) {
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
        if (!NavCom) {
          Transmit_Message(RADIO_DOCKING);
          if (!NavCom) {
            Enter_Idle_Mode();
            return 1;
          }
        }
        mission_state().set_step(kStack);
      } else {
        TechnoClass* tech = NavCom.AsTechno();
        if (tech && Transmit_Message(RADIO_CAN_LOAD, tech) == RADIO_ROGER) {
          Transmit_Message(RADIO_HELLO, tech);
          Transmit_Message(RADIO_DOCKING);
          mission_state().set_step(kStack);
        } else if (tech == nullptr || tech->What_Am_I() != RTTI_VESSEL) {
          // Reached when there is no NavCom object at all, or when the one
          // there is refused the dock request. Only a vessel is left alone to
          // be approached again; anything else means the order is dead.
          Assign_Destination(Target{});
          Enter_Idle_Mode();
        }
      }
      break;

    case kStack:
      if (Class->IsFixedWing) {
        Target togo = Target{};

        const BuildingClass* building = NavCom.AsBuilding();
        if (building) {
          togo = Target::FromCell(building->Check_Point(CHECK_STACK));
        } else {
          togo = NavCom;
        }

        const int distance = Process_Fly_To(true, togo);
        if (distance < 0x0080) {
          mission_state().set_step(kDownwind);
        }
      } else {
        mission_state().set_step(kDownwind);
      }
      break;

    case kDownwind:
      if (Class->IsFixedWing) {
        Target togo = Target{};

        Set_Speed(200);
        const BuildingClass* building = NavCom.AsBuilding();
        if (building) {
          togo = Target::FromCell(building->Check_Point(CHECK_DOWNWIND));
        } else {
          togo = NavCom;
        }

        const int distance = Process_Fly_To(true, togo);
        if (distance < 0x0080) {
          mission_state().set_step(kCrosswind);
        }
      } else {
        mission_state().set_step(kCrosswind);
      }
      break;

    case kCrosswind:
      if (Class->IsFixedWing) {
        Target togo = Target{};

        Set_Speed(140);
        const BuildingClass* building = NavCom.AsBuilding();
        if (building) {
          togo = Target::FromCell(building->Check_Point(CHECK_CROSSWIND));
        } else {
          togo = NavCom;
        }

        const int distance = Process_Fly_To(true, togo);
        if (distance < 0x0080) {
          mission_state().set_step(kTravel);
        }
      } else {
        mission_state().set_step(kTravel);
      }
      break;

    case kTravel:
      Transmit_Message(RADIO_DOCKING);
      if (!radio().InContact() && NavCom.kind() != RTTI_VESSEL) {
        Assign_Destination(Target{});
        Enter_Idle_Mode();
      } else {
        const int distance = Process_Fly_To(true, NavCom);

        if (Class->IsFixedWing) {
          if (distance < 0x0400) {
            mission_state().set_step(kLanding);
          }
          return 1;
        }
        if (distance < 0x0080) {
          if (TarCom) {
            SecondaryFacing.set_desired(DirectionTo(TarCom));
          } else {
            SecondaryFacing.set_desired(Pose_Dir());
          }

          if (NavCom.kind() == RTTI_VESSEL && !radio().InContact()) {
            Enter_Idle_Mode();
            break;
          }
          if (distance < 0x0010) {
            mission_state().set_step(kLanding);
            if (NavCom.kind() == RTTI_VESSEL && NavCom.AsVessel()->NavCom) {
              mission_state().set_step(kTravel);
            }
          }
          break;
        }
        SecondaryFacing.set_desired(DirectionTo(NavCom));
        return 3;
      }
      break;

    case kLanding:
      if (IsTakingOff && !Class->IsFixedWing) {
        Assign_Destination(Target{});
        Enter_Idle_Mode();
      }
      // If we were trying to land on a carrier and it moved, take off again
      if (NavCom.AsVessel() && !radio().InContact()) {
        mission_state().set_step(kInitial);
        break;
      }
      if (Process_Landing()) {
        switch (Transmit_Message(RADIO_IM_IN)) {
          case RADIO_ROGER:
            Assign_Mission(MISSION_GUARD);
            break;

          case RADIO_ATTACH:
            if (Contact_With_Whom()->What_Am_I() != RTTI_VESSEL) {
              Limbo();
            }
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
          case RadioMessageType::RADIO_CANT:
          case RadioMessageType::RADIO_ALL_DONE:
          case RadioMessageType::RADIO_NEED_REPAIR:
          case RadioMessageType::RADIO_ON_DEPOT:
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
 * AircraftClass::Good_LZ -- Locates a good spot to land. *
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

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
      if (*building == Class->Building) {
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
    return Target::FromCell(bestcell);
  }

  /*
  **	No good location was found. Just try to land here.
  */
  return Target::FromCell(Cell::Containing(Coord));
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  FootClass::Set_Speed(speed);

  const int sp = std::min(Class->MaxSpeed * SpeedBias * House->AirspeedBias,
                          game::kMphLightSpeed);
  flight_.Set_Speed(speed, sp);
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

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
    **	Remove this member from any team it may be associated with. This must
    *occur at the *	top most level of the inheritance hierarchy because it
    *may call virtual functions.
    */
    if (Team) {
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

    AircraftClass::Limbo();
    Class = nullptr;
  }
  ID = -1;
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
void AircraftClass::Scatter(Coordinate /*unused*/, bool /*forced*/,
                            bool /*nokidding*/) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  /*
  **	Certain missions prevent scattering regardless of whether it would be
  **	a good idea or not.
  */
  if (!TheRules().mission_control().at(mission_state().current()).IsScatter) {
    return;
  }

  /*
  **	Fixed wing aircraft never scatter.
  */
  if (Class->IsFixedWing) {
    return;
  }

  if (IsLanding || Height == 0) {
    IsLanding = false;
    IsTakingOff = true;
  }
  Enter_Idle_Mode();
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
 * HISTORY: * 07/18/1995 JLB : Created. * 10/10/1995 JLB : Hunts for harvesters
 *that are unescorted.                                *
 *=============================================================================================*/
int AircraftClass::Mission_Guard() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Height == kFlightLevel) {
    /*
    **	If part of a team, then do nothing, since the team
    **	handler will take care of giving this aircraft a
    **	mission.
    */
    if (Team) {
      if (NavCom) {
        Assign_Mission(MISSION_MOVE);
      }
      return TheRules()
          .mission_control()
          .at(mission_state().current())
          .Normal_Delay();
    }

    if (Class->PrimaryWeapon == nullptr) {
      Assign_Destination(Target::FromCell(Cell::Containing(Coord)));
      Assign_Mission(MISSION_MOVE);
    } else {
      if (Team == nullptr) {
        Enter_Idle_Mode();
      }
    }
    return 1;
  }
  if (House->IsHuman) {
    return TheRules()
        .mission_control()
        .at(mission_state().current())
        .Normal_Delay();
  }

  /*
  **	If the aircraft is very badly damaged, then it will search for a
  **	repair bay first.
  */
  if (House->Available_Money() >= 100 &&
      Health_Ratio() <= TheRules().ConditionYellow) {
    if (!radio().InContact() ||
        (Height == 0 && (Contact_With_Whom()->What_Am_I() != RTTI_BUILDING ||
                         *dynamic_cast<BuildingClass*>(Contact_With_Whom()) !=
                             STRUCT_REPAIR))) {
      const BuildingClass* building = Find_Docking_Bay(STRUCT_REPAIR, true);
      if (building != nullptr) {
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
  if ((Ammo == 0 && Is_Weapon_Equipped()) && (!radio().InContact())) {
    const TechnoClass* dock = Find_Docking_Bay(STRUCT_HELIPAD, false);
    if (!Class->IsFixedWing) {
      int dist = 0x7FFFFFFF;
      if (dock) {
        dist = Distance(dock);
      }
      for (int index = 0; index < TheObjectHeaps().vessel().Count(); index++) {
        VesselClass* ship = TheObjectHeaps().vessel().ActiveAt(index);
        if (ship != nullptr && *ship == VESSEL_CARRIER && !ship->IsInLimbo &&
            ship->IsActive && ship->House == House &&
            ship->cargo().How_Many() < ship->Class->Max_Passengers()) {
          if (Distance(ship) < dist || !dock) {
            dock = ship;
            dist = Distance(ship);
          }
          //				break;
        }
      }
    }
    if (dock != nullptr) {
      Assign_Destination(dock->As_Target());
      Assign_Target(Target{});
      Assign_Mission(MISSION_ENTER);
      return 1;
    }
  }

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
  if (!Is_Weapon_Equipped()) {
    return kTicksPerSecond * 3;
  }

  /*
  **	Computer controlled helicopters will defend themselves by bouncing
  *around *	and looking for a free helipad.
  */
  if (Height == 0 && !radio().InContact()) {
    Scatter(Coordinate{}, true);
    return kTicksPerSecond * 3;
  }

  /*
  **	Perform a special check to hunt for harvesters that are outside of the
  *protective *	shield of their base.
  */
  if (House->State != STATE_ATTACKED) {
    const Target target = House->Find_Juicy_Target(Coord);

    if (target) {
      Assign_Target(target);
      Assign_Mission(MISSION_ATTACK);
    }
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Height == kFlightLevel) {
    if (Team == nullptr) {
      Enter_Idle_Mode();
    }
    return 1;
  }
  if (House->IsHuman) {
    return kTicksPerSecond;
  }

  if (Height == 0 && !radio().InContact()) {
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  static const VocType _response[] = {VOC_AFFIRM, VOC_ACKNOWL};
  const VocType response =
      base::At(_response, LocalRandomPick<int>(0, std::ssize(_response) - 1));
  if (TheGameState().allow_voice()) {
    PlaySoundEffect(response, Fixed(1), -(ID + 1));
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  static const VocType _response[] = {VOC_ACKNOWL, VOC_AFFIRM};
  const VocType response =
      base::At(_response, LocalRandomPick<int>(0, std::ssize(_response) - 1));
  if (TheGameState().allow_voice()) {
    PlaySoundEffect(response, Fixed(1), -(ID + 1));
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
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  static const VocType _response[] = {VOC_VEHIC,  VOC_REPORT, VOC_YESSIR,
                                      VOC_YESSIR, VOC_YESSIR, VOC_AWAIT};
  const VocType response =
      base::At(_response, LocalRandomPick<int>(0, std::ssize(_response) - 1));
  if (TheGameState().allow_voice()) {
    PlaySoundEffect(response, Fixed(1), -(ID + 1));
  }
}

/***********************************************************************************************
 * AircraftClass::Can_Fire -- Checks to see if the aircraft can fire. *
 *                                                                                             *
 *    This routine is used to determine if the aircraft can fire its weapon at
 *the target      * specified. If it cannot, then the reason why is returned. *
 *                                                                                             *
 * INPUT:   target   -- The target that the aircraft might fire upon. *
 *                                                                                             *
 *          which    -- The weapon that will be used to fire. *
 *                                                                                             *
 * OUTPUT:  Returns with the reason why it can't fire or with FIRE_OK. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/05/1996 JLB : Created. * 07/11/1996 JLB : Fixed for camera
 *carrying aircraft.                                      *
 *=============================================================================================*/
game::FireErrorType AircraftClass::Can_Fire(Target target, int which) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().aircraft(), this);
  DCHECK(IsActive);

  if (Passenger && !cargo().Is_Something_Attached()) {
    return game::FIRE_AMMO;
  }

  const bool camera =
      Class->PrimaryWeapon != nullptr && Class->PrimaryWeapon->IsCamera;
  const bool fudge = Passenger || (Class->PrimaryWeapon != nullptr &&
                                   Class->PrimaryWeapon->Bullet != nullptr &&
                                   Class->PrimaryWeapon->Bullet->IsParachuted);

  if (fudge && !camera && !Ammo && !Passenger) {
    return game::FIRE_AMMO;
  }

  /*
  **	Passenger aircraft that wish to 'fire' actually are requesting to
  **	paradrop or 'throw out' the cargo. This is always allowed if the terrain
  *under the *	aircraft is generally clear.
  */
  if (camera || (fudge && Passenger && cargo().Is_Something_Attached())) {
    if (Arm.HasTimeLeft()) {
      return game::FIRE_REARM;
    }

    if (Distance(target) < (camera ? 0x0380 : 0x0200) &&
        TheMap().In_Radar(Cell::Containing(Center_Coord()))) {
      //		if (Distance(target) < (camera ? 0x0380 : 0x0280) &&
      // Map.In_Radar(Cell::Containing(Center_Coord()))) {
      return game::FIRE_OK;
    }
    return game::FIRE_RANGE;
  }

  const game::FireErrorType canfire = FootClass::Can_Fire(target, which);

  /*
  **	Double check to make sure that the facing is roughly toward
  **	the target. If the difference is too great, then firing is
  **	temporarily postponed.
  */
  if ((canfire == game::FIRE_OK) && Class->IsFixedWing) {
    const int diff =
        game::ShortestTurn(PrimaryFacing.current(), DirectionTo(TarCom));
    if (std::abs(diff) > (fudge ? 16 : 8)) {
      return game::FIRE_FACING;
    }
  }

  return canfire;
}

/***********************************************************************************************
 * AircraftClass::Landing_Takeoff_AI -- Handle aircraft take off and landing
 *processing.       *
 *                                                                                             *
 *    This routine handles the tricky maneuver of taking off and landing. The
 *process of       * landing is not entirely safe and thus the aircraft may be
 *destroyed as a consequence.    *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the aircraft destroyed by this process? *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per aircraft per game logic loop. Be
 *sure to        * examine the return value and if true, abort all further
 *processing of this      * aircraft since it is now dead. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Landing_Takeoff_AI() {
  /*
  **	Handle landing and taking off logic. Helicopters are prime users of this
  *technique. The *	aircraft will either gain or lose altitude as
  *appropriate. As the aircraft transitions *	between flying level and ground
  *level, it will be moved into the appropriate render *	layer.
  */
  if (door().IsClosed() && (IsLanding || IsTakingOff)) {
    const LayerType layer = In_Which_Layer();

    if (IsLanding) {
      Mark(MARK_UP);
      if (Height) {
        Height -= Pixel_To_Lepton(1);
      }
      if (Height <= 0) {
        Height = 0;
        IsLanding = false;
        Set_Speed(0);

        /*
        **	If the NavCom now equals the destination, then clear out the
        *NavCom.
        */
        if (Cell::Containing(Center_Coord()) == NavCom.AsCell()) {
          Assign_Destination(Target{});
        }

        /*
        ** If a fixed-wing aircraft just landed on the ground, blow him up
        */
        if (Class->IsFixedWing && mission_state().current() != MISSION_ENTER) {
          Strength = 1;

          MapEditClass::Remove(this, layer);
          Destroy();
          return true;
        }

        if ((NavCom && NavCom.AsTechno() == Contact_With_Whom()) &&
            (radio().InContact() &&
             Transmit_Message(RADIO_IM_IN) != RADIO_ROGER)) {
          Scatter(Coordinate{}, true);
        }
      }
      Mark(MARK_DOWN);
    }
    if (IsTakingOff) {
      Mark(MARK_UP);
      //			Map.Remove(this, layer);
      Height += Pixel_To_Lepton(1);
      if (Height >= kFlightLevel) {
        Height = kFlightLevel;
        IsTakingOff = false;
      }
      //			Map.Submit(this, In_Which_Layer());
      Mark(MARK_DOWN);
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
      if ((In_Which_Layer() == LAYER_GROUND && !IsTakingOff &&
           !Class->IsFixedWing) &&
          (!Is_LZ_Clear(Target::FromCell(Cell::Containing(Coord))))) {
        IsTakingOff = true;
        Mark(MARK_UP);
        Height += Pixel_To_Lepton(1);
        Mark(MARK_DOWN);
        ok = false;
      }

      if (ok) {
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
          Look();
          //					Map.Sight_From(Cell::Containing(Coord),
          // 1, House, false);
        } else {
          Transmit_Message(RADIO_UNTETHER);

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
  return false;
}

/***********************************************************************************************
 * AircraftClass::Edge_Of_World_AI -- Detect if aircraft has exited the map. *
 *                                                                                             *
 *    Certain aircraft will be eliminated when they leave the edge of the world
 *presumably     * after completing their mission. An exception is for aircraft
 *that have been newly        * created as reinforcements and have not yet
 *completed their mission.                      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the aircraft deleted by this routine? *
 *                                                                                             *
 * WARNINGS:   Be sure to call this routine only once per aircraft per game
 *logic loop. If     * the return value is true, then abort any further
 *processing of this aircraft    * since it has been eliminated. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Edge_Of_World_AI() {
  if (!TheMap().In_Radar(Cell::Containing(Coord))) {
    if (mission_state().current() == MISSION_RETREAT /*|| (*this == AIRCRAFT_CARGO && !cargo().Is_Something_Attached())*/) {
      /*
      **	Check to see if there are any civilians aboard. If so, then flag
      *the house *	that the civilian evacuation trigger event has been
      *fulfilled.
      */
      while (cargo().Is_Something_Attached()) {
        const FootClass* obj = cargo().Detach_Object();

        /*
        **	Flag the owning house that civ evacuation has occurred.
        */
        if (Counts_As_Civ_Evac(obj)) {
          obj->House->IsCivEvacuated = true;
        }

        if (obj->Team != nullptr) {
          obj->Team->NoteMemberLeftMap();
        }

#ifdef OLD
        /*
        **	Transport planes that leave can only be because they carry
        *purchased *	equipment and must be have their cost refunded.
        */
        if (*this == AIRCRAFT_CARGO) {
          House->Refund_Money(obj->Class_Of().Cost_Of());
        }
#endif
        base::DeletePooled(obj);
      }
      if (Team != nullptr) {
        Team->NoteMemberLeftMap();
      }
      Stun();
      delete this;
      return true;
    }
  } else {
    IsLocked = true;
  }
  return false;
}

/***********************************************************************************************
 * AircraftClass::Movement_AI -- Handles aircraft physical movement logic. *
 *                                                                                             *
 *    This routine manages the aircraft movement across the map. If any movement
 *occurred, the * aircraft will be flagged to be redrawn. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per aircraft per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Movement_AI() {
  /*
  **	If for some strange reason, there is a valid NavCom, but this aircraft
  *is not *	in a movement order, then give it a movement order.
  */
  if (NavCom && mission_state().current() == MISSION_GUARD &&
      mission_state().queued() == MISSION_NONE) {
    Assign_Mission(MISSION_MOVE);
  }

  if (Speed != 0) {
    if (In_Which_Layer() == LAYER_GROUND) {
      Mark(MARK_UP);
      flight_.Physics(Coord, PrimaryFacing.current());
      Mark(MARK_DOWN);
    } else {
      Mark(MARK_CHANGE_REDRAW);
      if (flight_.Physics(Coord, PrimaryFacing.current()) != IMPACT_NONE) {
        Mark(MARK_CHANGE_REDRAW);
      }
    }
  }
}

/***********************************************************************************************
 * AircraftClass::Rotation_AI -- Handle aircraft body and flight rotation. *
 *                                                                                             *
 *    This will process the aircraft visible body and flight model rotation
 *operations. If     * any rotation occurred, the aircraft will be flagged to be
 *redrawn.                       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per aircraft per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Rotation_AI() {
  if (PrimaryFacing.IsRotating() && PrimaryFacing.Turn(Class->ROT)) {
    Mark(MARK_CHANGE_REDRAW);
  }

  if (Class->IsFixedWing) {
    SecondaryFacing = PrimaryFacing;
  }
  if (SecondaryFacing.IsRotating() && SecondaryFacing.Turn(Class->ROT)) {
    Mark(MARK_CHANGE_REDRAW);
  }
}

/***********************************************************************************************
 * AircraftClass::Per_Cell_Process -- Handle the aircraft per cell process. *
 *                                                                                             *
 *    This is a seldom used function since its only purpose is to be called when
 *an aircraft   * lands on the ground. *
 *                                                                                             *
 * INPUT:   why   -- Why was this per cell process function called. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/15/1996 JLB : Created. *
 *=============================================================================================*/
bool AircraftClass::Per_Cell_Process(PCPType why) {
  return FootClass::Per_Cell_Process(why);
}

/***********************************************************************************************
 * AircraftClass::Assign_Destination -- Assigns movement destination to the
 *object.            *
 *                                                                                             *
 *    This routine is called when the object needs to have a new movement
 *destination          * assigned.  Aircraft have their own version of this
 *routine because a fixed-wing plane	  * trying to land will behave poorly if
 *given a new destinatio while it's landing.			  * *
 *                                                                                             *
 * INPUT:   destination -- The destination to assign to this object. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/24/1995 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Assign_Destination(Target dest) {
  DCHECK(IsActive);
  if (dest == NavCom) {
    return;
  }

  if (dest && Class->IsFixedWing && (IsLanding || (NavCom && dest != NavCom))) {
    //	if (dest /*&& Class->IsFixedWing*/ && (IsLanding ||
    //(NavCom && dest != NavCom))) {

    //		if (Class->IsFixedWing || dest.AsCell() !=
    // Cell::Containing(Center_Coord())) {
    Process_Take_Off();
    mission_state().set_step(0);
    //		}
  }
  FootClass::Assign_Destination(dest);
}

/***********************************************************************************************
 * AircraftClass::In_Which_Layer -- Calculates the display layer of the
 *aircraft.              *
 *                                                                                             *
 *    This examines the aircraft to determine what display layer it should be
 *located          * in. Fixed wing aircraft must always be in the top layer if
 *they are flying even though   * they may be low to the ground. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the layer that this aircraft resides in. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/20/1996 JLB : Created. *
 *=============================================================================================*/
LayerType AircraftClass::In_Which_Layer() const {
  if (Class->IsFixedWing && Height > 0) {
    return LAYER_TOP;
  }
  return FootClass::In_Which_Layer();
}

/***********************************************************************************************
 * AircraftClass::Look -- Aircraft will look if they are on the ground always. *
 *                                                                                             *
 *    Aircraft perform a look operation according to their sight range. If the
 *aircraft is     * on the ground, then it will look a distance of one cell
 *regardless of what its           * specified sight range is. *
 *                                                                                             *
 * INPUT:   incremental -- Is this an incremental look? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/23/1996 JLB : Created. *
 *=============================================================================================*/
void AircraftClass::Look(bool incremental) {
  DCHECK(IsActive);
  DCHECK(!IsInLimbo);

  int sight_range = Techno_Type_Class()->SightRange;
  if (Height == 0) {
    sight_range = 1;
  }

  if (sight_range) {
    TheMap().Sight_From(Cell::Containing(Coord), sight_range, House,
                        incremental);
  }
}

}  // namespace ra
