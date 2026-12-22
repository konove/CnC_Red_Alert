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

/* $Header: /CounterStrike/INFANTRY.CPP 2     3/03/97 10:35p Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : INFANTRY.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : August 15, 1994 *
 *                                                                                             *
 *                  Last Update : October 28, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * InfantryClass::AI -- Handles the infantry non-graphic related
 *   AI processing. * InfantryClass::Active_Click_With -- Handles action when
 *   clicking with infantry soldier. * InfantryClass::Assign_Destination --
 * Gives the infantry a movement destination. * InfantryClass::Assign_Target --
 * Gives the infantry a combat target. * InfantryClass::Can_Enter_Cell --
 * Determines if the infantry can enter the cell specified. *
 * InfantryClass::Can_Fire -- Can the infantry fire its weapon? *
 * InfantryClass::Class_Of -- Returns the class reference for this object. *
 * InfantryClass::Clear_Occupy_Bit -- Clears occupy bit and given cell *
 * InfantryClass::Detach -- Removes the specified target from targeting
 * computer. * InfantryClass::Do_Action -- Launches the infantry into an
 * animation sequence. * InfantryClass::Doing_AI -- Handles the animation AI
 * processing. * InfantryClass::Draw_It -- Draws a unit object. *
 * InfantryClass::Edge_Of_World_AI -- Detects when infantry has left the map. *
 * InfantryClass::Enter_Idle_Mode -- The infantry unit enters idle mode by this
 * routine. * InfantryClass::Fear_AI -- Process any fear related affects on this
 * infantry. * InfantryClass::Fire_At -- Fires projectile from infantry unit. *
 * InfantryClass::Firing_AI -- Handles firing and combat AI for the infantry. *
 * InfantryClass::Full_Name -- Fetches the full name of the infantry unit. *
 * InfantryClass::Get_Image_Data -- Fetches the image data for this infantry
 * unit. * InfantryClass::Greatest_Threat -- Determines greatest threat (target)
 * for infantry unit. * InfantryClass::InfantryClass -- The constructor for
 * infantry objects. * InfantryClass::Init -- Initialize the infantry object
 * system. * InfantryClass::Is_Ready_To_Random_Anima -- Checks to see if it is
 * ready to perform an idle* InfantryClass::Limbo -- Performs cleanup operations
 * needed when limboing. * InfantryClass::Mission_Attack -- Intercept attack
 * mission for special handling. * InfantryClass::Movement_AI
 *   -- This routine handles all infantry movement logic. *
 *   InfantryClass::Overlap_List -- The list of cells that the infantry
 * overlaps, but doesn't o* InfantryClass::Paradrop -- Handles paradropping
 * infantry. * InfantryClass::Per_Cell_Process -- Handles special operations
 * that occur once per cell. * InfantryClass::Random_Animate -- Randomly animate
 * the infantry (maybe) * InfantryClass::Read_INI -- Reads units from scenario
 * INI file. * InfantryClass::Response_Attack -- Plays infantry audio response
 * to attack order. * InfantryClass::Response_Move -- Plays infantry response to
 *   movement order. * InfantryClass::Response_Select -- Plays infantry audio
 *   response due to being selected. * InfantryClass::Scatter -- Causes the
 *   infantry to scatter to nearby cell. * InfantryClass::Set_Occupy_Bit -- Sets
 *   the occupy bit cell and bit pos * InfantryClass::Set_Primary_Facing --
 *   Change infantry primary facing -- always and instantl*
 *   InfantryClass::Shape_Number -- Fetch the shape number for this infantry. *
 *   InfantryClass::Start_Driver -- Handles giving immediate destination and
 * move orders. * InfantryClass::Stop_Driver -- Stops the infantry from moving
 * any further. * InfantryClass::Take_Damage -- Applies damage to the infantry
 *   unit. * InfantryClass::Unlimbo -- Unlimbo infantry unit in legal sub-
 *   location. * InfantryClass::What_Action -- Determines what action to perform
 *   for the cell specified. * InfantryClass::What_Action -- Infantry units
 * might be able to capture -- check. * InfantryClass::Write_INI -- Store the
 *   infantry to the INI database. * InfantryClass::operator delete -- Returns
 *   the infantry object back to the free pool * InfantryClass::operator new --
 *   Allocates an infantry object from the free pool. *
 *   InfantryClass::~InfantryClass -- Default destructor for infantry units. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/objects/infantry.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "absl/log/check.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/bit.h"
#include "base/buffer.h"
#include "base/enum_array.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "base/strings/number_parse.h"
#include "base/strings/tokenizer.h"
#include "engine/file/ini_file.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/heading.h"
#include "game/sim/mph.h"
#include "game/sim/occupy_flags.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/team.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/assets/audio.h"
#include "ra/core/config.h"
#include "ra/core/const.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/random_pick.h"
#include "ra/core/special_flags.h"
#include "ra/core/target.h"
#include "ra/core/type_heaps.h"
#include "ra/data/rules.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/anim.h"
#include "ra/objects/building.h"
#include "ra/objects/combat.h"
#include "ra/objects/foot.h"
#include "ra/objects/house.h"
#include "ra/objects/mission.h"
#include "ra/objects/super.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/objects/warhead.h"
#include "ra/objects/weapon.h"
#include "ra/screens/goptions.h"
#include "ra/startup/game_state.h"

namespace ra {

const int InfantryClass::HumanShape[32] = {0, 0, 7, 7, 7, 7, 6, 6, 6, 6, 5,
                                           5, 5, 5, 5, 4, 4, 4, 3, 3, 3, 3,
                                           2, 2, 2, 2, 1, 1, 1, 1, 1, 0};

/***************************************************************************
** This is the array of constant data associated with infantry maneuvers. It
**	specifies the frame rate as well as if the animation can be aborted.
*/
// interruptible, mobile, randomstart, rate
const base::EnumArray<DoType, DoStruct> InfantryClass::MasterDoControls = {{
    {true, false, false, 0},   // DO_STAND_READY
    {true, false, false, 0},   // DO_STAND_GUARD
    {true, false, false, 0},   // DO_PRONE
    {true, true, true, 2},     // DO_WALK
    {true, false, false, 1},   // DO_FIRE_WEAPON
    {false, true, false, 2},   // DO_LIE_DOWN
    {true, true, true, 2},     // DO_CRAWL
    {false, false, false, 3},  // DO_GET_UP
    {true, false, false, 1},   // DO_FIRE_PRONE
    {true, false, false, 2},   // DO_IDLE1
    {true, false, false, 2},   // DO_IDLE2
    {false, false, false, 2},  // DO_GUN_DEATH
    {false, false, false, 2},  // DO_EXPLOSION_DEATH
    {false, false, false, 2},  // DO_EXPLOSION2_DEATH
    {false, false, false, 2},  // DO_GRENADE_DEATH
    {false, false, false, 2},  // DO_FIRE_DEATH
    {false, false, false, 2},  // DO_GESTURE1
    {false, false, false, 2},  // DO_SALUTE1
    {false, false, false, 2},  // DO_GESTURE2
    {false, false, false, 2},  // DO_SALUTE2
    {false, false, false, 2},  // DO_DOG_MAUL
}};

/***********************************************************************************************
 * InfantryClass::InfantryClass -- The constructor for infantry objects. *
 *                                                                                             *
 *    This is the constructor used when creating an infantry unit. All values
 *are required     * except for facing and position. If these are absent, then
 *the infantry is created in     * a state of limbo -- not placed upon the map.
 **
 *                                                                                             *
 * INPUT:   see below... *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. *
 *=============================================================================================*/
InfantryClass::InfantryClass(InfantryType classid, HousesType house)
    : FootClass(RTTI_INFANTRY, TheObjectHeaps().infantry().SlotIndexOf(this),
                house),
      Class(TheTypeHeaps().infantry().ActiveAt(static_cast<int>(classid))) {
  House->Tracking_Add(this);
  IsCloakable = Class->IsCloakable;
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
  **	Civilians carry much less ammo than soldiers do.
  */
  Ammo = Class->MaxAmmo;
}

/***********************************************************************************************
 * InfantryClass::~InfantryClass -- Default destructor for infantry units. *
 *                                                                                             *
 *    This is the default destructor for infantry type units. It will put the
 *infantry into    * a limbo state if it isn't already in that state and the
 *game is still active.            *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/10/1995 JLB : Created. *
 *=============================================================================================*/
InfantryClass::~InfantryClass() {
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
    Limbo();
  }
  ID = -1;
}

/***********************************************************************************************
 * InfantryClass::operator new -- Allocates an infantry object from the free
 *pool.             *
 *                                                                                             *
 *    This will allocate an infantry object from the infantry object free pool.
 *If there is    * no available slot, then nullptr is returned. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the allocated infantry object or nullptr
 * if none could be   * allocated. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. *
 *=============================================================================================*/
void* InfantryClass::operator new(std::size_t /*unused*/) noexcept {
  void* ptr = TheObjectHeaps().infantry().Allocate();
  if (ptr != nullptr) {
    static_cast<InfantryClass*>(ptr)->IsActive = true;
  }
  return ptr;
}

/***********************************************************************************************
 * InfantryClass::operator delete -- Returns the infantry object back to the
 *free pool         *
 *                                                                                             *
 *    This routine is used return an infantry object back to the system. *
 *                                                                                             *
 * INPUT:   ptr   -- Pointer to the infantry object to delete. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::operator delete(void* ptr) {
  if (ptr != nullptr) {
    static_cast<InfantryClass*>(ptr)->IsActive = false;
  }
  TheObjectHeaps().infantry().Free(static_cast<InfantryClass*>(ptr));
}

/***********************************************************************************************
 * InfantryClass::Take_Damage -- Applies damage to the infantry unit. *
 *                                                                                             *
 *    This routine applies the damage specified to the infantry object. It is
 *possible that    * this routine will DESTROY the infantry unit in the process.
 **
 *                                                                                             *
 * INPUT:   damage   -- The damage points to inflict. *
 *                                                                                             *
 *          distance -- The distance from the damage center point to the
 *object's center point.*
 *                                                                                             *
 *          warhead  -- The warhead type that is inflicting the damage. *
 *                                                                                             *
 *          source   -- Who is responsible for inflicting the damage. *
 *                                                                                             *
 * OUTPUT:  bool; Was the infantry unit destroyed by this damage? *
 *                                                                                             *
 * WARNINGS:   Since the infantry unit could be destroyed by this routine, be
 *sure to check    * for this in the code that follows the call to
 *Take_Damage().                    *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. * 11/22/1994 JLB : Shares base damage
 *handler for techno objects.                           * 03/31/1995 JLB :
 *Revenge factor.                                                          *
 *=============================================================================================*/
game::ResultType InfantryClass::Take_Damage(int& damage, int distance,
                                            WarheadType warhead,
                                            TechnoClass* source, bool forced) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  game::ResultType res = game::RESULT_NONE;

  /*
  **	Prone infantry take only half damage, but never below one damage point.
  */
  if (IsProne && damage > 0) {
    damage = damage * TheRules().ProneDamageBias;
  }

  /*
  ** If we're taking damage from a dog, we have to decide if we're the
  ** target of the dog.  Dogs don't spill collateral damage onto anyone
  ** else, so if we're the target of a valid dog, take full damage, but if
  ** we're not the target, or the dog doesn't exist, then take no damage.
  */
  if (source != nullptr && source->What_Am_I() == RTTI_INFANTRY &&
      dynamic_cast<InfantryClass*>(source)->Class->IsDog) {
    if (source->TarCom == As_Target()) {
      damage = Strength;
    } else {
      damage = 0;
    }
  }
  res = FootClass::Take_Damage(damage, distance, warhead, source, forced);

  /*
  ** hack for dog: if you're hit by a dog, and you're the target, your
  ** damage gets upped to max.
  */

  if (res == game::RESULT_NONE) {
    return res;
  }

  if (res == game::RESULT_DESTROYED) {
    if (*this == INFANTRY_TANYA) {
      TheWorld().is_tanya_dead() = true;
    }
    Death_Announcement(source);
    Stop_Driver();
    Stun();
    mission_state().set_current(MISSION_NONE);
    Assign_Mission(MISSION_GUARD);
    Commence();

    VocType sound = LocalRandomPick(VOC_SCREAM1, VOC_SCREAM11);
    VocType altsound = VOC_YELL1;
    if (*this == INFANTRY_TANYA) {
      sound = altsound = VOC_TANYA_DIE;
    }
    if (Class->IsDog) {
      sound = altsound = VOC_DOG_HURT;
    }

    /*
    **	The type of warhead determines the animation the infantry
    **	will perform when killed.
    */
    bool delthis = false;
    switch (WarheadTypeClass::As_Pointer(warhead)->InfantryDeath) {
      default:
      case 0:
        delthis = true;
        break;

      case 1:
        PlaySoundEffectAt(sound, Coord);
        Do_Action(DO_GUN_DEATH, true);
        break;

      case 2:
        PlaySoundEffectAt(sound, Coord);
        Do_Action(DO_EXPLOSION_DEATH, true);
        break;

      case 3:
        PlaySoundEffectAt(sound, Coord);
        Do_Action(DO_GRENADE_DEATH, true);
        break;

      case 4:
        PlaySoundEffectAt(altsound, Coord);
        Do_Action(DO_FIRE_DEATH, true);
        break;

      case 5:
        PlaySoundEffectAt(sound, Coord);
        AnimType anim = ANIM_ELECT_DIE;
        if (Class->IsDog) {
          anim = ANIM_DOG_ELECT_DIE;
        }
        base::NewPooled<AnimClass>(anim, Coord);
        delthis = true;
        break;
    }

    if (delthis) {
      delete this;
    }
    return res;
  }

  /*
  **	When infantry gets hit, it gets scared.
  */
  if (res != game::RESULT_DESTROYED) {
    const Coordinate source_coord = source ? source->Coord : Coordinate{};

    /*
    **	If an engineer is damaged and it is just sitting there, then tell it
    **	to go do something since it will definitely die if it doesn't.
    */
    if (!House->IsHuman && *this == INFANTRY_RENOVATOR &&
        (mission_state().current() == MISSION_GUARD ||
         mission_state().current() == MISSION_GUARD_AREA)) {
      Assign_Mission(MISSION_HUNT);
    }

    if (source != nullptr) {
      Scatter(source_coord);
    }

    if (source != nullptr && Fear < FEAR_SCARED) {
      if (Class->IsFraidyCat) {
        Fear = FEAR_PANIC;
      } else {
        Fear = FEAR_SCARED;
      }
    } else {
      /*
      **	Increase the fear of the infantry by a bit. The fear increases
      *more *	quickly if the infantry is damaged.
      */
      int morefear = static_cast<int>(FEAR_ANXIOUS);
      if (Health_Ratio() > TheRules().ConditionRed) {
        morefear /= 2;
      }
      if (Health_Ratio() > TheRules().ConditionYellow) {
        morefear /= 2;
      }
      Fear = static_cast<FearType>(std::min(static_cast<int>(Fear) + morefear,
                                            static_cast<int>(FEAR_MAXIMUM)));
    }
  }
  return res;
}

