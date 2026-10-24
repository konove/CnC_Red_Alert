// Tests for TeamInstance, a team of objects working through its type's script,
// against a real Game with no game data.

#include "ra/ai/team.h"

#include <cstddef>
#include <initializer_list>
#include <span>
#include <vector>

#include "absl/strings/str_cat.h"
#include "base/array.h"
#include "base/fixed.h"
#include "base/pooled.h"
#include "engine/stream/archive.h"
#include "engine/stream/span_source.h"
#include "engine/stream/vector_sink.h"
#include "game/core/game_clock.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/mph.h"
#include "gtest/gtest.h"
#include "ra/ai/reinforcements.h"
#include "ra/ai/scenario.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/core/cell.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/data/rules.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/building.h"
#include "ra/objects/cargo.h"
#include "ra/objects/foot.h"
#include "ra/objects/house.h"
#include "ra/objects/infantry.h"
#include "ra/objects/techno.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/startup/game_state.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

// The global a test's trigger sets, so that it can tell the trigger sprang.
constexpr int kTriggerGlobal = 4;

class TeamTest : public GameFixture {
 protected:
  TeamTest() {
    InitInfantryTypes();
    InitTemplateTypes();
    // No rules are loaded, so every type has no strength, and a team takes no
    // member that looks dead.
    UnitTypeClass::As_Reference(UNIT_JEEP).MaxStrength = 100;
    UnitTypeClass::As_Reference(UNIT_CHRONOTANK).MaxStrength = 100;
    UnitTypeClass::As_Reference(UNIT_MINELAYER).MaxStrength = 100;
    UnitTypeClass::As_Reference(UNIT_MCV).MaxStrength = 100;
    InfantryTypeClass::As_Reference(INFANTRY_E1).MaxStrength = 50;
    // Nor any ground anything can cross.
    for (const SpeedType speed : {SPEED_FOOT, SPEED_WHEEL, SPEED_TRACK}) {
      TheRules().ground().at(LAND_CLEAR).Cost.at(speed) = Fixed(1);
    }
    TheObjectHeaps().unit().Reset(6);
    TheObjectHeaps().infantry().Reset(6);
    TheObjectHeaps().team().Reset(3);
    TheObjectHeaps().team_type().Reset(3);
    TheObjectHeaps().trigger().Reset(2);
    TheObjectHeaps().trigger_type().Reset(2);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_USSR);
    // A house is its own ally once its scenario has been read.
    TheWorld().scenario_init()++;
    ThePlayer()->Make_Ally(HOUSE_USSR);
    TheWorld().scenario_init()--;
    TheGameState().active() = true;
  }

  // A Soviet team type of `quantity` objects of `type`, with no script.
  static TeamType* NewTeamType(const TechnoTypeClass& type,
                               const int quantity = 1) {
    auto* team_type = base::NewPooled<TeamType>();
    EXPECT_NE(team_type, nullptr);
    team_type->set_house(HOUSE_USSR);
    team_type->AddMember({.quantity = quantity, .type = &type});
    return team_type;
  }

  // Puts `object` on the map in `cell`.
  static void Place(TechnoClass* object, const Cell cell) {
    ASSERT_NE(object, nullptr);
    // With no rules loaded an object is only placed while a scenario is read.
    TheWorld().scenario_init()++;
    EXPECT_TRUE(object->Unlimbo(cell.Center(), game::Direction::kNorth));
    TheWorld().scenario_init()--;
  }

  // A vehicle of `type` on the map in `cell`.
  static UnitClass* NewUnit(const UnitType type, const Cell cell,
                            const HousesType house = HOUSE_USSR) {
    auto* unit = base::NewPooled<UnitClass>(type, house);
    Place(unit, cell);
    return unit;
  }

  // A Soviet soldier of `type` on the map in `cell`.
  static InfantryClass* NewInfantry(const InfantryType type, const Cell cell) {
    auto* infantry = base::NewPooled<InfantryClass>(type, HOUSE_USSR);
    Place(infantry, cell);
    return infantry;
  }

  // A team of `team_type` with `members`, added in that order (so the last
  // one leads), forced into action and run until it has started on the first
  // line of its script.
  static TeamInstance* StartTeam(
      TeamType* team_type, const std::initializer_list<FootClass*> members) {
    auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
    EXPECT_NE(team, nullptr);
    for (FootClass* member : members) {
      EXPECT_TRUE(team->Add(member));
    }
    team->ForceActive();
    team->AI();
    EXPECT_TRUE(team->is_moving());
    return team;
  }

  // Brings one jeep onto the map as a team whose script is the single line
  // `mission`, and runs the team until it has started on that line.
  static TeamInstance* StartTeam(const TeamMission mission) {
    TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
    team_type->AddMission(mission);
    EXPECT_TRUE(DeliverReinforcements(team_type));
    EXPECT_EQ(TheObjectHeaps().team().Count(), 1);
    TeamInstance* team = TheObjectHeaps().team().ActiveAt(0);
    team->AI();
    EXPECT_TRUE(team->is_moving());
    return team;
  }

  static int TeamCount() { return TheObjectHeaps().team().Count(); }

  // The mission `object` has been given: the queued one, or the one it is on
  // when none is queued.
  static MissionType Ordered(const TechnoClass* object) {
    const MissionType queued = object->mission_state().queued();
    return queued != MISSION_NONE ? queued : object->mission_state().current();
  }

  static bool& Global(const int global) {
    return base::At(TheScenario().GlobalFlags, global);
  }
};

TEST_F(TeamTest, ATeamMovingToAWaypointOffTheRadarIsLeavingTheMap) {
  base::At(TheScenario().Waypoint, 3) = Cell::None();

  EXPECT_TRUE(StartTeam({TeamMissionType::kMove, 3})->IsLeavingMap());
}

TEST_F(TeamTest, ATeamMovingToAWaypointOnTheRadarIsNotLeavingTheMap) {
  base::At(TheScenario().Waypoint, 3) = Cell::FromXY(10, 10);

  EXPECT_FALSE(StartTeam({TeamMissionType::kMove, 3})->IsLeavingMap());
}

TEST_F(TeamTest, ATeamMovingToAWaypointPastTheLastIsNotLeavingTheMap) {
  EXPECT_FALSE(StartTeam({TeamMissionType::kMove, 500})->IsLeavingMap());
}

TEST_F(TeamTest, ATeamMovingToANegativeWaypointIsNotLeavingTheMap) {
  EXPECT_FALSE(StartTeam({TeamMissionType::kMove, -1})->IsLeavingMap());
}

// The jump leaves the team past the end of its script until its next turn.
TEST_F(TeamTest, AJumpPastTheEndOfTheScriptEndsTheTeam) {
  TeamInstance* const team = StartTeam({TeamMissionType::kLoop, 5});
  EXPECT_FALSE(team->IsLeavingMap());

  team->AI();

  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, AJumpToANegativeLineEndsTheTeam) {
  TeamInstance* const team = StartTeam({TeamMissionType::kLoop, -3});
  EXPECT_FALSE(team->IsLeavingMap());

  team->AI();

  EXPECT_EQ(TeamCount(), 0);
}

// The original kept the formation's speed in the player's ten selection-group
// slots, indexed by the team's group (its ID + 10), past their end.
TEST_F(TeamTest, AFormationLineMovesTheMembersAtTheSlowestSpeed) {
  UnitTypeClass& jeep_type = UnitTypeClass::As_Reference(UNIT_JEEP);
  jeep_type.MaxSpeed = 20;
  TeamInstance* const team = StartTeam(
      {TeamMissionType::kFormation, static_cast<int>(FORMATION_TIGHT)});

  team->AI();

  const UnitClass* const jeep = TheObjectHeaps().unit().ActiveAt(0);
  EXPECT_TRUE(jeep->IsFormationMove);
  EXPECT_EQ(jeep->FormationSpeed, jeep_type.Speed);
  EXPECT_EQ(jeep->FormationMaxSpeed, 20);
}

