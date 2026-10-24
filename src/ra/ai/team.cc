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

// TeamInstance: recruiting a team, working through its script and ordering its
// members for each line.

#include "ra/ai/team.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <optional>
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
static inline bool IsBreathing(const FootClass* object) {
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
static inline bool IsPlaying(const FootClass* object) {
  if (!IsBreathing(object)) {
    return false;
  }
  if (!object->IsInitiated && object->What_Am_I() != RTTI_AIRCRAFT) {
    return false;
  }
  return true;
}

void TeamInstance::FreeAll() { TheObjectHeaps().team().FreeAll(); }

void* TeamInstance::operator new(std::size_t /*unused*/) noexcept {
  void* ptr = TheObjectHeaps().team().Allocate();
  if (ptr != nullptr) {
    static_cast<TeamInstance*>(ptr)->IsActive = true;
  }
  return ptr;
}

void TeamInstance::operator delete(void* ptr) {
  if (ptr != nullptr) {
    static_cast<TeamInstance*>(ptr)->IsActive = false;
  }
  TheObjectHeaps().team().Free(static_cast<TeamInstance*>(ptr));
}

TeamInstance::~TeamInstance() {
  // Outside a running game the objects are being cleared wholesale, and the
  // shell ObjectHeap::Load makes has no type yet.
  if (TheGameState().active() && Class != nullptr) {
    while (first_member_ != nullptr) {
      Remove(first_member_);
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

TeamInstance::TeamInstance(TeamType* type, HouseClass* owner)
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

void TeamInstance::AssignMissionTarget(ra::Target new_target) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Release the members still busy with the old mission target, so that the
  // next order they get is not fighting a leftover one.
  FootClass* member = first_member_;
  if (MissionTarget != ra::Target{}) {
    while (member != nullptr) {
      const bool tar = member->TarCom == MissionTarget;
      const bool nav = member->NavCom == MissionTarget;
      if (tar || nav) {
        // Guard is the mission a member is easiest to move off.
        member->Assign_Mission(MISSION_GUARD);
        if (nav) {
          member->Assign_Destination(ra::Target{});
        }
        if (tar) {
          member->Assign_Target(ra::Target{});
        }
      }
      member = member->Member;
    }
  }

  // A Target other than the mission target is an attacker ReactToDamage()
  // turned the team on; it is finished first, and Target falls back to the new
  // mission target once it is cleared.
  if (Target == MissionTarget || !Target) {
    MissionTarget = Target = new_target;
  } else {
    MissionTarget = new_target;
  }
}

void TeamInstance::AI() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  int desired_count = 0;
  const bool was_under_strength = IsUnderStrength;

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
      desired_count += base::At(Class->members(), index).quantity;
    }
    DCHECK(desired_count != 0);

    if (Total) {
      IsFullStrength = Total == desired_count;
      if (IsFullStrength) {
        IsHasBeen = true;
      }

      // A reinforceable team falls back to regroup at a third of its strength
      // (a team of one or two at any loss), and goes out again once it is
      // above that.
      if (Class->is_reinforceable()) {
        if (desired_count > 2) {
          IsUnderStrength = Total <= desired_count / 3;
        } else {
          IsUnderStrength = Total < desired_count;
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
            TriggerInstance* trigger =
                base::At(TheWorld().logic_triggers(), index);
            if (trigger->Spring(TriggerEventType::kLeavesMap)) {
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
    if (was_under_strength != IsUnderStrength) {
      IsReforming = true;
    }
  }

  // A moving team that has dropped under strength stops its script and falls
  // back to regroup; it starts the script over once it is back to strength.
  if (IsMoving && IsUnderStrength) {
    IsMoving = false;
    current_mission_ = -1;
    if (Total) {
      UpdateCenter();

      // Regroup by one of the house's unarmed buildings: the nearest, weighed
      // by the threat around it, with a repair facility counting as half as
      // far. A building with no safe spot near it is passed over; with none
      // at all the team regroups where it is.
      Cell regroup_cell = Zone.AsCell();
      int64_t best_score = INT64_MAX;

      for (int index = 0; index < TheObjectHeaps().building().Count();
           index++) {
        const BuildingClass* building =
            TheObjectHeaps().building().ActiveAt(index);

        if (building != nullptr && !building->IsInLimbo &&
            building->House == House &&
            building->Class->PrimaryWeapon == nullptr) {
          Cell cell = Cell::Containing(building->Center_Coord());
          int64_t score =
              ra::Distance(building->Center_Coord(), Zone.AsCoordinate()) *
              (MapEditClass::Cell_Threat(cell, House->Class->House) + 1);

          if (*building == STRUCT_REPAIR) {
            score /= 2;
          }
          if (score < best_score) {
            cell = FindLeader()->Safety_Point(Zone.AsCell(), cell, 2, 4);
            if (cell != Cell::None()) {
              best_score = score;
              regroup_cell = cell;
            }
          }
        }
      }

      Target = ra::Target::FromCell(regroup_cell);
      MoveToTarget();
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
    FootClass* member = first_member_;
    const DoType gesture = PercentChance(50) ? DO_GESTURE1 : DO_GESTURE2;
    while (member) {
      if (IsBreathing(member) && member->What_Am_I() == RTTI_INFANTRY) {
        dynamic_cast<InfantryClass*>(member)->Do_Action(gesture);
      }

      if (IsReforming || IsForcedActive) {
        member->IsInitiated = true;
      }

      member = member->Member;
    }
    current_mission_ = -1;
    IsNextMission = true;
  }

  // The center follows a team that moves or regroups; a still one needs it
  // only when it is not known yet.
  if (IsReforming || IsMoving || Zone == ra::Target{} ||
      ClosestMember == ra::Target{}) {
    UpdateCenter();
  }

  // A forming team recruits, and so does a reinforceable one on the move that
  // has lost members. A human player's team recruits only until it starts:
  // after that it is the player's to command. No team recruits in multiplayer.
  if ((!IsMoving || (!IsFullStrength && Class->is_reinforceable())) &&
      (!House->IsHuman || !IsHasBeen) && TheSession().Type == GAME_NORMAL) {
    for (int index = 0; index < Class->member_count(); index++) {
      if (std::cmp_less(base::At(type_counts_, index),
                        base::At(Class->members(), index).quantity)) {
        Recruit(index);
      }
    }
  }

  // A team that has been active and has no members left is done. This catches
  // a team whose last member left after the recount above.
  if (first_member_ == nullptr && IsHasBeen) {
    // As above.
    if (IsLeaveMap) {
      for (int index = 0; index < std::ssize(TheWorld().logic_triggers());
           index++) {
        TriggerInstance* trigger = base::At(TheWorld().logic_triggers(), index);
        if (trigger->Spring(TriggerEventType::kLeavesMap)) {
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
    current_mission_++;
    // A jump to a line the script does not have ends the team, as running
    // off its end does.
    if (current_mission_ >= 0 && current_mission_ < Class->mission_count()) {
      const TeamMission* mission =
          &base::At(Class->missions(), current_mission_);

      // The value is in tenths of a minute for the lines that time out.
      mission_timeout_.Set(mission->value() * (kTicksPerMinute / 10));
      Target = ra::Target{};
      switch (mission->mission()) {
        case TeamMissionType::kMoveCell:
          AssignMissionTarget(
              ra::Target::FromCell(Cell::FromIndex(mission->value())));
          break;

        // A waypoint the leader cannot stand on is moved to the nearest cell
        // it can, unless the team is leaving the map through it.
        case TeamMissionType::kMove:
          if (ScenarioClass::IsWaypoint(mission->value()) &&
              first_member_ != nullptr) {
            const FootClass* leader = FindLeader();
            Cell move_cell = base::At(TheScenario().Waypoint, mission->value());
            if ((!IsLeavingMap()) &&
                (leader->Can_Enter_Cell(move_cell) != game::MOVE_OK)) {
              move_cell = TheMap().Nearby_Location(
                  move_cell, leader->Techno_Type_Class()->Speed);
            }

            AssignMissionTarget(ra::Target::FromCell(move_cell));
            Target = ra::Target::FromCell(move_cell);
          }
          break;

        case TeamMissionType::kAttackWaypoint:
        case TeamMissionType::kPatrol:
        case TeamMissionType::kSpy:
          if (ScenarioClass::IsWaypoint(mission->value())) {
            AssignMissionTarget(ra::Target::FromCell(
                base::At(TheScenario().Waypoint, mission->value())));
          }
          break;

        case TeamMissionType::kAttackTarcom:
          AssignMissionTarget(ra::Target::FromPacked(mission->value()));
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
          AssignMissionTarget(ra::Target{});
          break;
      }
    } else {
      delete this;
      return;
    }
  }

  // Carry out the current line.
  if (first_member_ != nullptr && IsMoving && !IsReforming &&
      !IsUnderStrength) {
    // Back to the mission target once an attacker has been dealt with.
    if (!Target) {
      Target = MissionTarget;
    }

    const TeamMission* mission = &base::At(Class->missions(), current_mission_);

    switch (mission->mission()) {
      case TeamMissionType::kPatrol:
        RunPatrolMission();
        break;

      case TeamMissionType::kFormation:
        RunFormationMission();
        break;

      case TeamMissionType::kAttackTarcom:
      case TeamMissionType::kAttack:
        RunAttackMission();
        break;

      case TeamMissionType::kLoad:
        RunLoadMission();
        break;

      case TeamMissionType::kDeploy:
        RunDeployMission();
        break;

      case TeamMissionType::kUnload:
        RunUnloadMission();
        break;

      case TeamMissionType::kMove:
      case TeamMissionType::kMoveCell:
        MoveToTarget();
        break;

      case TeamMissionType::kInvulnerable:
        RunInvulnerableMission();
        break;

      case TeamMissionType::kGuard:
        Regroup();
        break;

      case TeamMissionType::kDo:
        RunDoMission();
        break;

      case TeamMissionType::kSetGlobal:
        RunSetGlobalMission();
        break;

      case TeamMissionType::kAttackWaypoint:
        if (!MissionTarget) {
          AssignMissionTarget(ra::Target{});
          IsNextMission = true;
        } else {
          AttackTarget();
        }
        break;

      case TeamMissionType::kSpy:
        RunSpyMission();
        break;

      case TeamMissionType::kHoundDog:
        RunFollowMission();
        break;

      case TeamMissionType::kLoop:
        RunLoopMission();
        break;
      case TeamMissionType::kNone:
      default:
        break;
    }

    // Of the lines with a time limit, only guarding ends when it runs out.
    if (mission->mission() == TeamMissionType::kGuard &&
        mission_timeout_.IsFinished()) {
      IsNextMission = true;
    }

  } else {
    // A reforming team gathers until everyone is there; a forming one keeps
    // its recruits moving to the team.
    if (IsMoving) {
      IsReforming = !Regroup();
    } else {
      MoveToTarget();
    }
  }
}

bool TeamInstance::Add(FootClass* foot) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);
  if (!foot) {
    return false;
  }

  const std::optional<int> type_index = JoinableTypeIndex(foot);
  if (!type_index.has_value()) {
    return false;
  }

  // JoinableTypeIndex() has checked that the old team's priority is lower.
  if (foot->Team != nullptr) {
    foot->Team->Remove(foot);
  }

  base::At(type_counts_, *type_index)++;
  foot->IsInitiated = first_member_ == nullptr;
  foot->Member = first_member_;
  first_member_ = foot;
  foot->Team = this;

  if (Trigger != nullptr) {
    foot->Attach_Trigger(Trigger);
  }

  Total++;
  Risk += foot->Risk();
  if (Zone == ra::Target{}) {
    UpdateCenter();
  }

  IsAltered = JustAltered = true;
  return true;
}

std::optional<int> TeamInstance::JoinableTypeIndex(FootClass* foot) const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Already a member.
  if (foot->Team == this) {
    return std::nullopt;
  }

  // An object in radio contact is busy (docking, loading, being repaired) and
  // is left alone.
  if (!IsBreathing(foot) || foot->radio().InContact() || foot->House != House) {
    return std::nullopt;
  }

  // The rules say which missions a team may cut short ("Recruitable").
  if (foot->mission_state().current() != MISSION_NONE &&
      !MissionClass::Is_Recruitable_Mission(foot->mission_state().current())) {
    return std::nullopt;
  }

  // A team can take a member only from a team of lower recruit priority.
  if (foot->Team != nullptr &&
      foot->Team->Class->recruit_priority() >= Class->recruit_priority()) {
    return std::nullopt;
  }

  // An armed aircraft out of ammunition would only fly home to reload.
  if (foot->What_Am_I() == RTTI_AIRCRAFT &&
      foot->Techno_Type_Class()->PrimaryWeapon != nullptr && !foot->Ammo) {
    return std::nullopt;
  }

  // The object's type must be one the team type lists...
  int type_index = 0;
  while (type_index < Class->member_count() &&
         base::At(Class->members(), type_index).type != &foot->Class_Of()) {
    type_index++;
  }
  if (type_index == Class->member_count()) {
    return std::nullopt;
  }

  // ...and the team must still need more of it.
  if (std::cmp_greater_equal(base::At(type_counts_, type_index),
                             base::At(Class->members(), type_index).quantity)) {
    return std::nullopt;
  }

  return type_index;
}

bool TeamInstance::Remove(FootClass* foot, int typeindex) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  // Not a member: the result is the same as removing it.
  if (this != foot->Team) {
    return true;
  }

  // A player's member keeps the trigger: a reinforcement that breaks off its
  // team still sets off the trigger it arrived with. The destructor keeps the
  // trigger alive for it.
  if (foot->Trigger == Trigger && !foot->House->IsPlayerControl) {
    foot->Attach_Trigger(nullptr);
  }

  // Look the index up when the caller did not give it. Add() only takes the
  // types the team type lists; should one get in anyway, the index ends up out
  // of range and the counts are left alone, but the object still leaves.
  if (typeindex == -1) {
    for (typeindex = 0; typeindex < Class->member_count(); typeindex++) {
      if (base::At(Class->members(), typeindex).type == &foot->Class_Of()) {
        break;
      }
    }
  }

  if (typeindex >= 0 && typeindex < Class->member_count()) {
    base::At(type_counts_, typeindex)--;
  }

  // Unlink the object from the member list, noting on the way whether any
  // member left is initiated. The scan stops once both are known.
  bool any_initiated = false;
  FootClass* previous = nullptr;
  FootClass* current = first_member_;
  bool found = false;
  while (current != nullptr && (!found || !any_initiated)) {
    if (current == foot) {
      if (previous != nullptr) {
        previous->Member = current->Member;
      } else {
        first_member_ = current->Member;
      }
      FootClass* next = current->Member;
      current->Member = nullptr;
      current->Team = nullptr;
      current->mission_state().set_suspended(MISSION_NONE);
      current->SuspendedNavCom = ra::Target{};
      current->SuspendedTarCom = ra::Target{};
      current = next;
      Total--;
      found = true;
      Risk -= foot->Risk();
      continue;
    }

    any_initiated |= current->IsInitiated;

    previous = current;
    current = current->Member;
  }

  foot->Enter_Idle_Mode();

  // A team needs an initiated member to have a center at all; without one the
  // first member left becomes the one the others gather around.
  if (!any_initiated && first_member_ != nullptr) {
    first_member_->IsInitiated = true;
    Zone = ra::Target{};
  }

  IsAltered = JustAltered = true;
  return true;
}

int TeamInstance::Recruit(int type_index) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);
  Coordinate origin = Zone.AsCoordinate();

  if (Class->origin() != -1) {
    origin = base::At(TheScenario().Waypoint, Class->origin()).Center();
  }

  int added = 0;

  if (std::cmp_greater(base::At(Class->members(), type_index).quantity,
                       base::At(type_counts_, type_index))) {
    switch (base::At(Class->members(), type_index).type->What_Am_I()) {
      // Infantry and aircraft: the nearest one that may join. Unlike the
      // vehicle and vessel branches these do not check the type, so the
      // nearest of any type the team still needs is taken, not just of this
      // one, as in the original game.
      case RTTI_INFANTRYTYPE:
      case RTTI_INFANTRY: {
        InfantryClass* best = nullptr;
        int best_distance = -1;

        for (int index = 0; index < TheObjectHeaps().infantry().Count();
             index++) {
          InfantryClass* infantry = TheObjectHeaps().infantry().ActiveAt(index);
          const int distance = infantry->Distance(origin);

          if ((distance < best_distance || best_distance == -1) &&
              JoinableTypeIndex(infantry).has_value()) {
            best = infantry;
            best_distance = distance;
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
        int best_distance = -1;

        for (int index = 0; index < TheObjectHeaps().aircraft().Count();
             index++) {
          AircraftClass* aircraft = TheObjectHeaps().aircraft().ActiveAt(index);
          const int distance = aircraft->Distance(origin);

          if ((distance < best_distance || best_distance == -1) &&
              JoinableTypeIndex(aircraft).has_value()) {
            best = aircraft;
            best_distance = distance;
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
        int best_distance = -1;

        for (int index = 0; index < TheObjectHeaps().unit().Count(); index++) {
          UnitClass* vehicle = TheObjectHeaps().unit().ActiveAt(index);
          const int distance = vehicle->Distance(origin);

          if (vehicle->House == House &&
              vehicle->Class == base::At(Class->members(), type_index).type &&
              (distance < best_distance || best_distance == -1) &&
              JoinableTypeIndex(vehicle).has_value()) {
            best = vehicle;
            best_distance = distance;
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
            FootClass* passenger = best->cargo().Attached_Object();
            while (passenger) {
              Add(passenger);
              passenger = dynamic_cast<FootClass*>(passenger->Next);
            }
          }
        }
      } break;

      case RTTI_VESSELTYPE:
      case RTTI_VESSEL: {
        VesselClass* best = nullptr;
        int best_distance = -1;

        for (int index = 0; index < TheObjectHeaps().vessel().Count();
             index++) {
          VesselClass* vessel = TheObjectHeaps().vessel().ActiveAt(index);
          const int distance = vessel->Distance(origin);

          if (vessel->House == House &&
              vessel->Class == base::At(Class->members(), type_index).type &&
              (distance < best_distance || best_distance == -1) &&
              JoinableTypeIndex(vessel).has_value()) {
            best = vessel;
            best_distance = distance;
          }

          // Inside the loop as for the vehicles above, and for the same
          // reason.
          if (best) {
            best->Assign_Target(ra::Target{});
            Add(best);
            added++;

            // As for the vehicles.
            FootClass* passenger = best->cargo().Attached_Object();
            while (passenger) {
              Add(passenger);
              passenger = dynamic_cast<FootClass*>(passenger->Next);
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

void TeamInstance::Detach(ra::Target target) {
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

void TeamInstance::UpdateCenter() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  ClosestMember = ra::Target{};
  Zone = ra::Target{};

  const FootClass* member = first_member_;
  if (member == nullptr) {
    return;
  }

  // A team following friendlies centers on the nearest one. A team that is
  // forming or regrouping is on no line (current_mission_ is -1).
  if (current_mission_ >= 0 && current_mission_ < Class->mission_count() &&
      base::At(Class->missions(), current_mission_).mission() ==
          TeamMissionType::kHoundDog) {
    // Nearest to the first member, that is.
    if (!member) {
      return;
    }

    const FootClass* closest = nullptr;
    int distance = -1;  // -1 until a friendly has been found.

    // Vehicles, then infantry, then vessels; aircraft are not followed.
    for (int unit_index = 0; unit_index < TheObjectHeaps().unit().Count();
         unit_index++) {
      const FootClass* trial_unit =
          TheObjectHeaps().unit().ActiveAt(unit_index);

      if (IsBreathing(trial_unit) && trial_unit->House->Is_Ally(House) &&
          trial_unit->Team != this) {
        const int trial_distance = member->Distance(trial_unit);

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

      if (IsBreathing(trial_infantry) &&
          trial_infantry->House->Is_Ally(House) &&
          trial_infantry->Team != this) {
        const int trial_distance = member->Distance(trial_infantry);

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

      if (IsBreathing(trial_vessel) && trial_vessel->House->Is_Ally(House) &&
          trial_vessel->Team != this) {
        const int trial_distance = member->Distance(trial_vessel);

        if (distance == -1 || trial_distance < distance) {
          distance = trial_distance;
          closest = trial_vessel;
        }
      }
    }

    if (closest) {
      Zone = closest->As_Target();
      ClosestMember = first_member_->As_Target();
    }

  } else {
    // The sums of the playing members' positions, in leptons.
    int32_t x_sum = 0;
    int32_t y_sum = 0;
    // The distance from `closest` to Target; 0 until a member is counted.
    int closest_distance = 0;
    int playing_count = 0;
    const FootClass* closest = nullptr;

    // Only the playing members count: recruits still on their way would pull
    // the center away from the team.
    while (member != nullptr) {
      if (IsPlaying(member)) {
        x_sum += member->Coord.x();
        y_sum += member->Coord.y();
        playing_count++;

        // TODO: 0 also stands for "none yet", so a member standing on the
        // target is replaced by the next member counted, as in the original.
        const int member_distance = member->Distance(Target);
        if (!closest_distance || member_distance < closest_distance) {
          closest_distance = member_distance;
          closest = member;
        }
      }

      member = member->Member;
    }

    if (playing_count) {
      x_sum /= playing_count;
      y_sum /= playing_count;
      const Coordinate average = Coordinate::FromLeptons(x_sum, y_sum);
      Zone = ra::Target::FromCoordinate(average);

      // A center the members cannot reach (water between them, a building)
      // moves to the member nearest the target.
      if (closest->Can_Enter_Cell(Zone.AsCell()) != game::MOVE_OK) {
        Zone = ra::Target::FromCell(Cell::Containing(closest->Center_Coord()));
      }
    }

    if (closest != nullptr) {
      ClosestMember =
          ra::Target::FromCell(Cell::Containing(closest->Center_Coord()));
    }
  }
}

void TeamInstance::ReactToDamage(FootClass* /*unused*/, game::ResultType result,
                                 TechnoClass* attacker) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (result != game::RESULT_NONE && !Class->is_suicide()) {
    if (!IsMoving) {
      // A forming team does not react. The original left a note that it
      // should run to a better hiding place or break up into hunting units.

    } else {
      // Aircraft and transport ships do not turn on attackers; the team is led
      // by its newest member here, not by FindLeader().
      if (attacker && !IsMember(attacker) && first_member_ &&
          first_member_->What_Am_I() != RTTI_AIRCRAFT &&
          (first_member_->What_Am_I() != RTTI_VESSEL ||
           *dynamic_cast<VesselClass*>(first_member_) != VESSEL_TRANSPORT)) {
        if (Target != attacker->As_Target()) {
          // Keep a target that can shoot back and is in range of the team:
          // switching between armed targets would never finish either.
          if (Target) {
            const TechnoClass* target_techno = Target.AsTechno();

            if ((target_techno &&
                 dynamic_cast<const TechnoTypeClass&>(target_techno->Class_Of())
                         .PrimaryWeapon != nullptr) &&
                target_techno->In_Range(Zone.AsCoordinate(), 0)) {
              return;
            }
          }

          // Ground members cannot fight an aircraft or a ship, so they ignore
          // it. (Aircraft are ignored by every team that gets here.)
          if (attacker->What_Am_I() == RTTI_AIRCRAFT ||
              (attacker->What_Am_I() == RTTI_VESSEL &&
               (first_member_->What_Am_I() == RTTI_UNIT ||
                first_member_->What_Am_I() == RTTI_INFANTRY))) {
            return;
          }

          Target = attacker->As_Target();
        }
      }
    }
  }
}

void TeamInstance::AttackTarget() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (!Target) {
    Target = MissionTarget;
  }

  // A ground team attacking a cell attacks what is in it, or the bridge on
  // it; an empty cell is no target. An aircraft team attacks the cell itself:
  // that is how paratroopers and parabombs are dropped. A chrono tank on a spy
  // line keeps the cell to teleport to.
  if (Target.kind() == RTTI_CELL && first_member_ != nullptr &&
      FindLeader()->What_Am_I() != RTTI_AIRCRAFT) {
    const CellClass* cell = &TheMap().at(Target.AsCell());
    const TemplateType template_type = cell->TType;
    if (cell->Cell_Object()) {
      Target = cell->Cell_Object()->As_Target();
    } else {
      if (template_type != TEMPLATE_BRIDGE1 &&
          template_type != TEMPLATE_BRIDGE2 &&
          template_type != TEMPLATE_BRIDGE1H &&
          template_type != TEMPLATE_BRIDGE2H &&
          template_type != TEMPLATE_BRIDGE_1A &&
          template_type != TEMPLATE_BRIDGE_1B &&
          template_type != TEMPLATE_BRIDGE_2A &&
          template_type != TEMPLATE_BRIDGE_2B &&
          template_type != TEMPLATE_BRIDGE_3A &&
          template_type != TEMPLATE_BRIDGE_3B) {
        FootClass* member = first_member_;
        const TeamMission* mission =
            &base::At(Class->missions(), current_mission_);
        if (member->What_Am_I() != RTTI_UNIT ||
            *dynamic_cast<UnitClass*>(member) != UNIT_CHRONOTANK ||
            mission->mission() != TeamMissionType::kSpy) {
          Target = ra::Target{};
        }
      }
    }
  }

  if (!Target) {
    IsNextMission = true;

  } else {
    const TeamMission* mission = &base::At(Class->missions(), current_mission_);

    FootClass* member = first_member_;
    while (member != nullptr) {
      GuideRecruit(member);

      if (IsPlaying(member)) {
        if (mission->mission() == TeamMissionType::kSpy &&
            member->What_Am_I() == RTTI_INFANTRY &&
            *dynamic_cast<InfantryClass*>(member) == INFANTRY_SPY) {
          member->Assign_Mission(MISSION_CAPTURE);
          member->Assign_Target(Target);
        } else {
          if (mission->mission() == TeamMissionType::kSpy &&
              member->What_Am_I() == RTTI_UNIT &&
              *dynamic_cast<UnitClass*>(member) == UNIT_CHRONOTANK) {
            auto* tank = dynamic_cast<UnitClass*>(member);
            tank->Teleport_To(Target.AsCell());
            tank->MoebiusCountDown.Set(TheRules().ChronoTankDuration *
                                       kTicksPerMinute);
            TheScenario().Do_BW_Fade();
            PlaySoundEffectAt(VOC_CHRONOTANK1, member->Coord);
            tank->Assign_Target(ra::Target{});
            tank->Assign_Mission(MISSION_GUARD);
          } else {
            if (member->mission_state().current() != MISSION_ATTACK &&
                member->mission_state().current() != MISSION_ENTER &&
                member->mission_state().current() != MISSION_CAPTURE) {
              member->Transmit_Message(RADIO_OVER_OUT);
              member->Assign_Mission(MISSION_ATTACK);
              member->Assign_Target(ra::Target{});
              member->Assign_Destination(ra::Target{});
            }
          }
        }
        if (member->TarCom != Target) {
          member->Assign_Target(Target);
        }
      }

      member = member->Member;
    }
  }
}

bool TeamInstance::Regroup() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  bool all_gathered = true;

  while (member != nullptr) {
    GuideRecruit(member);

    if (IsPlaying(member)) {
      // A member too far out is sent back, unless it is guarding an area and
      // fighting there, or already on its way somewhere.
      if (member->Distance(Zone) > TheRules().StrayDistance &&
          (member->mission_state().current() != MISSION_GUARD_AREA ||
           !member->TarCom)) {
        if (!member->NavCom) {
          member->Assign_Mission(MISSION_MOVE);
          member->Assign_Destination(Zone);

          all_gathered = false;
          if (!member->IsFormationMove) {
            member->Assign_Mission(MISSION_MOVE);
            const Cell dest = member->Adjust_Dest(Zone.AsCell());
            member->Assign_Destination(ra::Target::FromCell(dest));
          } else {
            // A formation moves as one, so it counts as regrouped.
            all_gathered = true;
          }
        }
      } else {
        // Close enough: wait for the others.
        if (member->mission_state().current() != MISSION_GUARD_AREA) {
          member->Assign_Mission(MISSION_GUARD);
          member->Assign_Destination(ra::Target{});
        }
      }
    }

    member = member->Member;
  }
  return all_gathered;
}

void TeamInstance::RunDoMission() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  const MissionType do_mission =
      base::At(Class->missions(), current_mission_).unit_mission();

  // A member with nothing to do is sent back when it is far from the center,
  // and otherwise given the line's mission. One with a target or a
  // destination is left to finish it.
  while (member != nullptr) {
    GuideRecruit(member);

    if (IsPlaying(member)) {
      if (!member->TarCom && !member->NavCom &&
          member->Distance(Zone) > TheRules().StrayDistance * 2) {
        member->Assign_Mission(MISSION_MOVE);
        member->Assign_Destination(Zone);
        member->Assign_Mission(MISSION_MOVE);
        const Cell dest = member->Adjust_Dest(Zone.AsCell());
        member->Assign_Destination(ra::Target::FromCell(dest));

      } else {
        if (!member->TarCom && !member->NavCom &&
            member->mission_state().current() != do_mission) {
          member->ArchiveTarget = ra::Target{};
          member->Assign_Mission(do_mission);
          member->Assign_Target(ra::Target{});
          member->Assign_Destination(ra::Target{});
        }
      }
    }

    member = member->Member;
  }
}

void TeamInstance::MoveToTarget() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  bool finished = true;
  bool any_playing = false;

  // The script's next line, if it has one, is another move. current_mission_
  // is -1 while the team is still forming.
  const int next_mission = current_mission_ + 1;
  const bool next_is_move =
      next_mission >= 0 && next_mission < Class->mission_count() &&
      base::At(Class->missions(), next_mission).mission() ==
          TeamMissionType::kMove;

  if (!Target) {
    Target = MissionTarget;
  }

  if (Target) {
    if (!WaitForLaggingMembers()) {
      while (member != nullptr) {
        // A recruit still closing in has not arrived.
        if (GuideRecruit(member)) {
          finished = false;
        }

        // Nor has a transport still unloading; it is left to finish.
        if (member->mission_state().current() == MISSION_UNLOAD ||
            member->mission_state().queued() == MISSION_UNLOAD) {
          finished = false;
        }

        if (IsPlaying(member) &&
            member->mission_state().current() != MISSION_UNLOAD &&
            member->mission_state().queued() != MISSION_UNLOAD) {
          // How close counts as there: three times as far for aircraft, and
          // for an attack dog with a target, its threat range, beyond which
          // it gives the target up.
          int stray_distance = TheRules().StrayDistance;
          if (member->What_Am_I() == RTTI_AIRCRAFT) {
            stray_distance *= 3;
          }
          if (member->What_Am_I() == RTTI_INFANTRY &&
              dynamic_cast<const InfantryClass*>(member)->Class->IsDog) {
            if (member->TarCom) {
              stray_distance = member->Techno_Type_Class()->ThreatRange;
            }
            if (member->TarCom &&
                member->Distance(member->TarCom) > stray_distance) {
              member->Assign_Target(ra::Target{});
            }
          }
          any_playing = true;

          int distance = member->Distance(Target);
          if (member->IsFormationMove &&
              (ra::Target::FromCell(Cell::Containing(member->Coord)) !=
               member->NavCom)) {
            // A formation member must reach its own spot exactly.
            distance = TheRules().StrayDistance + 1;
          }

          // A helicopter in the air must also be over the target cell itself,
          // unless the next line moves it on anyway.
          if (distance > stray_distance ||
              (member->What_Am_I() == RTTI_AIRCRAFT && member->Height > 0 &&
               Cell::Containing(member->Center_Coord()) != Target.AsCell() &&
               !dynamic_cast<AircraftClass*>(member)->Class->IsFixedWing &&
               !next_is_move)) {
            bool on_formation_spot = false;

            if (member->mission_state().current() != MISSION_MOVE) {
              member->Assign_Mission(MISSION_MOVE);
            }

            if (member->NavCom != Target) {
              // A formation member heads for its offset from the target, and
              // stops when it is there.
              if (Target.kind() == RTTI_CELL && member->IsFormationMove) {
                const Cell formation_cell =
                    member->Adjust_Dest(Target.AsCell());
                if (Cell::Containing(member->Coord) != formation_cell) {
                  member->Assign_Destination(
                      ra::Target::FromCell(formation_cell));
                } else {
                  member->Assign_Mission(MISSION_GUARD);
                  member->Assign_Destination(ra::Target{});
                  on_formation_spot = true;
                }
              } else {
                member->Assign_Destination(Target);
              }
            }

            if (!on_formation_spot) {
              finished = false;
            }

          } else {
            // Close enough: stop.
            // TODO: Distance() here is the team's own, from its unset Coord to
            // the member's destination, as in the original; the member's
            // distance was meant, so only a member with no destination stops.
            if (member->mission_state().current() == MISSION_MOVE &&
                (!member->NavCom ||
                 Distance(member->NavCom) < game::kCellWidthLeptons)) {
              member->Assign_Destination(ra::Target{});
              member->Enter_Idle_Mode();
            }
          }

          // The line is not done while any member is still moving, so the
          // members come to a stop before the next line starts.
          if (member->NavCom) {
            finished = false;
          }
        }

        member = member->Member;
      }
    } else {
      finished = false;
    }
  }

  // With no playing member, nobody has arrived.
  if (!any_playing) {
    finished = false;
  }

  if (finished && IsMoving) {
    IsNextMission = true;
  }
}

bool TeamInstance::WaitForLaggingMembers() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  bool any_lagging = false;

  // A formation moves as one, so nobody lags.
  if (member != nullptr && member->IsFormationMove) {
    IsLagging = false;
  }

  if (!IsLagging) {
    return false;
  }

  while (member != nullptr) {
    if (IsPlaying(member)) {
      int stray_distance = TheRules().StrayDistance;
      if (member->What_Am_I() == RTTI_AIRCRAFT) {
        stray_distance *= 3;
      }

      // A straggler heads for the member nearest the destination; the others
      // hold until it catches up.
      if (member->Distance(ClosestMember) > stray_distance) {
        if (!member->NavCom) {
          member->Assign_Mission(MISSION_MOVE);
          member->Assign_Destination(ClosestMember);
        }
        any_lagging = true;

      } else {
        if (member->mission_state().current() != MISSION_GUARD) {
          member->Assign_Mission(MISSION_GUARD);
          member->Assign_Destination(ra::Target{});
        }
      }
    }
    member = member->Member;
  }

  IsLagging = any_lagging;
  return any_lagging;
}

int TeamInstance::RunUnloadMission() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  bool finished = true;

  while (member != nullptr) {
    GuideRecruit(member);

    if (IsPlaying(member)) {
      // Unloading means dropping passengers, laying a mine (a minelayer with
      // mines left) or setting off a MAD tank.
      if (member->cargo().Is_Something_Attached() ||
          (member->What_Am_I() == RTTI_UNIT &&
           *dynamic_cast<UnitClass*>(member) == UNIT_MINELAYER &&
           member->Ammo) ||
          (member->What_Am_I() == RTTI_UNIT &&
           *dynamic_cast<UnitClass*>(member) == UNIT_MAD)) {
        if (member->cargo().Is_Something_Attached()) {
          // Not done while anyone is still aboard.
          finished = false;
        }

        // A mine is a building: a minelayer standing on the mine it laid gets
        // no new order and no longer holds the line open. The original said
        // the check was for a minelayer still pulling its arm in.
        if (TheMap().at(member->Center_Coord()).Cell_Building() == nullptr &&
            member->mission_state().current() != MISSION_UNLOAD) {
          member->Assign_Destination(ra::Target{});
          member->Assign_Target(ra::Target{});
          member->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }

      } else {
        // An empty loaner transport (one that brought reinforcements) leaves
        // the team and the map.
        // TODO: Remove() clears member->Member, so the walk ends here and the
        // members after it are not looked at this frame; with nothing else
        // holding the line open it ends. The same in the original and in
        // td::TeamClass::Coordinate_Unload().
        if (member->IsALoaner) {
          Remove(member);
          member->Assign_Mission(MISSION_RETREAT);
          member->Commence();
        }
      }
    }

    member = member->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

int TeamInstance::RunLoadMission() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  const FootClass* transport = nullptr;

  // The first member that carries passengers is the transport; a team should
  // have only one.
  while (member != nullptr && transport == nullptr) {
    if (member->Techno_Type_Class()->Max_Passengers() > 0) {
      transport = member;
      break;
    }
    member = member->Member;
  }

  // With no transport the line could never finish.
  if (transport == nullptr) {
    IsNextMission = true;
    return 1;
  }

  // A transport in radio contact is taking a passenger aboard; the next one
  // waits its turn.
  if (transport->radio().InContact()) {
    return 1;
  }

  // Send one member that is not boarding yet; the line is done when nobody
  // outside the transport is left to send or on the way.
  bool finished = true;
  member = first_member_;
  while (member != nullptr && Total > 1) {
    GuideRecruit(member);

    if (IsPlaying(member) && member != transport) {
      if (member->mission_state().current() != MISSION_ENTER) {
        member->Assign_Mission(MISSION_ENTER);
        member->Assign_Target(ra::Target{});
        member->Assign_Destination(transport->As_Target());
        finished = false;
        break;
      }
      finished = false;
    }

    member = member->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

bool TeamInstance::GuideRecruit(FootClass* recruit) {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (IsBreathing(recruit) && !recruit->IsInitiated) {
    if (recruit->Distance(Zone) > TheRules().StrayDistance) {
      if (!recruit->NavCom) {
        recruit->Assign_Mission(MISSION_MOVE);
        recruit->Assign_Target(ra::Target{});
        recruit->IsFormationMove = false;
        recruit->Assign_Destination(Zone);
      }
      return true;
    }
    // Arrived: from now on it counts toward the center and takes orders.
    recruit->IsInitiated = true;
  }
  return false;
}

bool TeamInstance::IsMember(const TechnoClass* techno) const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  const FootClass* member = first_member_;
  while (member != nullptr) {
    if (member == techno) {
      return true;
    }
    member = member->Member;
  }
  return false;
}

void TeamInstance::SuspendTeams(int survival_priority,
                                const HouseClass* house) {
  for (int index = 0; index < TheObjectHeaps().team().Count(); index++) {
    TeamInstance* team = TheObjectHeaps().team().ActiveAt(index);

    // The team itself stays, empty, and recruits again once the suspension
    // ends.
    if (team != nullptr && team->House == house &&
        team->Class->recruit_priority() < survival_priority) {
      while (team->first_member_) {
        team->Remove(team->first_member_);
      }
      team->IsAltered = team->JustAltered = true;
      team->SuspendTimer.Set(TheRules().SuspendDelay * kTicksPerMinute);
      team->Suspended = true;
    }
  }
}

bool TeamInstance::IsLeavingMap() const {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  if (IsMoving && current_mission_ >= 0 &&
      current_mission_ < Class->mission_count()) {
    const TeamMission* mission = &base::At(Class->missions(), current_mission_);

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

bool TeamInstance::HasEnteredMap() const {
  bool all_entered = true;
  const FootClass* member = first_member_;
  while (member != nullptr) {
    if (!member->IsLocked) {
      all_entered = false;
      break;
    }
    member = dynamic_cast<FootClass*>(member->Next);
  }
  return all_entered;
}

void TeamInstance::LimitTargetScans() {
  AssignMissionTarget(ra::Target{});
  FootClass* member = first_member_;
  while (member != nullptr) {
    member->Assign_Target(ra::Target{});
    member->IsScanLimited = true;
    member = member->Member;
  }
}

int TeamInstance::RunFormationMission() {
  FootClass* member = first_member_;
  const TeamMission* mission = &base::At(Class->missions(), current_mission_);
  Formation = mission->formation();
  // Groups 0 to 9 are the player's selection groups.
  const int group = ID + 10;
  int x_offset = 0;
  int y_offset = 0;
  bool stagger = true;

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
      y_offset = -(Total / 2);
      x_offset = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = x_offset;
        member->YFormOffset = y_offset;
        member->IsFormationMove = true;
        x_offset = -x_offset;
        stagger ^= 1;
        if (!stagger) {
          x_offset -= 2;
          y_offset += 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_E:
      x_offset = Total / 2;
      y_offset = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = x_offset;
        member->YFormOffset = y_offset;
        member->IsFormationMove = true;
        y_offset = -y_offset;
        stagger ^= 1;
        if (!stagger) {
          x_offset -= 2;
          y_offset -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_S:
      y_offset = Total / 2;
      x_offset = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = x_offset;
        member->YFormOffset = y_offset;
        member->IsFormationMove = true;
        x_offset = -x_offset;
        stagger ^= 1;
        if (!stagger) {
          x_offset -= 2;
          y_offset -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_WEDGE_W:
      x_offset = -(Total / 2);
      y_offset = 0;
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = x_offset;
        member->YFormOffset = y_offset;
        member->IsFormationMove = true;
        y_offset = -y_offset;
        stagger ^= 1;
        if (!stagger) {
          x_offset += 2;
          y_offset -= 2;
        }
        member = member->Member;
      }
      break;
    case FORMATION_LINE_NS:
      y_offset = -(Total / 2);
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = 0;
        member->YFormOffset = y_offset;
        member->IsFormationMove = true;
        member = member->Member;
        y_offset += 2;
      }
      break;
    case FORMATION_LINE_EW:
      x_offset = -(Total / 2);
      while (member != nullptr) {
        member->Group = static_cast<unsigned char>(group);
        member->XFormOffset = x_offset;
        member->YFormOffset = 0;
        member->IsFormationMove = true;
        member = member->Member;
        x_offset += 2;
      }
      break;
    default:
      break;
  }

  // The formation moves at its slowest member's speed. Infantry have speed
  // type SPEED_FOOT whatever their speed; aircraft do not count. The original
  // kept the result in the player's selection-group slots, indexed by `group`
  // past their end; nothing reads it back, so it stays local.
  if (Formation != FORMATION_NONE) {
    SpeedType team_speed = SPEED_WHEEL;
    int team_max_speed = game::kMphLightSpeed;
    member = first_member_;
    while (member != nullptr) {
      const RTTIType rtti = member->What_Am_I();
      SpeedType member_speed = SPEED_NONE;
      int member_max_speed = game::kMphImmobile;
      bool counts_toward_speed = false;

      if (rtti == RTTI_INFANTRY) {
        member_speed = SPEED_FOOT;
        member_max_speed =
            dynamic_cast<InfantryClass*>(member)->Class->MaxSpeed;
        counts_toward_speed = true;
      }
      if (rtti == RTTI_UNIT) {
        member_speed = dynamic_cast<UnitClass*>(member)->Class->Speed;
        member_max_speed = dynamic_cast<UnitClass*>(member)->Class->MaxSpeed;
        counts_toward_speed = true;
      }

      if (rtti == RTTI_VESSEL) {
        member_speed = dynamic_cast<VesselClass*>(member)->Class->Speed;
        member_max_speed = dynamic_cast<VesselClass*>(member)->Class->MaxSpeed;
        counts_toward_speed = true;
      }

      if (counts_toward_speed && member_max_speed < team_max_speed) {
        team_max_speed = member_max_speed;
        team_speed = member_speed;
      }

      member = member->Member;
    }

    // Infantry move at a fixed slow pace whatever the formation's speed.
    member = first_member_;
    while (member != nullptr) {
      member->FormationSpeed = team_speed;
      member->FormationMaxSpeed = team_max_speed;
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

int TeamInstance::RunAttackMission() {
  if (!MissionTarget && first_member_ != nullptr) {
    const TeamMission* mission = &base::At(Class->missions(), current_mission_);

    // The leader picks the target, from its own position.
    FootClass* leader = FindLeader();
    switch (mission->quarry()) {
      case QUARRY_ANYTHING:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_NORMAL));
        break;

      case QUARRY_BUILDINGS:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_BUILDINGS));
        break;

      case QUARRY_HARVESTERS:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_TIBERIUM));
        break;

      case QUARRY_INFANTRY:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_INFANTRY));
        break;

      case QUARRY_VEHICLES:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_VEHICLES));
        break;

      case QUARRY_FACTORIES:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_FACTORIES));
        break;

      case QUARRY_DEFENSE:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_BASE_DEFENSE));
        break;

      case QUARRY_THREAT:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_NORMAL));
        break;

      case QUARRY_POWER:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_POWER));
        break;

      case QUARRY_FAKES:
        AssignMissionTarget(leader->Greatest_Threat(THREAT_FAKES));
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
  AttackTarget();
  return 1;
}