/***********************************************************************************************
 * InfantryClass::Shape_Number -- Fetch the shape number for this infantry. *
 *                                                                                             *
 *    This will determine the shape number to use for this infantry soldier. The
 *shape number  * is relative to the shape file associated with this infantry
 *unit.                        *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the shape number for this infantry object to be used
 *when drawing.    *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
int InfantryClass::Shape_Number() const {
  /*
  **	Fetch the shape pointer to use for the infantry. This is controlled by
  *what *	choreograph sequence the infantry is performing, it's facing,
  *and whether it *	is prone.
  */
  DoType doit = Doing;
  if (doit == DO_NOTHING) {
    doit = DO_STAND_READY;
  }

  /*
  **	The infantry shape is always modulo the number of animation frames
  **	of the action stage that the infantry is doing.
  */
  int shapenum =
      animation().stage() %
      std::max(static_cast<int>(base::At(Class->DoControls,
                                         base::ToSize(static_cast<int>(doit)))
                                    .Count),
               1);

  /*
  **	If facing makes a difference, then the shape number will be incremented
  **	by the facing accordingly.
  */
  if (base::At(Class->DoControls, base::ToSize(static_cast<int>(doit))).Jump) {
    shapenum +=
        base::At(HumanShape, game::BodyFrame32(PrimaryFacing.current())) *
        base::At(Class->DoControls, base::ToSize(static_cast<int>(doit))).Jump;
  }

  /*
  **	Finally, the shape number is biased according to the starting frame
  *number for *	that action in the infantry shape file.
  */
  shapenum +=
      base::At(Class->DoControls, base::ToSize(static_cast<int>(doit))).Frame;

  /*
  **	Return with the final infantry shape number.
  */
  return shapenum;
}

/***********************************************************************************************
 * InfantryClass::Draw_It -- Draws a unit object. *
 *                                                                                             *
 *    This routine is the one that actually draws a unit object. It displays the
 *unit          * according to its current state flags and centered at the
 *location specified.             *
 *                                                                                             *
 * INPUT:   x,y   -- The X and Y coordinate of where to draw the unit. *
 *                                                                                             *
 *          window   -- The clipping window to use. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/20/1994 JLB : Created. * 06/27/1994 JLB : Takes a window
 *parameter.                                                * 08/15/1994 JLB :
 *Converted to infantry support.                                           *
 *   08/14/1996 JLB : Simplified. *
 *=============================================================================================*/
void InfantryClass::Draw_It(PixelView& view, int x, int y,
                            WindowNumberType window) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	Verify the legality of the unit class by seeing if there is shape
  *imagery for it. If *	there is no shape image, then it certainly can't be
  *drawn -- bail.
  */
  const auto shapefile = Get_Image_Data();

  if (shapefile.empty()) {
    return;
  }

  y += 4;
  x -= 2;

  /*
  **	Actually draw the root body of the unit.
  */
  Techno_Draw_Object(view, shapefile, Shape_Number(), x, y, window);

  FootClass::Draw_It(view, x, y, window);
}

/***********************************************************************************************
 * InfantryClass::Per_Cell_Process -- Handles special operations that occur once
 *per cell.     *
 *                                                                                             *
 *    This routine will handle any special operations that need to be performed
 *once each      * cell travelled. This includes radioing a transport that it is
 *now clear and the          * transport is free to leave. *
 *                                                                                             *
 * INPUT:   why   -- Specifies the circumstances under which this routine was
 *called.          *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. * 03/01/1995 JLB : Capture building
 *options.                                                * 05/31/1995 JLB :
 *Capture is always successful now.                                        *
 *=============================================================================================*/
bool InfantryClass::Per_Cell_Process(PCPType why) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  CellClass* cellptr = &TheMap().at(Coord);

  if (why == PCP_END) {
    /*
    **	If the infantry unit is entering a cell that contains the building it is
    *trying to *	capture, then capture it.
    */
    if (mission_state().current() == MISSION_CAPTURE) {
      TechnoClass* tech = cellptr->Cell_Building();

      if (tech == nullptr) {
        tech = cellptr->Cell_Techno();
      }
      if (tech != nullptr &&
          (tech->As_Target() == NavCom || tech->As_Target() == TarCom)) {
        if (*this == INFANTRY_RENOVATOR) {
          /*
          **	An engineer will either mega-repair a friendly or allied
          **	building or it will damage/capture an enemy building. Whether
          **	it damages or captures depends on how badly damaged the
          **	enemy building is.
          */
          if (tech->House->Is_Ally(House)) {
            tech->Renovate();
          } else {
            bool iscapturable = false;
            if (tech->What_Am_I() == RTTI_BUILDING) {
              iscapturable =
                  dynamic_cast<BuildingClass*>(tech)->Class->IsCaptureable;
            }
            if (tech->Health_Ratio() <= TheRules().EngineerCaptureLevel &&
                iscapturable) {
              if (tech->Trigger != nullptr) {
                tech->Trigger->Spring(TriggerEventType::kPlayerEntered, this);
              }
              tech->House->IsThieved = true;
              tech->Captured(House);
            } else {
              int damage = std::min(tech->Techno_Type_Class()->MaxStrength *
                                        TheRules().EngineerDamage,
                                    tech->Strength - 1);
              tech->Take_Damage(damage, 0, WARHEAD_HE, this, true);
            }
            delete this;
            return true;
          }

        } else {
          if (*this != INFANTRY_SPY && tech->Trigger != nullptr) {
            tech->Trigger->Spring(TriggerEventType::kPlayerEntered, this);
          }

          if (*this == INFANTRY_SPY) {
            const auto housespy = base::Bit<uint32_t>(House->Class->House);

            if (tech->Trigger != nullptr) {
              tech->Trigger->Spring(TriggerEventType::kSpied, this);
            }

            if (IsOwnedByPlayer) {
              Speak(VOX_BUILDING_INFILTRATED);
            }

            tech->Mark(MARK_OVERLAP_UP);
            tech->SpiedBy |= housespy;
            tech->Mark(MARK_OVERLAP_DOWN);
            if (tech->What_Am_I() == RTTI_BUILDING) {
              const StructType build = *dynamic_cast<BuildingClass*>(tech);
              if (build == STRUCT_RADAR /* || build == STRUCT_EYE */) {
                tech->House->RadarSpied |= housespy;
              }
              // If they're spying on a sub pen, give 'em a sonar pulse
              if (build == STRUCT_SUB_PEN) {
                House->SuperWeapon.at(SPC_SONAR_PULSE)
                    .Enable(false, true, false);
                if (IsOwnedByPlayer) {
                  TheMap().Add(RTTI_SPECIAL, static_cast<int>(SPC_SONAR_PULSE));
                  base::At(TheMap().Column, 1).Flag_To_Redraw();
                }
              }
            }

          } else {
            if (*this ==
                INFANTRY_THIEF) {  // Thief just raided a storage facility
              tech->House->IsThieved = true;

              if (tech->What_Am_I() == RTTI_BUILDING) {
                const auto* bldg = dynamic_cast<BuildingClass*>(tech);
                if (bldg->Class->Capacity) {
                  /*
                  ** If we just raided a storage facility (refinery or silo)
                  ** then give the thief up to half the capacity of the
                  ** storage facility.
                  */
                  if (IsOwnedByPlayer || bldg->IsOwnedByPlayer) {
                    Speak(VOX_MONEY_STOLEN);
                  }
                  const int cash =
                      static_cast<int>(bldg->House->Available_Money() / 2);
                  bldg->House->Spend_Money(cash);
                  House->Refund_Money(cash);
                }
              }
            }
          }
        }
        delete this;
        return true;
      }
      if (!NavCom) {
        Enter_Idle_Mode();
        if (TheMap().at(Coord).Cell_Building()) {
          Scatter(Coordinate{}, true);
        }
      }
    }

    /*
    **	Infantry entering a transport vehicle will break radio contact
    **	at attach itself to the transporter.
    */
    TechnoClass* techno = Contact_With_Whom();
    if (mission_state().current() == MISSION_ENTER && techno != nullptr &&
        Cell::Containing(Coord) == Cell::Containing(techno->Coord) &&
        techno == NavCom.AsTechno()) {
      if (Transmit_Message(RADIO_IM_IN) == RADIO_ATTACH) {
        Limbo();
        techno->cargo().Attach(this);
      }
      return false;
    }

    /*
    **	If the infantry unit is entering a cell that contains the building it is
    *trying to *	sabotage, then sabotage it.
    */
    if (mission_state().current() == MISSION_SABOTAGE) {
      BuildingClass* building = cellptr->Cell_Building();
      if (building != nullptr && building->As_Target() == NavCom) {
        if (building->IronCurtainCountDown.IsFinished() &&
            building->mission_state().current() != MISSION_DECONSTRUCTION) {
          building->IsGoingToBlow = true;
          building->Clicked_As_Target(TheRules().C4Delay * kTicksPerMinute / 2);
          building->CountDown.Set(TheRules().C4Delay * kTicksPerMinute);
          building->WhomToRepay = As_Target();
        }
        NavCom = Target{};
        Do_Uncloak();
        Arm.Set(Rearm_Delay(true));
        Scatter(building->Center_Coord(), true, true);  // RUN AWAY!
        return false;
      }
      if (Target::FromCell(Cell::Containing(Center_Coord())) == NavCom) {
        Explosion_Damage(Coord, TheRules().BridgeStrength, this, WARHEAD_HE);

        Stop_Driver();
        Scatter(AdjacentCell(Coord, PrimaryFacing.current()), true, true);
        Assign_Mission(MISSION_MOVE);

        if (!NavCom || TheMap().at(NavCom.AsCell()).Land_Type() == LAND_WATER) {
          Mark(MARK_DOWN);  // Needed only so that Tanya will get destroyed by
                            // the explosion.
        }
        Explosion_Damage(Coord, TheRules().BridgeStrength, nullptr, WARHEAD_HE);
        Explosion_Damage(Coord, TheRules().BridgeStrength, nullptr, WARHEAD_HE);
        if (!IsActive) {
          return true;
        }

        Mark(MARK_DOWN);
      }
    }

    /*
    **	If this unit is on a teather, then cut it at this time so that
    **	the "parent" unit is free to proceed. Note that the parent
    **	unit might actually be a building.
    */
    if (IsTethered) {
      Transmit_Message(RADIO_UNLOADED);
      if (IsSovietHouse(House->ActLike)) {
        Do_Action(DO_GESTURE1);
      } else {
        Do_Action(DO_GESTURE2);
      }

      /*
      **	Special voice play.
      */
      if (*this == INFANTRY_TANYA) {
        PlaySoundEffectAt(VOC_TANYA_LAUGH, Coord);
      }

      /*
      **	If the cell is now full of infantry, tell them all to scatter
      **	in order to make room for more.
      */
      if (cellptr->Flag.AllSpots()) {
        cellptr->Incoming(Coordinate{}, true, true);
        //				cellptr->Incoming(0, true);
      }
    }

    /*
    **	When the infantry reaches the center of the cell, it may begin a new
    *mission.
    */
    if (mission_state().queued() == MISSION_NONE && !NavCom && !TarCom &&
        !radio().InContact()) {
      Enter_Idle_Mode();
    }
    Commence();

    /*
    ** If entering a cell with a land mine in it, blow up the mine.
    */
    const BuildingClass* bldng = cellptr->Cell_Building();
    if (bldng != nullptr && *bldng == STRUCT_APMINE) {
      /*
      ** Show the animation and get rid of the land mine
      */
      const Coordinate blcoord = bldng->Center_Coord();
      base::NewPooled<AnimClass>(Combat_Anim(TheRules().APMineDamage,
                                             WARHEAD_HE, cellptr->Land_Type()),
                                 blcoord);
      base::DeletePooled(bldng);
      for (int index = 0; index < TheObjectHeaps().infantry().Count();
           index++) {
        InfantryClass* obj = TheObjectHeaps().infantry().ActiveAt(index);
        if (obj != nullptr && !obj->IsInLimbo) {
          const int dist = ra::Distance(obj->Coord, blcoord);
          if (dist <= 0xC0) {
            int damage = TheRules().APMineDamage;
            obj->Take_Damage(damage, 0, WARHEAD_HE);
          }
        }
      }
      if (!IsActive) {
        return true;
      }
    }
    Look(true);

    /*
    **	If after all is said and done, the unit finishes its move on an
    *impassable cell, then *	it must presume that it is in the case of a unit
    *driving onto a bridge that blows up *	before the unit completes it's
    *move. In such a case the unit should have been destroyed *	anyway, so blow
    *it up now.
    */
    const LandType land = TheMap().at(Coord).Land_Type();
    if (!IsDriving && !Class->IsBomber &&
        (land == LAND_ROCK || land == LAND_WATER || land == LAND_RIVER)) {
      Destroy();
      return !IsActive;
    }
  }

  if (!IsActive) {
    return true;
  }
  return FootClass::Per_Cell_Process(why);
}

/***********************************************************************************************
 * InfantryClass::Detach -- Removes the specified target from targeting
 *computer.              *
 *                                                                                             *
 *    This is a support routine that removes the target specified from any
 *targeting or        * navigation computers. When a target is destroyed or
 *removed from the game system,        * the target must be removed from any
 *tracking systems of the other units. This routine    * handles removal for
 *infantry units.                                                      *
 *                                                                                             *
 * INPUT:   target   -- The target to remove from the infantry unit's tracking
 *systems.        *
 *                                                                                             *
 *          all      -- Is the target going away for good as opposed to just
 *cloaking/hiding?  *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Detach(Target target, bool all) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (TarCom == target) {
    Mark(MARK_OVERLAP_UP);
    IsFiring = false;
    Mark(MARK_OVERLAP_DOWN);
  }
  FootClass::Detach(target, all);
}

/***********************************************************************************************
 * InfantryClass::Init -- Initialize the infantry object system. *
 *                                                                                             *
 *    This routine will force the infantry object system into its empty initial
 *state. It      * is called when the scenario needs to be cleared in
 *preparation for a scenario load.      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Init() { TheObjectHeaps().infantry().FreeAll(); }

/***********************************************************************************************
 * InfantryClass::Assign_Destination -- Gives the infantry a movement
 *destination.             *
 *                                                                                             *
 *    This routine updates the infantry's navigation computer so that the
 *infantry will        * travel to the destination target specified. *
 *                                                                                             *
 * INPUT:   target   -- The target to have the infantry unit move to. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Assign_Destination(Target target) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	Special flag so that infantry will start heading in the right direction
  *immediately.
  */
  if (IsDriving && !IsFormationMove && target &&
      TheMap().at(Center_Coord()).Is_Clear_To_Move(Class->Speed, true, false)) {
    Stop_Driver();
  }

  /*
  **	When telling an infantry soldier to move to a location twice, then this
  **	means that movement is more important than safety. Get up and run!
  */
  if (House->IsHuman && target && NavCom == target && IsProne &&
      !Class->IsFraidyCat && !Class->IsDog) {
    Do_Action(DO_GET_UP);
  }

  /*
  **	Handle entry logic here.
  */
  if (mission_state().current() == MISSION_ENTER ||
      mission_state().queued() == MISSION_ENTER) {
    /*
    **	If not already in radio contact (presumed with the transport), then
    **	either try to establish contact if allowed, or just move close and
    **	wait until radio contact can be established.
    */
    if (!radio().InContact()) {
      TechnoClass* techno = target.AsTechno();
      if (techno != nullptr) {
        /*
        **	Determine if the transport is already in radio contact. If so,
        *then just move *	toward the transport and try to establish
        *contact at a later time.
        */
        if (techno->radio().InContact()) {
          // TCTCTC -- call for an update from the transport to get a good
          // rendezvous position.

          ArchiveTarget = target;
        } else {
          if (Transmit_Message(RADIO_HELLO, techno) == RADIO_ROGER) {
            if (Transmit_Message(RADIO_DOCKING) != RADIO_ROGER) {
              Transmit_Message(RADIO_OVER_OUT);
            } else {
              // BG: keep retransmitted navcom from radio-move-here.
              return;
            }
          }
        }
      }
    } else {
      base::At(Path, 0) = game::Facing::kNone;
    }
  } else {
    base::At(Path, 0) = game::Facing::kNone;
  }
  FootClass::Assign_Destination(target);
}

