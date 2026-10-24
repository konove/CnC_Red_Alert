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

// TeamClass: recruiting a team, working through its script and ordering its
// members for each line.

#include "ra/ai/team.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <utility>

#include "absl/log/check.h"
#include "base/array.h"
#include "base/fixed.h"
#include "base/pooled.h"
#include "game/core/cell_size.h"
#include "game/core/game_clock.h"
#include "game/core/object_heap.h"
#include "game/sim/enums.h"
#include "game/sim/mph.h"
#include "ra/ai/scenario.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_event.h"
#include "ra/assets/audio.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/random_pick.h"
#include "ra/core/target.h"
#include "ra/data/rules.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/abstract.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/building.h"
#include "ra/objects/cell.h"
#include "ra/objects/foot.h"
#include "ra/objects/house.h"
#include "ra/objects/infantry.h"
#include "ra/objects/mission.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/startup/game_state.h"

namespace ra {

// Returns true when `object` is a team member able to take orders: present,
// alive, and on the map. A member in limbo (a reinforcement still inside its
// transport, or one dying) is not, except while the scenario is being set up,
// when the members still need their first orders.
static inline bool Is_It_Breathing(const FootClass* object) {
  if (object == nullptr || !object->IsActive || object->Strength == 0) {
    return false;
  }

  if (!TheWorld().scenario_init() && object->IsInLimbo) {
    return false;
  }

  return true;
}

// Returns true when `object` takes part in the team's script: breathing and
// initiated. A recruit is initiated once it reaches the team; until then it
// keeps closing in while the others carry out their orders. Aircraft take part
// at once.
static inline bool Is_It_Playing(const FootClass* object) {
  if (!Is_It_Breathing(object)) {
    return false;
  }
  if (!object->IsInitiated && object->What_Am_I() != RTTI_AIRCRAFT) {
    return false;
  }
  return true;
}

void TeamClass::Init() { TheObjectHeaps().team().FreeAll(); }

void* TeamClass::operator new(std::size_t /*unused*/) noexcept {
  void* ptr = TheObjectHeaps().team().Allocate();
  if (ptr != nullptr) {
    static_cast<TeamClass*>(ptr)->IsActive = true;
  }
  return ptr;
}

void TeamClass::operator delete(void* ptr) {
  if (ptr != nullptr) {
    static_cast<TeamClass*>(ptr)->IsActive = false;
  }
  TheObjectHeaps().team().Free(static_cast<TeamClass*>(ptr));
}

TeamClass::~TeamClass() {
  // Outside a running game the objects are being cleared wholesale, and the
  // shell ObjectHeap::Load makes has no type yet.
  if (TheGameState().active() && Class != nullptr) {
    while (Member != nullptr) {
      Remove(Member);
    }

    // The members just let go of the trigger, except the player's (Remove()
    // leaves theirs attached), which keep it alive.
    if (Trigger != nullptr) {
      if (Trigger->attach_count() == 0) {
        base::DeletePooled(Trigger);
      }
      Trigger = nullptr;
    }
  }
}

TeamClass::TeamClass(TeamType* type, HouseClass* owner)
    : AbstractClass(RTTI_TEAM, TheObjectHeaps().team().SlotIndexOf(this)),
      Class(type),
      House(owner) {
  DCHECK(Class);
  DCHECK(Class->is_active());
  DCHECK(Class->member_count() > 0);

  if (owner == nullptr) {
    House = HouseClass::As_Pointer(Class->house());
  }

  if (Class->origin() != -1) {
    Zone =
        ra::Target::FromCell(base::At(TheScenario().Waypoint, Class->origin()));
  }

  // Add() attaches the trigger to each member as it joins.
  if (Class->trigger() != nullptr) {
    Trigger = base::NewPooled<TriggerInstance>(Class->trigger());
  }
}

void TeamClass::Assign_Mission_Target(ra::Target new_target) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Release the members still busy with the old mission target, so that the
  // next order they get is not fighting a leftover one.
  FootClass* unit = Member;
  if (MissionTarget != ra::Target{}) {
    while (unit != nullptr) {
      const bool tar = unit->TarCom == MissionTarget;
      const bool nav = unit->NavCom == MissionTarget;
      if (tar || nav) {
        // Guard is the mission a member is easiest to move off.
        unit->Assign_Mission(MISSION_GUARD);
        if (nav) {
          unit->Assign_Destination(ra::Target{});
        }
        if (tar) {
          unit->Assign_Target(ra::Target{});
        }
      }
      unit = unit->Member;
    }
  }

  // A Target other than the mission target is an attacker Took_Damage() turned
  // the team on; it is finished first, and Target falls back to the new
  // mission target once it is cleared.
  if (Target == MissionTarget || !Target) {
    MissionTarget = Target = new_target;
  } else {
    MissionTarget = new_target;
  }
}