// The original read every member as a vehicle while it checked the chrono
// tanks' jumps, whatever the member was.
TEST_F(TeamTest, AChronoTankSpyLineWithInfantryAlongDoesNotReadThemAsTanks) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(30, 30);
  TeamType* team_type =
      NewTeamType(InfantryTypeClass::As_Reference(INFANTRY_E1));
  team_type->AddMember(
      {.quantity = 1, .type = &UnitTypeClass::As_Reference(UNIT_CHRONOTANK)});
  team_type->AddMission({TeamMissionType::kSpy, 0});
  InfantryClass* rifleman = NewInfantry(INFANTRY_E1, Cell::FromXY(40, 40));
  UnitClass* tank = NewUnit(UNIT_CHRONOTANK, Cell::FromXY(41, 40));

  // The newest member leads, so the tank is the one the line looks at first.
  TeamInstance* const team = StartTeam(team_type, {rifleman, tank});
  team->AI();

  EXPECT_EQ(tank->Team, team);
  EXPECT_EQ(rifleman->Team, team);
}

// The original game adds the best vehicle so far on every pass of its search,
// not once after it, so a single round of recruiting takes more than the
// nearest one.
TEST_F(TeamTest, RecruitsTheFirstVehicleFoundAndEachNearerOneAfterIt) {
  const Cell origin = Cell::FromXY(40, 50);
  base::At(TheScenario().Waypoint, 0) = origin;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->set_origin(0);
  team_type->AddMission({TeamMissionType::kMove, 0});

  // In the order the search meets them: six cells away, nine, then three.
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(46, 50));
  UnitClass* farther = NewUnit(UNIT_JEEP, Cell::FromXY(49, 50));
  UnitClass* nearer = NewUnit(UNIT_JEEP, Cell::FromXY(43, 50));

  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  ASSERT_NE(team, nullptr);
  team->AI();

  EXPECT_EQ(first->Team, team);
  EXPECT_EQ(farther->Team, nullptr);
  EXPECT_EQ(nearer->Team, team);
}

TEST_F(TeamTest, NothingIsAddedForNoObject) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  EXPECT_FALSE(team->Add(nullptr));
  EXPECT_TRUE(team->IsEmpty());
}

// The first member is the one the others gather around; the later ones take
// part only once they reach it.
TEST_F(TeamTest, OnlyTheFirstMemberIsInitiatedOnJoining) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40));

  ASSERT_TRUE(team->Add(first));
  ASSERT_TRUE(team->Add(second));

  EXPECT_FALSE(team->IsEmpty());
  EXPECT_EQ(first->Team, team);
  EXPECT_EQ(second->Team, team);
  EXPECT_TRUE(first->IsInitiated);
  EXPECT_FALSE(second->IsInitiated);
  EXPECT_TRUE(team->just_altered());
}

TEST_F(TeamTest, AnObjectOfAnotherHouseDoesNotJoin) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* greek = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40), HOUSE_GREECE);

  EXPECT_FALSE(team->Add(greek));
  EXPECT_EQ(greek->Team, nullptr);
}

TEST_F(TeamTest, AnObjectOfATypeTheTeamDoesNotListDoesNotJoin) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  EXPECT_FALSE(team->Add(NewInfantry(INFANTRY_E1, Cell::FromXY(40, 40))));
  EXPECT_TRUE(team->IsEmpty());
}

TEST_F(TeamTest, NoMoreOfATypeJoinThanTheTypeAsksFor) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  ASSERT_TRUE(team->Add(NewUnit(UNIT_JEEP, Cell::FromXY(40, 40))));

  UnitClass* extra = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  EXPECT_FALSE(team->Add(extra));
  EXPECT_EQ(extra->Team, nullptr);
}

TEST_F(TeamTest, ADeadObjectDoesNotJoin) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* wreck = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  wreck->Strength = 0;

  EXPECT_FALSE(team->Add(wreck));
}

TEST_F(TeamTest, AnObjectOnAMissionTheRulesDoNotLetATeamCutShortDoesNotJoin) {
  TheRules().mission_control().at(MISSION_HARVEST).IsRecruitable = false;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* harvesting = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  harvesting->Set_Mission(MISSION_HARVEST);

  EXPECT_FALSE(team->Add(harvesting));
}

// A team type read with recruit priority `priority`, of one jeep.
TeamType* NewJeepTeamTypeOfPriority(const int priority) {
  auto* team_type = base::NewPooled<TeamType>();
  EXPECT_NE(team_type, nullptr);
  TheWorld().new_ini_format() = 3;
  EXPECT_TRUE(team_type->ReadIniEntry(
      "jeeps",
      absl::StrCat(static_cast<int>(HOUSE_USSR), ",0,", priority,
                   ",0,1,-1,-1,1,",
                   UnitTypeClass::As_Reference(UNIT_JEEP).IniName, ":1,0")));
  return team_type;
}

TEST_F(TeamTest, ATeamTakesAMemberFromATeamOfLowerPriority) {
  auto* low =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(3), ThePlayer());
  auto* high =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(9), ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(low->Add(jeep));

  EXPECT_TRUE(high->Add(jeep));

  EXPECT_EQ(jeep->Team, high);
  EXPECT_TRUE(low->IsEmpty());
}

TEST_F(TeamTest, ATeamDoesNotTakeAMemberFromATeamOfEqualPriority) {
  auto* first =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(5), ThePlayer());
  auto* second =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(5), ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(first->Add(jeep));

  EXPECT_FALSE(second->Add(jeep));
  EXPECT_FALSE(first->Add(jeep));

  EXPECT_EQ(jeep->Team, first);
}

TEST_F(TeamTest, RemovingAnObjectOfAnotherTeamLeavesItThere) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  auto* other = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(other->Add(jeep));

  team->Remove(jeep);

  EXPECT_EQ(jeep->Team, other);
}

// Without an initiated member the team would have no center at all.
TEST_F(TeamTest, RemovingTheOnlyInitiatedMemberInitiatesTheNext) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40));
  ASSERT_TRUE(team->Add(first));
  ASSERT_TRUE(team->Add(second));
  ASSERT_FALSE(second->IsInitiated);

  team->Remove(first);

  EXPECT_EQ(first->Team, nullptr);
  EXPECT_TRUE(second->IsInitiated);
  EXPECT_FALSE(team->IsEmpty());

  // Its type's count went down with it, so another may take its place.
  EXPECT_TRUE(team->Add(NewUnit(UNIT_JEEP, Cell::FromXY(41, 40))));
}

TEST_F(TeamTest, FreeAllEmptiesTheTeamHeap) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  base::NewPooled<TeamInstance>(team_type, ThePlayer());
  base::NewPooled<TeamInstance>(team_type, ThePlayer());

  TeamInstance::FreeAll();

  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, AnEmptyTeamHasEnteredTheMap) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  EXPECT_TRUE(team->HasEnteredMap());
}

TEST_F(TeamTest, ATeamHasEnteredTheMapOnceItsMemberIsLockedToIt) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(jeep));

  jeep->IsLocked = false;
  EXPECT_FALSE(team->HasEnteredMap());
  jeep->IsLocked = true;
  EXPECT_TRUE(team->HasEnteredMap());
}

TEST_F(TeamTest, LimitingTheScansClearsTheMembersTargets) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* enemy = NewUnit(UNIT_JEEP, Cell::FromXY(45, 40));
  ASSERT_TRUE(team->Add(jeep));
  jeep->Assign_Target(enemy->As_Target());

  team->LimitTargetScans();

  EXPECT_EQ(jeep->TarCom, Target{});
  EXPECT_TRUE(jeep->IsScanLimited);
}