/***********************************************************************************************
 * InfantryClass::Assign_Target -- Gives the infantry a combat target. *
 *                                                                                             *
 *    This routine will update the infantry's targeting computer so that it will
 *try to        * attack the target specified. This might result in it moving to
 *be within range and thus  * also cause adjustment of the navigation computer.
 **
 *                                                                                             *
 * INPUT:   target   -- The target that this infantry should attack. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. * 06/30/1995 JLB : Tries to capture
 *target if possible.                                     *
 *=============================================================================================*/
void InfantryClass::Assign_Target(Target target) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  base::At(Path, 0) = game::Facing::kNone;
  if (Class->IsDog &&
      (target.AsObject() && target.AsObject()->What_Am_I() != RTTI_INFANTRY)) {
    target = Target{};
  }

  FootClass::Assign_Target(target);

  /*
  **	If this is an infantry that can only capture, then also assign its
  *destination to the *	target specified.
  */
  if (!NavCom && Class->IsCapture && !Is_Weapon_Equipped()) {
    const BuildingClass* building = target.AsBuilding();
    if (building != nullptr && building->Class->IsCaptureable) {
      Assign_Destination(target);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::AI -- Handles the infantry non-graphic related AI processing.
 **
 *                                                                                             *
 *    This routine is used to handle the non-graphic AI processing the infantry
 *requires.      * Call this routine ONCE per game frame. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. * 08/14/1996 JLB : Simplified. *
 *=============================================================================================*/
void InfantryClass::AI() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  FootClass::AI();

  if (!IsActive) {
    return;
  }

  if (IsUnloading) {
    Mark(MARK_CHANGE_REDRAW);
  }

  /*
  **	Infantry that are not on the ground should always be redrawn. Such is
  **	the case when they are parachuting to the ground.
  */
  if (In_Which_Layer() != LAYER_GROUND) {
    Mark(MARK_CHANGE);
  }

  /*
  **	Special hack to make sure that if this infantry is in firing animation,
  *but the *	stage class isn't set, then abort the firing flag.
  */
  if (IsFiring && !animation().IsAnimating()) {
    Mark(MARK_OVERLAP_UP);
    IsFiring = false;
    Do_Action(DO_STAND_READY);
    Mark(MARK_OVERLAP_DOWN);
  }

  /*
  **	Delete this unit if it finds itself off the edge of the map and it is in
  **	guard or other static mission mode.
  */
  if (Edge_Of_World_AI()) {
    return;
  }

  /*
  **	Act on new orders if the unit is at a good position to do so.
  */
  if (!IsFiring && !IsFalling && !IsDriving &&
      (Doing == DO_NOTHING || MasterDoControls.at(Doing).Interrupt)) {
    if (mission_state().current() == MISSION_NONE &&
        mission_state().queued() == MISSION_NONE) {
      Enter_Idle_Mode();
    }
    Commence();
  }

  /*
  **	Special hack to make sure the dog never attacks a cell.
  */
  if (Class->IsDog && TarCom && TarCom.kind() == RTTI_CELL) {
    Assign_Target(Target{});
  }

  /*
  **	Handle any infantry fear logic or related actions.
  */
  Fear_AI();

  /*
  **	Special victory dance action.
  */
  if (!NavCom && !IsProne && IsStoked && Comment.IsFinished()) {
    IsStoked = false;
    Do_Action(PercentChance(50) ? DO_GESTURE1 : DO_GESTURE2);
  }

  /*
  **	Determine if this infantry unit should fire off an
  **	attack or not.
  */
  Firing_AI();

  /*
  **	Handle the completion of the animation sequence. A finished death
  **	sequence deletes the infantry, so nothing below may run afterwards.
  */
  if (Doing_AI()) {
    return;
  }

  /*
  **	Perform movement operations at this time.
  */
  Movement_AI();
}

/***********************************************************************************************
 * InfantryClass::Can_Enter_Cell -- Determines if the infantry can enter the
 *cell specified.   *
 *                                                                                             *
 *    This routine is used to examine the cell specified and determine if the
 *infantry is      * allowed to enter it. It is used by the path finding
 *algorithm.                           *
 *                                                                                             *
 * INPUT:   cell  -- The cell to examine. *
 *                                                                                             *
 * OUTPUT:  Returns the type of blockage in the cell. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. *
 *=============================================================================================*/
game::MoveType InfantryClass::Can_Enter_Cell(Cell cell,
                                             game::Facing /*from*/) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  ** If we are moving into an illegal cell, then we can't do that.
  */
  if (static_cast<unsigned>(cell.index()) >= MAP_CELL_TOTAL) {
    return game::MOVE_NO;
  }

  /*
  **	If moving off the edge of the map, then consider that an illegal move.
  */
  if (!TheWorld().scenario_init() && !TheMap().In_Radar(cell) &&
      !Is_Allowed_To_Leave_Map()) {
    return game::MOVE_NO;
  }

  const CellClass* cellptr = &TheMap().at(cell);

  /*
  **	Walls are considered impassable for infantry UNLESS the wall has a hole
  **	in it.
  */
  if (cellptr->Overlay != OVERLAY_NONE) {
    const OverlayTypeClass& otype =
        OverlayTypeClass::As_Reference(cellptr->Overlay);

    if (otype.IsCrate &&
        !(TheSession().Type == GAME_NORMAL ? House->IsPlayerControl
                                           : House->IsHuman) &&
        TheSession().Type == GAME_NORMAL) {
      return game::MOVE_NO;
    }

    if (otype.IsWall && (cellptr->OverlayData / 16 != otype.DamageLevels)) {
      /*
      **	If the wall can be destroyed, then return this fact instead of
      **	a complete failure to enter.
      */
      if (Is_Weapon_Equipped() && Class->PrimaryWeapon->Is_Wall_Destroyer()) {
        return game::MOVE_DESTROYABLE;
      }
      return game::MOVE_NO;
    }
  }

  /*
  ** Loop through all of the objects in the square setting a bit
  ** for how they affect movement.
  */
  game::MoveType retval = game::MOVE_OK;
  ObjectClass* obj = cellptr->Cell_Occupier();
  while (obj != nullptr) {
    if (obj != this) {
      /*
      **	Always allow movement if the cell is the object to be captured
      *or sabotaged.
      */
      if (((mission_state().current() == MISSION_ENTER &&
            radio().InContact()) ||
           mission_state().current() == MISSION_CAPTURE ||
           mission_state().current() == MISSION_SABOTAGE) &&
          (obj->As_Target() == NavCom || obj->As_Target() == TarCom)) {
        return game::MOVE_OK;
      }

      /*
      **	Guard area should not allow the guarding unit to enter the cell
      *with the *	guarded unit.
      */
      if (mission_state().current() == MISSION_GUARD_AREA &&
          ArchiveTarget == obj->As_Target() &&
          ArchiveTarget.kind() == RTTI_UNIT) {
        return game::MOVE_NO;
      }

      /*
      ** If object is a land mine, allow movement
      */
      if (obj->What_Am_I() == RTTI_BUILDING) {
        if (*dynamic_cast<BuildingClass*>(obj) == STRUCT_AVMINE) {
          obj = obj->Next;
          continue;
        }
        if (!TheRules().IsMineAware ||
            !dynamic_cast<BuildingClass*>(obj)->House->Is_Ally(House)) {
          if (*dynamic_cast<BuildingClass*>(obj) == STRUCT_APMINE) {
            obj = obj->Next;
            continue;
          }
        }
      }

      /*
      **	Special case check so that a landed aircraft that is in radio
      *contact, will not block *	a capture attempt. It is presumed that
      *this case happens when a helicopter is landed *	at a helipad.
      */
      //			if ((Mission != MISSION_CAPTURE && Mission !=
      // MISSION_SABOTAGE) || obj->What_Am_I() != RTTI_AIRCRAFT ||
      //!((AircraftClass *)obj)->radio().InContact()) {

      /*
      **	Special check to always allow entry into the building that this
      *infantry *	is trying to capture.
      */
      //				if (obj->What_Am_I() == RTTI_BUILDING ||
      // obj->What_Am_I() == RTTI_AIRCRAFT || obj->What_Am_I() == RTTI_UNIT) {
      // if
      //((Mission == MISSION_CAPTURE || Mission == MISSION_SABOTAGE) &&
      //(obj->As_Target() == NavCom || obj->As_Target() == TarCom)) {
      //						return(MOVE_OK);
      //					}
      //				}

      /*
      **	Special check to always allow entry into the building that this
      *infantry *	is trying to capture.
      */
      if (mission_state().current() == MISSION_ENTER &&
          obj->As_Target() == NavCom && IsTethered) {
        return game::MOVE_OK;
      }

      /*
      **	Allied objects block movement using different rules than for
      *enemy *	objects.
      */
      if (House->Is_Ally(obj) || TheWorld().scenario_init()) {
        switch (obj->What_Am_I()) {
          /*
          **	A unit blocks as either a moving blockage or a stationary temp
          *blockage. *	This depends on whether the unit is currently moving or
          *not.
          */
          case RTTI_UNIT:
            if (dynamic_cast<UnitClass*>(obj)->IsDriving ||
                dynamic_cast<UnitClass*>(obj)->NavCom) {
              retval = std::max(retval, game::MOVE_MOVING_BLOCK);
            } else {
              retval = std::max(retval, game::MOVE_TEMP);
            }
            break;

          /*
          **	Aircraft and buildings always block movement. If for some reason
          *there is an *	allied terrain object, that blocks movement as
          *well.
          */
          case RTTI_TERRAIN:
          case RTTI_AIRCRAFT:
          case RTTI_BUILDING:
            return game::MOVE_NO;

          case RTTIType::RTTI_NONE:
          case RTTIType::RTTI_AIRCRAFTTYPE:
          case RTTIType::RTTI_ANIM:
          case RTTIType::RTTI_ANIMTYPE:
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
          case RTTIType::RTTI_TERRAINTYPE:
          case RTTIType::RTTI_TRIGGER:
          case RTTIType::RTTI_TRIGGERTYPE:
          case RTTIType::RTTI_UNITTYPE:
          case RTTIType::RTTI_VESSEL:
          case RTTIType::RTTI_VESSELTYPE:
          default:
            break;
        }

      } else {
        /*
        **	Cloaked enemy objects are not considered if this is a
        *Find_Path() *	call.
        */
        if (!obj->Is_Techno() ||
            dynamic_cast<TechnoClass*>(obj)->Cloak != game::CLOAKED) {
          /*
          **	Any non-allied blockage is considered impassible if the infantry
          **	is not equipped with a weapon.
          */
          if (Combat_Damage() <= 0) {
            return game::MOVE_NO;
          }

          /*
          **	Terrain is always impassable. Tiberian Dawn let infantry with a
          **	wood-destroying weapon burn through trees; Red Alert dropped
          **	that.
          */
          switch (obj->What_Am_I()) {
            case RTTI_TERRAIN:
              return game::MOVE_NO;
            case RTTI_INFANTRY:
              if (*dynamic_cast<InfantryClass*>(obj) == INFANTRY_SPY &&
                  !Class->IsDog) {
                retval = game::MOVE_TEMP;
                break;
              }
              [[fallthrough]];
            case RTTIType::RTTI_NONE:
            case RTTIType::RTTI_AIRCRAFT:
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
            case RTTIType::RTTI_TERRAINTYPE:
            case RTTIType::RTTI_TRIGGER:
            case RTTIType::RTTI_TRIGGERTYPE:
            case RTTIType::RTTI_UNIT:
            case RTTIType::RTTI_UNITTYPE:
            case RTTIType::RTTI_VESSEL:
            case RTTIType::RTTI_VESSELTYPE:
            default:
              retval = std::max(retval, game::MOVE_DESTROYABLE);
              break;
          }
        } else {
          retval = std::max(retval, game::MOVE_CLOAK);
        }
      }
      //			}
    }

    /*
    **	Move to next object in chain.
    */
    obj = obj->Next;
  }

  /*
  **	If foot soldiers cannot travel on the cell -- consider it impassable.
  */
  if (retval == game::MOVE_OK && !IsTethered &&
      TheRules().ground().at(cellptr->Land_Type()).Cost.at(SPEED_FOOT) == 0) {
    return game::MOVE_NO;
  }

  /*
  ** if a unit has the cell reserved then we just can't go in there.
  */
  if (retval == game::MOVE_OK && cellptr->Flag.Has(game::Occupant::kVehicle)) {
    return game::MOVE_NO;
  }

  /*
  ** if a block of infantry has the cell reserved then there are two
  ** possibilities...
  */
  if (cellptr->InfType != HOUSE_NONE) {
    if (House->Is_Ally(cellptr->InfType)) {
      if (cellptr->Flag.AllSpots()) {
        retval = std::max(retval, game::MOVE_MOVING_BLOCK);
      }
    } else {
      if (Combat_Damage() > 0) {
        retval = std::max(retval, game::MOVE_DESTROYABLE);
      } else {
        return game::MOVE_NO;
      }
    }
  }

  /*
  **	If it is still ok to move the infantry, then perform the last check
  **	to see if the cell is already full of infantry.
  */
  if (retval == game::MOVE_OK && cellptr->Flag.AllSpots()) {
    return game::MOVE_NO;
  }

  /*
  **	Return with the most severe reason why this cell would be impassable.
  */
  return retval;
}

/***********************************************************************************************
 * InfantryClass::Overlap_List -- The list of cells that the infantry overlaps,
 *but doesn't occ*
 *                                                                                             *
 *    This is a rendering support routine that will return a pointer to a list
 *of cell offsets * that specify the cells the infantry unit is currently
 *overlapping (graphic wise) but     * is not considered to occupy. This list is
 *used to update the map display.                *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns a pointer to an offset list for cells that the unit overlaps
 *but doesn't   * occupy. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. *
 *=============================================================================================*/
std::span<const int16_t> InfantryClass::Overlap_List(bool /*redraw*/) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (Class->IsDog) {
    return OverlappedCellOffsets(
        Coord, 24 + (Doing == DO_DOG_MAUL ? 40 : 0) +
                   (Doing >= DO_GUN_DEATH && Doing <= DO_FIRE_DEATH ? 40 : 0));
  }
  /*
   **	The default infantry rectangle will be as large as the largest shape the
   *infantry *	can be.
   */

  static constexpr base::Rect rect{-16, -24, 32, 36};
  return OverlappedCellOffsets(Coord, rect, true);

  //		return(OverlappedCellOffsets(Coord, 24 /*+ ((Doing > DO_WALK ||
  // IsSelected)?12:0)*/ ));
}

/***********************************************************************************************
 * InfantryClass::Can_Fire -- Can the infantry fire its weapon? *
 *                                                                                             *
 *    Determines if the infantry unit can fire on the target. If it can't fire,
 *then the       * reason why is returned. *
 *                                                                                             *
 * INPUT:   target   -- The target to determine if the infantry can fire upon. *
 *                                                                                             *
 * OUTPUT:  Returns the fire error type that indicates if the infantry can fire
 *and if it      * can't, why not. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. * 06/27/1995 JLB : Flame thrower can
 *fire while prone now.                                  *
 *=============================================================================================*/