void TeamClass::AI() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  int desired = 0;
  const bool old_under = IsUnderStrength;

  // A suspended team does nothing until its suspension runs out.
  if (Suspended) {
    if (SuspendTimer.HasTimeLeft()) {
      return;
    }
    Suspended = false;
  }

  // The strength flags change only when a member joins or leaves, so they are
  // recounted only then.
  if (IsAltered) {
    // The number of members the type asks for.
    for (int index = 0; index < Class->member_count(); index++) {
      desired += base::At(Class->members(), index).quantity;
    }
    DCHECK(desired != 0);

    if (Total) {
      IsFullStrength = Total == desired;
      if (IsFullStrength) {
        IsHasBeen = true;
      }

      // A reinforceable team falls back to regroup at a third of its strength
      // (a team of one or two at any loss), and goes out again once it is
      // above that.
      if (Class->is_reinforceable()) {
        if (desired > 2) {
          IsUnderStrength = Total <= desired / 3;
        } else {
          IsUnderStrength = Total < desired;
        }
      } else {
        // Once a team that is not reinforceable has started on its script, it
        // never counts as under strength, so it does not stop to pick up new
        // members.
        IsUnderStrength = !IsHasBeen;
      }

      IsAltered = JustAltered = false;
    } else {
      IsUnderStrength = true;
      IsFullStrength = false;
      Zone = ra::Target{};

      // A team that has been active, or any team in a multiplayer game, has no
      // use once its members are gone. One still forming waits for recruits.
      if (IsHasBeen || TheSession().Type != GAME_NORMAL) {
        // The team ran out of members because they left the map: spring the
        // triggers waiting for that while the team is still in the heap for
        // them to find. Spring() returning true means the trigger deleted
        // itself and the later ones moved down a slot.
        if (IsLeaveMap) {
          for (int index = 0; index < std::ssize(TheWorld().logic_triggers());
               index++) {
            TriggerInstance* trig =
                base::At(TheWorld().logic_triggers(), index);
            if (trig->Spring(TriggerEventType::kLeavesMap)) {
              index--;
              if (std::ssize(TheWorld().logic_triggers()) == 0) {
                break;
              }
            }
          }
        }
        delete this;
        return;
      }
    }

    // Crossing the under-strength line either way calls the members together.
    if (old_under != IsUnderStrength) {
      IsReforming = true;
    }
  }

  // A moving team that has dropped under strength stops its script and falls
  // back to regroup; it starts the script over once it is back to strength.
  if (IsMoving && IsUnderStrength) {
    IsMoving = false;
    CurrentMission = -1;
    if (Total) {
      Calc_Center(Zone, ClosestMember);

      // Regroup by one of the house's unarmed buildings: the nearest, weighed
      // by the threat around it, with a repair facility counting as half as
      // far. A building with no safe spot near it is passed over; with none
      // at all the team regroups where it is.
      Cell dest = Zone.AsCell();
      int64_t max = INT64_MAX;

      for (int index = 0; index < TheObjectHeaps().building().Count();
           index++) {
        const BuildingClass* b = TheObjectHeaps().building().ActiveAt(index);

        if (b != nullptr && !b->IsInLimbo && b->House == House &&
            b->Class->PrimaryWeapon == nullptr) {
          Cell cell = Cell::Containing(b->Center_Coord());
          int64_t dist =
              ra::Distance(b->Center_Coord(), Zone.AsCoordinate()) *
              (MapEditClass::Cell_Threat(cell, House->Class->House) + 1);

          if (*b == STRUCT_REPAIR) {
            dist /= 2;
          }
          if (dist < max) {
            cell = Fetch_A_Leader()->Safety_Point(Zone.AsCell(), cell, 2, 4);
            if (cell != Cell::None()) {
              max = dist;
              dest = cell;
            }
          }
        }
      }

      Target = ra::Target::FromCell(dest);
      Coordinate_Move();
      return;
    }
    Zone = ra::Target{};
  }

  // A complete team, or a forced one (reinforcements, which arrive complete),
  // starts its script.
  if (!IsMoving && (IsFullStrength || IsForcedActive)) {
    IsMoving = true;
    IsHasBeen = true;
    IsUnderStrength = false;

    // The infantry salute as they set out, all with the same gesture. A
    // reforming or forced team initiates every member, so the stragglers take
    // part at once instead of closing in first.
    FootClass* techno = Member;
    const DoType doaction = PercentChance(50) ? DO_GESTURE1 : DO_GESTURE2;
    while (techno) {
      if (Is_It_Breathing(techno) && techno->What_Am_I() == RTTI_INFANTRY) {
        dynamic_cast<InfantryClass*>(techno)->Do_Action(doaction);
      }

      if (IsReforming || IsForcedActive) {
        techno->IsInitiated = true;
      }

      techno = techno->Member;
    }
    CurrentMission = -1;
    IsNextMission = true;
  }

  // The center follows a team that moves or regroups; a still one needs it
  // only when it is not known yet.
  if (IsReforming || IsMoving || Zone == ra::Target{} ||
      ClosestMember == ra::Target{}) {
    Calc_Center(Zone, ClosestMember);
  }

  // A forming team recruits, and so does a reinforceable one on the move that
  // has lost members. A human player's team recruits only until it starts:
  // after that it is the player's to command. No team recruits in multiplayer.
  if ((!IsMoving || (!IsFullStrength && Class->is_reinforceable())) &&
      (!House->IsHuman || !IsHasBeen) && TheSession().Type == GAME_NORMAL) {
    for (int index = 0; index < Class->member_count(); index++) {
      if (std::cmp_less(base::At(Quantity, index),
                        base::At(Class->members(), index).quantity)) {
        Recruit(index);
      }
    }
  }

  // A team that has been active and has no members left is done. This catches
  // a team whose last member left after the recount above.
  if (Member == nullptr && IsHasBeen) {
    // As above.
    if (IsLeaveMap) {
      for (int index = 0; index < std::ssize(TheWorld().logic_triggers());
           index++) {
        TriggerInstance* trig = base::At(TheWorld().logic_triggers(), index);
        if (trig->Spring(TriggerEventType::kLeavesMap)) {
          index--;
          if (std::ssize(TheWorld().logic_triggers()) == 0) {
            break;
          }
        }
      }
    }
    delete this;
    return;
  }

  // Start the next script line. Each line's function sets IsNextMission when
  // it is done; starting a line sets its mission target and time limit.
  if (IsMoving && !IsReforming && IsNextMission) {
    IsNextMission = false;
    CurrentMission++;
    // A jump to a line the script does not have ends the team, as running
    // off its end does.
    if (CurrentMission >= 0 && CurrentMission < Class->mission_count()) {
      const TeamMission* mission = &base::At(Class->missions(), CurrentMission);

      // The value is in tenths of a minute for the lines that time out.
      TimeOut.Set(mission->value() * (kTicksPerMinute / 10));
      Target = ra::Target{};
      switch (mission->mission()) {
        case TeamMissionType::kMoveCell:
          Assign_Mission_Target(
              ra::Target::FromCell(Cell::FromIndex(mission->value())));
          break;

        // A waypoint the leader cannot stand on is moved to the nearest cell
        // it can, unless the team is leaving the map through it.
        case TeamMissionType::kMove:
          if (ScenarioClass::IsWaypoint(mission->value()) &&
              Member != nullptr) {
            const FootClass* leader = Fetch_A_Leader();
            Cell movecell = base::At(TheScenario().Waypoint, mission->value());
            if ((!Is_Leaving_Map()) &&
                (leader->Can_Enter_Cell(movecell) != game::MOVE_OK)) {
              movecell = TheMap().Nearby_Location(
                  movecell, leader->Techno_Type_Class()->Speed);
            }

            Assign_Mission_Target(ra::Target::FromCell(movecell));
            Target = ra::Target::FromCell(movecell);
          }
          break;

        case TeamMissionType::kAttackWaypoint:
        case TeamMissionType::kPatrol:
        case TeamMissionType::kSpy:
          if (ScenarioClass::IsWaypoint(mission->value())) {
            Assign_Mission_Target(ra::Target::FromCell(
                base::At(TheScenario().Waypoint, mission->value())));
          }
          break;

        case TeamMissionType::kAttackTarcom:
          Assign_Mission_Target(ra::Target::FromPacked(mission->value()));
          break;

        case TeamMissionType::kUnload:
        case TeamMissionType::kNone:
        case TeamMissionType::kAttack:
        case TeamMissionType::kFormation:
        case TeamMissionType::kGuard:
        case TeamMissionType::kLoop:
        case TeamMissionType::kDeploy:
        case TeamMissionType::kHoundDog:
        case TeamMissionType::kDo:
        case TeamMissionType::kSetGlobal:
        case TeamMissionType::kInvulnerable:
        case TeamMissionType::kLoad:
        default:
          Assign_Mission_Target(ra::Target{});
          break;
      }
    } else {
      delete this;
      return;
    }
  }

  // Carry out the current line.
  if (Member != nullptr && IsMoving && !IsReforming && !IsUnderStrength) {
    // Back to the mission target once an attacker has been dealt with.
    if (!Target) {
      Target = MissionTarget;
    }

    const TeamMission* mission = &base::At(Class->missions(), CurrentMission);

    switch (mission->mission()) {
      case TeamMissionType::kPatrol:
        TMission_Patrol();
        break;

      case TeamMissionType::kFormation:
        TMission_Formation();
        break;

      case TeamMissionType::kAttackTarcom:
      case TeamMissionType::kAttack:
        TMission_Attack();
        break;

      case TeamMissionType::kLoad:
        TMission_Load();
        break;

      case TeamMissionType::kDeploy:
        TMission_Deploy();
        break;

      case TeamMissionType::kUnload:
        TMission_Unload();
        break;

      case TeamMissionType::kMove:
      case TeamMissionType::kMoveCell:
        Coordinate_Move();
        break;

      case TeamMissionType::kInvulnerable:
        TMission_Invulnerable();
        break;

      case TeamMissionType::kGuard:
        Coordinate_Regroup();
        break;

      case TeamMissionType::kDo:
        Coordinate_Do();
        break;

      case TeamMissionType::kSetGlobal:
        TMission_Set_Global();
        break;

      case TeamMissionType::kAttackWaypoint:
        if (!MissionTarget) {
          Assign_Mission_Target(ra::Target{});
          IsNextMission = true;
        } else {
          Coordinate_Attack();
        }
        break;

      case TeamMissionType::kSpy:
        TMission_Spy();
        break;

      case TeamMissionType::kHoundDog:
        TMission_Follow();
        break;

      case TeamMissionType::kLoop:
        TMission_Loop();
        break;
      case TeamMissionType::kNone:
      default:
        break;
    }

    // Of the lines with a time limit, only guarding ends when it runs out.
    if (mission->mission() == TeamMissionType::kGuard && TimeOut.IsFinished()) {
      IsNextMission = true;
    }

  } else {
    // A reforming team gathers until everyone is there; a forming one keeps
    // its recruits moving to the team.
    if (IsMoving) {
      IsReforming = !Coordinate_Regroup();
    } else {
      Coordinate_Move();
    }
  }
}