int TeamInstance::RunSpyMission() {
  // The line's waypoint marks the building to spy on.
  if (MissionTarget.kind() == RTTI_CELL) {
    const Cell cell = MissionTarget.AsCell();
    const CellClass* cell_object = &TheMap().at(cell);
    const ObjectClass* building = cell_object->Cell_Building();
    if (building != nullptr) {
      AssignMissionTarget(building->As_Target());
      AttackTarget();
    } else {
      // No building: only a chrono tank team, which teleports to the cell,
      // has anything to do. It is done once every vehicle has jumped; one
      // whose jump has run out (or never started) jumps again. The original
      // read the other members as vehicles too.
      FootClass* member = first_member_;
      if (member->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(member) == UNIT_CHRONOTANK) {
        bool finished = true;
        while (member) {
          const auto* vehicle = dynamic_cast<const UnitClass*>(member);
          if (vehicle != nullptr && vehicle->MoebiusCountDown.IsFinished()) {
            finished = false;
          }
          member = member->Member;
        }

        if (!finished) {
          AttackTarget();
        } else {
          AssignMissionTarget(ra::Target{});
          IsNextMission = true;
        }
      }
    }
  } else {
    if (!MissionTarget) {
      AssignMissionTarget(ra::Target{});
      IsNextMission = true;
    } else {
      AttackTarget();
    }
  }
  return 1;
}