game::FireErrorType InfantryClass::Can_Fire(Target target, int which) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	Don't allow firing if the infantry is still firing on previous target.
  */
  //	if (IsFiring) return(FIRE_REARM);

  /*
  ** If a medic is shooting at a healed target, let's declare the target
  ** illegal so he won't be constantly healing healed infantrymen.
  */
  if (Combat_Damage() < 0) {
    const TechnoClass* targ = target.AsTechno();
    if (targ == nullptr || targ->Health_Ratio() >= TheRules().ConditionGreen) {
      return game::FIRE_ILLEGAL;
    }
  }

  /*
  **	If this unit cannot fire while moving, then bail.
  */
  if (IsDriving || (NavCom && Doing != DO_NOTHING &&
                    !MasterDoControls.at(Doing).Interrupt)) {
    return game::FIRE_MOVING;
  }

  return FootClass::Can_Fire(target, which);
}

/***********************************************************************************************
 * InfantryClass::Enter_Idle_Mode -- The infantry unit enters idle mode by this
 *routine.       *
 *                                                                                             *
 *    Use this routine when the infantry unit as accomplished its task and needs
 *to find       * something to do. The default behavior is to enter some idle
 *state such as guarding.      *
 *                                                                                             *
 * INPUT:   initial  -- Is this called when the unit just leaves a factory or is
 *initially     * or is initially placed on the map? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Enter_Idle_Mode(bool /*initial*/) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  MissionType order = MISSION_GUARD;

  if (TarCom) {
    order = MISSION_ATTACK;
    if (mission_state().current() == MISSION_SABOTAGE) {
      order = MISSION_SABOTAGE;
    }
    if (mission_state().current() == MISSION_CAPTURE) {
      order = MISSION_CAPTURE;
    }
  } else {
    Handle_Navigation_List();

    if (NavCom) {
      order = MISSION_MOVE;
      if (mission_state().current() == MISSION_CAPTURE) {
        order = MISSION_CAPTURE;
      }
      if (mission_state().current() == MISSION_SABOTAGE) {
        order = MISSION_SABOTAGE;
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

      if (Class->IsDog) {
        if (House->IsHuman || Team != nullptr) {
          order = MISSION_GUARD;
        } else {
          order = MISSION_GUARD_AREA;
          ArchiveTarget = Target::FromCell(Cell::Containing(Center_Coord()));
        }
      } else {
        if (House->IsHuman || Team != nullptr) {
          order = MISSION_GUARD;
        } else {
          if (House->IQ < TheRules().IQGuardArea) {
            order = MISSION_GUARD;
          } else {
            if (Is_Weapon_Equipped()) {
              order = MISSION_GUARD_AREA;
            } else {
              order = MISSION_GUARD;
            }
          }
        }
      }
    }
  }
  Assign_Mission(order);
}

/***********************************************************************************************
 * InfantryClass::Random_Animate -- Randomly animate the infantry (maybe) *
 *                                                                                             *
 *    This routine is the random animator initiator for infantry units. This
 *routine should    * be called regularly. On occasion, it will cause the
 *infantry to go into an idle          * animation. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/01/1994 JLB : Created. * 12/13/1994 JLB : Does random facing
 *change.                                               * 07/02/1995 JLB :
 *Nikoomba special effects.                                                *
 *=============================================================================================*/
bool InfantryClass::Random_Animate() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (Is_Ready_To_Random_Animate()) {
    IdleTimer.Set(
        RandomPick(TheRules().RandomAnimateTime * (kTicksPerMinute / 2),
                   TheRules().RandomAnimateTime * (kTicksPerMinute * 2)));

    /*
    **	Scared infantry will always follow the golden rule of civilians;
    **		"When in darkness or in doubt, run in circles, scream, and
    *shout!"
    */
    if (Class->IsFraidyCat && !House->IsHuman && Fear > FEAR_ANXIOUS) {
      Scatter(Coordinate{}, true);
      return true;
    }

    switch (RandomPick(0, 10)) {
      case 0:
        if (Class->IsDog) {
          Do_Action(DO_IDLE1);
        }
        break;

      case 1:
        Do_Action(DO_SALUTE1);
        break;

      case 2:
        Do_Action(DO_SALUTE2);
        break;

      case 3:
        Do_Action(DO_GESTURE1);
        break;

      case 4:
        Do_Action(DO_GESTURE2);
        break;

      case 5:
        Do_Action(DO_IDLE1);
        break;

      case 6:
        Mark(MARK_CHANGE_REDRAW);
        PrimaryFacing.SnapTo(game::DirectionOf(
            RandomPick(game::Facing::kNorth, game::Facing::kNorthWest)));
        Mark(MARK_CHANGE_REDRAW);
        break;

      case 7:
        Do_Action(DO_IDLE2);
        Mark(MARK_CHANGE_REDRAW);
        PrimaryFacing.SnapTo(game::DirectionOf(
            RandomPick(game::Facing::kNorth, game::Facing::kNorthWest)));
        Mark(MARK_CHANGE_REDRAW);
        if (!IsSelected && IsOwnedByPlayer && *this == INFANTRY_TANYA &&
            LocalRandomPick(0, 2) == 0) {
          PlaySoundEffectAt(VOC_TANYA_SHAKE, Coord);
        }
        break;

      /*
      **	On occasion, civilian types will wander about.
      */
      case 8:
        Mark(MARK_CHANGE_REDRAW);
        PrimaryFacing.SnapTo(game::DirectionOf(
            RandomPick(game::Facing::kNorth, game::Facing::kNorthWest)));
        Mark(MARK_CHANGE_REDRAW);
        if (!House->IsHuman && Class->IsFraidyCat) {
          Scatter(Coordinate{}, true);
        }
        break;

      case 9:
      case 10:
        Mark(MARK_CHANGE_REDRAW);
        PrimaryFacing.SnapTo(game::DirectionOf(
            RandomPick(game::Facing::kNorth, game::Facing::kNorthWest)));
        Mark(MARK_CHANGE_REDRAW);
        break;

      default:
        break;
    }
    return true;
  }
  return false;
}

/***********************************************************************************************
 * InfantryClass::Scatter -- Causes the infantry to scatter to nearby cell. *
 *                                                                                             *
 *    This routine is used when the infantry should scatter to a nearby cell.
 *Scattering       * occurs as an occasional consequence of being fired upon. It
 *is one of the features       * that makes infantry so "charming". *
 *                                                                                             *
 * INPUT:   threat   -- The coordinate source of the threat that is causing the
 *infantry to    * scatter. If the threat isn't from a particular direction,
 *then this    * parameter will be nullptr. *
 *                                                                                             *
 *          forced   -- The threat is real and a serious effort to scatter
 *should be made.     *
 *                                                                                             *
 *          nokidding-- The scatter should affect the player's infantry even if
 *it otherwise   * wouldn't have. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/24/1994 JLB : Created. * 12/12/1994 JLB : Flame thrower
 *infantry always scatter.                                   * 08/02/1996 JLB :
 *Added the nokidding parameter                                            *
 *=============================================================================================*/
void InfantryClass::Scatter(Coordinate threat, bool forced, bool nokidding) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	A unit that is in the process of going somewhere will never scatter.
  */
  if (IsDriving) {
    forced = false;
  }

  /*
  **	Certain missions prevent scattering regardless of whether it would be
  **	a good idea or not.
  */
  if (!TheRules().mission_control().at(mission_state().current()).IsScatter &&
      !forced) {
    return;
  }

  /*
  **	If the infantry is currently engaged in legitimate combat, then don't
  **	scatter unless forced to.
  */
  if (!Class->IsFraidyCat && TarCom && !forced) {
    return;
  }

  /*
  **	Don't scatter if performing an action that can't be interrupted.
  */
  if (Doing != DO_NOTHING && !MasterDoControls.at(Doing).Interrupt) {
    return;
  }

  /*
  **	For human players, don't scatter the infantry, if the special
  **	flag has not been enabled that allows infantry scatter.
  */
  if (!TheRules().IsScatter && !nokidding && House->IsHuman && !forced &&
      Team == nullptr) {
    return;
  }

  if (forced || Class->IsFraidyCat /*|| !(RandomPick(1, 4) == 1)*/) {
    game::Facing toface = game::Facing::kNone;

    if (threat) {
      toface = game::NearestFacing(Direction8(threat, Coord));
      toface = toface + static_cast<game::Facing>(RandomPick(0, 4) - 2);
    } else {
      const Coordinate coord = Center_Coord().Fraction();

      if (coord != Coordinate::CellCenterOffset()) {
        toface = game::NearestFacing(
            game::Direction8Toward({0x0080, 0x0080}, {coord.x(), coord.y()}));
      } else {
        toface = game::NearestFacing(PrimaryFacing.current());
      }
      toface = toface + static_cast<game::Facing>(RandomPick(0, 4) - 2);
    }

    Cell newcell{};
    Cell altcell{};
    bool found = false;
    for (const game::Facing face : magic_enum::enum_values<game::Facing>()) {
      const game::Facing newface = toface + face;
      newcell = AdjacentCell(Cell::Containing(Coord), newface);

      if (TheMap().In_Radar(newcell) &&
          Can_Enter_Cell(newcell) == game::MOVE_OK) {
        if (altcell.index() == 0) {
          altcell = newcell;
        }
        if (!TheMap().at(newcell).Is_Bridge_Here()) {
          found = true;
          break;
        }
      }
    }
    if (!found) {
      newcell = Cell{};
    }

    if (newcell.index() == 0) {
      newcell = altcell;
    }

    if (newcell.index() != 0) {
      Assign_Mission(MISSION_MOVE);
      Assign_Destination(Target::FromCell(newcell));
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Do_Action -- Launches the infantry into an animation sequence.
 **
 *                                                                                             *
 *    This starts the infantry into a choreographed animation sequence. These
 *sequences can    * be as simple as standing up or lying down, but can also be
 *complex, such as dying or     * performing some idle animation. *
 *                                                                                             *
 * INPUT:   todo     -- The choreographed sequence to start. *
 *                                                                                             *
 *          force    -- Force starting this animation even if the current
 *animation is flagged * as uninterruptible. This is necessary for death
 *animations.            *
 *                                                                                             *
 * OUTPUT:  bool; Was the animation started? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/24/1994 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Do_Action(DoType todo, bool force) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (todo == DO_NOTHING ||
      base::At(Class->DoControls, base::ToSize(static_cast<int>(todo))).Count ==
          0) {
    return false;
  }

  if (*this == INFANTRY_SPY && todo >= DO_GESTURE1) {
    todo = static_cast<DoType>(static_cast<int>(DO_IDLE1) + RandomPick(0, 1));
  }

  if (todo != Doing &&
      (Doing == DO_NOTHING || force || MasterDoControls.at(Doing).Interrupt)) {
    Mark(MARK_OVERLAP_UP);
    Doing = todo;
    Mark(MARK_OVERLAP_DOWN);
    if (todo == DO_IDLE1 || todo == DO_IDLE2) {
      animation().SetFramesPerStage(
          TheOptions().Normalize_Delay(MasterDoControls.at(Doing).Rate));
    } else {
      animation().SetFramesPerStage(MasterDoControls.at(Doing).Rate);
    }
    animation().set_stage(0);

    /*
    **	Kludge to make sure that if infantry is in the dying animation, it isn't
    *still *	moving as well.
    */
    if (Strength == 0) {
      Stop_Driver();
    }

    /*
    **	Since the animation sequence might be interrupted. Set any flags
    **	necessary so that if interrupted, the affect on the infantry is
    **	still accomplished.
    */
    switch (todo) {
      case DO_LIE_DOWN:
        IsProne = true;
        break;

      case DO_GET_UP:
        IsProne = false;
        break;

      case DoType::DO_NOTHING:
      case DoType::DO_STAND_READY:
      case DoType::DO_STAND_GUARD:
      case DoType::DO_PRONE:
      case DoType::DO_WALK:
      case DoType::DO_FIRE_WEAPON:
      case DoType::DO_CRAWL:
      case DoType::DO_FIRE_PRONE:
      case DoType::DO_IDLE1:
      case DoType::DO_IDLE2:
      case DoType::DO_GUN_DEATH:
      case DoType::DO_EXPLOSION_DEATH:
      case DoType::DO_EXPLOSION2_DEATH:
      case DoType::DO_GRENADE_DEATH:
      case DoType::DO_FIRE_DEATH:
      case DoType::DO_GESTURE1:
      case DoType::DO_SALUTE1:
      case DoType::DO_GESTURE2:
      case DoType::DO_SALUTE2:
      case DoType::DO_DOG_MAUL:
      default:
        break;
    }

    return true;
  }

  return false;
}

/***********************************************************************************************
 * InfantryClass::Stop_Driver -- Stops the infantry from moving any further. *
 *                                                                                             *
 *    This is used to stop the infantry from animating in movement. This
 *function will stop    * the infantry moving and revert it to either a prone or
 *standing.                         *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the driving stopped? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/24/1994 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Stop_Driver() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (Head_To_Coord()) {
    /*
    **	Remove the "reservation" bit in the destination location.
    */
    Clear_Occupy_Bit(Head_To_Coord());
  }

  /*
  **	Set the occupation bit at the current location.
  */
  Set_Occupy_Bit(Coord);

  if (Class->IsDog) {
    Do_Action(DO_STAND_READY);
  } else {
    if (IsProne) {
      Do_Action(DO_PRONE);
    } else {
      Do_Action(DO_STAND_READY);
    }
  }

  IsZoneCheat = Can_Enter_Cell(Cell::Containing(Coord)) != game::MOVE_OK;

  return FootClass::Stop_Driver();
}

/***********************************************************************************************
 * InfantryClass::Start_Driver -- Handles giving immediate destination and move
 *orders.        *
 *                                                                                             *
 *    Use this routine to being the infantry moving toward the destination
 *specified. The      * destination is first checked to see if there is a free
 *spot available. Then the infantry * reserves that spot and begins movement
 *toward it.                                        *
 *                                                                                             *
 * INPUT:   headto   -- The coordinate location desired for the infantry to head
 *to.           *
 *                                                                                             *
 * OUTPUT:  bool; Was the infantry successfully started on its journey? Failure
 *may be because * the specified destination could not contain the infantry
 *unit.               *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/21/1994 JLB : Created. * 05/14/1995 JLB : Tries to move to
 *closest spot possible.                                  * 05/15/1995 JLB :
 *Uses closest spot if moving onto transport.                              *
 *=============================================================================================*/
bool InfantryClass::Start_Driver(Coordinate& headto) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  const Coordinate old = headto;

  /*
  **	Convert the head to coordinate to a legal sub-position location.
  */
  headto = TheMap().at(headto).Closest_Free_Spot(MoveCoordinate(
      headto, DirectionTo(headto) + game::Direction::kSouth, 0x007C));
  if (!headto && Can_Enter_Cell(Cell::Containing(old)) == game::MOVE_OK) {
    headto = TheMap().at(old).Closest_Free_Spot(
        MoveCoordinate(old, DirectionTo(headto) + game::Direction::kSouth,
                       0x0080),
        true);
  }

  /*
  **	If the infantry started moving, then fixup the occupation bits.
  */
  if (headto && FootClass::Start_Driver(headto)) {
    if (!IsActive) {
      return false;
    }

    /*
    **	Remove the occupation bit from the infantry's current location.
    */
    Clear_Occupy_Bit(Coord);

    /*
    **	Set the occupation bit for the new headto location.
    */
    Set_Occupy_Bit(headto);
    return true;
  }

  return false;
}

