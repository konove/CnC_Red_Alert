#include "td/debug/debug_report.h"

#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "engine/platform/timer.h"
#include "engine/window/debug_source.h"
#include "game/core/debug_report.h"
#include "game/core/game_clock.h"
#include "magic_enum/magic_enum.hpp"
#include "td/ai/team.h"
#include "td/ai/team_type.h"
#include "td/ai/trigger.h"
#include "td/core/cell.h"
#include "td/core/coordinate.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/core/target.h"
#include "td/data/text.h"
#include "td/map/world.h"
#include "td/net/network.h"
#include "td/net/session.h"
#include "td/objects/building.h"
#include "td/objects/factory.h"
#include "td/objects/foot.h"
#include "td/objects/house.h"
#include "td/objects/mission.h"
#include "td/objects/object.h"
#include "td/objects/techno.h"
#include "td/objects/type.h"

namespace td {

namespace {

using engine::window::DebugField;
using engine::window::DebugSection;

using Fields = std::vector<DebugField>;

std::string CellText(const Cell cell) {
  return absl::StrCat(cell.x(), ",", cell.y());
}

// Returns the name of the type of `object` and its heap index: "JEEP #3".
std::string IdText(const ObjectClass& object) {
  return absl::StrCat(object.Class_Of().IniName, " #",
                      object.As_Target().value());
}

// Returns what `target` names and the cell it is in, or "-" for no target.
std::string TargetText(const Target target) {
  if (!target) {
    return "-";
  }
  if (const ObjectClass* object = target.AsObject(); object != nullptr) {
    return absl::StrCat(IdText(*object), " at ", CellText(target.AsCell()));
  }
  const auto kind =
      game::WithoutEnumPrefix(magic_enum::enum_name(target.kind()));
  if (target.kind() == KIND_CELL) {
    return absl::StrCat(kind, " ", CellText(target.AsCell()));
  }
  return absl::StrCat(kind, " #", target.value());
}

Fields TechnoFields(const TechnoClass& techno) {
  const MissionClass& mission = techno.mission_state();
  const TechnoClass* contact = techno.Contact_With_Whom();
  return {
      {.name = "Mission",
       .value = absl::StrFormat("%s, step %d, next in %d",
                                MissionClass::Mission_Name(mission.current()),
                                mission.step(), mission.FramesToNextStep())},
      {.name = "Mission queued",
       .value = MissionClass::Mission_Name(mission.queued())},
      {.name = "Target", .value = TargetText(techno.TarCom)},
      {.name = "Radio", .value = contact != nullptr ? IdText(*contact) : "-"},
      {.name = "Facing",
       .value = absl::StrCat(techno.PrimaryFacing.current().value(), " to ",
                             techno.PrimaryFacing.desired().value())},
      {.name = "Ammo", .value = absl::StrCat(techno.Ammo)},
      {.name = "Rearm", .value = absl::StrCat(int{techno.Arm})},
      {.name = "Cloak",
       .value = std::string(magic_enum::enum_name(techno.Cloak))},
      {.name = "Cargo", .value = absl::StrCat(techno.cargo().How_Many())},
      {.name = "Kills", .value = absl::StrCat(techno.kills())},
      {.name = "Techno flags",
       .value = game::SetFlagNames(
           {{"ticked off", techno.IsTickedOff},
            {"cloakable", techno.IsCloakable},
            {"leader", techno.IsLeader},
            {"loaner", techno.IsALoaner},
            {"locked", techno.IsLocked},
            {"recoil", techno.IsInRecoilState},
            {"tethered", techno.IsTethered},
            {"player's", techno.IsOwnedByPlayer},
            {"seen by player", techno.IsDiscoveredByPlayer},
            {"seen by computer", techno.IsDiscoveredByComputer},
            {"lemon", techno.IsALemon}})},
  };
}

Fields FootFields(const FootClass& foot) {
  return {
      {.name = "Destination", .value = TargetText(foot.NavCom)},
      {.name = "Archive", .value = TargetText(foot.ArchiveTarget)},
      {.name = "Heading to",
       .value = foot.Head_To_Coord()
                    ? CellText(Cell::Containing(foot.Head_To_Coord()))
                    : "-"},
      {.name = "Speed", .value = absl::StrCat(int{foot.Speed})},
      {.name = "Path delay",
       .value = absl::StrCat(foot.PathDelay.Remaining(), ", tries left ",
                             foot.TryTryAgain)},
      {.name = "Team",
       .value = foot.Team != nullptr ? foot.Team->Class->IniName : "-"},
      {.name = "Group",
       .value = foot.Group != kNoGroup ? absl::StrCat(int{foot.Group}) : "-"},
      {.name = "Foot flags",
       .value = game::SetFlagNames({{"initiated", foot.IsInitiated},
                                    {"new destination", foot.IsNewNavCom},
                                    {"planning to look", foot.IsPlanningToLook},
                                    {"deploying", foot.IsDeploying},
                                    {"firing", foot.IsFiring},
                                    {"rotating", foot.IsRotating},
                                    {"driving", foot.IsDriving},
                                    {"unloading", foot.IsUnloading}})},
  };
}

Fields BuildingFields(const BuildingClass& building) {
  std::string production = "-";
  if (building.Factory != nullptr) {
    const TechnoClass* product = building.Factory->Get_Object();
    production = absl::StrFormat(
        "%s %d%%", product != nullptr ? product->Class_Of().IniName : "special",
        building.Factory->Completion() * 100 / FactoryClass::kStepCount);
  }
  return {
      {.name = "Production", .value = production},
      {.name = "Building flags",
       .value =
           game::SetFlagNames({{"repairing", building.IsRepairing},
                               {"charging", building.IsCharging},
                               {"charged", building.IsCharged},
                               {"captured", building.IsCaptured},
                               {"about to blow", building.IsGoingToBlow}})},
  };
}

DebugSection ObjectSection(const ObjectClass* object) {
  DebugSection section{.title = "Object", .fields = {}};
  if (object == nullptr) {
    return section;
  }
  section.fields = {
      {.name = "Name",
       .value = absl::StrCat(IdText(*object), " ",
                             TextStringView(object->Class_Of().Full_Name()))},
      {.name = "Cell", .value = CellText(Cell::Containing(object->Coord))},
      {.name = "Strength",
       .value = absl::StrCat(object->Strength, " / ",
                             object->Class_Of().MaxStrength)},
      {.name = "Trigger",
       .value = object->Trigger != nullptr ? object->Trigger->Get_Name() : "-"},
      {.name = "Object flags",
       .value = game::SetFlagNames({{"down", object->IsDown},
                                    {"to damage", object->IsToDamage},
                                    {"to display", object->IsToDisplay},
                                    {"in limbo", object->IsInLimbo},
                                    {"selected", object->IsSelected},
                                    {"animation", object->IsAnimAttached}})},
  };
  if (const auto* techno = dynamic_cast<const TechnoClass*>(object)) {
    absl::c_move(TechnoFields(*techno), std::back_inserter(section.fields));
  }
  if (const auto* foot = dynamic_cast<const FootClass*>(object)) {
    absl::c_move(FootFields(*foot), std::back_inserter(section.fields));
  }
  if (const auto* building = dynamic_cast<const BuildingClass*>(object)) {
    absl::c_move(BuildingFields(*building), std::back_inserter(section.fields));
  }
  return section;
}

// Returns the house to report on: the owner of `object`, or the player's. Null
// while there is neither. While one scenario replaces another the player
// points at a house that is gone, so only one the heap knows is returned.
const HouseClass* ReportedHouse(const ObjectClass* object) {
  const auto* techno = dynamic_cast<const TechnoClass*>(object);
  const HouseClass* house = techno != nullptr ? techno->House : ThePlayer();
  return TheObjectHeaps().house().PositionOf(house) >= 0 ? house : nullptr;
}

DebugSection HouseSection(const HouseClass* house) {
  DebugSection section{.title = "House", .fields = {}};
  if (house == nullptr) {
    return section;
  }
  section.fields = {
      {.name = "Name",
       .value = absl::StrCat(house->Class->IniName, " ", house->Name)},
      {.name = "Credits", .value = absl::StrCat(house->Credits)},
      {.name = "Tiberium stored",
       .value = absl::StrCat(house->Tiberium, " / ", house->Capacity)},
      {.name = "Power",
       .value = absl::StrCat(house->Power, ", drain ", house->Drain)},
      {.name = "Buildings",
       .value = absl::StrCat(house->CurBuildings, " / ", house->MaxBuilding,
                             ", lost ", house->BuildingsLost)},
      {.name = "Units",
       .value = absl::StrCat(house->CurUnits, " / ", house->MaxUnit, ", lost ",
                             house->UnitsLost)},
      {.name = "Timers",
       .value =
           absl::StrCat("alert ", house->AlertTime.Remaining(), ", borrowed ",
                        house->BorrowedTime.Remaining(), ", free harvester ",
                        house->FreeHarvester.Remaining())},
      {.name = "Flags",
       .value =
           game::SetFlagNames({{"human", house->IsHuman},
                               {"started", house->IsStarted},
                               {"alerted", house->IsAlerted},
                               {"discovered", house->IsDiscovered},
                               {"maxed out", house->IsMaxedOut},
                               {"defeated", house->IsDefeated},
                               {"to die", house->IsToDie},
                               {"to win", house->IsToWin},
                               {"to lose", house->IsToLose},
                               {"to recalculate", house->IsRecalcNeeded}})},
  };
  return section;
}

DebugSection LogicSection(const int frame_rate) {
  const int64_t frame = game::CurrentFrame();
  ObjectHeaps& heaps = TheObjectHeaps();
  return {.title = "Logic",
          .fields = {
              {.name = "Scenario",
               .value = std::string(&base::At(TheWorld().scenario_name(), 0))},
              {.name = "Frame",
               .value = absl::StrCat(frame, ", ",
                                     game::FrameTime(frame, kTicksPerSecond))},
              {.name = "Frames a second", .value = absl::StrCat(frame_rate)},
              {.name = "Units", .value = game::HeapUse(heaps.unit())},
              {.name = "Infantry", .value = game::HeapUse(heaps.infantry())},
              {.name = "Aircraft", .value = game::HeapUse(heaps.aircraft())},
              {.name = "Buildings", .value = game::HeapUse(heaps.building())},
              {.name = "Terrain", .value = game::HeapUse(heaps.terrain())},
              {.name = "Bullets", .value = game::HeapUse(heaps.bullet())},
              {.name = "Animations", .value = game::HeapUse(heaps.anim())},
              {.name = "Teams", .value = game::HeapUse(heaps.team())},
              {.name = "Triggers", .value = game::HeapUse(heaps.trigger())},
              {.name = "Factories", .value = game::HeapUse(heaps.factory())},
          }};
}

DebugSection NetworkSection() {
  SessionClass& session = TheSession();
  Network& network = TheNetwork();
  DebugSection section{
      .title = "Network",
      .fields = {
          {.name = "Game",
           .value = std::string(
               game::WithoutEnumPrefix(magic_enum::enum_name(session.type())))},
          {.name = "Players", .value = absl::StrCat(session.player_count())},
          {.name = "Max ahead", .value = absl::StrCat(session.max_ahead())},
          {.name = "Send rate",
           .value = absl::StrCat(session.frame_send_rate())},
          {.name = "Desired rate",
           .value = absl::StrCat(session.desired_frame_rate())},
          {.name = "Processing",
           .value = absl::StrCat(session.process_ticks(), " ticks, ",
                                 session.process_frames(), " frames")},
          {.name = "Events to send",
           .value = game::HeapUse(network.out_list())},
          {.name = "Events to run", .value = game::HeapUse(network.do_list())},
      }};
  absl::c_move(game::ConnectionFields("IPX", network.ipx()),
               std::back_inserter(section.fields));
  absl::c_move(game::ConnectionFields("Modem", network.null_modem()),
               std::back_inserter(section.fields));
  return section;
}

}  // namespace

std::vector<DebugSection> DebugReport::Report() {
  const auto& selected = TheWorld().current_object();
  const ObjectClass* object = selected.empty() ? nullptr : selected.front();
  const int frame_rate = frame_rate_.Sample(
      game::CurrentFrame(), engine::platform::SystemMilliseconds());
  return {ObjectSection(object), HouseSection(ReportedHouse(object)),
          LogicSection(frame_rate), NetworkSection()};
}

}  // namespace td