int TeamInstance::RunFollowMission() {
  UpdateCenter();
  Target = Zone;
  MoveToTarget();
  return 1;
}

int TeamInstance::RunLoopMission() {
  const TeamMission* mission = &base::At(Class->missions(), current_mission_);
  // AI() steps to the line after the current one when it starts the next.
  current_mission_ = mission->value() - 1;
  IsNextMission = true;
  return 1;
}

int TeamInstance::RunInvulnerableMission() {
  FootClass* member = first_member_;
  while (member != nullptr) {
    member->IronCurtainCountDown.Set(TheRules().IronCurtainDuration *
                                     kTicksPerMinute);
    member->Mark(MARK_CHANGE);
    member = member->Member;
  }
  IsNextMission = true;
  return 1;
}

int TeamInstance::RunSetGlobalMission() {
  const TeamMission* mission = &base::At(Class->missions(), current_mission_);
  TheScenario().Set_Global_To(mission->value(), true);
  IsNextMission = true;
  return 1;
}

int TeamInstance::RunPatrolMission() {
  // Back to the waypoint once the target picked on the way is gone.
  if (!Target) {
    const TeamMission* mission = &base::At(Class->missions(), current_mission_);
    if (ScenarioClass::IsWaypoint(mission->value())) {
      AssignMissionTarget(ra::Target::FromCell(
          base::At(TheScenario().Waypoint, mission->value())));
    }
  }

  // Every PatrolScan minutes the leader looks for the biggest threat in
  // range; finding none clears the target and the team moves on.
  // TODO: a PatrolScan short enough to round to 0 frames divides by zero.
  if (game::CurrentFrame() % (TheRules().PatrolTime * kTicksPerMinute) == 0) {
    FootClass* leader = FindLeader();
    if (leader != nullptr) {
      const ra::Target target =
          leader->Greatest_Threat(THREAT_NORMAL | THREAT_RANGE);

      if (target) {
        AssignMissionTarget(target);
      } else {
        AssignMissionTarget(ra::Target{});
      }
    }
  }

  // A target that is an object is attacked; a cell is moved to.
  if (Target.is_object()) {
    AttackTarget();
  } else {
    MoveToTarget();
  }
  return 1;
}

