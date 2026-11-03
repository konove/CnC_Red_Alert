/*
**	Command & Conquer Red Alert(mission)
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

// The scenario editor's team type dialog, TeamType::Edit().

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/enum_array.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/stream/readline.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/ui/checkbox.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger_type.h"
#include "ra/ai/waypoint_name.h"
#include "ra/assets/screen.h"
#include "ra/core/const.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/objects/house.h"
#include "ra/objects/mission.h"
#include "ra/objects/type.h"
#include "ra/startup/conquer.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/drop.h"
#include "ra/ui/tlist.h"
#include "ra/ui/ui_skin.h"

namespace ra {

using enum engine::window::KeyNumber;

bool TeamType::Edit() {
  // Dialog and button dimensions, in pixels of the editor's 640x400 screen.
  constexpr int kDialogW = 400;
  constexpr int kDialogH = 250;
  constexpr int kDialogX = 0;
  constexpr int kDialogY = 0;
  constexpr int kNameX = kDialogX + 35;
  constexpr int kNameY = kDialogY + 27;
  constexpr int kEditWidth = 40;
  constexpr int kCheckX = kDialogX + 35;  // Start of check box attribute list.
  constexpr int kCheckY = kNameY + 25;
  constexpr int kCheckGapY = 2;  // Between one check box and the next.
  constexpr int kFieldSpacingX =
      9;  // Horizontal spacing between data entry fields.
  constexpr int kCancelW = 50;
  constexpr int kCancelH = 9;
  constexpr int kCancelX = kDialogX + kDialogW - (kCancelW + 35);
  constexpr int kCancelY = kDialogY + kDialogH - (kCancelH + 20);
  constexpr int kOkW = 50;
  constexpr int kOkH = 9;
  constexpr int kOkX = kDialogX + kDialogW - ((kOkW + 18) * 2);
  constexpr int kOkY = kCancelY;

  // Control IDs; Input() returns the one that was used.
  constexpr int kButtonName = 100;
  constexpr int kButtonRecruit = 101;
  constexpr int kButtonMaxnum = 102;
  constexpr int kButtonInitnum = 103;
  constexpr int kButtonHouse = 104;
  constexpr int kButtonRoundabout = 105;
  constexpr int kButtonSuicide = 107;
  constexpr int kButtonAuto = 108;
  constexpr int kButtonPrebuilt = 109;
  constexpr int kButtonReinforce = 110;
  constexpr int kButtonMission1 = 111;
  constexpr int kButtonMission2 = 112;
  constexpr int kButtonAdd = 113;
  constexpr int kButtonInsert = 114;
  constexpr int kButtonDelete = 115;
  constexpr int kButtonReplace = 116;
  constexpr int kButtonArg = 117;
  constexpr int kButtonFormation = 118;
  constexpr int kButtonMembers = 119;
  constexpr int kButtonMission = 120;
  constexpr int kButtonTrigger = 121;
  constexpr int kButtonOrigin = 122;
  constexpr int kButtonOk = 123;
  constexpr int kButtonCancel = 124;
  constexpr int kButtonQuarry = 125;

  const auto up_shape = MixArchive::RetrieveData("EBTN-UP.SHP");
  const auto down_shape = MixArchive::RetrieveData("EBTN-DN.SHP");

  // Head of the dialog's control list.
  game::GadgetList commands;
  RemapControlType* scheme = Get_Color_Scheme();

  // Team name edit field.
  char name_text[10];
  game::EditField name_edit(kUiSkin, kButtonName, name_text, sizeof(name_text),
                            FontType::kEditor, TPF_NOSHADOW,
                            base::Point{kNameX, kNameY}, kEditWidth, 9,
                            game::EditField::kAlphanumeric);
  base::SafeCopy(name_text, IniName);
  commands.Add(name_edit);

  // House ownership of this team.
  char house_text[25] = "";
  DropListClass house_drop(
      kUiSkin, kButtonHouse, house_text, sizeof(house_text), FontType::kEditor,
      TPF_NOSHADOW,
      base::Rect{name_edit.x() + name_edit.width() + kFieldSpacingX,
                 name_edit.y(), 55, 8 * 5},
      up_shape, down_shape);
  for (const HousesType house : magic_enum::enum_values<HousesType>()) {
    house_drop.Add_Item(HouseTypeClass::As_Reference(house).IniName);
  }
  // A team type without a house is offered the first one; OK stores it.
  house_drop.Set_Selected_Index(
      static_cast<int>(house_ == HOUSE_NONE ? HOUSE_GOOD : house_));
  commands.AddAfter(house_drop, name_edit);

  // Recruit priority for this team.
  char priority_text[4];
  game::EditField priority_edit(
      kUiSkin, kButtonRecruit, priority_text, sizeof(priority_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Point{house_drop.x() + house_drop.width() + 5 + kFieldSpacingX,
                  house_drop.y()},
      kEditWidth, 9, game::EditField::kNumeric);
  absl::SNPrintF(priority_text, sizeof(priority_text), "%d", recruit_priority_);
  commands.AddAfter(priority_edit, name_edit);

  // Maximum allowed for this team type.
  char max_text[4];
  game::EditField max_edit(
      kUiSkin, kButtonMaxnum, max_text, sizeof(max_text), FontType::kEditor,
      TPF_NOSHADOW,
      base::Point{priority_edit.x() + priority_edit.width() + kFieldSpacingX,
                  priority_edit.y()},
      kEditWidth, 9, game::EditField::kNumeric);
  absl::SNPrintF(max_text, sizeof(max_text), "%d", max_teams_);
  commands.AddAfter(max_edit, name_edit);

  // Initial number for this team type.
  char initial_text[4];
  game::EditField initial_edit(
      kUiSkin, kButtonInitnum, initial_text, sizeof(initial_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Point{max_edit.x() + max_edit.width() + kFieldSpacingX,
                  max_edit.y()},
      kEditWidth, 9, game::EditField::kNumeric);
  absl::SNPrintF(initial_text, sizeof(initial_text), "%d", initial_count_);
  commands.AddAfter(initial_edit, name_edit);

  // Waypoint to create or reinforce this team at, as the editor's letters;
  // empty for none.
  char origin_text[4];
  game::EditField origin_edit(
      kUiSkin, kButtonOrigin, origin_text, sizeof(origin_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Point{initial_edit.x() + initial_edit.width() + kFieldSpacingX,
                  initial_edit.y()},
      20, 9, game::EditField::kAlpha);
  base::SafeCopy(origin_text, origin_ != -1 ? WaypointLetters(origin_) : "");
  commands.AddAfter(origin_edit, name_edit);

  // Button that opens the members dialog.
  game::TextButton members_button(
      kUiSkin, kButtonMembers, "Members", kEButtonFont, kEButtonFlags,
      base::Point{name_edit.x(), name_edit.y() + 12}, 50);
  commands.AddAfter(members_button, name_edit);

  // Trigger to assign to each member of this team (when object joins team).
  // Entry 0 is "<NONE>", so a trigger type's entry is its heap position + 1.
  char trigger_text[25] = "";
  DropListClass trigger_drop(
      kUiSkin, kButtonTrigger, trigger_text, sizeof(trigger_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Rect{kDialogX + kDialogW - 95, members_button.y(), 60, 8 * 5},
      up_shape, down_shape);
  trigger_drop.Add_Item("<NONE>");
  for (int index = 0; index < TheObjectHeaps().trigger_type().Count();
       index++) {
    trigger_drop.Add_Item(
        TheObjectHeaps().trigger_type().ActiveAt(index)->IniName);
  }
  if (trigger_ != nullptr) {
    trigger_drop.Set_Selected_Index(trigger_->Name());
  } else {
    trigger_drop.Set_Selected_Index(0);
  }
  commands.AddAfter(trigger_drop, name_edit);

  const auto set_check = [](game::CheckBox& box, const bool on) {
    if (on) {
      box.TurnOn();
    } else {
      box.TurnOff();
    }
  };

  // Roundabout travel logic attribute for this team.
  game::CheckBox roundabout_check(kUiSkin, kButtonRoundabout,
                                  base::Point{kCheckX, kCheckY});
  set_check(roundabout_check, is_roundabout_);
  commands.AddAfter(roundabout_check, name_edit);

  // Suicide travel to target attribute.
  game::CheckBox suicide_check(
      kUiSkin, kButtonSuicide,
      base::Point{kCheckX, roundabout_check.region().bottom() + kCheckGapY});
  set_check(suicide_check, is_suicide_);
  commands.AddAfter(suicide_check, name_edit);

  // Autocreate attribute for this team.
  game::CheckBox autocreate_check(
      kUiSkin, kButtonAuto,
      base::Point{kCheckX, suicide_check.region().bottom() + kCheckGapY});
  set_check(autocreate_check, is_autocreate_);
  commands.AddAfter(autocreate_check, name_edit);

  // Prebuild team members attribute for this team.
  game::CheckBox prebuilt_check(
      kUiSkin, kButtonPrebuilt,
      base::Point{kCheckX, autocreate_check.region().bottom() + kCheckGapY});
  set_check(prebuilt_check, is_prebuilt_);
  commands.AddAfter(prebuilt_check, name_edit);

  // Reinforce this team in progress attribute.
  game::CheckBox reinforce_check(
      kUiSkin, kButtonReinforce,
      base::Point{kCheckX, prebuilt_check.region().bottom() + kCheckGapY});
  set_check(reinforce_check, is_reinforceable_);
  commands.AddAfter(reinforce_check, name_edit);

  // Drop list of the possible team missions, in TeamMissionType order so an
  // entry's index is its mission. It and the argument control beside it hold
  // the "work mission" that Append, Insert and Replace put into the script.
  char mission_text[45];
  DropListClass mission_drop(
      kUiSkin, kButtonMission1, mission_text, sizeof(mission_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Rect{reinforce_check.x(), reinforce_check.y() + 15, 170, 8 * 8},
      up_shape, down_shape);
  for (const TeamMissionType mission :
       magic_enum::enum_values<TeamMissionType>()) {
    mission_drop.Add_Item(MissionName(mission));
  }
  mission_drop.Set_Selected_Index(0);
  commands.Add(mission_drop);

  // The mission's argument. Four controls share the spot beside the mission
  // list and the redraw links in the one the selected mission needs: a text
  // field for a number or waypoint, or a list of quarries, formations or unit
  // missions.
  char argument_text[6] = {};
  game::EditField argument_edit(
      kUiSkin, kButtonArg, argument_text, sizeof(argument_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Point{mission_drop.x() + mission_drop.width() + 15,
                  mission_drop.y()},
      60, -1, game::EditField::kAlphanumeric);

  char quarry_text[55];
  DropListClass quarry_drop(
      kUiSkin, kButtonQuarry, quarry_text, sizeof(quarry_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Rect{mission_drop.x() + mission_drop.width() + 15, mission_drop.y(),
                 100, 5 * 8},
      up_shape, down_shape);
  for (const QuarryType q : magic_enum::enum_values<QuarryType>()) {
    quarry_drop.Add_Item(QuarryName.at(q));
  }
  quarry_drop.Set_Selected_Index(0);
  commands.Add(quarry_drop);

  char formation_text[55];
  DropListClass formation_drop(
      kUiSkin, kButtonFormation, formation_text, sizeof(formation_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Rect{mission_drop.x() + mission_drop.width() + 15, mission_drop.y(),
                 100, 5 * 8},
      up_shape, down_shape);
  for (const FormationType f : magic_enum::enum_values<FormationType>()) {
    formation_drop.Add_Item(FormationName.at(f));
  }
  formation_drop.Set_Selected_Index(0);
  commands.Add(formation_drop);

  char unit_mission_text[55];
  DropListClass unit_mission_drop(
      kUiSkin, kButtonMission, unit_mission_text, sizeof(unit_mission_text),
      FontType::kEditor, TPF_NOSHADOW,
      base::Rect{mission_drop.x() + mission_drop.width() + 15, mission_drop.y(),
                 100, 5 * 8},
      up_shape, down_shape);
  for (const MissionType m : magic_enum::enum_values<MissionType>()) {
    unit_mission_drop.Add_Item(MissionClass::Mission_Name(m));
  }
  unit_mission_drop.Set_Selected_Index(0);
  commands.Add(unit_mission_drop);

  // Owns the missions script_list shows: copies of the team type's own, and
  // the ones the dialog adds.
  std::vector<std::unique_ptr<TeamMission>> missions;
  TListClass<TeamMission*> script_list(
      kButtonMission2,
      base::Rect{mission_drop.x() + 60, mission_drop.y() + 22, 240, 8 * 7},
      FontType::kEditor, TPF_NOSHADOW, up_shape, down_shape);
  for (int index = 0; index < mission_count_; index++) {
    script_list.Add_Item(missions
                             .emplace_back(std::make_unique<TeamMission>(
                                 base::At(missions_, index)))
                             .get());
  }
  commands.Add(script_list);

  // Mission editing command buttons.
  game::TextButton append_button(
      kUiSkin, kButtonAdd, "Append", kEButtonFont, kEButtonFlags,
      base::Point{kNameX, mission_drop.y() + mission_drop.height() + 1}, 50);
  commands.AddAfter(append_button, name_edit);

  game::TextButton insert_button(
      kUiSkin, kButtonInsert, "Insert", kEButtonFont, kEButtonFlags,
      base::Point{append_button.x(), append_button.y() + 10}, 50);
  commands.AddAfter(insert_button, name_edit);

  game::TextButton delete_button(
      kUiSkin, kButtonDelete, "Delete", kEButtonFont, kEButtonFlags,
      base::Point{insert_button.x(), insert_button.y() + 10}, 50);
  commands.AddAfter(delete_button, name_edit);

  game::TextButton replace_button(
      kUiSkin, kButtonReplace, "Replace", kEButtonFont, kEButtonFlags,
      base::Point{delete_button.x(), delete_button.y() + 10}, 50);
  commands.AddAfter(replace_button, name_edit);

  game::TextButton ok_button(kUiSkin, kButtonOk, TXT_OK, kEButtonFont,
                             kEButtonFlags, base::Point{kOkX, kOkY}, kOkW,
                             kOkH);
  game::TextButton cancel_button(
      kUiSkin, kButtonCancel, TXT_CANCEL, kEButtonFont, kEButtonFlags,
      base::Point{kCancelX, kCancelY}, kCancelW, kCancelH);

  // Returns the work mission: the mission selected in mission_drop with the
  // argument its control holds.
  const auto work_mission = [&] {
    TeamMission mission{};
    mission.set_mission(
        static_cast<TeamMissionType>(mission_drop.Current_Index()));
    mission.set_value(0);
    switch (TeamMissionNeeds(mission.mission())) {
      case NeedType::kMission:
        mission.set_unit_mission(
            static_cast<MissionType>(unit_mission_drop.Current_Index()));
        break;

      case NeedType::kFormation:
        mission.set_formation(
            static_cast<FormationType>(formation_drop.Current_Index()));
        break;

      case NeedType::kQuarry:
        mission.set_quarry(
            static_cast<QuarryType>(quarry_drop.Current_Index()));
        break;

      case NeedType::kNumber:
        mission.set_value(base::ParseIntegerOr<int>(argument_edit.text(), 0));
        break;

      case NeedType::kHexNumber:
        mission.set_value(base::ParseHexOr<int>(argument_edit.text(), 0));
        break;

      // A waypoint the scenario does not have becomes waypoint A.
      case NeedType::kWaypoint:
        mission.set_value(WaypointFromLetters(argument_edit.text()));
        if (!Scenario::IsLetterWaypoint(mission.value())) {
          mission.set_value(0);
        }
        break;

      case NeedType::kNone:
      case NeedType::kTheme:
      case NeedType::kMovie:
      case NeedType::kSound:
      case NeedType::kSpeech:
      case NeedType::kInfantry:
      case NeedType::kUnit:
      case NeedType::kAircraft:
      case NeedType::kStructure:
      case NeedType::kTrigger:
      case NeedType::kTeam:
      case NeedType::kHouse:
      case NeedType::kTime:
      case NeedType::kBool:
      case NeedType::kSpecial:
      default:
        break;
    }
    return mission;
  };

  // Shows `line` as the work mission: selects its mission in mission_drop and
  // puts its argument into the control that mission needs. The inverse of
  // work_mission().
  const auto load_work_mission = [&](const TeamMission& line) {
    mission_drop.Set_Selected_Index(static_cast<int>(line.mission()));

    switch (TeamMissionNeeds(line.mission())) {
      case NeedType::kMission:
        unit_mission_drop.Set_Selected_Index(
            static_cast<int>(line.unit_mission()));
        break;

      case NeedType::kFormation:
        formation_drop.Set_Selected_Index(static_cast<int>(line.formation()));
        break;

      case NeedType::kNumber:
        absl::SNPrintF(argument_text, sizeof(argument_text), "%d",
                       line.value());
        break;

      case NeedType::kHexNumber:
        absl::SNPrintF(argument_text, sizeof(argument_text), "%x",
                       static_cast<unsigned int>(line.value()));
        break;

      case NeedType::kQuarry:
        quarry_drop.Set_Selected_Index(static_cast<int>(line.quarry()));
        break;

      case NeedType::kWaypoint:
        base::SafeCopy(argument_text, WaypointLetters(line.value()));
        break;
      case NeedType::kNone:
      case NeedType::kTheme:
      case NeedType::kMovie:
      case NeedType::kSound:
      case NeedType::kSpeech:
      case NeedType::kInfantry:
      case NeedType::kUnit:
      case NeedType::kAircraft:
      case NeedType::kStructure:
      case NeedType::kTrigger:
      case NeedType::kTeam:
      case NeedType::kHouse:
      case NeedType::kTime:
      case NeedType::kBool:
      case NeedType::kSpecial:
      default:
        break;
    }
  };

  PixelView& view = TheScreen().visible_view();

  const TextPrinter caption(
      view, {scheme, game::kTransparentBlack, FontType::kEditor, TPF_NOSHADOW});

  commands.AddAfter(ok_button, name_edit);
  commands.Add(cancel_button);

  // The members dialog writes to the team type at once; Cancel puts these
  // back.
  std::vector<TeamMember> saved_members;
  saved_members.reserve(kMaxMemberTypes);
  for (int index = 0; index < member_count_; index++) {
    saved_members.push_back(base::At(members_, index));
  }

  // Main processing loop. The last* values are the script list's selection,
  // its length and the control used on the previous event (-1 before any):
  // clicking the same script line twice in a row loads it into the work
  // mission.
  int last_script_index = -1;
  int last_script_count = -1;
  int last_control = -1;
  bool redraw = true;
  while (true) {
    // Keep the sound, timers and network serviced while the dialog is up.
    ServiceRealTime();

    // Refresh display if needed
    if (redraw) {
      // Link in only the argument control the work mission needs.
      commands.Remove(argument_edit);
      commands.Remove(quarry_drop);
      commands.Remove(formation_drop);
      commands.Remove(unit_mission_drop);
      switch (TeamMissionNeeds(
          static_cast<TeamMissionType>(mission_drop.Current_Index()))) {
        case NeedType::kNone:
        case NeedType::kTheme:
        case NeedType::kMovie:
        case NeedType::kSound:
        case NeedType::kSpeech:
        case NeedType::kInfantry:
        case NeedType::kUnit:
        case NeedType::kAircraft:
        case NeedType::kStructure:
        case NeedType::kTrigger:
        case NeedType::kTeam:
        case NeedType::kHouse:
        case NeedType::kTime:
        case NeedType::kBool:
        case NeedType::kSpecial:
        default:
          break;

        case NeedType::kMission:
          commands.AddAfter(unit_mission_drop, name_edit);
          break;

        case NeedType::kFormation:
          commands.AddAfter(formation_drop, name_edit);
          break;

        case NeedType::kWaypoint:
        case NeedType::kNumber:
        case NeedType::kHexNumber:
          commands.AddAfter(argument_edit, name_edit);
          break;

        case NeedType::kQuarry:
          commands.AddAfter(quarry_drop, name_edit);
          break;
      }

      // Display the dialog box
      game::TheMouse().Hide();
      Dialog_Box(kDialogX, kDialogY, kDialogW, kDialogH);

      Draw_Caption(view, TXT_TEAM_EDIT, kDialogX, kDialogY, kDialogW);

      // Draw the captions
      caption.Print("Name:", {name_edit.x(), name_edit.y() - 7});
      caption.Print("House:", {house_drop.x(), house_drop.y() - 7});
      caption.Print("Pri:", {priority_edit.x(), priority_edit.y() - 7});
      caption.Print("Max:", {max_edit.x(), max_edit.y() - 7});
      caption.Print("Num:", {initial_edit.x(), initial_edit.y() - 7});
      caption.Print("Loc:", {origin_edit.x(), origin_edit.y() - 7});
      caption.Print("#  Team Mission", {script_list.x(), script_list.y() - 7});
      caption.With(TPF_RIGHT).Print(
          "Trigger:", {trigger_drop.x() - 4, trigger_drop.y() + 1});

      caption.Print(MemberDescription(),
                    {members_button.x() + members_button.width() + 3,
                     members_button.y() + 1});

      // Between a check box and its description.
      constexpr int kCheckTextGapX = 1;
      caption.Print("Use safest, possibly longer, route to target?",
                    {roundabout_check.region().right() + kCheckTextGapX,
                     roundabout_check.y()});
      caption.Print(
          "Charge toward target ignoring distractions?",
          {suicide_check.region().right() + kCheckTextGapX, suicide_check.y()});
      caption.Print("Only 'Autocreate A.I.' uses this team type?",
                    {autocreate_check.region().right() + kCheckTextGapX,
                     autocreate_check.y()});
      caption.Print("Prebuild team members before team is created?",
                    {prebuilt_check.region().right() + kCheckTextGapX,
                     prebuilt_check.y()});
      caption.Print("Automatically reinforce team whenever possible?",
                    {reinforce_check.region().right() + kCheckTextGapX,
                     reinforce_check.y()});

      // Redraw the buttons
      commands.DrawAll(view);
      game::TheMouse().Show();

      redraw = false;
    }

    // Get user input
    const engine::window::KeyNumber input = commands.Input(view).key;

    // Process input
    switch (static_cast<int>(input)) {
      // A click on the script. The second click on the same line, with no
      // other control used in between, copies that line into the work mission
      // and its argument control as an aid to editing.
      case engine::window::ButtonKey(kButtonMission2):
        if (script_list.Count() && last_script_count == script_list.Count() &&
            last_control == kButtonMission2 &&
            last_script_index == script_list.Current_Index()) {
          load_work_mission(*script_list.Current_Item());
        }
        last_script_index = script_list.Current_Index();
        last_script_count = script_list.Count();
        redraw = true;
        break;

      // Insert the work mission at the selected line of the script; the
      // lines from there on move down.
      case engine::window::ButtonKey(kButtonInsert):
        if (script_list.Count() < kMaxMissions) {
          script_list.Insert_Item(
              missions
                  .emplace_back(std::make_unique<TeamMission>(work_mission()))
                  .get());
        }
        redraw = true;
        break;

      // Append the work mission to the script.
      case engine::window::ButtonKey(kButtonAdd):
        if (script_list.Count() < kMaxMissions) {
          script_list.Add_Item(
              missions
                  .emplace_back(std::make_unique<TeamMission>(work_mission()))
                  .get());
          redraw = true;
        }
        break;

      // Overwrite the selected line of the script with the work mission.
      case engine::window::ButtonKey(kButtonReplace):
        if (script_list.Count()) {
          *script_list.Current_Item() = work_mission();
        }
        redraw = true;
        break;

      // Delete the currently selected mission.
      case engine::window::ButtonKey(kButtonDelete):
        if (script_list.Count()) {
          const TeamMission* mission = script_list.Current_Item();
          script_list.Remove_Index(script_list.Current_Index());
          std::erase_if(missions, [mission](const auto& owned) {
            return owned.get() == mission;
          });
        }
        redraw = true;
        break;

      // Invoke the members dialog
      case engine::window::ButtonKey(kButtonMembers):

        // The button stays pressed otherwise: the other dialog takes the
        // release.
        members_button.TurnOff();

        TheMap().Team_Members(
            *this, static_cast<HousesType>(house_drop.Current_Index()));

        redraw = true;
        break;

      // OK: copy the dialog's values into the team type. A blank name becomes
      // "----" so the team type can still be listed and written to the INI.
      case engine::window::ButtonKey(kButtonOk):
        strtrim(name_edit.buffer());
        base::SafeCopy(IniName,
                       name_edit.text().empty() ? "----" : name_edit.text());

        is_roundabout_ = roundabout_check.is_on();
        is_suicide_ = suicide_check.is_on();
        is_autocreate_ = autocreate_check.is_on();
        is_prebuilt_ = prebuilt_check.is_on();
        is_reinforceable_ = reinforce_check.is_on();

        recruit_priority_ = base::ParseIntegerOr<int>(priority_edit.text(), 0);
        // The fields take three digits; the team type stores a byte.
        set_initial_count(base::ParseIntegerOr<int>(initial_edit.text(), 0));
        set_max_teams(base::ParseIntegerOr<int>(max_edit.text(), 0));
        house_ = static_cast<HousesType>(house_drop.Current_Index());
        trigger_ = nullptr;
        if (trigger_drop.Current_Index() > 0) {
          trigger_ = TheObjectHeaps().trigger_type().ActiveAt(
              trigger_drop.Current_Index() - 1);
        }

        mission_count_ = script_list.Count();
        for (int index = 0; index < mission_count_; index++) {
          base::At(missions_, index) = *script_list.at(index);
        }

        // Text that names no waypoint of the scenario - letters past the last
        // one, or a letter and a space, which comes out negative - is none.
        set_origin(WaypointFromLetters(origin_edit.text()));
        return true;

      // Cancel: leave the team type as it was.
      case engine::window::ButtonKey(kButtonCancel):
        ClearMembers();
        for (const TeamMember& member : saved_members) {
          AddMember(member);
        }
        return false;

      // Unrecognized events are ignored. If any button related event is
      // detected, then collapse any drop down list boxes. This keeps the
      // dialog box clean.
      default:
        if (input & KN_BUTTON) {
          house_drop.Collapse();
          mission_drop.Collapse();
          trigger_drop.Collapse();
          redraw = true;
        }
        break;
    }

    // Record the last dialog control touched so that a double click
    // can be detected.
    if (input & KN_BUTTON) {
      last_control = ButtonId(input);
    }
  }
}

}  // namespace ra