TEST_F(TeamTest, ANewMissionTargetReleasesTheMembersBusyWithTheOld) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMission({TeamMissionType::kMove, 0});
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});
  ASSERT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));

  team->AssignMissionTarget(Target::FromCell(Cell::FromXY(20, 40)));

  EXPECT_EQ(jeep->NavCom, Target{});
}

// A forming team keeps waiting for recruits however long it is empty.
TEST_F(TeamTest, AnEmptyTeamThatNeverStartedWaits) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  team->AI();

  EXPECT_EQ(TeamCount(), 1);
  EXPECT_FALSE(team->has_been_active());
}

TEST_F(TeamTest, AnEmptyTeamInAMultiplayerGameIsDeleted) {
  TheSession().Type = GAME_SKIRMISH;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  base::NewPooled<TeamInstance>(team_type, ThePlayer())->AI();
  TheSession().Type = GAME_NORMAL;

  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, ATeamThatHasBeenActiveIsDeletedWhenItLosesItsMembers) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});
  ASSERT_TRUE(team->has_been_active());

  team->Remove(jeep);
  team->AI();

  EXPECT_EQ(TeamCount(), 0);
}

// The team springs the triggers waiting for its type to leave the map while it
// is still in the heap for them to find.
TEST_F(TeamTest, ATeamWhoseMembersLeftTheMapSpringsItsTriggers) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMission({TeamMissionType::kGuard, 100});
  auto* trigger_type = base::NewPooled<TriggerType>();
  ASSERT_NE(trigger_type, nullptr);
  trigger_type->house = HOUSE_USSR;
  trigger_type->event1.set_type(TriggerEventType::kLeavesMap);
  trigger_type->event1.set_team_type(team_type);
  trigger_type->action1 = MakeTriggerAction(
      {.type = TriggerActionType::kSetGlobal, .value = kTriggerGlobal});
  TheWorld().logic_triggers().push_back(
      base::NewPooled<TriggerInstance>(trigger_type));
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});

  team->NoteMemberLeftMap();
  team->Remove(jeep);
  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, EachMemberCarriesTheTeamsTriggerAndLosesItOnLeaving) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* trigger_type = base::NewPooled<TriggerType>();
  ASSERT_NE(trigger_type, nullptr);
  team_type->set_trigger(trigger_type);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  ASSERT_TRUE(team->Add(jeep));
  ASSERT_NE(jeep->Trigger, nullptr);
  EXPECT_EQ(jeep->Trigger->type(), trigger_type);

  team->Remove(jeep);
  EXPECT_EQ(jeep->Trigger, nullptr);

  // With nothing holding it, the trigger goes with the team.
  base::DeletePooled(team);
  EXPECT_EQ(TheObjectHeaps().trigger().Count(), 0);
}

// A reinforcement that breaks off its team still sets off the trigger it
// arrived with.
TEST_F(TeamTest, APlayersMemberKeepsTheTeamsTriggerAfterTheTeamIsGone) {
  ThePlayer()->IsPlayerControl = true;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* trigger_type = base::NewPooled<TriggerType>();
  ASSERT_NE(trigger_type, nullptr);
  team_type->set_trigger(trigger_type);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(jeep));
  TriggerInstance* const trigger = jeep->Trigger;

  base::DeletePooled(team);

  EXPECT_EQ(jeep->Team, nullptr);
  EXPECT_EQ(jeep->Trigger, trigger);
  EXPECT_EQ(TheObjectHeaps().trigger().Count(), 1);
}

TEST_F(TeamTest, ADetachedTriggerIsNoLongerGivenToNewMembers) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* trigger_type = base::NewPooled<TriggerType>();
  ASSERT_NE(trigger_type, nullptr);
  team_type->set_trigger(trigger_type);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  auto* trigger = TheObjectHeaps().trigger().ActiveAt(0);

  team->Detach(trigger->AsTarget());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(jeep));

  EXPECT_EQ(jeep->Trigger, nullptr);
}

TEST_F(TeamTest, ASuspendedTeamOfLowPriorityLetsGoAndStopsRecruiting) {
  auto* low =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(3), ThePlayer());
  auto* high =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(9), ThePlayer());
  UnitClass* low_jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* high_jeep = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));
  ASSERT_TRUE(low->Add(low_jeep));
  ASSERT_TRUE(high->Add(high_jeep));

  TeamInstance::SuspendTeams(5, ThePlayer());

  EXPECT_EQ(low_jeep->Team, nullptr);
  EXPECT_EQ(high_jeep->Team, high);
  low->AI();
  EXPECT_EQ(low_jeep->Team, nullptr);
}

TEST_F(TeamTest, SuspendingAnotherHousesTeamsLeavesThisOnesAlone) {
  auto* greece = base::NewPooled<HouseClass>(HOUSE_GREECE);
  auto* team =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(3), ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(jeep));

  TeamInstance::SuspendTeams(5, greece);

  EXPECT_EQ(jeep->Team, team);
}

// Once the suspension runs out, the team recruits again.
TEST_F(TeamTest, ASuspendedTeamRecruitsAgainOnceTheSuspensionEnds) {
  auto* team =
      base::NewPooled<TeamInstance>(NewJeepTeamTypeOfPriority(3), ThePlayer());
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(jeep));
  TeamInstance::SuspendTeams(5, ThePlayer());

  game::TheGameClock().set_frame(game::CurrentFrame() +
                                 TheRules().SuspendDelay * kTicksPerMinute);
  team->AI();

  EXPECT_EQ(jeep->Team, team);
}

// A team of one jeep at `cell` whose script is `mission` followed by setting
// kTriggerGlobal, started on the first line, so that a test can tell when the
// first line is done.
TeamInstance* StartJeepTeam(const TeamMission mission, UnitClass* jeep) {
  auto* team_type = base::NewPooled<TeamType>();
  team_type->set_house(HOUSE_USSR);
  team_type->AddMember(
      {.quantity = 1, .type = &UnitTypeClass::As_Reference(UNIT_JEEP)});
  team_type->AddMission(mission);
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  EXPECT_TRUE(team->Add(jeep));
  team->ForceActive();
  team->AI();
  return team;
}