bool TeamClass::Add(FootClass* obj) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);
  if (!obj) {
    return false;
  }

  int typeindex = 0;
  if (!Can_Add(obj, typeindex)) {
    return false;
  }

  // Can_Add() has checked that the old team's priority is lower.
  if (obj->Team != nullptr) {
    obj->Team->Remove(obj);
  }

  base::At(Quantity, typeindex)++;
  obj->IsInitiated = Member == nullptr;
  obj->Member = Member;
  Member = obj;
  obj->Team = this;

  if (Trigger != nullptr) {
    obj->Attach_Trigger(Trigger);
  }

  Total++;
  Risk += obj->Risk();
  if (Zone == ra::Target{}) {
    Calc_Center(Zone, ClosestMember);
  }

  IsAltered = JustAltered = true;
  return true;
}

bool TeamClass::Can_Add(FootClass* obj, int& typeindex) const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Already a member.
  if (obj->Team == this) {
    return false;
  }

  // An object in radio contact is busy (docking, loading, being repaired) and
  // is left alone.
  if (!Is_It_Breathing(obj) || obj->radio().InContact() ||
      obj->House != House) {
    return false;
  }

  // The rules say which missions a team may cut short ("Recruitable").
  if (obj->mission_state().current() != MISSION_NONE &&
      !MissionClass::Is_Recruitable_Mission(obj->mission_state().current())) {
    return false;
  }

  // A team can take a member only from a team of lower recruit priority.
  if (obj->Team != nullptr &&
      obj->Team->Class->recruit_priority() >= Class->recruit_priority()) {
    return false;
  }

  // An armed aircraft out of ammunition would only fly home to reload.
  if (obj->What_Am_I() == RTTI_AIRCRAFT &&
      obj->Techno_Type_Class()->PrimaryWeapon != nullptr && !obj->Ammo) {
    return false;
  }

  // The object's type must be one the team type lists...
  for (typeindex = 0; typeindex < Class->member_count(); typeindex++) {
    if (base::At(Class->members(), typeindex).type == &obj->Class_Of()) {
      break;
    }
  }
  if (typeindex == Class->member_count()) {
    return false;
  }

  // ...and the team must still need more of it.
  if (std::cmp_greater_equal(base::At(Quantity, typeindex),
                             base::At(Class->members(), typeindex).quantity)) {
    return false;
  }

  return true;
}

bool TeamClass::Remove(FootClass* obj, int typeindex) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Not a member: the result is the same as removing it.
  if (this != obj->Team) {
    return true;
  }

  // A player's member keeps the trigger: a reinforcement that breaks off its
  // team still sets off the trigger it arrived with. The destructor keeps the
  // trigger alive for it.
  if (obj->Trigger == Trigger && !obj->House->IsPlayerControl) {
    obj->Attach_Trigger(nullptr);
  }

  // Look the index up when the caller did not give it. Add() only takes the
  // types the team type lists; should one get in anyway, the index ends up out
  // of range and the counts are left alone, but the object still leaves.
  if (typeindex == -1) {
    for (typeindex = 0; typeindex < Class->member_count(); typeindex++) {
      if (base::At(Class->members(), typeindex).type == &obj->Class_Of()) {
        break;
      }
    }
  }

  // The unsigned compare also rejects a negative index.
  if (static_cast<unsigned>(typeindex) <
      static_cast<unsigned>(Class->member_count())) {
    base::At(Quantity, typeindex)--;
  }

  // Unlink the object from the member list, noting on the way whether any
  // member left is initiated. The scan stops once both are known.
  bool initiated = false;
  FootClass* prev = nullptr;
  FootClass* curr = Member;
  bool found = false;
  while (curr != nullptr && (!found || !initiated)) {
    if (curr == obj) {
      if (prev != nullptr) {
        prev->Member = curr->Member;
      } else {
        Member = curr->Member;
      }
      FootClass* temp = curr->Member;
      curr->Member = nullptr;
      curr->Team = nullptr;
      curr->mission_state().set_suspended(MISSION_NONE);
      curr->SuspendedNavCom = ra::Target{};
      curr->SuspendedTarCom = ra::Target{};
      curr = temp;
      Total--;
      found = true;
      Risk -= obj->Risk();
      continue;
    }

    initiated |= curr->IsInitiated;

    prev = curr;
    curr = curr->Member;
  }

  obj->Enter_Idle_Mode();

  // A team needs an initiated member to have a center at all; without one the
  // first member left becomes the one the others gather around.
  if (!initiated && Member != nullptr) {
    Member->IsInitiated = true;
    Zone = ra::Target{};
  }

  IsAltered = JustAltered = true;
  return true;
}