/***********************************************************************************************
 * InfantryClass::Limbo -- Performs cleanup operations needed when limboing. *
 *                                                                                             *
 *    This routine will clean up the infantry occupation bits (as necessary) as
 *well as stop   * the infantry movement process when it gets limboed. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the infantry unit limboed? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/22/1994 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Limbo() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (!IsInLimbo) {
    Stop_Driver();

    Clear_Occupy_Bit(Coord);
  }
  return FootClass::Limbo();
}

/***********************************************************************************************
 * InfantryClass::Fire_At -- Fires projectile from infantry unit. *
 *                                                                                             *
 *    Use this routine when the infantry unit wishes to fire a projectile. This
 *routine        * will launch the projectile and perform any other necessary
 *infantry specific operations. *
 *                                                                                             *
 * INPUT:   target   -- The target of the attack. *
 *                                                                                             *
 *          which    -- Which weapon to use for firing. 0=primary, 1=secondary.
 **
 *                                                                                             *
 * OUTPUT:  Returns with pointer to the projectile launched. If none could be
 *launched, then   * nullptr is returned. If there is already the maximum bullet
 *objects in play, then     * this could happen. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/26/1994 JLB : Created. *
 *=============================================================================================*/
BulletClass* InfantryClass::Fire_At(Target target, int which) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  Mark(MARK_OVERLAP_UP);
  IsFiring = false;
  Mark(MARK_OVERLAP_DOWN);

  BulletClass* bullet = FootClass::Fire_At(target, which);
  /*
  **	For fraidycat infantry that run out of ammo, always go into
  **	a maximum fear state at that time.
  */
  if ((bullet != nullptr && !IsInLimbo) && (Class->IsFraidyCat && !Ammo)) {
    Fear = FEAR_MAXIMUM;
    if (mission_state().current() == MISSION_ATTACK ||
        mission_state().current() == MISSION_HUNT) {
      Assign_Mission(MISSION_GUARD);
    }
  }

  return bullet;
}

/***********************************************************************************************
 * InfantryClass::Unlimbo -- Unlimbo infantry unit in legal sub-location. *
 *                                                                                             *
 *    This will attempt to unlimbo the infantry unit at the designated
 *coordinate, but will    * ensure that the coordinate is a legal subposition. *
 *                                                                                             *
 * INPUT:   coord    -- The coordinate to unlimbo the infantry at. *
 *                                                                                             *
 *          facing   -- The desired initial facing for the infantry unit. *
 *                                                                                             *
 *          strength -- The desired initial strength for the infantry unit. *
 *                                                                                             *
 *          mission  -- The desired initial mission for the infantry unit. *
 *                                                                                             *
 * OUTPUT:  bool; Was the infantry unlimboed successfully? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/26/1994 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Unlimbo(Coordinate coord, game::Direction facing) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	Make sure that the infantry start in a legal position on the map.
  */
  coord = TheMap().at(coord).Closest_Free_Spot(coord,
                                               TheWorld().scenario_init() != 0);
  if (!coord) {
    return false;
  }

  if (FootClass::Unlimbo(coord, facing)) {
    /*
    **	Ensure that the owning house knows about the
    **	new object.
    */
    House->IScan |= ScanBit(static_cast<int>(Class->Type));
    House->ActiveIScan |= ScanBit(static_cast<int>(Class->Type));

    /*
    **	If there is no sight range, then this object isn't discovered by the
    *player unless *	it actually appears in a cell mapped by the player.
    */
    if (Class->SightRange == 0) {
      IsDiscoveredByPlayer = false;
    }

    Set_Occupy_Bit(coord);
    return true;
  }
  return false;
}

/***********************************************************************************************
 * InfantryClass::Greatest_Threat -- Determines greatest threat (target) for
 *infantry unit.    *
 *                                                                                             *
 *    This routine intercepts the Greatest_Threat request and adds the
 *appropriate target      * types to search for. For regular infantry, this
 *consists of all the ground types. For    * rocket launching infantry, this
 *also includes aircraft.                                  *
 *                                                                                             *
 * INPUT:   threat   -- The basic threat control value. *
 *                                                                                             *
 * OUTPUT:  Returns with the best target for this infantry unit to attack. If no
 *suitable      * target could be found, then Target{} is returned. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/01/1995 JLB : Created. * 09/28/1995 JLB : Engineers try to
 *recapture buildings first.                              *
 *=============================================================================================*/
Target InfantryClass::Greatest_Threat(ThreatType threat)  // const
{
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  **	Engineers consider only buildings that can be captured as being a
  *threat. All others *	are ignored. If there is a building that needs to be
  *recaptured and it is nearby *	then automatically head toward it to
  *recapture it.
  */
  if (!House->IsHuman && Class->IsCapture && !Is_Weapon_Equipped()) {
    if (House->ToCapture != Target{} && Distance(House->ToCapture) < 0x0F00) {
      return House->ToCapture;
    }
    threat = threat | THREAT_CAPTURE;
  }

  if (!Is_Weapon_Equipped()) {
    if (!Class->IsCapture && *this != INFANTRY_RENOVATOR &&
        *this != INFANTRY_SPY && *this != INFANTRY_THIEF) {
      return Target{};
    }
  }

  /*
  **	Special hack to make Tanya not auto-fire if controlled by a
  **	human player.
  */
  if (*this == INFANTRY_TANYA && House->IsHuman) {
    return Target{};
  }

  if (Class->PrimaryWeapon != nullptr) {
    threat = threat | Class->PrimaryWeapon->Allowed_Threats();
  }
  if (Class->SecondaryWeapon != nullptr) {
    threat = threat | Class->SecondaryWeapon->Allowed_Threats();
  }

  /*
  **	Organic weapon types don't consider anything but infantry to be a
  *threat. Such *	weapon types would be the dog jaw and the medic first
  *aid kit.
  */
  if (Class->PrimaryWeapon != nullptr &&
      Class->PrimaryWeapon->WarheadPtr->IsOrganic) {
    threat = threat &
             ~(THREAT_BUILDINGS | THREAT_VEHICLES | THREAT_BOATS | THREAT_AIR);
  }

  /*
  **	Human controlled infantry don't automatically fire upon buildings.
  */
  if (Is_Weapon_Equipped() && House->IsHuman) {
    threat = threat & ~THREAT_BUILDINGS;
  }

  /*
  **	If this is a bomber type, then allow buildings to be considered a
  *threat.
  */
  if (Class->IsBomber && !House->IsHuman) {
    threat = threat | THREAT_BUILDINGS;
  }

  /*
  ** Special hack: if it's a thief, then the only possible objects to
  ** consider are tiberium-processing objects (silos & refineries).
  */
  if (*this == INFANTRY_THIEF) {
    threat = threat | THREAT_CAPTURE | THREAT_TIBERIUM;
    //		threat = (ThreatType)(THREAT_CAPTURE | THREAT_TIBERIUM);
  }
  return FootClass::Greatest_Threat(threat);
}

/***********************************************************************************************
 * InfantryClass::Response_Select -- Plays infantry audio response due to being
 *selected.      *
 *                                                                                             *
 *    This routine handles playing an audio response as a result of the player
 *selecting the   * infantry unit. This occurs prior to giving it an order and
 *may not be followed by any    * order at all. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/01/1995 JLB : Created. * 05/05/1995 JLB : Rambo response types
 *added.                                              *
 *=============================================================================================*/