TEST_F(TeamTest, AMoveToCellLineSendsTheMembersToTheCell) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  const Cell cell = Cell::FromXY(60, 40);

  StartJeepTeam({TeamMissionType::kMoveCell, cell.index()}, jeep);

  EXPECT_EQ(jeep->NavCom, Target::FromCell(cell));
  EXPECT_EQ(Ordered(jeep), MISSION_MOVE);
  EXPECT_FALSE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AMoveLineIsDoneOnceTheMembersAreThere) {
  const Cell cell = Cell::FromXY(40, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  UnitClass* jeep = NewUnit(UNIT_JEEP, cell);
  TeamInstance* team = StartJeepTeam({TeamMissionType::kMove, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

// A waypoint the leader cannot stand on moves to the nearest cell it can.
TEST_F(TeamTest, AMoveToAWaypointTheLeaderCannotEnterHeadsNearby) {
  const Cell cell = Cell::FromXY(60, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  NewUnit(UNIT_JEEP, cell);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kMove, 0}, jeep);

  EXPECT_NE(jeep->NavCom, Target{});
  EXPECT_NE(jeep->NavCom, Target::FromCell(cell));
}

TEST_F(TeamTest, AnAttackTargetLineSetsTheMembersOnTheTarget) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* enemy = NewUnit(UNIT_JEEP, Cell::FromXY(45, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kAttackTarcom, enemy->As_Target().packed()},
                jeep);

  EXPECT_EQ(jeep->TarCom, enemy->As_Target());
  EXPECT_EQ(Ordered(jeep), MISSION_ATTACK);
}

TEST_F(TeamTest, AnAttackWaypointLineAttacksWhatIsInTheCell) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  const Cell cell = Cell::FromXY(45, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  UnitClass* enemy = NewUnit(UNIT_JEEP, cell, HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kAttackWaypoint, 0}, jeep);

  EXPECT_EQ(jeep->TarCom, enemy->As_Target());
}

// An empty cell is no target for a ground team.
TEST_F(TeamTest, AnAttackWaypointLineOnAnEmptyCellIsDone) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(45, 40);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team =
      StartJeepTeam({TeamMissionType::kAttackWaypoint, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AnAttackWaypointLineWithNoWaypointIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team =
      StartJeepTeam({TeamMissionType::kAttackWaypoint, 500}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

class TeamQuarryTest : public TeamTest,
                       public ::testing::WithParamInterface<QuarryType> {};

// The leader, an unarmed jeep, finds no target of any kind.
TEST_P(TeamQuarryTest, AnAttackLineWithNothingToAttackIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam(
      {TeamMissionType::kAttack, static_cast<int>(GetParam())}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

INSTANTIATE_TEST_SUITE_P(EveryQuarry, TeamQuarryTest,
                         ::testing::Values(QUARRY_NONE, QUARRY_ANYTHING,
                                           QUARRY_BUILDINGS, QUARRY_HARVESTERS,
                                           QUARRY_INFANTRY, QUARRY_VEHICLES,
                                           QUARRY_VESSELS, QUARRY_FACTORIES,
                                           QUARRY_DEFENSE, QUARRY_THREAT,
                                           QUARRY_POWER, QUARRY_FAKES));

TEST_F(TeamTest, AGuardLineIsDoneWhenItsTimeRunsOut) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kGuard, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

// The value is in tenths of a minute.
TEST_F(TeamTest, AGuardLineHoldsTheTeamUntilItsTimeRunsOut) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kGuard, 10}, jeep);

  game::TheGameClock().set_frame(game::CurrentFrame() + kTicksPerMinute - 1);
  team->AI();
  EXPECT_FALSE(Global(kTriggerGlobal));

  game::TheGameClock().set_frame(game::CurrentFrame() + 1);
  team->AI();
  team->AI();
  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AnInvulnerableLinePutsTheMembersUnderTheIronCurtain) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kInvulnerable, 0}, jeep);

  EXPECT_TRUE(jeep->IronCurtainCountDown.HasTimeLeft());
  team->AI();
  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, ADoLineGivesTheMembersItsMission) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kDo, static_cast<int>(MISSION_HUNT)}, jeep);

  EXPECT_EQ(Ordered(jeep), MISSION_HUNT);
}

// Twenty cells apart, each member is far from the center between them.
TEST_F(TeamTest, ADoLineSendsMembersFarFromTheCenterBackFirst) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  team_type->AddMission({TeamMissionType::kDo, static_cast<int>(MISSION_HUNT)});
  UnitClass* west = NewUnit(UNIT_JEEP, Cell::FromXY(30, 40));
  UnitClass* east = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40));

  StartTeam(team_type, {west, east});

  EXPECT_EQ(Ordered(west), MISSION_MOVE);
  EXPECT_EQ(Ordered(east), MISSION_MOVE);
  EXPECT_NE(west->NavCom, Target{});
}

TEST_F(TeamTest, AFollowLineHeadsForTheNearestFriendlyOutsideTheTeam) {
  UnitClass* friendly = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40));
  NewUnit(UNIT_JEEP, Cell::FromXY(60, 40));
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kHoundDog, 0}, jeep);

  EXPECT_EQ(jeep->NavCom, friendly->As_Target());
}

TEST_F(TeamTest, AFollowLineWithNoFriendlyGoesNowhere) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kHoundDog, 0}, jeep);

  EXPECT_EQ(jeep->NavCom, Target{});
}

TEST_F(TeamTest, ASetGlobalLineSetsTheGlobalAndIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kSetGlobal, 7}, jeep);

  EXPECT_TRUE(Global(7));
  team->AI();
  EXPECT_TRUE(Global(kTriggerGlobal));
}

// Patrolling scans for a threat every PatrolScan minutes; finding none, the
// team goes on to the waypoint.
TEST_F(TeamTest, APatrolLineHeadsForTheWaypointBetweenScans) {
  const Cell cell = Cell::FromXY(60, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  const int scan_frames = TheRules().PatrolTime * kTicksPerMinute;
  game::TheGameClock().set_frame(scan_frames);

  TeamInstance* team = StartJeepTeam({TeamMissionType::kPatrol, 0}, jeep);
  EXPECT_EQ(jeep->NavCom, Target{});

  game::TheGameClock().set_frame(scan_frames + 1);
  team->AI();
  EXPECT_EQ(jeep->NavCom, Target::FromCell(cell));
}

TEST_F(TeamTest, ALoadLineSendsTheOthersIntoTheTransportOneAtATime) {
  UnitTypeClass::As_Reference(UNIT_APC).MaxStrength = 100;
  UnitTypeClass::As_Reference(UNIT_APC).MaxPassengers = 5;
  TeamType* team_type =
      NewTeamType(InfantryTypeClass::As_Reference(INFANTRY_E1), 2);
  team_type->AddMember(
      {.quantity = 1, .type = &UnitTypeClass::As_Reference(UNIT_APC)});
  team_type->AddMission({TeamMissionType::kLoad, 0});
  InfantryClass* first = NewInfantry(INFANTRY_E1, Cell::FromXY(40, 40));
  InfantryClass* second = NewInfantry(INFANTRY_E1, Cell::FromXY(40, 41));
  UnitClass* apc = NewUnit(UNIT_APC, Cell::FromXY(41, 40));

  StartTeam(team_type, {first, second, apc});

  // The newest member is looked at first.
  EXPECT_EQ(Ordered(second), MISSION_ENTER);
  EXPECT_NE(Ordered(first), MISSION_ENTER);
}

TEST_F(TeamTest, ALoadLineWithNoTransportIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kLoad, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AnUnloadLineWithNothingToUnloadIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kUnload, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AnUnloadLineHasAMinelayerLayItsMines) {
  TeamType* team_type =
      NewTeamType(UnitTypeClass::As_Reference(UNIT_MINELAYER));
  team_type->AddMission({TeamMissionType::kUnload, 0});
  UnitClass* minelayer = NewUnit(UNIT_MINELAYER, Cell::FromXY(40, 40));
  minelayer->Ammo = 3;

  StartTeam(team_type, {minelayer});

  EXPECT_EQ(Ordered(minelayer), MISSION_UNLOAD);
}

TEST_F(TeamTest, AnUnloadLineSetsOffAMadTank) {
  UnitTypeClass::As_Reference(UNIT_MAD).MaxStrength = 100;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_MAD));
  team_type->AddMission({TeamMissionType::kUnload, 0});
  UnitClass* mad = NewUnit(UNIT_MAD, Cell::FromXY(40, 40));

  StartTeam(team_type, {mad});

  EXPECT_EQ(Ordered(mad), MISSION_UNLOAD);
}

// A loaner brought reinforcements; empty, it leaves for home.
TEST_F(TeamTest, AnEmptyLoanerTransportLeavesTheTeamOnAnUnloadLine) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  jeep->IsALoaner = true;

  StartJeepTeam({TeamMissionType::kUnload, 0}, jeep);

  EXPECT_EQ(jeep->Team, nullptr);
  EXPECT_EQ(Ordered(jeep), MISSION_RETREAT);
}

TEST_F(TeamTest, ADeployLineDeploysTheMcv) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_MCV));
  team_type->AddMission({TeamMissionType::kDeploy, 0});
  UnitClass* mcv = NewUnit(UNIT_MCV, Cell::FromXY(40, 40));

  StartTeam(team_type, {mcv});

  EXPECT_EQ(Ordered(mcv), MISSION_UNLOAD);
}

TEST_F(TeamTest, ADeployLineHasAMinelayerLayItsMines) {
  TeamType* team_type =
      NewTeamType(UnitTypeClass::As_Reference(UNIT_MINELAYER));
  team_type->AddMission({TeamMissionType::kDeploy, 0});
  UnitClass* minelayer = NewUnit(UNIT_MINELAYER, Cell::FromXY(40, 40));
  minelayer->Ammo = 3;

  StartTeam(team_type, {minelayer});

  EXPECT_EQ(Ordered(minelayer), MISSION_UNLOAD);
}