int TeamInstance::RunDeployMission() {
  DCHECK(IsActive);
  DCHECK_HEAP_SLOT(TheObjectHeaps().team(), this);

  FootClass* member = first_member_;
  bool finished = true;

  while (member != nullptr) {
    GuideRecruit(member);

    if (IsPlaying(member)) {
      if (member->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(member) == UNIT_MCV) {
        if (member->mission_state().current() != MISSION_UNLOAD) {
          member->Assign_Destination(ra::Target{});
          member->Assign_Target(ra::Target{});
          member->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }
      }

      if (member->What_Am_I() == RTTI_UNIT &&
          *dynamic_cast<UnitClass*>(member) == UNIT_MINELAYER &&
          member->Ammo != 0) {
        // As in RunUnloadMission(): a minelayer standing on its mine is done.
        if (!TheMap().at(member->Center_Coord()).Cell_Building() &&
            member->mission_state().current() != MISSION_UNLOAD) {
          member->Assign_Destination(ra::Target{});
          member->Assign_Target(ra::Target{});
          member->Assign_Mission(MISSION_UNLOAD);
          finished = false;
        }
      }
    }

    member = member->Member;
  }

  if (finished) {
    IsNextMission = true;
  }
  return 1;
}

FootClass* TeamInstance::FindLeader() const {
  FootClass* leader = first_member_;

  while (leader != nullptr) {
    if (IsPlaying(leader) && leader->Is_Weapon_Equipped()) {
      break;
    }
    leader = leader->Member;
  }

  // Any member is a better leader than none.
  if (leader == nullptr) {
    leader = first_member_;
  }

  return leader;
}

}  // namespace ra