int TeamClass::Recruit(int typeindex) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);
  Coordinate center = Zone.AsCoordinate();

  if (Class->origin() != -1) {
    center = base::At(TheScenario().Waypoint, Class->origin()).Center();
  }

  int added = 0;

  if (std::cmp_greater(base::At(Class->members(), typeindex).quantity,
                       base::At(Quantity, typeindex))) {
    switch (base::At(Class->members(), typeindex).type->What_Am_I()) {
      // Infantry and aircraft: the nearest one that may join. Can_Add() sets
      // typeindex to each candidate's own index, so the nearest of any type
      // the team still needs is taken, not just of this one, as in the
      // original game.
      case RTTI_INFANTRYTYPE:
      case RTTI_INFANTRY: {
        InfantryClass* best = nullptr;
        int bestdist = -1;

        for (int index = 0; index < TheObjectHeaps().infantry().Count();
             index++) {
          InfantryClass* infantry = TheObjectHeaps().infantry().ActiveAt(index);
          const int d = infantry->Distance(center);

          if ((d < bestdist || bestdist == -1) &&
              Can_Add(infantry, typeindex)) {
            best = infantry;
            bestdist = d;
          }
        }

        if (best) {
          best->Assign_Target(ra::Target{});
          Add(best);
          added++;
        }
      } break;

      case RTTI_AIRCRAFTTYPE:
      case RTTI_AIRCRAFT: {
        AircraftClass* best = nullptr;
        int bestdist = -1;

        for (int index = 0; index < TheObjectHeaps().aircraft().Count();
             index++) {
          AircraftClass* aircraft = TheObjectHeaps().aircraft().ActiveAt(index);
          const int d = aircraft->Distance(center);

          if ((d < bestdist || bestdist == -1) &&
              Can_Add(aircraft, typeindex)) {
            best = aircraft;
            bestdist = d;
          }
        }

        if (best) {
          best->Assign_Target(ra::Target{});
          Add(best);
          added++;
        }
      } break;

      case RTTI_UNITTYPE:
      case RTTI_UNIT: {
        UnitClass* best = nullptr;
        int bestdist = -1;

        for (int index = 0; index < TheObjectHeaps().unit().Count(); index++) {
          UnitClass* unit = TheObjectHeaps().unit().ActiveAt(index);
          const int d = unit->Distance(center);

          if (unit->House == House &&
              unit->Class == base::At(Class->members(), typeindex).type &&
              (d < bestdist || bestdist == -1) && Can_Add(unit, typeindex)) {
            best = unit;
            bestdist = d;
          }

          // This sits inside the loop in the original game too, unlike the
          // infantry and aircraft branches. Add() refuses a member the team
          // already has, so the first vehicle that qualifies joins at once,
          // and after it every later one that is nearer than the last to
          // join, until the team has its quantity. Kept as shipped: the
          // missions were tuned to it (T-31).
          if (best) {
            best->Assign_Target(ra::Target{});
            Add(best);
            added++;

            // A transport brings its passengers along, when the team needs
            // them. Inside cargo, Next links the passengers.
            FootClass* f = best->cargo().Attached_Object();
            while (f) {
              Add(f);
              f = dynamic_cast<FootClass*>(f->Next);
            }
          }
        }
      } break;

      case RTTI_VESSELTYPE:
      case RTTI_VESSEL: {
        VesselClass* best = nullptr;
        int bestdist = -1;

        for (int index = 0; index < TheObjectHeaps().vessel().Count();
             index++) {
          VesselClass* vessel = TheObjectHeaps().vessel().ActiveAt(index);
          const int d = vessel->Distance(center);

          if (vessel->House == House &&
              vessel->Class == base::At(Class->members(), typeindex).type &&
              (d < bestdist || bestdist == -1) && Can_Add(vessel, typeindex)) {
            best = vessel;
            bestdist = d;
          }

          // Inside the loop as for the vehicles above, and for the same
          // reason.
          if (best) {
            best->Assign_Target(ra::Target{});
            Add(best);
            added++;

            // As for the vehicles.
            FootClass* f = best->cargo().Attached_Object();
            while (f) {
              Add(f);
              f = dynamic_cast<FootClass*>(f->Next);
            }
          }
        }
      } break;
      // Nothing else can be a team member.
      case RTTIType::RTTI_NONE:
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
      default:
        break;
    }
  }
  return added;
}

void TeamClass::Detach(ra::Target target) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // The members detach the target themselves; the team only forgets it.
  if (Target == target) {
    Target = ra::Target{};
  }
  if (MissionTarget == target) {
    MissionTarget = ra::Target{};
  }
  if (Trigger != nullptr && Trigger->AsTarget() == target) {
    Trigger = nullptr;
  }
}

void TeamClass::Calc_Center(ra::Target& center,
                            ra::Target& close_member) const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  close_member = ra::Target{};
  center = ra::Target{};

  const FootClass* team_member = Member;
  if (team_member == nullptr) {
    return;
  }

  // A team following friendlies centers on the nearest one. A team that is
  // forming or regrouping is on no line (CurrentMission is -1).
  if (CurrentMission >= 0 && CurrentMission < Class->mission_count() &&
      base::At(Class->missions(), CurrentMission).mission() ==
          TeamMissionType::kHoundDog) {
    // Nearest to the first member, that is.
    if (!team_member) {
      return;
    }

    const FootClass* closest = nullptr;
    int distance = -1;  // -1 until a friendly has been found.

    // Vehicles, then infantry, then vessels; aircraft are not followed.
    for (int unit_index = 0; unit_index < TheObjectHeaps().unit().Count();
         unit_index++) {
      const FootClass* trial_unit =
          TheObjectHeaps().unit().ActiveAt(unit_index);

      if (Is_It_Breathing(trial_unit) && trial_unit->House->Is_Ally(House) &&
          trial_unit->Team != this) {
        const int trial_distance = team_member->Distance(trial_unit);

        if (distance == -1 || trial_distance < distance) {
          distance = trial_distance;
          closest = trial_unit;
        }
      }
    }

    for (int infantry_index = 0;
         infantry_index < TheObjectHeaps().infantry().Count();
         infantry_index++) {
      const FootClass* trial_infantry =
          TheObjectHeaps().infantry().ActiveAt(infantry_index);

      if (Is_It_Breathing(trial_infantry) &&
          trial_infantry->House->Is_Ally(House) &&
          trial_infantry->Team != this) {
        const int trial_distance = team_member->Distance(trial_infantry);

        if (distance == -1 || trial_distance < distance) {
          distance = trial_distance;
          closest = trial_infantry;
        }
      }
    }

    for (int vessel_index = 0; vessel_index < TheObjectHeaps().vessel().Count();
         vessel_index++) {
      const FootClass* trial_vessel =
          TheObjectHeaps().vessel().ActiveAt(vessel_index);

      if (Is_It_Breathing(trial_vessel) &&
          trial_vessel->House->Is_Ally(House) && trial_vessel->Team != this) {
        const int trial_distance = team_member->Distance(trial_vessel);

        if (distance == -1 || trial_distance < distance) {
          distance = trial_distance;
          closest = trial_vessel;
        }
      }
    }

    if (closest) {
      center = closest->As_Target();
      close_member = Member->As_Target();
    }

  } else {
    // The sums of the playing members' positions, in leptons.
    int32_t x = 0;
    int32_t y = 0;
    // The distance from `closest` to Target; 0 until a member is counted.
    int dist = 0;
    int quantity = 0;
    const FootClass* closest = nullptr;

    // Only the playing members count: recruits still on their way would pull
    // the center away from the team.
    while (team_member != nullptr) {
      if (Is_It_Playing(team_member)) {
        x += team_member->Coord.x();
        y += team_member->Coord.y();
        quantity++;

        // TODO: 0 also stands for "none yet", so a member standing on the
        // target is replaced by the next member counted, as in the original.
        const int try_dist = team_member->Distance(Target);
        if (!dist || try_dist < dist) {
          dist = try_dist;
          closest = team_member;
        }
      }

      team_member = team_member->Member;
    }

    if (quantity) {
      x /= quantity;
      y /= quantity;
      const Coordinate coord = Coordinate::FromLeptons(x, y);
      center = ra::Target::FromCoordinate(coord);

      // A center the members cannot reach (water between them, a building)
      // moves to the member nearest the target.
      if (closest->Can_Enter_Cell(center.AsCell()) != game::MOVE_OK) {
        center =
            ra::Target::FromCell(Cell::Containing(closest->Center_Coord()));
      }
    }

    if (closest != nullptr) {
      close_member =
          ra::Target::FromCell(Cell::Containing(closest->Center_Coord()));
    }
  }
}