TEST_F(TeamTest, ADeployLineWithNothingToDeployIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kDeploy, 0}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, ASpyLineWithNoWaypointIsDone) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kSpy, 500}, jeep);

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

// The offsets of three members, the newest first, in each formation.
struct FormationCase {
  FormationType formation;
  int offsets[3][2];
};

class TeamFormationTest : public TeamTest,
                          public ::testing::WithParamInterface<FormationCase> {
};

TEST_P(TeamFormationTest, AFormationLinePlacesEachMember) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->AddMission(
      {TeamMissionType::kFormation, static_cast<int>(GetParam().formation)});
  UnitClass* third = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));

  StartTeam(team_type, {third, second, first});

  const UnitClass* members[] = {first, second, third};
  for (int index = 0; index < 3; index++) {
    const UnitClass* member = base::At(members, index);
    EXPECT_TRUE(member->IsFormationMove);
    EXPECT_EQ(member->XFormOffset,
              base::At(base::At(GetParam().offsets, index), 0));
    EXPECT_EQ(member->YFormOffset,
              base::At(base::At(GetParam().offsets, index), 1));
  }
}

INSTANTIATE_TEST_SUITE_P(
    EveryShape, TeamFormationTest,
    ::testing::Values(
        FormationCase{FORMATION_TIGHT, {{0, 0}, {0, 0}, {0, 0}}},
        FormationCase{FORMATION_WEDGE_N, {{0, -1}, {-2, 1}, {2, 1}}},
        FormationCase{FORMATION_WEDGE_E, {{1, 0}, {-1, -2}, {-1, 2}}},
        FormationCase{FORMATION_WEDGE_S, {{0, 1}, {-2, -1}, {2, -1}}},
        FormationCase{FORMATION_WEDGE_W, {{-1, 0}, {1, -2}, {1, 2}}},
        FormationCase{FORMATION_LINE_NS, {{0, -1}, {0, 1}, {0, 3}}},
        FormationCase{FORMATION_LINE_EW, {{-1, 0}, {1, 0}, {3, 0}}}));

TEST_F(TeamTest, NoFormationLetsTheMembersMoveLoose) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  jeep->IsFormationMove = true;
  jeep->Group = 12;

  StartJeepTeam({TeamMissionType::kFormation, static_cast<int>(FORMATION_NONE)},
                jeep);

  EXPECT_FALSE(jeep->IsFormationMove);
  EXPECT_EQ(jeep->Group, kNoGroup);
  EXPECT_EQ(jeep->XFormOffset, kNoFormationOffset);
}

// A loose formation keeps the members where they are, at the slowest speed.
TEST_F(TeamTest, ALooseFormationKeepsTheOffsetsAndSetsTheSpeed) {
  UnitTypeClass::As_Reference(UNIT_JEEP).MaxSpeed = 30;
  InfantryTypeClass::As_Reference(INFANTRY_E1).MaxSpeed = 10;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMember(
      {.quantity = 1, .type = &InfantryTypeClass::As_Reference(INFANTRY_E1)});
  team_type->AddMission(
      {TeamMissionType::kFormation, static_cast<int>(FORMATION_LOOSE)});
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  InfantryClass* rifleman = NewInfantry(INFANTRY_E1, Cell::FromXY(41, 40));
  jeep->XFormOffset = 5;

  StartTeam(team_type, {jeep, rifleman});

  EXPECT_EQ(jeep->XFormOffset, 5);
  EXPECT_FALSE(jeep->IsFormationMove);
  EXPECT_EQ(jeep->FormationMaxSpeed, 10);
  EXPECT_EQ(jeep->FormationSpeed, SPEED_FOOT);
  EXPECT_EQ(rifleman->FormationSpeed, SPEED_FOOT);
  EXPECT_EQ(rifleman->FormationMaxSpeed, game::kMphSlowIsh);
}

// A team on a move line to waypoint 0 at (60, 40), started from (40, 40) with
// `jeep`.
TeamInstance* StartMovingJeepTeam(UnitClass* jeep) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  return StartJeepTeam({TeamMissionType::kMove, 0}, jeep);
}

TEST_F(TeamTest, AMovingTeamTurnsOnItsAttacker) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* attacker = NewUnit(UNIT_JEEP, Cell::FromXY(30, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);

  team->ReactToDamage(game::RESULT_LIGHT, attacker);
  team->AI();

  EXPECT_EQ(jeep->NavCom, attacker->As_Target());
}

TEST_F(TeamTest, AHitThatDidNoDamageIsIgnored) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* attacker = NewUnit(UNIT_JEEP, Cell::FromXY(30, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);

  team->ReactToDamage(game::RESULT_NONE, attacker);
  team->AI();

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

TEST_F(TeamTest, ATeamDoesNotTurnOnOneOfItsOwn) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);

  team->ReactToDamage(game::RESULT_LIGHT, jeep);
  team->ReactToDamage(game::RESULT_LIGHT, nullptr);
  team->AI();

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

TEST_F(TeamTest, ASuicideTeamKeepsGoing) {
  auto* team_type = base::NewPooled<TeamType>();
  TheWorld().new_ini_format() = 3;
  // Option bit 2: suicide.
  ASSERT_TRUE(team_type->ReadIniEntry(
      "jeeps",
      absl::StrCat(static_cast<int>(HOUSE_USSR), ",2,7,0,1,-1,-1,1,",
                   UnitTypeClass::As_Reference(UNIT_JEEP).IniName, ":1,1,",
                   static_cast<int>(TeamMissionType::kMove), ":0")));
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* attacker = NewUnit(UNIT_JEEP, Cell::FromXY(30, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});

  team->ReactToDamage(game::RESULT_LIGHT, attacker);
  team->AI();

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

// Once an attacker leaves the game, the team goes back to its line.
TEST_F(TeamTest, ADetachedAttackerIsForgotten) {
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* attacker = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);
  team->ReactToDamage(game::RESULT_LIGHT, attacker);

  team->Detach(attacker->As_Target());
  team->AI();

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

// A forgotten mission target no longer counts as the one members are busy
// with, so a new one does not stop them.
TEST_F(TeamTest, ADetachedMissionTargetIsForgotten) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);

  team->Detach(Target::FromCell(Cell::FromXY(60, 40)));
  team->AssignMissionTarget(Target::FromCell(Cell::FromXY(20, 40)));

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

TEST_F(TeamTest, ANoneLineHoldsTheTeam) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartJeepTeam({TeamMissionType::kNone, 0}, jeep);

  team->AI();

  EXPECT_FALSE(Global(kTriggerGlobal));
  EXPECT_TRUE(team->is_moving());
}

// With no members to recruit, a forced team has nothing to start with.
TEST_F(TeamTest, AForcedTeamWithNoMembersIsDeleted) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  team->ForceActive();

  team->AI();

  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, AnUnknownFormationLeavesTheMembersWhereTheyAre) {
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));

  StartJeepTeam({TeamMissionType::kFormation, 99}, jeep);

  EXPECT_FALSE(jeep->IsFormationMove);
}

// A team that is not reinforceable never stops to pick up members once it
// has started.
TEST_F(TeamTest, ATeamThatIsNotReinforceableCarriesOnAfterLosses) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  team_type->set_is_reinforceable(false);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  TeamInstance* team = StartTeam(team_type, {first, second});

  team->Remove(second);
  team->AI();

  EXPECT_TRUE(team->is_moving());
}