void InfantryClass::Response_Select() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (!TheGameState().allow_voice()) {
    return;
  }

  if (Class->IsCivilian && *this != INFANTRY_EINSTEIN) {
    VocType response = VOC_NONE;
    if (Class->IsFemale) {
      response = VOC_GIRL_YEAH;
    } else {
      response = VOC_GUY_YEAH;
    }
    PlaySoundEffect(response, Fixed(1), ID + 1);

  } else {
    static const VocType _eng_response[] = {VOC_ENG_YES, VOC_ENG_ENG};
    static const VocType _ein_response[] = {VOC_E_AH};
    static const VocType _dog_response[] = {VOC_DOG_YES};
    static const VocType _spy_response[] = {VOC_SPY_COMMANDER, VOC_SPY_YESSIR};
    static const VocType _medic_response[] = {VOC_MED_REPORTING,
                                              VOC_MED_YESSIR};
    static const VocType _tanya_response[] = {VOC_TANYA_YEA, VOC_TANYA_YES,
                                              VOC_TANYA_WHATS};
    static const VocType _thief_response[] = {VOC_THIEF_YEA, VOC_THIEF_WHAT};
    static const VocType _default_response[] = {
        VOC_ACKNOWL, VOC_REPORT, VOC_REPORT, VOC_YESSIR,
        VOC_YESSIR,  VOC_READY,  VOC_AWAIT};
    static const VocType _stavros[] = {VOC_STAVCMDR, VOC_STAVYES};
    static const VocType _mechanic_response[] = {VOC_MECHHOWDY1, VOC_MECHHUH1,
                                                 VOC_MECHLAFF1};
    static const VocType _shock_response[] = {VOC_STYES1, VOC_STJUMP1,
                                              VOC_STJUICE1};

    int size = 0;
    std::span<const VocType> response;
    HousesType house = ThePlayer()->ActLike;
    switch (Class->Type) {
      case INFANTRY_GENERAL:
        if (house != HOUSE_USSR && house != HOUSE_BAD) {
          response = _stavros;
          size = std::ssize(_stavros);
        } else {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        house = HOUSE_USSR;
        break;

      case INFANTRY_DOG:
        response = _dog_response;
        size = std::ssize(_dog_response);
        break;

      case INFANTRY_EINSTEIN:
        response = _ein_response;
        size = std::ssize(_ein_response);
        break;

      case INFANTRY_SPY:
        response = _spy_response;
        size = std::ssize(_spy_response);
        if (house == HOUSE_USSR) {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        break;

      case INFANTRY_MEDIC:
        response = _medic_response;
        size = std::ssize(_medic_response);
        break;
      case INFANTRY_MECHANIC:
        response = _mechanic_response;
        size = std::ssize(_mechanic_response);
        break;
      case INFANTRY_SHOCK:
        response = _shock_response;
        size = std::ssize(_shock_response);
        break;
      case INFANTRY_TANYA:
        response = _tanya_response;
        size = std::ssize(_tanya_response);
        break;

      case INFANTRY_THIEF:
        response = _thief_response;
        size = std::ssize(_thief_response);
        break;

      case INFANTRY_RENOVATOR:
        response = _eng_response;
        size = std::ssize(_eng_response);
        break;

      case InfantryType::INFANTRY_NONE:
      case InfantryType::INFANTRY_E1:
      case InfantryType::INFANTRY_E2:
      case InfantryType::INFANTRY_E3:
      case InfantryType::INFANTRY_E4:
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
      case InfantryType::INFANTRY_DELPHI:
      case InfantryType::INFANTRY_CHAN:
      default:
        response = _default_response;
        size = std::ssize(_default_response);
        break;
    }
    if (!response.empty()) {
      PlaySoundEffect(
          base::At(response, base::ToSize(LocalRandomPick(0, size - 1))),
          Fixed(1), ID + 1, house);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Response_Move -- Plays infantry response to movement order. *
 *                                                                                             *
 *    When the infantry is given the order to move, this routine handles the
 *audio response    * generated by the infantry unit. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/01/1995 JLB : Created. * 05/05/1995 JLB : Rambo response types
 *added.                                              *
 *=============================================================================================*/
void InfantryClass::Response_Move() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (!TheGameState().allow_voice()) {
    return;
  }

  if (Class->IsCivilian && *this != INFANTRY_EINSTEIN) {
    const VocType response = Class->IsFemale ? VOC_GIRL_OKAY : VOC_GUY_OKAY;
    PlaySoundEffect(response, Fixed(1), ID + 1);

  } else {
    static const VocType _eng_response[] = {VOC_ENG_AFFIRM, VOC_ENG_AFFIRM};
    static const VocType _ein_response[] = {VOC_E_OK, VOC_E_YES};
    static const VocType _dog_response[] = {VOC_DOG_BARK};
    static const VocType _spy_response[] = {VOC_SPY_ONWAY, VOC_SPY_KING,
                                            VOC_SPY_INDEED};
    static const VocType _medic_response[] = {VOC_MED_AFFIRM, VOC_MED_MOVEOUT};
    // Only the English speech set has the "rock and roll" line.
    static constexpr auto _tanya_response = [] {
      if constexpr (config::kIsEnglish) {
        return std::array{VOC_TANYA_THERE, VOC_TANYA_ROCK};
      } else {
        return std::array{VOC_TANYA_THERE, VOC_TANYA_GIVE};
      }
    }();
    static const VocType _thief_response[] = {VOC_THIEF_MOVEOUT, VOC_THIEF_OKAY,
                                              VOC_THIEF_AFFIRM};
    static const VocType _default_response[] = {
        VOC_ROGER, VOC_RIGHT_AWAY, VOC_UGOTIT, VOC_AFFIRM, VOC_AFFIRM};
    static const VocType _stavros[] = {VOC_STAVMOV, VOC_STAVCRSE};
    static const VocType _mechanic[] = {VOC_MECHYES1, VOC_MECHRISE1,
                                        VOC_MECHHEAR1, VOC_MECHBOSS1};
    static const VocType _shock[] = {VOC_STPOWER1, VOC_STDANCE1, VOC_STCHRGE1};

    int size = 0;
    std::span<const VocType> response;
    HousesType house = ThePlayer()->ActLike;
    switch (Class->Type) {
      case INFANTRY_GENERAL:
        if (house != HOUSE_USSR && house != HOUSE_BAD) {
          response = _stavros;
          size = std::ssize(_stavros);
        } else {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        house = HOUSE_USSR;
        break;

      case INFANTRY_DOG:
        response = _dog_response;
        size = std::ssize(_dog_response);
        break;

      case INFANTRY_EINSTEIN:
        response = _ein_response;
        size = std::ssize(_ein_response);
        break;

      case INFANTRY_RENOVATOR:
        response = _eng_response;
        size = std::ssize(_eng_response);
        break;

      case INFANTRY_SPY:
        response = _spy_response;
        size = std::ssize(_spy_response);
        if (house == HOUSE_USSR) {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        break;

      case INFANTRY_MEDIC:
        response = _medic_response;
        size = std::ssize(_medic_response);
        break;

      case INFANTRY_MECHANIC:
        response = _mechanic;
        size = std::ssize(_mechanic);
        break;

      case INFANTRY_SHOCK:
        response = _shock;
        size = std::ssize(_shock);
        break;

      case INFANTRY_TANYA:
        response = _tanya_response;
        size = std::ssize(_tanya_response);
        break;

      case INFANTRY_THIEF:
        response = _thief_response;
        size = std::ssize(_thief_response);
        break;

      case InfantryType::INFANTRY_NONE:
      case InfantryType::INFANTRY_E1:
      case InfantryType::INFANTRY_E2:
      case InfantryType::INFANTRY_E3:
      case InfantryType::INFANTRY_E4:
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
      case InfantryType::INFANTRY_DELPHI:
      case InfantryType::INFANTRY_CHAN:
      default:
        response = _default_response;
        size = std::ssize(_default_response);
        break;
    }
    if (!response.empty()) {
      PlaySoundEffect(
          base::At(response, base::ToSize(LocalRandomPick(0, size - 1))),
          Fixed(1), ID + 1, house);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Response_Attack -- Plays infantry audio response to attack
 *order.            *
 *                                                                                             *
 *    When the player gives an infantry unit the order to attack, this routine
 *handles         * the audio response by that unit. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/01/1995 JLB : Created. * 05/05/1995 JLB : Rambo response types
 *added.                                              *
 *=============================================================================================*/
void InfantryClass::Response_Attack() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (!TheGameState().allow_voice()) {
    return;
  }

  if (Class->IsCivilian && *this != INFANTRY_EINSTEIN) {
    const VocType response = Class->IsFemale ? VOC_GIRL_OKAY : VOC_GUY_OKAY;
    PlaySoundEffect(response, Fixed(1), ID + 1);

  } else {
    static const VocType _eng_response[] = {VOC_ENG_AFFIRM, VOC_ENG_AFFIRM};
    static const VocType _dog_response[] = {VOC_DOG_GROWL2};
    static const VocType _ein_response[] = {VOC_E_OK, VOC_E_YES};
    static const VocType _spy_response[] = {VOC_SPY_ONWAY, VOC_SPY_KING,
                                            VOC_SPY_INDEED};
    static const VocType _medic_response[] = {VOC_MED_AFFIRM, VOC_MED_MOVEOUT};
    static constexpr auto _tanya_response = [] {
      if constexpr (config::kIsEnglish) {
        return std::array{VOC_TANYA_CHEW, VOC_TANYA_CHING, VOC_TANYA_LAUGH};
      } else {
        return std::array{VOC_TANYA_CHEW, VOC_TANYA_CHING, VOC_TANYA_LAUGH,
                          VOC_TANYA_ROCK};
      }
    }();
    static const VocType _thief_response[] = {VOC_NONE};
    static const VocType _default_response[] = {
        VOC_RIGHT_AWAY, VOC_AFFIRM, VOC_AFFIRM, VOC_UGOTIT,
        VOC_NO_PROB,    VOC_YESSIR, VOC_YESSIR, VOC_YESSIR};
    static const VocType _stavros[] = {VOC_STAVCRSE};
    static const VocType _mechanic[] = {VOC_MECHYEEHAW1, VOC_MECHHOTDIG1,
                                        VOC_MECHWRENCH1};
    static const VocType _shock[] = {VOC_STLIGHT1, VOC_STBURN1, VOC_STCRISP1,
                                     VOC_STSHOCK1};

    int size = 0;
    std::span<const VocType> response;
    HousesType house = ThePlayer()->ActLike;
    switch (Class->Type) {
      case INFANTRY_GENERAL:
        if (house != HOUSE_USSR && house != HOUSE_BAD) {
          response = _stavros;
          size = std::ssize(_stavros);
        } else {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        house = HOUSE_USSR;
        break;

      case INFANTRY_DOG:
        response = _dog_response;
        size = std::ssize(_dog_response);
        break;

      case INFANTRY_SPY:
        response = _spy_response;
        size = std::ssize(_spy_response);
        if (house == HOUSE_USSR) {
          response = _default_response;
          size = std::ssize(_default_response);
        }
        break;

      case INFANTRY_EINSTEIN:
        response = _ein_response;
        size = std::ssize(_ein_response);
        break;

      case INFANTRY_RENOVATOR:
        response = _eng_response;
        size = std::ssize(_eng_response);
        break;

      case INFANTRY_MEDIC:
        response = _medic_response;
        size = std::ssize(_medic_response);
        break;

      case INFANTRY_MECHANIC:
        response = _mechanic;
        size = std::ssize(_mechanic);
        break;

      case INFANTRY_SHOCK:
        response = _shock;
        size = std::ssize(_shock);
        break;

      case INFANTRY_TANYA:
        response = _tanya_response;
        size = std::ssize(_tanya_response);
        break;

      case INFANTRY_THIEF:
        response = _thief_response;
        size = std::ssize(_thief_response);
        break;

      case InfantryType::INFANTRY_NONE:
      case InfantryType::INFANTRY_E1:
      case InfantryType::INFANTRY_E2:
      case InfantryType::INFANTRY_E3:
      case InfantryType::INFANTRY_E4:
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
      case InfantryType::INFANTRY_DELPHI:
      case InfantryType::INFANTRY_CHAN:
      default:
        response = _default_response;
        size = std::ssize(_default_response);
        break;
    }
    if (!response.empty()) {
      PlaySoundEffect(
          base::At(response, base::ToSize(LocalRandomPick(0, size - 1))),
          Fixed(1), ID + 1, house);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::What_Action -- Infantry units might be able to capture --
 *check.             *
 *                                                                                             *
 *    This routine checks to see if the infantry unit can capture the specified
 *object rather  * than merely attacking it. If this is the case, then
 *ACTION_CAPTURE will be returned.     *
 *                                                                                             *
 * INPUT:   object   -- The object that the mouse is currently over. *
 *                                                                                             *
 * OUTPUT:  Returns the action that will be performed if the mouse were clicked
 *over the       * object specified. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/01/1995 JLB : Created. *
 *=============================================================================================*/
ActionType InfantryClass::What_Action(ObjectClass* object) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);
  DCHECK(object != nullptr);

  ActionType action = FootClass::What_Action(object);

  /*
  ** If this is an engineer/renovator, we have to make some adjustments.
  ** If the cursor is over an enemy building, return action-none.  If it's
  ** over a friendly building, we have to return action-capture so he can
  ** renovate it.
  ** However, abort the whole thing if the building is a barrel or mine.
  */
  if (*this == INFANTRY_RENOVATOR && object->What_Am_I() == RTTI_BUILDING &&
      House->IsPlayerControl) {
    const auto* bldg = dynamic_cast<const BuildingClass*>(object);
    if (bldg->Class->IsRepairable) {
      if (House->Is_Ally(bldg)) {
        if (bldg->Health_Ratio() == 1) {
          return ACTION_NO_GREPAIR;
        }
        return ACTION_GREPAIR;
      }
      if (bldg->Class->IsCaptureable) {
        if (bldg->Health_Ratio() <= TheRules().EngineerCaptureLevel) {
          return ACTION_CAPTURE;
        }
        return ACTION_DAMAGE;
      }
    }
  }

  /*
  ** If this is a medic, and the cursor's over a friendly infantryman,
  ** execute an action-attack.  In CSII, if this is a mechanic and the
  ** cursor's over a friendly vehicle, execute an action-attack.
  */
  if (Combat_Damage() < 0 && House->IsPlayerControl) {
    if (House->Is_Ally(object)) {
      if ((object->What_Am_I() == RTTI_INFANTRY && object != this &&
           *this == INFANTRY_MEDIC) ||
          (*this == INFANTRY_MECHANIC &&
           (object->What_Am_I() == RTTI_UNIT ||
            object->What_Am_I() == RTTI_AIRCRAFT))) {
        if (object->Health_Ratio() < TheRules().ConditionGreen) {
          // If it's a mechanic force-moving into an APC, don't try to heal it.
          if (*this == INFANTRY_MECHANIC && object->What_Am_I() == RTTI_UNIT &&
              *dynamic_cast<const UnitClass*>(object) == UNIT_APC &&
              (engine::window::KeyBuffer::IsDown(TheOptions().KeyForceMove1) ||
               engine::window::KeyBuffer::IsDown(TheOptions().KeyForceMove2))) {
          } else {
            return ACTION_HEAL;
          }
        }
      }
      if (!object->Is_Techno() || !dynamic_cast<const TechnoClass*>(object)
                                       ->Techno_Type_Class()
                                       ->Max_Passengers()) {
        if (action == ACTION_GUARD_AREA || action == ACTION_MOVE) {
          return action;
        }
        return ACTION_SELECT;
      }
    } else {
      return ACTION_NOMOVE;
    }
  }

  /*
  ** Dogs can only attack infantrymen
  */
  if (Class->IsDog && action == ACTION_ATTACK &&
      object->What_Am_I() != RTTI_INFANTRY) {
    action = ACTION_NONE;
  }

  /*
  **	See if it's a commando, and if he's attacking a building,
  ** have him return ACTION_SABOTAGE instead
  */
  if (Class->IsBomber && action == ACTION_ATTACK &&
      object->What_Am_I() == RTTI_BUILDING) {
    const auto* obj = dynamic_cast<const BuildingClass*>(object);
    /*
    ** Hack: Tanya should shoot barrels, bomb other structures.
    */
    if (obj->Class->IsRepairable) {
      //		if (*obj != STRUCT_BARREL && *obj != STRUCT_BARREL3) {
      return ACTION_SABOTAGE;
    }
    return ACTION_ATTACK;
  }

  /*
  ** See if this infantry is trying to move onto where a land mine is.
  */
  if (action == ACTION_NONE && object->What_Am_I() == RTTI_BUILDING &&
      House->IsPlayerControl) {
    const StructType blah = *dynamic_cast<const BuildingClass*>(object);
    if (blah == STRUCT_AVMINE || blah == STRUCT_APMINE) {
      return ACTION_MOVE;
    }
  }

  /*
  **	There is no self-select action available for infantry types.
  */
  if (action == ACTION_SELF) {
    action = ACTION_NONE;
  }

  /*
  **	Check to see if it can enter a transporter.
  */
  if (House->Is_Ally(object) && House->IsPlayerControl && object->Is_Techno()) {
    if (object->What_Am_I() != RTTI_VESSEL ||
        *dynamic_cast<const VesselClass*>(object) != VESSEL_CARRIER) {
      switch (Transmit_Message(RADIO_CAN_LOAD,
                               dynamic_cast<TechnoClass*>(object))) {
        case RADIO_ROGER:
          action = ACTION_ENTER;
          break;

        case RADIO_NEGATIVE:
          action = ACTION_NO_ENTER;
          break;

        case RadioMessageType::RADIO_STATIC:
        case RadioMessageType::RADIO_HELLO:
        case RadioMessageType::RADIO_OVER_OUT:
        case RadioMessageType::RADIO_PICK_UP:
        case RadioMessageType::RADIO_ATTACH:
        case RadioMessageType::RADIO_DELIVERY:
        case RadioMessageType::RADIO_HOLD_STILL:
        case RadioMessageType::RADIO_UNLOADED:
        case RadioMessageType::RADIO_UNLOAD:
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
          break;
      }
    }
  }

  if (Class->IsCapture && action == ACTION_ATTACK) {
    if (!House->Is_Ally(object) &&
        // Disable capturing of helicopters
        // (object->What_Am_I() == RTTI_AIRCRAFT && ((AircraftClass
        // *)object)->Pip_Count() == 0 && *((AircraftClass *)object) ==
        // AIRCRAFT_TRANSPORT) ||
        object->What_Am_I() == RTTI_BUILDING &&
        dynamic_cast<const BuildingClass*>(object)->Class->IsCaptureable) {
      if (*this == INFANTRY_THIEF && object->What_Am_I() == RTTI_BUILDING &&
          dynamic_cast<const BuildingClass*>(object)->Class->Capacity == 0) {
        action = ACTION_NONE;
      } else {
        /*
        ** If we're trying to capture a building, make sure we can get
        ** to it.  Find an adjacent cell that's the same zone as us.
        ** The target circumstance is a naval yard that doesn't touch
        ** the shore - a total island.  In that case, we can't capture
        ** it, so we shouldn't show the action-capture cursor.
        */
        action = ACTION_CAPTURE;
        if (object->What_Am_I() == RTTI_BUILDING) {
          const Cell cell = object->As_Target().AsCell();
          const int targzone =
              TheMap().at(As_Target().AsCell()).Zones.at(Class->MZone);
          std::span<const int16_t> list =
              dynamic_cast<const BuildingClass*>(object)->Class->Occupy_List(
                  false);
          bool found = false;
          while (list.front() != kRefreshEol && !found) {
            const Cell newcell = cell.Offset(base::ConsumeFront(list));
            for (const game::Facing i :
                 magic_enum::enum_values<game::Facing>()) {
              if (std::cmp_equal(TheMap()
                                     .at(AdjacentCell(newcell, i))
                                     .Zones.at(Class->MZone),
                                 targzone)) {
                found = true;
                break;
              }
            }
          }
          if (!found) {
            action = ACTION_NONE;
          }
        }
      }
    } else {
      if (!Is_Weapon_Equipped()) {
        action = ACTION_NONE;
      }
    }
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
 * InfantryClass::Active_Click_With -- Handles action when clicking with
 *infantry soldier.     *
 *                                                                                             *
 *    This routine is called when the player clicks over an object while this
 *infantry soldier * is selected. Capture attempts are prohibited if the
 *infantry cannot capture. The         * command might respond if told to
 *sabotage something.                                     *
 *                                                                                             *
 * INPUT:   action   -- The action that is nominally to be performed. *
 *                                                                                             *
 *          object   -- The object over which the mouse was clicked. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/08/1995 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Active_Click_With(ActionType action, ObjectClass* object) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  action = What_Action(object);

  switch (action) {
    case ACTION_GREPAIR:
    case ACTION_DAMAGE:
    case ACTION_CAPTURE:
      action = ACTION_CAPTURE;
      break;

    case ACTION_HEAL:
      action = ACTION_ATTACK;
      break;

    case ACTION_SABOTAGE:
    case ACTION_ATTACK:
    case ACTION_GUARD_AREA:
    case ACTION_MOVE:
    case ActionType::ACTION_NONE:
    case ActionType::ACTION_NOMOVE:
    case ActionType::ACTION_ENTER:
    case ActionType::ACTION_SELF:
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
    case ActionType::ACTION_NO_DEPLOY:
    case ActionType::ACTION_NO_ENTER:
    case ActionType::ACTION_NO_GREPAIR:
    default:
      break;
  }

  FootClass::Active_Click_With(action, object);
}

/***********************************************************************************************
 * InfantryClass::Set_Occupy_Bit -- Sets the occupy bit cell and bit pos *
 *                                                                                             *
 * INPUT:      Cell      - the cell we are setting the bit in *
 *                                                                                             *
 *               int      - the spot index we are setting the bit for *
 *                                                                                             *
 * OUTPUT:     none *
 *                                                                                             *
 * HISTORY: * 06/08/1995 PWG : Created. *
 *=============================================================================================*/
void InfantryClass::Set_Occupy_Bit(Cell cell, int spot_index) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  ** Set the occupy position for the spot that we passed in
  */
  TheMap().at(cell).Flag.Set(static_cast<game::Occupant>(spot_index), true);

  /*
  ** Record the type of infantry that now owns the cell
  */
  TheMap().at(cell).InfType = Owner();
}

/***************************************************************************
 * InfantryClass::Clear_Occupy_Bit -- Clears occupy bit and given cell *
 *                                                                         *
 * INPUT:                                                                  *
 *                                                                         *
 * OUTPUT:                                                                 *
 *                                                                         *
 * WARNINGS:                                                               *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/08/1995 PWG : Created.                                             *
 *=========================================================================*/
void InfantryClass::Clear_Occupy_Bit(Cell cell, int spot_index) {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  /*
  ** Clear the occupy bit for the infantry in that cell
  */
  TheMap().at(cell).Flag.Set(static_cast<game::Occupant>(spot_index), false);

  /*
  ** If he was the last infantry recorded in the cell then
  ** remove the infantry ownership flag.
  */
  if (!TheMap().at(cell).Flag.AnySpot()) {
    TheMap().at(cell).InfType = HOUSE_NONE;
  }
}

/***********************************************************************************************
 * InfantryClass::Full_Name -- Fetches the full name of the infantry unit. *
 *                                                                                             *
 *    This routine will return with the full name (as a text number) for this
 *infantry         * unit. Typically, this is the normal name, but in cases of
 *civilian type survivors from   * a building explosion, it might be a
 *technician instead. In such a case, the special      * technician name number
 *is returned instead.                                              *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the full name to use for this infantry unit. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/30/1995 JLB : Created. * 10/28/1996 JLB : Spy returns "enemy
 *soldier" text name.                                   *
 *=============================================================================================*/
int InfantryClass::Full_Name() const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (IsTechnician) {
    return TXT_TECHNICIAN;
  }

  if (*this == INFANTRY_SPY && !House->IsPlayerControl) {
    return TXT_E1;
  }

  return Class->Full_Name();
}

/***********************************************************************************************
 * InfantryClass::Mission_Attack -- Intercept attack mission for special
 *handling.             *
 *                                                                                             *
 *    This routine intercepts the normal attack mission and if an engineer is
 *detected and the * target is a building, then the engineer will be
 *automatically assigned the capture       * mission. In other cases, the normal
 *attack logic will proceed.                           *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this
 *routine again. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/07/1995 JLB : Created. * 04/15/1996 BWG : Engineers can only
 *attack their own house's buildings now.               * 05/29/1996 JLB :
 *Engineers can now damage/capture enemy buildings.                        *
 *=============================================================================================*/
int InfantryClass::Mission_Attack() {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  if (Class->IsBomber && TarCom.AsBuilding()) {
    Assign_Destination(TarCom);
    Assign_Mission(MISSION_SABOTAGE);
    return 1;
  }

  if (Class->IsCapture && TarCom.AsBuilding() != nullptr) {
    Assign_Destination(TarCom);
    Assign_Mission(MISSION_CAPTURE);
    return 1;
  }

  return FootClass::Mission_Attack();
}

/***********************************************************************************************
 * InfantryClass::What_Action -- Determines what action to perform for the cell
 *specified.     *
 *                                                                                             *
 *    This routine will determine what action to perform if the mouse was
 *clicked on the cell  * specified. This is just a courier function since the
 *lower level classes actually        * perform the work. The need for this
 *routine at this level is due to the existence of     * a similarly named
 *function at this level as well.  C++ namespace rules require this      *
 *    function courier to be in place or an error will result. *
 *                                                                                             *
 * INPUT:   cell  -- The cell that the mouse might be clicked upon. *
 *                                                                                             *
 * OUTPUT:  Returns with the action that would be given to this infantry unit if
 *the mouse     * were clicked at the cell specified. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/21/1995 JLB : Created. *
 *=============================================================================================*/
ActionType InfantryClass::What_Action(Cell cell) const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  ActionType action = FootClass::What_Action(cell);

  /*
  ** Dogs can only attack infantrymen
  */
  if (Class->IsDog && action == ACTION_ATTACK) {
    action = ACTION_NONE;
  }

  /*
  ** If this is a medic, and the cursor's over a friendly infantryman,
  ** execute an action-attack.
  */
  if ((Combat_Damage() < 0 && House->IsPlayerControl) &&
      (action == ACTION_ATTACK)) {
    action = ACTION_NOMOVE;
  }

  /*
  **	Demolitioners may destroy a bridge
  */
  if (Class->IsBomber && action == ACTION_MOVE &&
      !TheSpecialFlags().capture_the_flag) {
    const TemplateType bridge_type = TheMap().at(cell).TType;
    if (bridge_type == TEMPLATE_BRIDGE1 || bridge_type == TEMPLATE_BRIDGE2 ||
        bridge_type == TEMPLATE_BRIDGE1H || bridge_type == TEMPLATE_BRIDGE2H ||
        bridge_type == TEMPLATE_BRIDGE_1A ||
        bridge_type == TEMPLATE_BRIDGE_1B ||
        bridge_type == TEMPLATE_BRIDGE_2A ||
        bridge_type == TEMPLATE_BRIDGE_2B) {
      // Middle bridge pieces (TEMPLATE_BRIDGE_3A/3B) are not sabotage targets.
      return ACTION_SABOTAGE;
    }
  }

  return action;
}

/***********************************************************************************************
 * InfantryClass::Class_Of -- Returns the class reference for this object. *
 *                                                                                             *
 *    This routine will return a reference to the infantry type class object
 *that describes    * this infantry's characteristics. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a reference to the InfantryTypeClass object associated
 *with this      * infantry object. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/21/1995 JLB : Created. *
 *=============================================================================================*/
const ObjectTypeClass& InfantryClass::Class_Of() const {
  DCHECK_HEAP_SLOT(TheObjectHeaps().infantry(), this);
  DCHECK(IsActive);

  return *Class;
}

/***********************************************************************************************
 * InfantryClass::Read_INI -- Reads units from scenario INI file. *
 *                                                                                             *
 *    This routine is used to read all the starting units from the * scenario
 *control INI file. The units are created and placed on the * map by this
 *routine.                                                                     *
 *                                                                                             *
 *    INI entry format: * Housename, Typename, Strength, Cellnum,
 *CellSublocation, Missionname,                  * Facingnum, Triggername *
 *                                                                                             *
 * INPUT:   buffer   -- Pointer to the loaded scenario INI file. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/24/1994 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Read_INI(engine::file::IniFile& ini) {
  game::Direction dir = game::Direction::kNorth;
  TriggerType* tp = nullptr;

  for (const auto& [entry, value] : ini.Entries(INI_Name())) {
    /*
    **	1st token: house name.
    */
    base::Tokenizer tokens(value);
    const HousesType inhouse =
        HouseTypeClass::From_Name(tokens.Next());  // Infantry house.
    if (inhouse != HOUSE_NONE) {
      /*
      **	2nd token: infantry type name.
      */
      const InfantryType classid =
          InfantryTypeClass::From_Name(tokens.Next());  // Infantry class.

      if (classid != INFANTRY_NONE) {
        auto* infantry = base::NewPooled<InfantryClass>(
            classid, inhouse);  // Working infantry pointer.
        if (infantry != nullptr) {
          /*
          **	3rd token: strength.
          */
          const int strength = base::ParseIntegerOr<int>(tokens.Next(), 0);

          /*
          **	4th token: cell #.
          */
          const Cell cell =
              Cell::FromIndex(base::ParseIntegerOr<int16_t>(tokens.Next(), 0));
          Coordinate coord = cell.Center();

          /*
          **	5th token: cell sub-location.
          */
          const int sub =
              std::clamp(base::ParseIntegerOr<int>(tokens.Next(), 0), 0, 4);
          coord = coord.Whole() + base::At(StoppingCoordAbs, sub);

          /*
          **	Fetch the mission and facing.
          */
          const MissionType mission =
              MissionClass::Mission_From_Name(tokens.Next());
          const std::string_view validation = tokens.Next();
          if (!validation.empty()) {
            dir = game::Direction(base::ParseIntegerOr<int>(validation, 0));
            tp = TriggerType::FromName(tokens.Next());
          } else {
            dir = game::Direction(0);
            tp = nullptr;
          }

          infantry->Trigger = nullptr;
          if (tp != nullptr) {
            TriggerInstance* tt = FindOrMakeTrigger(tp);
            if (tt != nullptr) {
              tt->AddAttachment();
              infantry->Trigger = tt;
            }
          }

          if (infantry->Unlimbo(coord, dir)) {
            infantry->Strength = static_cast<int16_t>(
                infantry->Class_Of().MaxStrength * Fixed(strength, 256));
            if (infantry->Strength > infantry->Class->MaxStrength - 3) {
              infantry->Strength = infantry->Class->MaxStrength;
            }
            //						infantry->Strength =
            // Fixed_To_Cardinal(infantry->Class_Of().MaxStrength, strength);
            if (TheSession().Type == GAME_NORMAL || infantry->House->IsHuman) {
              infantry->Assign_Mission(mission);
              infantry->Commence();
            } else {
              infantry->Enter_Idle_Mode();
            }
          } else {
            /*
            **	If the infantry could not be unlimboed, then this is a big
            *error. *	Delete the infantry.
            */
            base::DeletePooled(infantry);
          }
        }
      }
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Write_INI -- Store the infantry to the INI database. *
 *                                                                                             *
 *    This will store all the infantry objects to the INI database specified. *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database to store the infantry data
 *to.              *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 07/03/1996 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Write_INI(engine::file::IniFile& ini) {
  /*
  **	First, clear out all existing infantry data from the ini file.
  */
  ini.Clear(INI_Name());

  /*
  **	Write the infantry data out.
  */
  for (int index = 0; index < TheObjectHeaps().infantry().Count(); index++) {
    const InfantryClass* infantry = TheObjectHeaps().infantry().ActiveAt(index);
    if (!infantry->IsInLimbo) {
      char uname[10];
      char buf[128];

      absl::SNPrintF(uname, sizeof(uname), "%d", index);
      absl::SNPrintF(buf, sizeof(buf), "%s,%s,%d,%u,%d,%s,%d,%s",
                     infantry->House->Class->IniName, infantry->Class->IniName,
                     infantry->Health_Ratio() * 256,
                     Cell::Containing(infantry->Coord).index(),
                     CellClass::Spot_Index(infantry->Coord),
                     MissionClass::Mission_Name(
                         infantry->mission_state().current() == MISSION_NONE
                             ? infantry->mission_state().queued()
                             : infantry->mission_state().current()),
                     infantry->PrimaryFacing.current().value(),
                     infantry->Trigger != nullptr
                         ? infantry->Trigger->type()->IniName
                         : "None");
      ini.PutString(INI_Name(), uname, buf);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Fear_AI -- Process any fear related affects on this infantry.
 **
 *                                                                                             *
 *    Use this routine to handle the fear logic for this infantry. It will
 *slowly increase     * the bravery of the infantry as well as cause it to stand
 *up or lie down as appropriate.  * It will even handle the special fraidy cat
 *logic for civilian infantry.                  *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this once per game logic loop per infantry unit. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Fear_AI() {
  /*
  **	After a time, the infantry will gain courage.
  */
  if (Fear != FEAR_NONE) {
    Fear--;

    /*
    **	When an armed civilian becomes unafraid, he will then reload
    **	another clip into his pistol.
    */
    if (Fear == FEAR_NONE && Ammo == 0 && Is_Weapon_Equipped()) {
      Ammo = Class->MaxAmmo;
    }

    /*
    **	Stand up if brave and lie down if afraid.
    */
    if (IsProne) {
      if (Fear < FEAR_ANXIOUS) {
        Do_Action(DO_GET_UP);
      }
    } else {
      /*
      **	Drop to the ground if anxious. Don't drop to the ground while
      *moving *	and the special elite flag is active.
      */
      if (!Class->IsDog && Height == 0 && Fear >= FEAR_ANXIOUS && !NavCom &&
          !IsDriving) {
        Do_Action(DO_LIE_DOWN);
      }
    }
  }

  /*
  **	When in darkness or in doubt,
  **		run in circles, scream, and shout.
  */
  if (Class->IsFraidyCat && Fear > FEAR_ANXIOUS && !IsFalling && !IsDriving &&
      !NavCom) {
    Scatter(Coordinate{}, true);
  }
}

/***********************************************************************************************
 * InfantryClass::Edge_Of_World_AI -- Detects when infantry has left the map. *
 *                                                                                             *
 *    This routine will detect when the infantry has left the edge of the world
 *and will       * delete it as necessary. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Was the infantry unit deleted by this routine? *
 *                                                                                             *
 * WARNINGS:   Be sure the check the return value and if true, abort any further
 *processing    * for this infantry unit. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Edge_Of_World_AI() {
  /*
  **	Delete this unit if it finds itself off the edge of the map and it is in
  **	guard or other static mission mode.
  */
  if (Team != nullptr && IsLocked) {
    Team->NoteMemberLeftMap();
  }

  if (Team == nullptr && mission_state().current() == MISSION_GUARD &&
      !TheMap().In_Radar(Cell::Containing(Coord))) {
    Stun();
    delete this;
    return true;
  }
  return false;
}

/***********************************************************************************************
 * InfantryClass::Firing_AI -- Handles firing and combat AI for the infantry. *
 *                                                                                             *
 *    This will examine the infantry and determine what firing action is
 *required. It will     * search for targets, starting firing animations, and
 *launch bullets as necessary.         *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per infantry per game logic loop. *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Firing_AI() {
  if (TarCom) {
    const int primary = What_Weapon_Should_I_Use(TarCom);

    if (!IsFiring) {
      switch (Can_Fire(TarCom, primary)) {
        case game::FIRE_ILLEGAL:
          if (Combat_Damage(primary) < 0) {
            const ObjectClass* targ = TarCom.AsObject();
            if (targ) {
              if ((targ->What_Am_I() == RTTI_INFANTRY &&
                   *this == INFANTRY_MEDIC) ||
                  (*this == INFANTRY_MECHANIC &&
                   (targ->What_Am_I() == RTTI_AIRCRAFT ||
                    targ->What_Am_I() == RTTI_UNIT))) {
                if (targ->Health_Ratio() >= TheRules().ConditionGreen) {
                  Assign_Target(Target{});
                }
              }
            } else {
              Assign_Target(Target{});
            }
          }
          break;

        case game::FIRE_CLOAKED:
          Do_Uncloak();
          break;

        case game::FIRE_OK:
          /*
          **	Start firing animation.
          */
          if (IsProne) {
            Do_Action(DO_FIRE_PRONE);
          } else {
            Do_Action(DO_FIRE_WEAPON);
          }

          Mark(MARK_OVERLAP_UP);
          IsFiring = true;
          Mark(MARK_OVERLAP_DOWN);

          PrimaryFacing.SnapTo(
              Direction8(Center_Coord(), TarCom.AsCoordinate()));

          /*
          **	If the target is in range, and the NavCom is the same, then just
          **	stop and keep firing.
          */
          if (TarCom == NavCom) {
            NavCom = Target{};
            base::At(Path, 0) = game::Facing::kNone;
          }
          break;
        case game::FireErrorType::FIRE_AMMO:
        case game::FireErrorType::FIRE_FACING:
        case game::FireErrorType::FIRE_REARM:
        case game::FireErrorType::FIRE_ROTATING:
        case game::FireErrorType::FIRE_CANT:
        case game::FireErrorType::FIRE_MOVING:
        case game::FireErrorType::FIRE_RANGE:
        case game::FireErrorType::FIRE_BUSY:
        default:
          break;
      }
    }

    /*
    **	If in the middle of firing animation, then only
    **	process that. Infantry cannot fire and move simultaneously.
    **	At some point in the firing animation process, a projectile
    **	will be launched. When the required animation frames have
    **	been completed, the firing animation stops.
    */
    int firestage = Class->FireLaunch;
    if (IsProne) {
      firestage = Class->ProneLaunch;
    }

    if (IsFiring && animation().stage() == firestage) {
      Fire_At(TarCom, primary);

      /*
      **	Run away from slowly approaching projectiles.
      */
      if (Class->PrimaryWeapon->MaxSpeed < TheRules().Incoming) {
        TheMap().at(TarCom.AsCell()).Incoming(Coord, true);
      }

      /*
      ** If it's a dog, get rid of him (he'll be re-created when he hits)
      */
      if (Class->IsDog) {
        WasSelected = IsSelected;
        TheWorld().scenario_init()++;
        Limbo();
        TheWorld().scenario_init()--;
      }
    }
  } else {
    if (IsFiring) {
      Mark(MARK_OVERLAP_UP);
      IsFiring = false;
      Mark(MARK_OVERLAP_DOWN);
    }
  }
}

/***********************************************************************************************
 * InfantryClass::Doing_AI -- Handles the animation AI processing. *
 *                                                                                             *
 *    Infantry can be in one of many different animation sequences. At the
 *conclusion of each  * sequence, the infantry will quite likely transition to a
 *new animation state. This       * routine handles detecting when that
 *trasition should occur and starting the infantry     * into its new state. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Did the infantry delete itself? See the declaration. *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per infantry unit per game logic
 *loop.              *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Doing_AI() {
  if (Doing == DO_NOTHING ||
      animation().stage() >=
          base::At(Class->DoControls, base::ToSize(static_cast<int>(Doing)))
              .Count) {
    switch (Doing) {
      case DoType::DO_NOTHING:
      case DoType::DO_STAND_READY:
      case DoType::DO_STAND_GUARD:
      case DoType::DO_PRONE:
      case DoType::DO_WALK:
      case DoType::DO_FIRE_WEAPON:
      case DoType::DO_LIE_DOWN:
      case DoType::DO_CRAWL:
      case DoType::DO_GET_UP:
      case DoType::DO_FIRE_PRONE:
      case DoType::DO_IDLE1:
      case DoType::DO_IDLE2:
      case DoType::DO_GESTURE1:
      case DoType::DO_SALUTE1:
      case DoType::DO_GESTURE2:
      case DoType::DO_SALUTE2:
      default:
        if (IsDriving) {
          if (Class->IsDog) {
            /*
            **	Dog crawl animation is actually the run animation.
            */
            if (TarCom) {
              Do_Action(DO_CRAWL, true);
            } else {
              Do_Action(DO_WALK, true);
            }
          } else {
            if (IsProne) {
              Do_Action(DO_CRAWL, true);
            } else {
              Do_Action(DO_WALK, true);
            }
          }
        } else {
          if (Class->IsDog) {
            Do_Action(DO_STAND_READY, true);
          } else {
            if (IsProne) {
              Do_Action(DO_PRONE, true);
            } else {
              Do_Action(DO_STAND_READY, true);
            }
          }
        }
        break;

      case DO_DOG_MAUL:
        Do_Action(DO_STAND_READY, true);
        break;

      case DO_GUN_DEATH:
      case DO_EXPLOSION_DEATH:
      case DO_EXPLOSION2_DEATH:
      case DO_GRENADE_DEATH:
      case DO_FIRE_DEATH:
        if (animation().stage() >=
            base::At(Class->DoControls, base::ToSize(static_cast<int>(Doing)))
                .Count) {
          if (Doing == DO_GUN_DEATH && !Class->IsDog && Height == 0) {
            base::NewPooled<AnimClass>(ANIM_CORPSE1,
                                       Center_Coord() + CoordFromPixels(-2, 4));
          }
          if (Doing == DO_GRENADE_DEATH && !Class->IsDog && Height == 0) {
            base::NewPooled<AnimClass>(
                ANIM_CORPSE1, Center_Coord() + CoordFromPixels(-10, 3));
          }
          if (Doing == DO_EXPLOSION_DEATH && !Class->IsDog && Height == 0) {
            base::NewPooled<AnimClass>(ANIM_CORPSE3,
                                       Center_Coord() + CoordFromPixels(-2, 4));
          }
          if (Doing == DO_EXPLOSION2_DEATH && !Class->IsDog && Height == 0) {
            base::NewPooled<AnimClass>(ANIM_CORPSE2, Center_Coord());
          }
          delete this;
          return true;
        }
    }
  }
  return false;
}

/***********************************************************************************************
 * InfantryClass::Movement_AI -- This routine handles all infantry movement
 *logic.             *
 *                                                                                             *
 *    It examines the infantry state and determines what movement action should
 *be initiated   * or processed. It handles the actual movement of the infantry
 *as well as any path finding * or infantry startup logic. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this routine once per infantry unit per game logic
 *loop.              *
 *                                                                                             *
 * HISTORY: * 07/29/1996 JLB : Created. *
 *=============================================================================================*/
void InfantryClass::Movement_AI() {
  /*
  **	Special hack check to ensure that infantry will never get stuck in a
  *movement order if *	there is no place to go.
  */
  if (mission_state().current() == MISSION_MOVE && !NavCom) {
    Enter_Idle_Mode();
  }

  if (!IsFiring && !IsFalling && Doing != DO_DOG_MAUL) {
    if (!IsDriving) {
      /*
      **	When in guard mode, never allow a valid navcom.
      */
      if (mission_state().current() == MISSION_GUARD &&
          mission_state().queued() == MISSION_NONE && NavCom) {
        Assign_Destination(Target{});
        //				if (IsTethered) Scatter(0, true);
      }

      /*
      **	Double check to make sure it doesn't have a movement destination
      *into a zone *	that it can't travel to. In such a case, abort the
      *movement process by clearing *	the navigation computer.
      */
      if (((!IsZoneCheat ||
            Can_Enter_Cell(Cell::Containing(Coord)) != game::MOVE_NO) &&
           !IsDriving && !IsTethered && NavCom && IsLocked &&
           TheMap().at(Coord).Zones.at(Class->MZone) !=
               TheMap().at(NavCom.AsCell()).Zones.at(Class->MZone)) &&
          (!Class->IsCapture && mission_state().current() != MISSION_ENTER))
      // hack: if it's tanya, spy, or engineer, let 'em move there anyway.
      {
        //				if (*this != INFANTRY_TANYA && *this !=
        // INFANTRY_SPY && *this != INFANTRY_RENOVATOR) {
        Assign_Destination(Target{});
      }

      /*
      **	A head to coordinate is needed. If there is no path
      **	available, then create one.
      */
      if (NavCom && Strength && mission_state().current() != MISSION_GUARD) {
        /*
        **	Determine if the next cell in the list is available
        **	to be entered. If not, then abort the path and try
        **	again.
        */
        if (base::At(Path, 0) != game::Facing::kNone &&
            Can_Enter_Cell(AdjacentCell(Cell::Containing(Center_Coord()),
                                        base::At(Path, 0))) != game::MOVE_OK) {
          base::At(Path, 0) = game::Facing::kNone;
        }

        /*
        **	Check to see if the target is closer than expected. This occurs
        **	when heading toward a moving object and that object is heading
        **	toward the unit. Shorten the precalculated path to be no longer
        **	than the distance to the target.
        */
        const int d = Lepton_To_Cell(Distance(NavCom));
        if (d < kConquerPathMax) {
          base::At(Path, d) = game::Facing::kNone;
        }

        /*
        **	Find a path to follow if one isn't already calculated.
        */
        if (base::At(Path, 0) == game::Facing::kNone) {
          /*
          **	Calculate the path from the current location to the
          **	destination indicated by the navigation computer. If there
          **	was a fundamental error with finding a path, then this
          **	indicates that basic path & movement logic needs to be
          **	aborted.
          */
          if (PathDelay.HasTimeLeft()) {
            return;
          }
          if (!Basic_Path()) {
            /*
            **	Check to ensure that if a computer controlled unit is in
            **	hunt mode, but cannot reach the target it would like to,
            **	abort the target tracking and let the normal hunt logic
            **	assign a new one.
            */
            if (!House->IsHuman && mission_state().current() == MISSION_HUNT) {
              Assign_Destination(Target{});
              Assign_Target(Target{});
            } else {
              /*
              **	If the infantry unit is close enough to the target, then
              **	tell it to stop.
              */
              if (Distance(NavCom) < TheRules().CloseEnoughDistance &&
                  !IsTethered) {
                Assign_Destination(Target{});
              } else {
                /*
                **	Update the try try again counter so that this
                **	infantry unit will try again at a later time.
                */
                if (TryTryAgain) {
                  TryTryAgain--;
                } else {
                  if (IsNewNavCom) {
                    PlaySoundEffect(VOC_SCOLD);
                  }
                  IsNewNavCom = false;

                  /*
                  **	Abort the target and destination process since the path
                  **	could not be found. In such a case, processing should
                  *stop *	or else the game will bog down with repeated
                  *path failures. *	Only perform the abort of the target is
                  *in a different zone.
                  */
                  if ((!IsZoneCheat || Can_Enter_Cell(Cell::Containing(
                                           Coord)) != game::MOVE_NO) &&
                      IsLocked && NavCom &&
                      TheMap().at(NavCom.AsCell()).Zones.at(Class->MZone) !=
                          TheMap().at(Coord).Zones.at(Class->MZone)) {
                    Assign_Destination(Target{});
                  }
                  if (IsLocked && TarCom &&
                      TheMap().at(TarCom.AsCell()).Zones.at(Class->MZone) !=
                          TheMap().at(Coord).Zones.at(Class->MZone)) {
                    Assign_Target(Target{});
                  }
                }
              }
            }
            Stop_Driver();
            return;
          }
          TryTryAgain = kPathRetry;
        }

        /*
        **	Determine the coordinate to head to based on the infantry's
        **	current location and the next location in the path.
        */
        Coordinate acoord = AdjacentCell(Coord, base::At(Path, 0));
        const Cell acell = Cell::Containing(acoord);

        if (Can_Enter_Cell(acell) != game::MOVE_OK) {
          if ((mission_state().current() == MISSION_MOVE ||
               mission_state().current() == MISSION_ENTER) &&
              !IsTethered /*&& House->IsHuman*/ &&
              Distance(NavCom) < TheRules().CloseEnoughDistance) {
            Assign_Destination(Target{});
          } else {
            /*
            ** If blocked by a moving block then just exit start of move and
            ** try again next tick.
            */
            if (Can_Enter_Cell(acell) == game::MOVE_DESTROYABLE) {
              if (TheMap().at(acell).Cell_Object()) {
                if (!House->Is_Ally(TheMap().at(acell).Cell_Object())) {
                  Override_Mission(
                      MISSION_ATTACK,
                      TheMap().at(acell).Cell_Object()->As_Target(), Target{});
                }
              } else {
                if (TheMap().at(acell).Overlay != OVERLAY_NONE &&
                    OverlayTypeClass::As_Reference(TheMap().at(acell).Overlay)
                        .IsWall) {
                  Override_Mission(MISSION_ATTACK, Target::FromCell(acell),
                                   Target{});
                }
              }
            }
          }

          base::At(Path, 0) = game::Facing::kNone;
          Stop_Driver();
          if (IsNewNavCom) {
            PlaySoundEffect(VOC_SCOLD);
          }
          IsNewNavCom = false;

        } else {
          if (Start_Driver(acoord)) {
            if (!IsActive) {
              return;
            }
            PrimaryFacing.SnapTo(Direction8(Center_Coord(), Head_To_Coord()));
            if (IsFormationMove) {
              Set_Speed(TheRules()
                            .ground()
                            .at(TheMap().at(Coord).Land_Type())
                            .Cost.at(FormationSpeed) *
                        256);
            } else {
              Set_Speed(0xFF);
            }

            if (Class->IsDog) {
              /*
              **	Dog crawl animation is actually the run animation.
              */
              if (TarCom) {
                Do_Action(DO_CRAWL);
              } else {
                Do_Action(DO_WALK);
              }
            } else {
              if (IsProne) {
                Do_Action(DO_CRAWL);
              } else {
                Do_Action(DO_WALK);
              }
            }
          }
        }
      }

    } else {
      /*
      **	The infantry knows where it should be headed, so head there.
      *Check *	to see if the infantry is "close enough" to the desired location
      *that *	it should just consider itself to have arrived. In this case,
      *force *	the infantry to the destination location and mark this path step
      **	as complete.
      */
      Mark(MARK_UP);
      if (Distance(Head_To_Coord()) < 0x0010) {
        base::MoveBytes(std::as_writable_bytes(base::Suffix(Path, 0)),
                        std::as_bytes(base::Suffix(Path, 1)),
                        sizeof(Path) - sizeof(base::At(Path, 0)));
        base::At(Path, (sizeof(Path) / sizeof(base::At(Path, 0))) - 1) =
            game::Facing::kNone;
        Coord = Head_To_Coord();
        if (Per_Cell_Process(PCP_END)) {
          return;
        }
        if (!IsActive || IsInLimbo) {
          return;
        }

        Stop_Driver();
        if (!IsActive || IsInLimbo) {
          return;
        }

        if (Cell::Containing(Coord) == NavCom.AsCell()) {
          NavCom = Target{};
          if (mission_state().current() == MISSION_MOVE) {
            Enter_Idle_Mode();
          }
          // Stop_Driver();
          base::At(Path, 0) = game::Facing::kNone;
        }
      } else {
        int movespeed = Speed;

        /*
        **	When prone, the infantry moves at half speed or double
        **	speed. This depends on whether the infantry actually has
        **	prone animation stages. Civilians don't, and so they
        **	run instead.
        */
        if (Class->IsDog && TarCom) {
          movespeed *= 2;
        }

        if (IsProne && !Class->IsDog) {
          if (Class->IsFraidyCat && !Class->IsCrawling) {
            movespeed = Speed * 2;
          } else {
            movespeed = Speed / 2;
          }
        }

        if (IsTethered) {
          Transmit_Message(RADIO_REDRAW);
        }

        /*
        **	Advance the infantry as far as it should go.
        */
        int maxspeed =
            std::min(Class->MaxSpeed * SpeedBias * House->GroundspeedBias,
                     game::kMphLightSpeed);

        if (IsFormationMove) {
          maxspeed = FormationMaxSpeed;
        }

        Coord = MoveCoordinate(Coord, DirectionTo(Head_To_Coord()),
                               maxspeed * Fixed(movespeed, 256));
      }
      Mark(MARK_DOWN);
    }
    IsNewNavCom = false;
  }
}

/***********************************************************************************************
 * InfantryClass::Get_Image_Data -- Fetches the image data for this infantry
 *unit.             *
 *                                                                                             *
 *    The image data for the infantry differs from normal if this is a spy. A
 *spy always       * appears like a minigunner to the non-owning players. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the image data to use for this infantry
 *soldier.         *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/06/1996 JLB : Created. *
 *=============================================================================================*/
std::span<const std::byte> InfantryClass::Get_Image_Data() const {
  if (!IsOwnedByPlayer && *this == INFANTRY_SPY) {
    return MixArchive::RetrieveData("E1.SHP");
  }
  return TechnoClass::Get_Image_Data();
}

/***********************************************************************************************
 * InfantryClass::Is_Ready_To_Random_Anima -- Checks to see if it is ready to
 *perform an idle  *
 *                                                                                             *
 *    This routine will examine this infantry and determine if it is allowed and
 *ready to      * perform an idle animation. The conditions under which idle
 *animations can be performed   * are restrictive. Hence this routine. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Is this infantry ready to do an idle animation? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/01/1996 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Is_Ready_To_Random_Animate() const {
  /*
  **	See if the base classes (more rudimentary checking) determines that idle
  *animations *	cannot occur. If they cannot, then return with the failure code.
  */
  if (!FootClass::Is_Ready_To_Random_Animate()) {
    return false;
  }

  /*
  **	While the infantry is in the air (such as when paradropping), it won't
  *be allowed *	to idle animate.
  */
  if (Height > 0) {
    return false;
  }

  /*
  **	When the infantry is walking or otherwise engauged in travel, it won't
  *idle animate.
  */
  if (IsDriving) {
    return false;
  }

  /*
  **	When prone, idle animations cannot occur. This is primarily because
  *there are no prone *	idle animations.
  */
  if (IsProne) {
    return false;
  }

  /*
  **	When firing, the infantry should not perform any idle animations.
  */
  if (IsFiring) {
    return false;
  }

  /*
  **	Only if the infantry is in guard or ready stance is idle animations
  *allowed. This is *	because the idle animations start and end with these
  *frames.
  */
  if (Doing != DO_STAND_GUARD && Doing != DO_STAND_READY) {
    return false;
  }

  /*
  **	Since no reason was found to indicate it is not a good time to idle
  **	animate, then it must be a good time to do so.
  */
  return true;
}

/***********************************************************************************************
 * InfantryClass::Paradrop -- Handles paradropping infantry. *
 *                                                                                             *
 *    This routine will paradrop this soldier at the location specified. It will
 *cause the     * soldier to hunt if controlled by the computer and to guard if
 *controlledy by the         * human. *
 *                                                                                             *
 * INPUT:   coord -- The coordinate to paradrop the soldier to. *
 *                                                                                             *
 * OUTPUT:  bool; Was the paradrop successful? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/19/1996 JLB : Created. *
 *=============================================================================================*/
bool InfantryClass::Paradrop(Coordinate coord) {
  if (FootClass::Paradrop(coord)) {
    if (House->IsHuman) {
      Assign_Mission(MISSION_GUARD);
    } else {
      Assign_Mission(MISSION_HUNT);
    }
    return true;
  }
  return false;
}

}  // namespace ra