void TeamClass::Took_Damage(FootClass* /*unused*/, game::ResultType result,
                            TechnoClass* source) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (result != game::RESULT_NONE && !Class->is_suicide()) {
    if (!IsMoving) {
      // A forming team does not react. The original left a note that it
      // should run to a better hiding place or break up into hunting units.

    } else {
      // Aircraft and transport ships do not turn on attackers; the team is led
      // by its newest member here, not by Fetch_A_Leader().
      if (source && !Is_A_Member(source) && Member &&
          Member->What_Am_I() != RTTI_AIRCRAFT &&
          (Member->What_Am_I() != RTTI_VESSEL ||
           *dynamic_cast<VesselClass*>(Member) != VESSEL_TRANSPORT)) {
        if (Target != source->As_Target()) {
          // Keep a target that can shoot back and is in range of the team:
          // switching between armed targets would never finish either.
          if (Target) {
            const TechnoClass* techno = Target.AsTechno();

            if ((techno &&
                 dynamic_cast<const TechnoTypeClass&>(techno->Class_Of())
                         .PrimaryWeapon != nullptr) &&
                techno->In_Range(Zone.AsCoordinate(), 0)) {
              return;
            }
          }

          // Ground members cannot fight an aircraft or a ship, so they ignore
          // it. (Aircraft are ignored by every team that gets here.)
          if (source->What_Am_I() == RTTI_AIRCRAFT ||
              (source->What_Am_I() == RTTI_VESSEL &&
               (Member->What_Am_I() == RTTI_UNIT ||
                Member->What_Am_I() == RTTI_INFANTRY))) {
            return;
          }

          Target = source->As_Target();
        }
      }
    }
  }
}

void TeamClass::Coordinate_Attack() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (!Target) {
    Target = MissionTarget;
  }

  // A ground team attacking a cell attacks what is in it, or the bridge on
  // it; an empty cell is no target. An aircraft team attacks the cell itself:
  // that is how paratroopers and parabombs are dropped. A chrono tank on a spy
  // line keeps the cell to teleport to.
  if (Target.kind() == RTTI_CELL && Member != nullptr &&
      Fetch_A_Leader()->What_Am_I() != RTTI_AIRCRAFT) {
    const CellClass* cellptr = &TheMap().at(Target.AsCell());
    const TemplateType tt = cellptr->TType;
    if (cellptr->Cell_Object()) {
      Target = cellptr->Cell_Object()->As_Target();
    } else {
      if (tt != TEMPLATE_BRIDGE1 && tt != TEMPLATE_BRIDGE2 &&
          tt != TEMPLATE_BRIDGE1H && tt != TEMPLATE_BRIDGE2H &&
          tt != TEMPLATE_BRIDGE_1A && tt != TEMPLATE_BRIDGE_1B &&
          tt != TEMPLATE_BRIDGE_2A && tt != TEMPLATE_BRIDGE_2B &&
          tt != TEMPLATE_BRIDGE_3A && tt != TEMPLATE_BRIDGE_3B) {
        FootClass* unit = Member;
        const TeamMission* mission =
            &base::At(Class->missions(), CurrentMission);
        if (unit->What_Am_I() != RTTI_UNIT ||
            *dynamic_cast<UnitClass*>(unit) != UNIT_CHRONOTANK ||
            mission->mission() != TeamMissionType::kSpy) {
          Target = ra::Target{};
        }
      }
    }
  }

  if (!Target) {
    IsNextMission = true;

  } else {
    const TeamMission* mission = &base::At(Class->missions(), CurrentMission);

    FootClass* unit = Member;
    while (unit != nullptr) {
      Coordinate_Conscript(unit);

      if (Is_It_Playing(unit)) {
        if (mission->mission() == TeamMissionType::kSpy &&
            unit->What_Am_I() == RTTI_INFANTRY &&
            *dynamic_cast<InfantryClass*>(unit) == INFANTRY_SPY) {
          unit->Assign_Mission(MISSION_CAPTURE);
          unit->Assign_Target(Target);
        } else {
          if (mission->mission() == TeamMissionType::kSpy &&
              unit->What_Am_I() == RTTI_UNIT &&
              *dynamic_cast<UnitClass*>(unit) == UNIT_CHRONOTANK) {
            auto* tank = dynamic_cast<UnitClass*>(unit);
            tank->Teleport_To(Target.AsCell());
            tank->MoebiusCountDown.Set(TheRules().ChronoTankDuration *
                                       kTicksPerMinute);
            TheScenario().Do_BW_Fade();
            PlaySoundEffectAt(VOC_CHRONOTANK1, unit->Coord);
            tank->Assign_Target(ra::Target{});
            tank->Assign_Mission(MISSION_GUARD);
          } else {
            if (unit->mission_state().current() != MISSION_ATTACK &&
                unit->mission_state().current() != MISSION_ENTER &&
                unit->mission_state().current() != MISSION_CAPTURE) {
              unit->Transmit_Message(RADIO_OVER_OUT);
              unit->Assign_Mission(MISSION_ATTACK);
              unit->Assign_Target(ra::Target{});
              unit->Assign_Destination(ra::Target{});
            }
          }
        }
        if (unit->TarCom != Target) {
          unit->Assign_Target(Target);
        }
      }

      unit = unit->Member;
    }
  }
}

bool TeamClass::Coordinate_Regroup() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  bool retval = true;

  while (unit != nullptr) {
    Coordinate_Conscript(unit);

    if (Is_It_Playing(unit)) {
      // A member too far out is sent back, unless it is guarding an area and
      // fighting there, or already on its way somewhere.
      if (unit->Distance(Zone) > TheRules().StrayDistance &&
          (unit->mission_state().current() != MISSION_GUARD_AREA ||
           !unit->TarCom)) {
        if (!unit->NavCom) {
          unit->Assign_Mission(MISSION_MOVE);
          unit->Assign_Destination(Zone);

          retval = false;
          if (!unit->IsFormationMove) {
            unit->Assign_Mission(MISSION_MOVE);
            const Cell dest = unit->Adjust_Dest(Zone.AsCell());
            unit->Assign_Destination(ra::Target::FromCell(dest));
          } else {
            // A formation moves as one, so it counts as regrouped.
            retval = true;
          }
        }
      } else {
        // Close enough: wait for the others.
        if (unit->mission_state().current() != MISSION_GUARD_AREA) {
          unit->Assign_Mission(MISSION_GUARD);
          unit->Assign_Destination(ra::Target{});
        }
      }
    }

    unit = unit->Member;
  }
  return retval;
}

void TeamClass::Coordinate_Do() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  const MissionType do_mission =
      base::At(Class->missions(), CurrentMission).unit_mission();

  // A member with nothing to do is sent back when it is far from the center,
  // and otherwise given the line's mission. One with a target or a
  // destination is left to finish it.
  while (unit != nullptr) {
    Coordinate_Conscript(unit);

    if (Is_It_Playing(unit)) {
      if (!unit->TarCom && !unit->NavCom &&
          unit->Distance(Zone) > TheRules().StrayDistance * 2) {
        unit->Assign_Mission(MISSION_MOVE);
        unit->Assign_Destination(Zone);
        unit->Assign_Mission(MISSION_MOVE);
        const Cell dest = unit->Adjust_Dest(Zone.AsCell());
        unit->Assign_Destination(ra::Target::FromCell(dest));

      } else {
        if (!unit->TarCom && !unit->NavCom &&
            unit->mission_state().current() != do_mission) {
          unit->ArchiveTarget = ra::Target{};
          unit->Assign_Mission(do_mission);
          unit->Assign_Target(ra::Target{});
          unit->Assign_Destination(ra::Target{});
        }
      }
    }

    unit = unit->Member;
  }
}