// Down to a third of its strength, a reinforceable team falls back.
TEST_F(TeamTest, AReinforceableTeamFallsBackWhenBadlyHurt) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  UnitClass* third = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));
  TeamInstance* team = StartTeam(team_type, {first, second, third});

  team->Remove(second);
  team->Remove(third);
  team->AI();

  EXPECT_FALSE(team->is_moving());
  EXPECT_TRUE(team->has_been_active());
}

// Back to strength, it gathers and starts its script over.
TEST_F(TeamTest, AFallenBackTeamStartsAgainOnceReinforced) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  UnitClass* third = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));
  TeamInstance* team = StartTeam(team_type, {first, second, third});
  team->Remove(second);
  team->Remove(third);
  team->AI();
  ASSERT_FALSE(team->is_moving());
  Global(kTriggerGlobal) = false;

  ASSERT_TRUE(team->Add(second));
  ASSERT_TRUE(team->Add(third));
  for (int frame = 0; frame < 4 && !Global(kTriggerGlobal); frame++) {
    team->AI();
  }

  EXPECT_TRUE(team->is_moving());
  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AFallenBackTeamRegroupsByAnUnarmedBuildingOfItsHouse) {
  InitBuildingTypes();
  BuildingTypeClass::As_Reference(STRUCT_POWER).MaxStrength = 400;
  TheObjectHeaps().building().Reset(2);
  auto* power = base::NewPooled<BuildingClass>(STRUCT_POWER, HOUSE_USSR);
  Place(power, Cell::FromXY(60, 40));
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  UnitClass* third = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));
  TeamInstance* team = StartTeam(team_type, {first, second, third});

  team->Remove(second);
  team->Remove(third);
  team->AI();

  ASSERT_NE(first->NavCom, Target{});
  EXPECT_LT(first->NavCom.AsCell().x(), 70);
  EXPECT_GT(first->NavCom.AsCell().x(), 50);
}

TEST_F(TeamTest, RecruitsTheNearestSoldier) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(40, 40);
  TeamType* team_type =
      NewTeamType(InfantryTypeClass::As_Reference(INFANTRY_E1));
  team_type->set_origin(0);
  InfantryClass* far = NewInfantry(INFANTRY_E1, Cell::FromXY(50, 40));
  InfantryClass* near = NewInfantry(INFANTRY_E1, Cell::FromXY(43, 40));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  team->AI();

  EXPECT_EQ(near->Team, team);
  EXPECT_EQ(far->Team, nullptr);
}

// A transport recruited while the scenario is set up brings its passengers.
TEST_F(TeamTest, ARecruitedTransportBringsItsPassengers) {
  UnitTypeClass& apc_type = UnitTypeClass::As_Reference(UNIT_APC);
  apc_type.MaxStrength = 100;
  apc_type.MaxPassengers = 5;
  TeamType* team_type = NewTeamType(apc_type);
  team_type->AddMember(
      {.quantity = 1, .type = &InfantryTypeClass::As_Reference(INFANTRY_E1)});
  UnitClass* apc = NewUnit(UNIT_APC, Cell::FromXY(40, 40));
  auto* rifleman = base::NewPooled<InfantryClass>(INFANTRY_E1, HOUSE_USSR);
  apc->cargo().Attach(rifleman);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  TheWorld().scenario_init()++;
  team->AI();
  TheWorld().scenario_init()--;

  EXPECT_EQ(apc->Team, team);
  EXPECT_EQ(rifleman->Team, team);
}

TEST_F(TeamTest, ASpyLineSendsTheSpyIntoTheBuildingAtTheWaypoint) {
  InitBuildingTypes();
  BuildingTypeClass::As_Reference(STRUCT_POWER).MaxStrength = 400;
  InfantryTypeClass::As_Reference(INFANTRY_SPY).MaxStrength = 50;
  TheObjectHeaps().building().Reset(2);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  auto* power = base::NewPooled<BuildingClass>(STRUCT_POWER, HOUSE_GREECE);
  Place(power, Cell::FromXY(50, 40));
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(50, 40);
  TeamType* team_type =
      NewTeamType(InfantryTypeClass::As_Reference(INFANTRY_SPY));
  team_type->AddMission({TeamMissionType::kSpy, 0});
  InfantryClass* spy = NewInfantry(INFANTRY_SPY, Cell::FromXY(40, 40));

  TeamInstance* team = StartTeam(team_type, {spy});

  EXPECT_EQ(Ordered(spy), MISSION_CAPTURE);
  EXPECT_EQ(spy->TarCom, power->As_Target());

  // The building is the mission target from now on.
  team->AI();
  EXPECT_EQ(spy->TarCom, power->As_Target());
}