void TeamClass::Coordinate_Move() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  bool finished = true;
  bool found = false;

  // The script's next line, if it has one, is another move. CurrentMission
  // is -1 while the team is still forming.
  const int next_mission = CurrentMission + 1;
  const bool next_is_move =
      next_mission >= 0 && next_mission < Class->mission_count() &&
      base::At(Class->missions(), next_mission).mission() ==
          TeamMissionType::kMove;

  if (!Target) {
    Target = MissionTarget;
  }

  if (Target) {
    if (!Lagging_Units()) {
      while (unit != nullptr) {
        // A recruit still closing in has not arrived.
        if (Coordinate_Conscript(unit)) {
          finished = false;
        }

        // Nor has a transport still unloading; it is left to finish.
        if (unit->mission_state().current() == MISSION_UNLOAD ||
            unit->mission_state().queued() == MISSION_UNLOAD) {
          finished = false;
        }

        if (Is_It_Playing(unit) &&
            unit->mission_state().current() != MISSION_UNLOAD &&
            unit->mission_state().queued() != MISSION_UNLOAD) {
          // How close counts as there: three times as far for aircraft, and
          // for an attack dog with a target, its threat range, beyond which
          // it gives the target up.
          int stray = TheRules().StrayDistance;
          if (unit->What_Am_I() == RTTI_AIRCRAFT) {
            stray *= 3;
          }
          if (unit->What_Am_I() == RTTI_INFANTRY &&
              dynamic_cast<const InfantryClass*>(unit)->Class->IsDog) {
            if (unit->TarCom) {
              stray = unit->Techno_Type_Class()->ThreatRange;
            }
            if (unit->TarCom && unit->Distance(unit->TarCom) > stray) {
              unit->Assign_Target(ra::Target{});
            }
          }
          found = true;

          int dist = unit->Distance(Target);
          if (unit->IsFormationMove && (ra::Target::FromCell(Cell::Containing(
                                            unit->Coord)) != unit->NavCom)) {
            // A formation member must reach its own spot exactly.
            dist = TheRules().StrayDistance + 1;
          }

          // A helicopter in the air must also be over the target cell itself,
          // unless the next line moves it on anyway.
          if (dist > stray ||
              (unit->What_Am_I() == RTTI_AIRCRAFT && unit->Height > 0 &&
               Cell::Containing(unit->Center_Coord()) != Target.AsCell() &&
               !dynamic_cast<AircraftClass*>(unit)->Class->IsFixedWing &&
               !next_is_move)) {
            bool wasform = false;

            if (unit->mission_state().current() != MISSION_MOVE) {
              unit->Assign_Mission(MISSION_MOVE);
            }

            if (unit->NavCom != Target) {
              // A formation member heads for its offset from the target, and
              // stops when it is there.
              if (Target.kind() == RTTI_CELL && unit->IsFormationMove) {
                const Cell newcell = unit->Adjust_Dest(Target.AsCell());
                if (Cell::Containing(unit->Coord) != newcell) {
                  unit->Assign_Destination(ra::Target::FromCell(newcell));
                } else {
                  unit->Assign_Mission(MISSION_GUARD);
                  unit->Assign_Destination(ra::Target{});
                  wasform = true;
                }
              } else {
                unit->Assign_Destination(Target);
              }
            }

            if (!wasform) {
              finished = false;
            }

          } else {
            // Close enough: stop.
            // TODO: Distance() here is the team's own, from its unset Coord to
            // the member's destination, as in the original; the member's
            // distance was meant, so only a member with no destination stops.
            if (unit->mission_state().current() == MISSION_MOVE &&
                (!unit->NavCom ||
                 Distance(unit->NavCom) < game::kCellWidthLeptons)) {
              unit->Assign_Destination(ra::Target{});
              unit->Enter_Idle_Mode();
            }
          }

          // The line is not done while any member is still moving, so the
          // members come to a stop before the next line starts.
          if (unit->NavCom) {
            finished = false;
          }
        }

        unit = unit->Member;
      }
    } else {
      finished = false;
    }
  }

  // With no playing member, nobody has arrived.
  if (!found) {
    finished = false;
  }

  if (finished && IsMoving) {
    IsNextMission = true;
  }
}

bool TeamClass::Lagging_Units() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  bool lag = false;

  // A formation moves as one, so nobody lags.
  if (unit != nullptr && unit->IsFormationMove) {
    IsLagging = false;
  }

  if (!IsLagging) {
    return false;
  }

  while (unit != nullptr) {
    if (Is_It_Playing(unit)) {
      int stray = TheRules().StrayDistance;
      if (unit->What_Am_I() == RTTI_AIRCRAFT) {
        stray *= 3;
      }

      // A straggler heads for the member nearest the destination; the others
      // hold until it catches up.
      if (unit->Distance(ClosestMember) > stray) {
        if (!unit->NavCom) {
          unit->Assign_Mission(MISSION_MOVE);
          unit->Assign_Destination(ClosestMember);
        }
        lag = true;

      } else {
        if (unit->mission_state().current() != MISSION_GUARD) {
          unit->Assign_Mission(MISSION_GUARD);
          unit->Assign_Destination(ra::Target{});
        }
      }
    }
    unit = unit->Member;
  }

  IsLagging = lag;
  return lag;
}

int TeamClass::TMission_Unload() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  bool finished = true;

  while (unit != nullptr) {
    Coordinate_Conscript(unit);

    if (Is_It_Playing(unit)) {
      // Unloading means dropping passengers, laying a mine (a minelayer with
      // mines left) or setting off a MAD tank.
      if (unit->cargo().Is_Something_Attached() ||
          (unit->What_Am_I() == RTTI_UNIT &&
           *dynamic_cast<UnitClass*>(unit) == UNIT_MINELAYER && unit->Ammo) ||
          (unit->What_Am_I() == RTTI_UNIT &&
           *dynamic_cast<UnitClass*>(unit) == UNIT_MAD)) {
        if (unit->cargo().Is_Something_Attached()) {
          // Not done while anyone is still aboard.
          finished = false;
        }

        // A mine is a building: a minelayer standing on the mine it laid gets
        // no new order and no longer holds the line open. The original said
        // the check was for a minelayer still pulling its arm in.
        if (TheMap().at(unit->Center_Coord()).Cell_Building() == nullptr &&
            unit->mission_state().current() != MISSION_UNLOAD) {
          unit->Assign_Destination(ra::Target{});
          unit->Assign_Target(ra::Target{});
          unit->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }

      } else {
        // An empty loaner transport (one that brought reinforcements) leaves
        // the team and the map.
        // TODO: Remove() clears unit->Member, so the walk ends here and the
        // members after it are not looked at this frame; with nothing else
        // holding the line open it ends. The same in the original and in
        // td::TeamClass::Coordinate_Unload().
        if (unit->IsALoaner) {
          Remove(unit);
          unit->Assign_Mission(MISSION_RETREAT);
          unit->Commence();
        }
      }
    }

    unit = unit->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

int TeamClass::TMission_Load() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  const FootClass* trans = nullptr;

  // The first member that carries passengers is the transport; a team should
  // have only one.
  while (unit != nullptr && trans == nullptr) {
    if (unit->Techno_Type_Class()->Max_Passengers() > 0) {
      trans = unit;
      break;
    }
    unit = unit->Member;
  }

  // With no transport the line could never finish.
  if (trans == nullptr) {
    IsNextMission = true;
    return 1;
  }

  // A transport in radio contact is taking a passenger aboard; the next one
  // waits its turn.
  if (trans->radio().InContact()) {
    return 1;
  }

  // Send one member that is not boarding yet; the line is done when nobody
  // outside the transport is left to send or on the way.
  bool finished = true;
  unit = Member;
  while (unit != nullptr && Total > 1) {
    Coordinate_Conscript(unit);

    if (Is_It_Playing(unit) && unit != trans) {
      if (unit->mission_state().current() != MISSION_ENTER) {
        unit->Assign_Mission(MISSION_ENTER);
        unit->Assign_Target(ra::Target{});
        unit->Assign_Destination(trans->As_Target());
        finished = false;
        break;
      }
      finished = false;
    }

    unit = unit->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

bool TeamClass::Coordinate_Conscript(FootClass* unit) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (Is_It_Breathing(unit) && !unit->IsInitiated) {
    if (unit->Distance(Zone) > TheRules().StrayDistance) {
      if (!unit->NavCom) {
        unit->Assign_Mission(MISSION_MOVE);
        unit->Assign_Target(ra::Target{});
        unit->IsFormationMove = false;
        unit->Assign_Destination(Zone);
      }
      return true;
    }
    // Arrived: from now on it counts toward the center and takes orders.
    unit->IsInitiated = true;
  }
  return false;
}

bool TeamClass::Is_A_Member(const void* who) const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  const FootClass* unit = Member;
  while (unit != nullptr) {
    if (unit == who) {
      return true;
    }
    unit = unit->Member;
  }
  return false;
}

void TeamClass::Suspend_Teams(int priority, const HouseClass* house) {
  for (int index = 0; index < TheObjectHeaps().team().Count(); index++) {
    TeamClass* team = TheObjectHeaps().team().ActiveAt(index);

    // The team itself stays, empty, and recruits again once the suspension
    // ends.
    if (team != nullptr && team->House == house &&
        team->Class->recruit_priority() < priority) {
      while (team->Member) {
        team->Remove(team->Member);
      }
      team->IsAltered = team->JustAltered = true;
      team->SuspendTimer.Set(TheRules().SuspendDelay * kTicksPerMinute);
      team->Suspended = true;
    }
  }
}

bool TeamClass::Is_Leaving_Map() const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (IsMoving && CurrentMission >= 0 &&
      CurrentMission < Class->mission_count()) {
    const TeamMission* mission = &base::At(Class->missions(), CurrentMission);

    // A waypoint number outside the table is not a destination at all, so the
    // team is not going anywhere.
    if (mission->mission() == TeamMissionType::kMove &&
        ScenarioClass::IsWaypoint(mission->value()) &&
        !TheMap().In_Radar(
            base::At(TheScenario().Waypoint, mission->value()))) {
      return true;
    }
  }
  return false;
}

bool TeamClass::Has_Entered_Map() const {
  bool ok = true;
  const FootClass* foot = Member;
  while (foot != nullptr) {
    if (!foot->IsLocked) {
      ok = false;
      break;
    }
    foot = dynamic_cast<FootClass*>(foot->Next);
  }
  return ok;
}

void TeamClass::Scan_Limit() {
  Assign_Mission_Target(ra::Target{});
  FootClass* foot = Member;
  while (foot != nullptr) {
    foot->Assign_Target(ra::Target{});
    foot->IsScanLimited = true;
    foot = foot->Member;
  }
}

int TeamClass::TMission_Formation() {
  FootClass* member = Member;
  const TeamMission* mission = &base::At(Class->missions(), CurrentMission);
  Formation = mission->formation();
  // Groups 0 to 9 are the player's selection groups.
  const int group = ID + 10;
  int xdir = 0;
  int ydir = 0;
  bool evenodd = true;

  // Each member's offset from the formation's center, the members two apart.
  // A wedge alternates sides, stepping back every second member; a line runs
  // from one end to the other.
  switch (Formation) {
    case FORMATION_NONE:
      while (member != nullptr) {
        member->Group = kNoGroup;
        member->XFormOffset = kNoFormationOffset;
        member->YFormOffset = kNoFormationOffset;
        member->IsFormationMove = false;
        member = member->Member;
      }
      break;
    case FORMATION_TIGHT:
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = 0;
        member->YFormOffset = 0;
        member->IsFormationMove = true;
        member = member->Member;
      }
      break;
    // Keeps the members' groups and offsets as they are.
    case FORMATION_LOOSE:
      break;
    case FORMATION_WEDGE_N:
      ydir = -(Total / 2);
      xdir = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = xdir;
        member->YFormOffset = ydir;
        member->IsFormationMove = true;
        xdir = -xdir;
        evenodd ^= 1;
        if (!evenodd) {
          xdir -= 2;
          ydir += 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_E:
      xdir = Total / 2;
      ydir = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = xdir;
        member->YFormOffset = ydir;
        member->IsFormationMove = true;
        ydir = -ydir;
        evenodd ^= 1;
        if (!evenodd) {
          xdir -= 2;
          ydir -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_S:
      ydir = Total / 2;
      xdir = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = xdir;
        member->YFormOffset = ydir;
        member->IsFormationMove = true;
        xdir = -xdir;
        evenodd ^= 1;
        if (!evenodd) {
          xdir -= 2;
          ydir -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_W:
      xdir = -(Total / 2);
      ydir = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = xdir;
        member->YFormOffset = ydir;
        member->IsFormationMove = true;
        ydir = -ydir;
        evenodd ^= 1;
        if (!evenodd) {
          xdir += 2;
          ydir -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_LINE_NS:
      ydir = -(Total / 2);
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = 0;
        member->YFormOffset = ydir;
        member->IsFormationMove = true;
        member = member->Member;
        ydir += 2;
      }
      break;
    case FORMATION_LINE_EW:
      xdir = -(Total / 2);
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = xdir;
        member->YFormOffset = 0;
        member->IsFormationMove = true;
        member = member->Member;
        xdir += 2;
      }
      break;
    default:
      break;
  }

  // The formation moves at its slowest member's speed. Infantry have speed
  // type SPEED_FOOT whatever their speed; aircraft do not count.
  if (Formation != FORMATION_NONE) {
    base::At(std::span(TheWorld().team_speed()), group) = SPEED_WHEEL;
    base::At(std::span(TheWorld().team_max_speed()), group) =
        game::kMphLightSpeed;
    member = Member;
    while (member != nullptr) {
      const RTTIType mytype = member->What_Am_I();
      SpeedType memspeed = SPEED_NONE;
      int memmax = game::kMphImmobile;
      bool speedcheck = false;

      if (mytype == RTTI_INFANTRY) {
        memspeed = SPEED_FOOT;
        memmax = dynamic_cast<InfantryClass*>(member)->Class->MaxSpeed;
        speedcheck = true;
      }
      if (mytype == RTTI_UNIT) {
        memspeed = dynamic_cast<UnitClass*>(member)->Class->Speed;
        memmax = dynamic_cast<UnitClass*>(member)->Class->MaxSpeed;
        speedcheck = true;
      }

      if (mytype == RTTI_VESSEL) {
        memspeed = dynamic_cast<VesselClass*>(member)->Class->Speed;
        memmax = dynamic_cast<VesselClass*>(member)->Class->MaxSpeed;
        speedcheck = true;
      }

      if (speedcheck &&
          (memmax < base::At(std::span(TheWorld().team_max_speed()), group))) {
        base::At(std::span(TheWorld().team_max_speed()), group) = memmax;
        base::At(std::span(TheWorld().team_speed()), group) = memspeed;
      }

      member = member->Member;
    }

    // Infantry move at a fixed slow pace whatever the formation's speed.
    member = Member;
    while (member != nullptr) {
      member->FormationSpeed =
          base::At(std::span(TheWorld().team_speed()), group);
      member->FormationMaxSpeed =
          base::At(std::span(TheWorld().team_max_speed()), group);
      if (member->What_Am_I() == RTTI_INFANTRY) {
        member->FormationSpeed = SPEED_FOOT;
        member->FormationMaxSpeed = game::kMphSlowIsh;
      }
      member = member->Member;
    }
  }

  IsNextMission = true;

  return 1;
}

int TeamClass::TMission_Attack() {
  if (!MissionTarget && Member != nullptr) {
    const TeamMission* mission = &base::At(Class->missions(), CurrentMission);

    // The leader picks the target, from its own position.
    FootClass* candidate = Fetch_A_Leader();
    switch (mission->quarry()) {
      case QUARRY_ANYTHING:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_NORMAL));
        break;

      case QUARRY_BUILDINGS:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_BUILDINGS));
        break;

      case QUARRY_HARVESTERS:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_TIBERIUM));
        break;

      case QUARRY_INFANTRY:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_INFANTRY));
        break;

      case QUARRY_VEHICLES:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_VEHICLES));
        break;

      case QUARRY_FACTORIES:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_FACTORIES));
        break;

      case QUARRY_DEFENSE:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_BASE_DEFENSE));
        break;

      case QUARRY_THREAT:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_NORMAL));
        break;

      case QUARRY_POWER:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_POWER));
        break;

      case QUARRY_FAKES:
        Assign_Mission_Target(candidate->Greatest_Threat(THREAT_FAKES));
        break;

      // There is no threat type for vessels.
      case QuarryType::QUARRY_NONE:
      case QuarryType::QUARRY_VESSELS:
      default:
        break;
    }
    if (!MissionTarget) {
      IsNextMission = true;
    }
  }
  Coordinate_Attack();
  return 1;
}