TEST_F(TeamTest, AChronoTankTeamJumpsToAnEmptySpyWaypoint) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(30, 30);
  TeamType* team_type =
      NewTeamType(UnitTypeClass::As_Reference(UNIT_CHRONOTANK));
  team_type->AddMission({TeamMissionType::kSpy, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  UnitClass* tank = NewUnit(UNIT_CHRONOTANK, Cell::FromXY(40, 40));
  tank->MoebiusCountDown.Set(0);

  TeamInstance* team = StartTeam(team_type, {tank});
  EXPECT_TRUE(tank->MoebiusCountDown.HasTimeLeft());

  // Every tank has jumped, so the line is done.
  team->AI();
  team->AI();
  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, ALoadLineForATransportAloneIsDone) {
  UnitTypeClass& apc_type = UnitTypeClass::As_Reference(UNIT_APC);
  apc_type.MaxStrength = 100;
  apc_type.MaxPassengers = 5;
  TeamType* team_type = NewTeamType(apc_type);
  team_type->AddMission({TeamMissionType::kLoad, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  TeamInstance* team =
      StartTeam(team_type, {NewUnit(UNIT_APC, Cell::FromXY(40, 40))});

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, AnUnloadLineUnloadsATransportWithPassengers) {
  UnitTypeClass& apc_type = UnitTypeClass::As_Reference(UNIT_APC);
  apc_type.MaxStrength = 100;
  apc_type.MaxPassengers = 5;
  TeamType* team_type = NewTeamType(apc_type);
  team_type->AddMission({TeamMissionType::kUnload, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  UnitClass* apc = NewUnit(UNIT_APC, Cell::FromXY(40, 40));
  apc->cargo().Attach(base::NewPooled<InfantryClass>(INFANTRY_E1, HOUSE_USSR));
  TeamInstance* team = StartTeam(team_type, {apc});

  team->AI();

  EXPECT_EQ(Ordered(apc), MISSION_UNLOAD);
  EXPECT_FALSE(Global(kTriggerGlobal));
}

// A minelayer already at work gets no new order and holds nothing up.
TEST_F(TeamTest, ADeployLineIsDoneWithAMinelayerAlreadyLaying) {
  TeamType* team_type =
      NewTeamType(UnitTypeClass::As_Reference(UNIT_MINELAYER));
  team_type->AddMission({TeamMissionType::kDeploy, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  UnitClass* minelayer = NewUnit(UNIT_MINELAYER, Cell::FromXY(40, 40));
  minelayer->Ammo = 3;
  minelayer->Set_Mission(MISSION_UNLOAD);
  TeamInstance* team = StartTeam(team_type, {minelayer});

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
}

// A reinforceable team on the move recruits to make up a loss, and the
// recruit closes in on it before it takes part.
TEST_F(TeamTest, ARecruitStillOnItsWayIsSentToTheTeam) {
  // A human player's team stops recruiting once it has started.
  ThePlayer()->IsHuman = false;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 4);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* lost = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team =
      StartTeam(team_type, {lost, NewUnit(UNIT_JEEP, Cell::FromXY(41, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(42, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(43, 40))});
  team->Remove(lost);
  // Lost for good: otherwise the nearest, it would rejoin.
  lost->Strength = 0;
  UnitClass* recruit = NewUnit(UNIT_JEEP, Cell::FromXY(60, 40));

  team->AI();

  ASSERT_EQ(recruit->Team, team);
  EXPECT_TRUE(team->is_moving());
  EXPECT_FALSE(recruit->IsInitiated);
  EXPECT_EQ(Ordered(recruit), MISSION_MOVE);
  EXPECT_NE(recruit->NavCom, Target{});
}

TEST_F(TeamTest, ARecruitThatReachesTheTeamTakesPart) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  ASSERT_TRUE(team->Add(first));
  ASSERT_TRUE(team->Add(second));

  team->AI();

  EXPECT_TRUE(second->IsInitiated);
}

// Members already moving with the team in formation must reach their own
// spots.
TEST_F(TeamTest, AFormationMovesToTheTarget) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMission(
      {TeamMissionType::kFormation, static_cast<int>(FORMATION_TIGHT)});
  team_type->AddMission({TeamMissionType::kMove, 0});
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});

  team->AI();
  team->AI();

  EXPECT_TRUE(jeep->IsFormationMove);
  EXPECT_EQ(Ordered(jeep), MISSION_MOVE);
  EXPECT_NE(jeep->NavCom, Target{});
}

// A member that is close enough stops moving.
TEST_F(TeamTest, AMemberThatHasArrivedStops) {
  const Cell cell = Cell::FromXY(40, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  UnitClass* jeep = NewUnit(UNIT_JEEP, cell);
  jeep->Set_Mission(MISSION_MOVE);

  StartJeepTeam({TeamMissionType::kMove, 0}, jeep);

  EXPECT_NE(Ordered(jeep), MISSION_MOVE);
}

// A transport still unloading holds the move up until it is done.
TEST_F(TeamTest, AMoveLineWaitsForAMemberStillUnloading) {
  const Cell cell = Cell::FromXY(40, 40);
  base::At(TheScenario().Waypoint, 0) = cell;
  UnitClass* jeep = NewUnit(UNIT_JEEP, cell);
  jeep->Set_Mission(MISSION_UNLOAD);
  TeamInstance* team = StartJeepTeam({TeamMissionType::kMove, 0}, jeep);

  team->AI();

  EXPECT_FALSE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, ARepairFacilityCountsAsHalfAsFarToRegroupBy) {
  InitBuildingTypes();
  BuildingTypeClass::As_Reference(STRUCT_REPAIR).MaxStrength = 400;
  BuildingTypeClass::As_Reference(STRUCT_POWER).MaxStrength = 400;
  TheObjectHeaps().building().Reset(2);
  // The power plant is nearer, but not twice as near.
  Place(base::NewPooled<BuildingClass>(STRUCT_POWER, HOUSE_USSR),
        Cell::FromXY(30, 40));
  Place(base::NewPooled<BuildingClass>(STRUCT_REPAIR, HOUSE_USSR),
        Cell::FromXY(55, 40));
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 3);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  UnitClass* second = NewUnit(UNIT_JEEP, Cell::FromXY(41, 40));
  UnitClass* third = NewUnit(UNIT_JEEP, Cell::FromXY(42, 40));
  TeamInstance* team = StartTeam(team_type, {first, second, third});

  team->Remove(second);
  team->Remove(third);
  team->AI();

  ASSERT_NE(first->NavCom, Target{});
  EXPECT_GT(first->NavCom.AsCell().x(), 45);
}

// A forced team whose members all left the map before it started still
// springs the triggers waiting for it.
TEST_F(TeamTest, AForcedEmptyTeamWhoseMembersLeftSpringsItsTriggers) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* trigger_type = base::NewPooled<TriggerType>();
  ASSERT_NE(trigger_type, nullptr);
  trigger_type->house = HOUSE_USSR;
  trigger_type->event1.set_type(TriggerEventType::kLeavesMap);
  trigger_type->event1.set_team_type(team_type);
  trigger_type->action1 = MakeTriggerAction(
      {.type = TriggerActionType::kSetGlobal, .value = kTriggerGlobal});
  TheWorld().logic_triggers().push_back(
      base::NewPooled<TriggerInstance>(trigger_type));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  team->NoteMemberLeftMap();
  team->ForceActive();

  team->AI();

  EXPECT_TRUE(Global(kTriggerGlobal));
  EXPECT_EQ(TeamCount(), 0);
}

TEST_F(TeamTest, AGroundTeamIgnoresAShipAttackingIt) {
  InitVesselTypes();
  VesselTypeClass::As_Reference(VESSEL_DD).MaxStrength = 100;
  TheObjectHeaps().vessel().Reset(2);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  auto* ship = base::NewPooled<VesselClass>(VESSEL_DD, HOUSE_GREECE);
  Place(ship, Cell::FromXY(30, 40));
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartMovingJeepTeam(jeep);

  team->ReactToDamage(game::RESULT_LIGHT, ship);
  team->AI();

  EXPECT_EQ(jeep->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

TEST_F(TeamTest, ATransportShipDoesNotTurnOnItsAttacker) {
  InitVesselTypes();
  VesselTypeClass::As_Reference(VESSEL_TRANSPORT).MaxStrength = 100;
  TheObjectHeaps().vessel().Reset(2);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* attacker = NewUnit(UNIT_JEEP, Cell::FromXY(30, 40), HOUSE_GREECE);
  auto* lst = base::NewPooled<VesselClass>(VESSEL_TRANSPORT, HOUSE_USSR);
  Place(lst, Cell::FromXY(40, 40));
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  TeamType* team_type =
      NewTeamType(VesselTypeClass::As_Reference(VESSEL_TRANSPORT));
  team_type->AddMission({TeamMissionType::kMove, 0});
  TeamInstance* team = StartTeam(team_type, {lst});

  team->ReactToDamage(game::RESULT_LIGHT, attacker);
  team->AI();

  EXPECT_NE(lst->NavCom, attacker->As_Target());
}

TEST_F(TeamTest, RecruitsTheNearestShipOfTheType) {
  InitVesselTypes();
  VesselTypeClass::As_Reference(VESSEL_DD).MaxStrength = 100;
  TheObjectHeaps().vessel().Reset(2);
  TeamType* team_type = NewTeamType(VesselTypeClass::As_Reference(VESSEL_DD));
  auto* ship = base::NewPooled<VesselClass>(VESSEL_DD, HOUSE_USSR);
  Place(ship, Cell::FromXY(40, 40));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  team->AI();

  EXPECT_EQ(ship->Team, team);
}

TEST_F(TeamTest, RecruitsTheNearestAircraft) {
  InitAircraftTypes();
  AircraftTypeClass::As_Reference(AIRCRAFT_HIND).MaxStrength = 50;
  TheObjectHeaps().aircraft().Reset(2);
  TeamType* team_type =
      NewTeamType(AircraftTypeClass::As_Reference(AIRCRAFT_HIND));
  auto* helicopter = base::NewPooled<AircraftClass>(AIRCRAFT_HIND, HOUSE_USSR);
  Place(helicopter, Cell::FromXY(40, 40));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());

  team->AI();

  EXPECT_EQ(helicopter->Team, team);
}

TEST_F(TeamTest, ALoadLineWaitsForAMemberAlreadyBoarding) {
  UnitTypeClass& apc_type = UnitTypeClass::As_Reference(UNIT_APC);
  apc_type.MaxStrength = 100;
  apc_type.MaxPassengers = 5;
  TeamType* team_type =
      NewTeamType(InfantryTypeClass::As_Reference(INFANTRY_E1));
  team_type->AddMember({.quantity = 1, .type = &apc_type});
  team_type->AddMission({TeamMissionType::kLoad, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  InfantryClass* rifleman = NewInfantry(INFANTRY_E1, Cell::FromXY(40, 41));
  rifleman->Set_Mission(MISSION_ENTER);
  TeamInstance* team =
      StartTeam(team_type, {rifleman, NewUnit(UNIT_APC, Cell::FromXY(40, 40))});

  team->AI();

  EXPECT_FALSE(Global(kTriggerGlobal));
}

// Between scans, a patrol attacks a mission target that is an object.
TEST_F(TeamTest, APatrolLineAttacksAnObjectItIsSetOn) {
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* enemy = NewUnit(UNIT_JEEP, Cell::FromXY(45, 40), HOUSE_GREECE);
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  const int scan_frames = TheRules().PatrolTime * kTicksPerMinute;
  game::TheGameClock().set_frame(scan_frames + 1);
  TeamInstance* team = StartJeepTeam({TeamMissionType::kPatrol, 0}, jeep);

  team->AssignMissionTarget(enemy->As_Target());
  team->AI();

  EXPECT_EQ(jeep->TarCom, enemy->As_Target());
}

TEST_F(TeamTest, ARecruitClosingInHoldsUpAMove) {
  ThePlayer()->IsHuman = false;
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(41, 40);
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 4);
  team_type->AddMission({TeamMissionType::kMove, 0});
  team_type->AddMission({TeamMissionType::kSetGlobal, kTriggerGlobal});
  UnitClass* lost = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team =
      StartTeam(team_type, {lost, NewUnit(UNIT_JEEP, Cell::FromXY(41, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(42, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(41, 41))});
  team->Remove(lost);
  lost->Strength = 0;
  NewUnit(UNIT_JEEP, Cell::FromXY(60, 40));

  team->AI();
  team->AI();

  EXPECT_FALSE(Global(kTriggerGlobal));
}

TEST_F(TeamTest, ARecruitThatReachesTheTeamOnTheMoveTakesPart) {
  ThePlayer()->IsHuman = false;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 4);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* lost = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team =
      StartTeam(team_type, {lost, NewUnit(UNIT_JEEP, Cell::FromXY(41, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(42, 40)),
                            NewUnit(UNIT_JEEP, Cell::FromXY(41, 41))});
  team->Remove(lost);
  lost->Strength = 0;
  UnitClass* recruit = NewUnit(UNIT_JEEP, Cell::FromXY(42, 41));

  team->AI();
  team->AI();

  ASSERT_EQ(recruit->Team, team);
  EXPECT_TRUE(recruit->IsInitiated);
}

// An attack dog gives up a target that ran past its threat range.
TEST_F(TeamTest, ADogOnTheMoveDropsATargetOutOfReach) {
  InfantryTypeClass& dog_type = InfantryTypeClass::As_Reference(INFANTRY_DOG);
  dog_type.MaxStrength = 20;
  dog_type.IsDog = true;
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  base::NewPooled<HouseClass>(HOUSE_GREECE);
  UnitClass* enemy = NewUnit(UNIT_JEEP, Cell::FromXY(50, 40), HOUSE_GREECE);
  TeamType* team_type = NewTeamType(dog_type);
  team_type->AddMission({TeamMissionType::kMove, 0});
  InfantryClass* dog = NewInfantry(INFANTRY_DOG, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {dog});
  // An unarmed dog would not take the target by Assign_Target().
  dog->TarCom = enemy->As_Target();

  team->AI();

  EXPECT_EQ(dog->TarCom, Target{});
}

TEST_F(TeamTest, AHelicopterTeamFliesToTheWaypoint) {
  InitAircraftTypes();
  AircraftTypeClass::As_Reference(AIRCRAFT_HIND).MaxStrength = 50;
  TheObjectHeaps().aircraft().Reset(2);
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(60, 40);
  TeamType* team_type =
      NewTeamType(AircraftTypeClass::As_Reference(AIRCRAFT_HIND));
  team_type->AddMission({TeamMissionType::kMove, 0});
  auto* helicopter = base::NewPooled<AircraftClass>(AIRCRAFT_HIND, HOUSE_USSR);
  Place(helicopter, Cell::FromXY(40, 40));
  helicopter->Height = 256;

  StartTeam(team_type, {helicopter});

  EXPECT_EQ(Ordered(helicopter), MISSION_MOVE);
  EXPECT_EQ(helicopter->NavCom, Target::FromCell(Cell::FromXY(60, 40)));
}

// Close is not enough for a helicopter in the air: it must be over the cell,
// unless the next line moves it on anyway.
TEST_F(TeamTest, AHelicopterNearTheWaypointFliesOverIt) {
  InitAircraftTypes();
  AircraftTypeClass::As_Reference(AIRCRAFT_HIND).MaxStrength = 50;
  TheObjectHeaps().aircraft().Reset(2);
  base::At(TheScenario().Waypoint, 0) = Cell::FromXY(41, 40);
  TeamType* team_type =
      NewTeamType(AircraftTypeClass::As_Reference(AIRCRAFT_HIND));
  team_type->AddMission({TeamMissionType::kMove, 0});
  team_type->AddMission({TeamMissionType::kGuard, 100});
  auto* helicopter = base::NewPooled<AircraftClass>(AIRCRAFT_HIND, HOUSE_USSR);
  Place(helicopter, Cell::FromXY(40, 40));
  helicopter->Height = 256;

  StartTeam(team_type, {helicopter});

  EXPECT_EQ(helicopter->NavCom, Target::FromCell(Cell::FromXY(41, 40)));
}

TEST_F(TeamTest, ATeamWithEveryMemberItsTypeListsIsAtFullStrength) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  team_type->AddMission({TeamMissionType::kGuard, 100});
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  ASSERT_TRUE(team->Add(NewUnit(UNIT_JEEP, Cell::FromXY(40, 40))));
  team->AI();
  EXPECT_FALSE(team->is_full_strength());

  ASSERT_TRUE(team->Add(NewUnit(UNIT_JEEP, Cell::FromXY(41, 40))));
  team->AI();
  EXPECT_TRUE(team->is_full_strength());
}

TEST_F(TeamTest, AForcedTeamSaysSo) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  EXPECT_FALSE(team->is_forced_active());

  team->ForceActive();

  EXPECT_TRUE(team->is_forced_active());
}

TEST_F(TeamTest, TheTeamsRiskIsItsMembersTogether) {
  UnitTypeClass::As_Reference(UNIT_JEEP).Risk = 3;
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP), 2);
  auto* team = base::NewPooled<TeamInstance>(team_type, ThePlayer());
  UnitClass* first = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  ASSERT_TRUE(team->Add(first));
  ASSERT_TRUE(team->Add(NewUnit(UNIT_JEEP, Cell::FromXY(41, 40))));
  EXPECT_EQ(team->risk(), 2 * first->Risk());

  team->Remove(first);
  EXPECT_EQ(team->risk(), first->Risk());
}

// A saved game holds the team heap as each team's slot and contents; loading
// constructs each team in its old slot.
TEST_F(TeamTest, ASavedHeapLoadsEveryTeamIntoItsOldSlot) {
  TeamType* team_type = NewTeamType(UnitTypeClass::As_Reference(UNIT_JEEP));
  team_type->AddMission({TeamMissionType::kGuard, 100});
  UnitClass* jeep = NewUnit(UNIT_JEEP, Cell::FromXY(40, 40));
  TeamInstance* team = StartTeam(team_type, {jeep});
  std::vector<std::byte> saved;
  {
    VectorSink sink(saved);
    ArchiveWriter writer(sink);
    ASSERT_TRUE(TheObjectHeaps().team().Save(writer));
  }
  TeamInstance::FreeAll();

  SpanSource source{std::span<const std::byte>(saved)};
  ArchiveReader reader(source);
  ASSERT_TRUE(TheObjectHeaps().team().Load(reader)) << reader.error();

  ASSERT_EQ(TeamCount(), 1);
  TeamInstance* const loaded = TheObjectHeaps().team().ActiveAt(0);
  EXPECT_EQ(loaded, team);
  EXPECT_EQ(loaded->type(), team_type);
  EXPECT_TRUE(loaded->is_moving());
  EXPECT_TRUE(loaded->has_been_active());
  EXPECT_FALSE(loaded->IsEmpty());
}

}  // namespace
}  // namespace ra