int TeamClass::TMission_Spy() {
  // The line's waypoint marks the building to spy on.
  if (MissionTarget.kind() == RTTI_CELL) {
    const Cell cell = MissionTarget.AsCell();
    const CellClass* cellptr = &TheMap().at(cell);
    const ObjectClass* bldg = cellptr->Cell_Building();
    if (bldg != nullptr) {
      Assign_Mission_Target(bldg->As_Target());
      Coordinate_Attack();
    } else {
      // No building: only a chrono tank team, which teleports to the cell,
      // has anything to do. It is done once every tank has jumped; a tank
      // whose jump has run out (or never started) jumps again.
      FootClass* member = Member;
      if (member->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(member) == UNIT_CHRONOTANK) {
        bool finished = true;
        while (member) {
          if (dynamic_cast<UnitClass*>(member)->MoebiusCountDown.IsFinished()) {
            finished = false;
          }
          member = member->Member;
        }

        if (!finished) {
          Coordinate_Attack();
        } else {
          Assign_Mission_Target(ra::Target{});
          IsNextMission = true;
        }
      }
    }
  } else {
    if (!MissionTarget) {
      Assign_Mission_Target(ra::Target{});
      IsNextMission = true;
    } else {
      Coordinate_Attack();
    }
  }
  return 1;
}

int TeamClass::TMission_Follow() {
  Calc_Center(Zone, ClosestMember);
  Target = Zone;
  Coordinate_Move();
  return 1;
}

int TeamClass::TMission_Loop() {
  const TeamMission* mission = &base::At(Class->missions(), CurrentMission);
  // AI() steps to the line after the current one when it starts the next.
  CurrentMission = mission->value() - 1;
  IsNextMission = true;
  return 1;
}

int TeamClass::TMission_Invulnerable() {
  FootClass* foot = Member;
  while (foot != nullptr) {
    foot->IronCurtainCountDown.Set(TheRules().IronCurtainDuration *
                                   kTicksPerMinute);
    foot->Mark(MARK_CHANGE);
    foot = foot->Member;
  }
  IsNextMission = true;
  return 1;
}

int TeamClass::TMission_Set_Global() {
  const TeamMission* mission = &base::At(Class->missions(), CurrentMission);
  TheScenario().Set_Global_To(mission->value(), true);
  IsNextMission = true;
  return 1;
}

int TeamClass::TMission_Patrol() {
  // Back to the waypoint once the target picked on the way is gone.
  if (!Target) {
    const TeamMission* mission = &base::At(Class->missions(), CurrentMission);
    if (ScenarioClass::IsWaypoint(mission->value())) {
      Assign_Mission_Target(ra::Target::FromCell(
          base::At(TheScenario().Waypoint, mission->value())));
    }
  }

  // Every PatrolScan minutes the leader looks for the biggest threat in
  // range; finding none clears the target and the team moves on.
  // TODO: a PatrolScan short enough to round to 0 frames divides by zero.
  if (game::CurrentFrame() % (TheRules().PatrolTime * kTicksPerMinute) == 0) {
    FootClass* leader = Fetch_A_Leader();
    if (leader != nullptr) {
      const ra::Target target =
          leader->Greatest_Threat(THREAT_NORMAL | THREAT_RANGE);

      if (target) {
        Assign_Mission_Target(target);
      } else {
        Assign_Mission_Target(ra::Target{});
      }
    }
  }

  // A target that is an object is attacked; a cell is moved to.
  if (Target.is_object()) {
    Coordinate_Attack();
  } else {
    Coordinate_Move();
  }
  return 1;
}

int TeamClass::TMission_Deploy() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* unit = Member;
  bool finished = true;

  while (unit != nullptr) {
    Coordinate_Conscript(unit);

    if (Is_It_Playing(unit)) {
      if (unit->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(unit) == UNIT_MCV) {
        if (unit->mission_state().current() != MISSION_UNLOAD) {
          unit->Assign_Destination(ra::Target{});
          unit->Assign_Target(ra::Target{});
          unit->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }
      }

      if (unit->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(unit) == UNIT_MINELAYER &&
          unit->Ammo != 0) {
        // As in TMission_Unload(): a minelayer standing on its mine is done.
        if (!TheMap().at(unit->Center_Coord()).Cell_Building() &&
            unit->mission_state().current() != MISSION_UNLOAD) {
          unit->Assign_Destination(ra::Target{});
          unit->Assign_Target(ra::Target{});
          unit->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }
      }
    }

    unit = unit->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

FootClass* TeamClass::Fetch_A_Leader() const {
  FootClass* leader = Member;

  while (leader != nullptr) {
    if (Is_It_Playing(leader) && leader->Is_Weapon_Equipped()) {
      break;
    }
    leader = leader->Member;
  }

  // Any member is a better leader than none.
  if (leader == nullptr) {
    leader = Member;
  }

  return leader;
}

}  // namespace ra
