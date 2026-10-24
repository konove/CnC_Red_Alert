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

// Reading and writing scenarios, and the code that runs between missions:
// starting one, winning, losing, drawing and restarting, the briefing box,
// and the multiplayer setup of houses and starting units.

#include "ra/ai/scenario.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/enum_array.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/pooled.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/disk_file.h"
#include "engine/file/file_access.h"
#include "engine/file/game_file.h"
#include "engine/file/ini_file.h"
#include "engine/file/mix_archive.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/carryover.h"
#include "ra/ai/prebuilt_base.h"
#include "ra/ai/team.h"
#include "ra/ai/team_type.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/assets/audio.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/theme.h"
#include "ra/core/config.h"
#include "ra/core/const.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/random_pick.h"
#include "ra/core/special_flags.h"
#include "ra/data/ini_types.h"
#include "ra/data/mission_id.h"
#include "ra/data/rules.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/editor/mapedit.h"
#include "ra/map/logic.h"
#include "ra/map/world.h"
#include "ra/net/mplayer.h"
#include "ra/net/session.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/anim.h"
#include "ra/objects/building.h"
#include "ra/objects/bullet.h"
#include "ra/objects/cell.h"
#include "ra/objects/factory.h"
#include "ra/objects/house.h"
#include "ra/objects/infantry.h"
#include "ra/objects/object.h"
#include "ra/objects/overlay.h"
#include "ra/objects/smudge.h"
#include "ra/objects/techno.h"
#include "ra/objects/template.h"
#include "ra/objects/terrain.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/objects/weapon.h"
#include "ra/screens/credits_roll.h"
#include "ra/screens/goptions.h"
#include "ra/screens/mapsel.h"
#include "ra/screens/movie.h"
#include "ra/screens/score.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/startup.h"
#include "ra/startup/startup_options.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/msgbox.h"
#include "ra/ui/msglist.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;

// Removes the computer houses beyond the number of computer players the game
// was set up with, and everything they own.
static void RemoveUnusedComputerHouses();

// Gives every multiplayer house its starting position and units, and an MCV
// when bases are on. The units come from tables by tech level, the Allied or
// the Soviet list by the side the house acts like. `official` keeps the start
// positions to the first four waypoints when there are four players or fewer;
// an unofficial map picks among the first eight.
static void CreateStartingUnits(bool is_official_map);

// Returns `cell` moved by up to `maxdist` cells at random along each axis,
// kept on the map. Draws from the synchronized random number generator.
static Cell ScatterWithinMap(Cell cell, int max_distance);

// Returns `cell` moved `dist` cells towards `facing`, kept on the map.
static Cell MoveWithinMap(Cell cell, game::Facing facing, int distance);

// Adds every living object of `heap` that is on the map to the carryover list.
template <class T>
static void RecordCarryover(const game::ObjectHeap<T>& heap) {
  for (int index = 0; index < heap.Count(); index++) {
    const T* object = heap.ActiveAt(index);
    if (object != nullptr && !object->IsInLimbo && object->Strength > 0) {
      TheWorld().carryover().emplace_back(*object);
    }
  }
}

// Keeps the win, loss or draw announcement up for three seconds, or until
// the speech playing over it finishes.
static engine::platform::Countdown<engine::platform::SystemTickSource>
    announcement_timer;

// The tech level each multiplayer build level (the lobby's 1..10) gives a
// house; the two are not the same scale.
static constexpr std::array<int, 11> kBuildLevelTech = {
    2, 2,  // Tech level 0 and 1 are the same (tech 0 is never used).
    4, 5, 7, 8, 9, 10, 11, 12, 13};

ScenarioClass::ScenarioClass()
    :

      MissionTimer(0),
      // Not seeded from the rules: Scen is built before Game installs them,
      // and ClearScenario() zeroes this at the start of every scenario
      // anyway. LogicClass::AI() refills it from Rule.ShroudRate.
      ShroudTimer(0),

      CarryOverPercent(0),
#define AUTOSONAR_PERIOD (int64_t{kTicksPerSecond} * 40)
      FadeTimer(0),
      AutoSonarTimer(AUTOSONAR_PERIOD) {
  for (int index = 0; index < std::ssize(Waypoint); index++) {
    base::At(Waypoint, index) = Cell::None();
  }
  base::SafeCopy(Description, "");
  base::SafeCopy(ScenarioName, "");
  base::SafeCopy(BriefingText, "");
  base::FillBytes(base::ObjectBytes(GlobalFlags), '\0', sizeof(GlobalFlags));
  base::FillBytes(base::ObjectBytes(Views), '\0', sizeof(Views));
}

void ScenarioClass::StartGrayFade() {
  IsFadingBW = true;
  IsFadingColor = false;
  FadeTimer.Set(kGrayFadeTime);
}

// The saturation follows the timer: down to grey as the black-and-white fade
// runs out, then back up as the colour fade does. The last frame of each
// fade still draws, at the end value, before the flag clears.
void ScenarioClass::UpdateGrayFade() {
  if (IsFadingColor) {
    if (FadeTimer.IsFinished()) {
      IsFadingColor = false;
    }
    const Fixed saturation =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(kGrayFadeTime - FadeTimer.Remaining()),
              static_cast<int>(kGrayFadeTime));
    TheOptions().ShowPalette(saturation);
  }
  if (IsFadingBW) {
    if (FadeTimer.IsFinished()) {
      IsFadingBW = false;
    }
    const Fixed saturation =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(FadeTimer.Remaining()), kGrayFadeTime);
    TheOptions().ShowPalette(saturation);
    // Grey reached: turn round and fade back to colour.
    if (!IsFadingBW) {
      IsFadingColor = true;
      FadeTimer.Set(kGrayFadeTime);
    }
  }
}

bool ScenarioClass::SetGlobal(int global, bool value) {
  if (global >= 0 && global < std::ssize(GlobalFlags)) {
    const bool previous = base::At(GlobalFlags, global);
    if (previous != value) {
      base::At(GlobalFlags, global) = value;
      IsGlobalChanged = true;

      // A trigger that waits on this global usually pairs it with an
      // elapsed-time event: rearm that other event, so its time counts from
      // the change.
      for (int index = 0; index < TheObjectHeaps().trigger().Count(); index++) {
        TriggerInstance* trigger = TheObjectHeaps().trigger().ActiveAt(index);
        if ((trigger->type()->event1.type() == TriggerEventType::kGlobalSet ||
             trigger->type()->event1.type() ==
                 TriggerEventType::kGlobalClear) &&
            trigger->type()->event1.value() == global) {
          trigger->RearmEvent2();
        }
        if ((trigger->type()->event2.type() == TriggerEventType::kGlobalSet ||
             trigger->type()->event2.type() ==
                 TriggerEventType::kGlobalClear) &&
            trigger->type()->event2.value() == global) {
          trigger->RearmEvent1();
        }
      }
    }
    return previous;
  }
  return false;
}

bool StartScenario(const std::string_view name, bool briefing) {
  TheTheme().Stop();
  TheWorld().is_tanya_dead() = TheWorld().save_tanya();
  if (!LoadScenario(name)) {
    return false;
  }

  // LoadScenario() has made sure the scenario's CD is in; from here on any
  // CD will do.
  TheGameState().required_cd() = -1;
  TheTheme().Stop();

  if (briefing) {
    game::TheMouse().Hide();
    TheScreen().visible_page().view().Clear();
    game::TheMouse().Show();
    Play_Movie(TheScenario().IntroMovie);
    Play_Movie(TheScenario().BriefMovie);
  }

  // Without a briefing movie (none named, or its file missing), the briefing
  // text stands in for it.
  // Not in a -QUITFRAME run: nobody is there to read the mission and press
  // OK, and the run would wait at the box until it was killed.
  if (TheSession().Type == GAME_NORMAL &&
      TheStartupOptions().quit_at_frame < 0 &&
      (TheScenario().BriefMovie == VQ_NONE ||
       !GameFileExists(
           absl::StrCat(VQName.at(TheScenario().BriefMovie), ".VQA")))) {
    // A movie may have hidden the mouse; the box needs it.
    game::TheMouse().ForceShow();
    RestateMission();
  }

  if (briefing) {
    game::TheMouse().Hide();
    TheScreen().visible_page().view().Clear();
    game::TheMouse().Show();
    Play_Movie(TheScenario().ActionMovie, TheScenario().TransitTheme);
  }

  if (TheScenario().TransitTheme == THEME_NONE) {
    TheTheme().Queue_Song(magic_enum::enum_values<ThemeType>().front());
  }

  // Apply the options now that LoadScenario() has set up the palette they
  // adjust.
  TheOptions().Set();

  return true;
}

// The INI read and DeriveScenarioState() run with ScenarioInit raised, which
// tells
// the object code that it is placing a scenario rather than playing one.
bool LoadScenario(const std::string_view name) {
  ClearScenario();
  TheWorld().scenario_init()++;
  if (ReadScenarioIni(name)) {
    // An Aftermath multiplayer game plays by MPLAYER.INI's rules on top of the
    // scenario's, and that file is on the Aftermath CD.
    bool read_mplayer_rules = false;
    switch (TheSession().Type) {
      case GAME_NORMAL:
        read_mplayer_rules = false;
        break;
      case GAME_SKIRMISH:
      case GAME_INTERNET:
      case GameType::GAME_MODEM:
      case GameType::GAME_NULL_MODEM:
      case GameType::GAME_IPX:
      default:
        read_mplayer_rules = TheSession().IsAftermath;
        break;
    }
    if (read_mplayer_rules) {
      // CD index 3 is the Aftermath CD; index 5 is the DVD, which holds
      // everything.
      const int cd_index =
          Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60);
      if ((!Using_DVD() || cd_index != 5) && cd_index != 3) {
        ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
        TheGameState().required_cd() = 3;
        if (!Force_CD_Available(TheGameState().required_cd())) {
          EmergencyExit(EXIT_FAILURE);
        }
      }
      engine::file::IniFile ini;
      if (const auto rules_file = OpenGameFile("MPLAYER.INI");
          rules_file && ini.Load(*rules_file)) {
        TheRules().General(ini);
        TheRules().Recharge(ini);
        TheRules().AI(ini);
        TheRules().Powerups(ini);
        TheRules().Land_Types(ini);
        RulesClass::Themes(ini);
        TheRules().IQ(ini);
        TheRules().Objects(ini);
        TheRules().Difficulty(ini);
      }
    }
    DeriveScenarioState();
  } else {
    ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
    game::TheMouse().Show();
    WWMessageBox().Process(TXT_UNABLE_READ_SCENARIO);
    game::TheMouse().Hide();
    // Left raised, the rest of the session would play as if a scenario were
    // being placed: TeamType would ignore its team limit, for one.
    TheWorld().scenario_init()--;
    return false;
  }
  TheWorld().scenario_init()--;
  return true;
}

void DeriveScenarioState() {
  TheWorld().scenario_init()++;

  for (int index = 0; index < TheObjectHeaps().building().Count(); index++) {
    TheObjectHeaps().building().ActiveAt(index)->Update_Buildables();
  }

  TheMap().Flag_To_Redraw(true);

  // Reset the movement zones according to the terrain passability.
  TheMap().Zone_Reset(kZoneFlagAll);

  // Start every bookmark at the home waypoint, and the view left of it so
  // the sidebar, which starts open, does not cover the map's right edge.
  if (!TheDebugState().map_editor_active()) {
    TheMap().Activate(1);
    base::At(TheScenario().Views, 0) = base::At(TheScenario().Views, 1) =
        base::At(TheScenario().Views, 2) = base::At(TheScenario().Views, 3) =
            base::At(TheScenario().Waypoint, ScenarioClass::kHomeWaypoint);
    TheMap().Set_Tactical_Position(
        base::At(TheScenario().Waypoint, ScenarioClass::kHomeWaypoint)
            .Offset(-(MAP_CELL_W * 8) - 10)
            .Center());
  }

  // Distribute the triggers to the working lists of what they attach to.
  for (int index = 0; index < TheObjectHeaps().trigger_type().Count();
       index++) {
    TriggerType* trigger_type = TheObjectHeaps().trigger_type().ActiveAt(index);

    DCHECK(trigger_type != nullptr);

    if (base::Any(trigger_type->AttachesTo() & TriggerAttachment::kMap)) {
      TheWorld().map_triggers().push_back(FindOrMakeTrigger(trigger_type));
    }
    if (base::Any(trigger_type->AttachesTo() & TriggerAttachment::kGeneral)) {
      TheWorld().logic_triggers().push_back(FindOrMakeTrigger(trigger_type));
    }
    if (base::Any(trigger_type->AttachesTo() & TriggerAttachment::kHouse)) {
      TheWorld()
          .house_triggers()
          .at(trigger_type->house)
          .push_back(FindOrMakeTrigger(trigger_type));
    }
  }

  TheWorld().scenario_init()--;

  // Reveal the ring of cells just outside the playable map, so its edge
  // shows no wall of shroud.
  for (int x = TheMap().MapCellX - 1;
       x < TheMap().MapCellX + TheMap().MapCellWidth + 1; x++) {
    TheMap().at(Cell::FromXY(x, TheMap().MapCellY - 1)).IsVisible =
        TheMap().at(Cell::FromXY(x, TheMap().MapCellY - 1)).IsMapped = true;

    TheMap()
        .at(Cell::FromXY(x, TheMap().MapCellY + TheMap().MapCellHeight))
        .IsVisible =
        TheMap()
            .at(Cell::FromXY(x, TheMap().MapCellY + TheMap().MapCellHeight))
            .IsMapped = true;
  }
  for (int y = TheMap().MapCellY;
       y < TheMap().MapCellY + TheMap().MapCellHeight; y++) {
    TheMap().at(Cell::FromXY(TheMap().MapCellX - 1, y)).IsVisible =
        TheMap().at(Cell::FromXY(TheMap().MapCellX - 1, y)).IsMapped = true;
    TheMap()
        .at(Cell::FromXY(TheMap().MapCellX + TheMap().MapCellWidth, y))
        .IsVisible =
        TheMap()
            .at(Cell::FromXY(TheMap().MapCellX + TheMap().MapCellWidth, y))
            .IsMapped = true;
  }

  // Recreate the objects an earlier scenario carried over.
  if (TheScenario().IsToInherit) {
    for (const auto& object : TheWorld().carryover()) {
      object.Recreate();
    }
  }

  // A house cannot win while any of its "allow win" actions has yet to fire,
  // so count them per house. The second action only runs when the trigger
  // has more than one (action control other than MULTI_ONLY).
  for (int index = 0; index < TheObjectHeaps().trigger_type().Count();
       index++) {
    const TriggerType* trigger_type =
        TheObjectHeaps().trigger_type().ActiveAt(index);
    if (trigger_type->action1->type() == TriggerActionType::kAllowWin ||
        (trigger_type->action_control != MULTI_ONLY &&
         trigger_type->action2->type() == TriggerActionType::kAllowWin)) {
      HouseClass::As_Pointer(trigger_type->house)->Blockage++;
    }
  }

  // Fill the silos from the starting money, if the scenario asks for it.
  // TODO: behaviour - this takes the silos' whole free capacity out of the
  // credits however few there are, so a house with less money than storage
  // starts in debt.
  if (TheScenario().IsMoneyTiberium) {
    for (const HousesType house_id : magic_enum::enum_values<HousesType>()) {
      HouseClass* house = HouseClass::As_Pointer(house_id);
      if (house != nullptr) {
        const int ore_to_move =
            static_cast<int>(house->Capacity - house->Tiberium);
        house->Credits -= ore_to_move;
        house->Tiberium += ore_to_move;
      }
    }
  }

  // Count all non-destroyed bridges on the map.
  TheScenario().BridgeCount = TheMap().Intact_Bridge_Count();

  MapEditClass::All_To_Look(true);
}

void RebuildAfterLoad(const bool is_multiplayer) {
  if (!is_multiplayer) {
    TheMap().Overpass();
  }
  TheScenario().BridgeCount = TheMap().Intact_Bridge_Count();
  TheMap().Zone_Reset(kZoneFlagAll);
}

void ClearScenario() {
  TheScenario().MissionTimer.Set(0);
  TheScenario().MissionTimer.Stop();
  TheScenario().ElapsedTime.Reset();
  TheScenario().ShroudTimer.Set(0);
  TheScenario().IntroMovie = VQ_NONE;
  TheScenario().BriefMovie = VQ_NONE;
  TheScenario().WinMovie = VQ_NONE;
  TheScenario().LoseMovie = VQ_NONE;
  TheScenario().ActionMovie = VQ_NONE;
  TheScenario().IsNoSpyPlane = false;
  TheScenario().IsTanyaEvac = false;
  TheScenario().IsEndOfGame = false;
  TheScenario().IsInheritTimer = false;
  TheScenario().IsToCarryOver = false;
  TheScenario().IsSkipScore = false;
  TheScenario().IsOneTimeOnly = false;
  TheScenario().IsTruckCrate = false;
  TheScenario().IsMoneyTiberium = false;
  TheScenario().IsNoMapSel = false;
  TheScenario().CarryOverCap = 0;
  TheScenario().CarryOverPercent = Fixed(0);
  TheScenario().TransitTheme = THEME_NONE;
  TheScenario().Percent = 0;

  base::FillBytes(base::ObjectBytes(TheScenario().GlobalFlags), 0,
                  sizeof(TheScenario().GlobalFlags));

  TheWorld().map_triggers().clear();
  TheWorld().logic_triggers().clear();

  for (const HousesType house : magic_enum::enum_values<HousesType>()) {
    TheWorld().house_triggers().at(house).clear();
  }

  // Of the map's Init routines only Init_Clear(), which clears the cells: the
  // full one needs the theater, which is not known yet, and would reload the
  // theater's MIX files. Reading the map's INI runs the full one.
  TheMap().Init_Clear();
  TheWorld().score().Init();
  TheWorld().logic().Init();

  HouseClass::Init();
  ObjectClass::Init();
  TeamType::FreeAll();
  TeamInstance::FreeAll();
  TriggerInstance::FreeAll();
  TriggerType::DestroyAll();
  AircraftClass::Init();
  AnimClass::Init();
  BuildingClass::Init();
  BulletClass::Init();
  InfantryClass::Init();
  OverlayClass::Init();
  SmudgeClass::Init();
  TemplateClass::Init();
  TerrainClass::Init();
  UnitClass::Init();
  VesselClass::Init();

  FactoryClass::Init();

  TheWorld().base().Clear();

  TheWorld().current_object().clear();

  for (Cell& waypoint : TheScenario().Waypoint) {
    waypoint = Cell::None();
  }

  // For endgame auto-sonar pulse.
  TheWorld().auto_sonar_pulse() = false;

  // Stalemate games.
  TheScenario().bLocalProposesDraw = false;
  TheScenario().bOtherProposesDraw = false;
}

void EndInVictory() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();
  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int center_x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);

  // Announce the win, unless this campaign mission skips the score (the ant
  // missions announce it anyway).
  if (TheSession().Type != GAME_NORMAL || !TheScenario().IsSkipScore ||
      TheWorld().ants_enabled()) {
    PixelView& view = TheScreen().visible_view();
    TheMap().Flag_To_Redraw(true);
    TheMap().Render();
    TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                       game::kTransparentBlack, FontType::kVcr,
                       TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
        .Print(TXT_SCENARIO_WON, {center_x, 180});
    announcement_timer.Set(int64_t{kTimerSecond} * 3);
    // Let whatever is being said finish before the announcement.
    while (IsSpeaking()) {
    }
    Speak(VOX_ACCOMPLISHED);
    while (announcement_timer.HasTimeLeft() || IsSpeaking()) {
      ServiceRealTime();
    }
  }

  // A multiplayer game ends here, with its score.
  if (TheSession().Type != GAME_NORMAL) {
    if (!TheSession().Play) {
      TheSession().GamesPlayed++;
      Multi_Score_Presentation();
      TheSession().CurGame++;
      if (TheSession().CurGame >= MAX_MULTI_GAMES) {
        TheSession().CurGame = MAX_MULTI_GAMES - 1;
      }
    }
    TheGameState().active() = false;
    game::TheMouse().Show();
    return;
  }

  game::TheMouse().Hide();
  TheScreen().visible_page().view().Clear();
  game::TheMouse().Show();
  Play_Movie(TheScenario().WinMovie);

  game::TheKeyboard().Clear();

  TheWorld().save_tanya() = TheWorld().is_tanya_dead();
  TheScenario().CarryOverTimer =
      static_cast<int>(TheScenario().MissionTimer.Remaining());

  // A recording being played back has no ending screens.
  if (!TheSession().Play) {
    game::TheKeyboard().Clear();
    if (!TheScenario().IsSkipScore) {
      TheWorld().score().Presentation();
    }

    if (TheScenario().IsOneTimeOnly) {
      TheGameState().active() = false;
      game::TheMouse().Show();
      TheWorld().ants_enabled() = false;
      return;
    }

    // The side's last mission: its ending, the credits, and back to the menu.
    if (TheScenario().IsEndOfGame) {
      if (ThePlayer()->ActLike == HOUSE_USSR) {
        Play_Movie(VQ_SOVFINAL);
      } else {
        Play_Movie(VQ_ALLYEND);
      }
      ShowCredits();
      TheGameState().active() = false;
      game::TheMouse().Show();
      TheWorld().ants_enabled() = false;
      return;
    }

    // Pick the next mission. Allied mission 10 is played in two halves: its
    // A map sets SkipMapSelect, so winning it goes on to its own B map rather
    // than to scenario 11.
    if (TheWorld().ants_enabled()) {
      // The ant campaign has neither a mission map nor variants.
      TheScenario().AdvanceToNextScenario();
    } else if (TheScenario().IsNoMapSel) {
      TheScenario().SetScenarioVariant(SCEN_VAR_B);
    } else {
      TheScenario().AdvanceToNextScenario(ChooseMissionVariant());
    }

    game::TheKeyboard().Clear();
  }

  TheScenario().CarryOverMoney = static_cast<int>(ThePlayer()->Credits);

  // Record the scenario's objects for a later scenario to recreate.
  if (TheScenario().IsToCarryOver) {
    // Only one list is kept, so this scenario's replaces any earlier one.
    TheWorld().carryover().clear();
    RecordCarryover(TheObjectHeaps().building());
    RecordCarryover(TheObjectHeaps().unit());
    RecordCarryover(TheObjectHeaps().infantry());
    RecordCarryover(TheObjectHeaps().vessel());
  }

  // ScenarioName now names the next scenario.
  StartScenario(TheScenario().ScenarioName);

  // Reading the scenario stopped the mission timer; restart it from this
  // mission's if the new one inherits it.
  if (TheScenario().IsInheritTimer) {
    TheScenario().MissionTimer.Set(TheScenario().CarryOverTimer);
    TheScenario().MissionTimer.Start();
  }

  TheMap().Render();
  ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
  game::TheMouse().Show();
}

void EndInDefeat() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();

  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int center_x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);

  // Announce the loss.
  PixelView& view = TheScreen().visible_view();
  TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                     game::kTransparentBlack, FontType::kVcr,
                     TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
      .Print(TXT_SCENARIO_LOST, {center_x, 180});
  announcement_timer.Set(int64_t{kTimerSecond} * 3);
  // Let whatever is being said finish before the announcement.
  while (IsSpeaking()) {
  }
  Speak(VOX_FAIL);
  while (announcement_timer.HasTimeLeft() || IsSpeaking()) {
    ServiceRealTime();
  }

  // A multiplayer game ends here, with its score.
  if (TheSession().Type != GAME_NORMAL) {
    if (!TheSession().Play) {
      TheSession().GamesPlayed++;
      Multi_Score_Presentation();
      TheSession().CurGame++;
      if (TheSession().CurGame >= MAX_MULTI_GAMES) {
        TheSession().CurGame = MAX_MULTI_GAMES - 1;
      }
    }
    TheGameState().active() = false;
    game::TheMouse().Show();
    return;
  }

  game::TheMouse().Hide();
  TheScreen().visible_page().view().Clear();
  game::TheMouse().Show();
  DLOG(INFO) << "Trying to play lose movie";
  Play_Movie(TheScenario().LoseMovie);

  // Offer to play the same scenario again ("Yes" is the first button, so
  // Process() returns 0 for it). A recording being played back just ends.
  ThePalettes().game_palette().Set();
  game::TheMouse().Show();
  if (!TheSession().Play &&
      !WWMessageBox().Process(TXT_TO_REPLAY, TXT_YES, TXT_NO)) {
    game::TheMouse().Hide();
    game::TheKeyboard().Clear();
    StartScenario(TheScenario().ScenarioName, false);

    // Start the mission timer from the value carried into this scenario.
    if (TheScenario().IsInheritTimer) {
      TheScenario().MissionTimer.Set(TheScenario().CarryOverTimer);
      TheScenario().MissionTimer.Start();
    }

    TheMap().Render();
  } else {
    game::TheMouse().Hide();
    TheGameState().active() = false;
  }

  ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
  game::TheMouse().Show();
}

// Follows EndInVictory() and EndInDefeat(); only a multiplayer game can end in
// a draw.
void EndInDraw() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();

  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int center_x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);

  // Announce the draw.
  PixelView& view = TheScreen().visible_view();
  TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                     game::kTransparentBlack, FontType::kVcr,
                     TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
      .Print(TXT_WOL_DRAW, {center_x, 180});
  announcement_timer.Set(int64_t{kTimerSecond} * 3);
  // Let whatever is being said finish before the announcement.
  while (IsSpeaking()) {
  }
  Speak(VOX_CONTROL_EXIT);
  while (announcement_timer.HasTimeLeft() || IsSpeaking()) {
    ServiceRealTime();
  }

  // Score the game, unless a recording is being played back, and end it.
  if (!TheSession().Play) {
    TheSession().GamesPlayed++;
    Multi_Score_Presentation();
    TheSession().CurGame++;
    if (TheSession().CurGame >= MAX_MULTI_GAMES) {
      TheSession().CurGame = MAX_MULTI_GAMES - 1;
    }
  }
  TheGameState().active() = false;
  game::TheMouse().Show();
}

void RestartMission() {
  // Started before the restart, so the time spent loading counts towards it.
  engine::platform::Countdown<engine::platform::SystemTickSource> message_timer;
  message_timer.Set(int64_t{kTicksPerSecond} * 4);
  TheTheme().Queue_Song(THEME_QUIET);

  WWMessageBox().Process(TXT_RESTARTING, TXT_NONE);

  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheKeyboard().Clear();
  StartScenario(TheScenario().ScenarioName, false);

  // Start the mission timer from the value carried into this scenario.
  if (TheScenario().IsInheritTimer) {
    TheScenario().MissionTimer.Set(TheScenario().CarryOverTimer);
    TheScenario().MissionTimer.Start();
  }

  // Keep the "restarting" message up for at least four seconds.
  while (message_timer.HasTimeLeft()) {
    ServiceRealTime();
  }
  game::TheKeyboard().Clear();

  TheMap().Render();
}

BriefingAction RestateMission() {
  if (std::string_view(TheScenario().ScenarioName).empty() ||
      std::string_view(TheScenario().BriefingText).empty()) {
    return BriefingAction::kResume;
  }

  // Check if briefing video is available.
  bool has_video = false;
  if (TheScenario().BriefMovie != VQ_NONE) {
    const auto video_filename =
        std::string(VQName.at(TheScenario().BriefMovie)) + ".VQA";
    has_video = GameFileExists(video_filename);
  }

  // Choose buttons based on video availability.
  const int resume_text_id = has_video ? TXT_RESUME_MISSION : TXT_OK;
  const int video_text_id = has_video ? TXT_VIDEO : TXT_NONE;

  // Display mission briefing.
  const int clicked = ShowBriefingMessageBox(TheScenario().BriefingText,
                                             resume_text_id, video_text_id);
  if (clicked == video_text_id && has_video) {
    return BriefingAction::kPlayVideo;
  }

  return BriefingAction::kResume;
}

// The briefing box's button ids. A click comes back from the gadget list as
// the id with kBriefingButtonFlag set.
static constexpr int kLeftButton = 1;
static constexpr int kRightButton = 2;
static constexpr int kMoreButton = 3;
static constexpr uint32_t kBriefingButtonFlag =
    0x8000;  // Set in a pressed button's key.

// Maximum characters to display per page of briefing text.
static constexpr size_t kMaxCharsPerPage = 512;

// "MORE" sits between the left and the right button. The box types the page out
// a character at a time, with a click and a short pause at each line break,
// then waits for a button.
int ShowBriefingMessageBox(std::string_view text, int left_text_id,
                           int right_text_id, bool fade_to_black) {
  if (fade_to_black) {
    ThePalettes().black_palette().Set(kFadePaletteMedium, ServiceRealTime);
  }

  // 1 for the left button, 0 for the right one, 2 for "MORE".
  int choice = 0;

  // Track which text ID each button position represents after shifting.
  int left_result_id = left_text_id;
  const int right_result_id = right_text_id;
  int selection = 0;
  // The buttons in their left-to-right order, which the arrow keys walk, and
  // the id of each.
  std::array<game::TextButton*, 3> buttons{};
  bool buttons_need_drawing = true;
  // 0, which no button has, where there is no button.
  std::array<int, 3> button_ids{};
  // Which button says "MORE": 3 ("MORE" itself), or 1 once the text has moved
  // to the right button; one more than its `choice`.
  int more_button_number = 3;

  // A button with an empty text is not shown.
  std::string_view left_text = TextString(left_text_id);
  std::string_view right_text = TextString(right_text_id);
  std::string_view more_text = [] {
    if (config::kIsFrench) {
      return "SUITE";
    }
    if (config::kIsGerman) {
      return "MEHR";
    }
    return "MORE";
  }();

  const auto line_break_sound = MixArchive::RetrieveData("BRIEFING.AUD");

  Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_TYPE));

  // If the message fits on one page, hide the "MORE" button.
  if (text.size() < kMaxCharsPerPage) {
    more_text = {};
  }

  // With no text for the left button, the right button's text moves to it.
  if (left_text.empty()) {
    left_text = right_text;
    right_text = {};
    left_result_id = right_text_id;  // The left button now shows its text.
  }

  // With no text for the right button, the "MORE" text moves to it, and so
  // does the "more" role.
  if (right_text.empty() && !more_text.empty()) {
    right_text = more_text;
    more_text = {};
    more_button_number = 1;
  }

  PixelView& view = TheScreen().visible_view();
  // The buttons and the page of text are both laid out in this font.
  const FontStyle font =
      TextFontStyle(FontType::k6PointGradient, TPF_USE_GRAD_PAL);
  // Size the buttons and note each one's first letter, its hotkey. All the
  // buttons are as wide as the widest, and at least 80 pixels.
  char left_hotkey = '\0';
  char right_hotkey = '\0';
  char more_hotkey = '\0';
  int button_width = 0;
  int button_height = 0;
  int button_count = 0;
  if (!left_text.empty()) {
    left_hotkey = static_cast<char>(toupper(left_text.front()));

    button_height = FontLineHeight(font) + 2;
    button_width = std::max(StringPixelWidth(font, left_text) + 8, 80);
    if (!right_text.empty()) {
      button_count = 2;
      right_hotkey = static_cast<char>(toupper(right_text.front()));
      button_width =
          std::max(StringPixelWidth(font, right_text) + 8, button_width);

      if (!more_text.empty()) {
        button_count = 3;
        more_hotkey = static_cast<char>(toupper(more_text.front()));
        button_width =
            std::max(StringPixelWidth(font, more_text) + 8, button_width);
      }

    } else {
      button_count = 1;
    }
  }

  // Determine the portion of text to display on this page.
  // If text is longer than one page, truncate at the last space.
  std::string_view page_text = text.substr(0, kMaxCharsPerPage - 1);
  if (page_text.size() < text.size()) {
    const size_t last_space = page_text.rfind(' ');
    if (last_space != std::string_view::npos) {
      page_text = page_text.substr(0, last_space);
    }
  }

  // A copy for Format_Window_String() to break into lines.
  std::string page(page_text);
  int box_width = 0;
  int box_height = 0;
  Format_Window_String(font, page, 300, box_width, box_height);
  // Room for the margins, and for the row of buttons when there is one.
  box_height += button_count == 0 ? 30 : 60;

  const int box_x = (view.width() - box_width) / 2;
  const int box_y = (view.height() - box_height) / 2;

  // Build all three buttons; only the ones with a text join the list. A lone
  // left button is centred.
  game::TextButton left_button(
      kUiSkin, kLeftButton, left_text, kButtonFont, kButtonFlags,
      base::Point{
          box_x + (button_count == 1 ? (box_width - button_width) / 2 : 10),
          box_y + box_height - (button_height + 5)},
      button_width);

  game::TextButton right_button(
      kUiSkin, kRightButton, right_text, kButtonFont, kButtonFlags,
      base::Point{box_x + box_width - (button_width + 10),
                  box_y + box_height - (button_height + 5)},
      button_width);

  game::TextButton more_button(
      kUiSkin, kMoreButton, more_text, kButtonFont, kButtonFlags,
      base::Point{0, box_y + box_height - (button_height + 5)});
  more_button.SetPosition(base::Point{
      box_x + ((box_width - more_button.width()) / 2), more_button.y()});

  game::GadgetList gadgets;
  // The highlighted button, as an index into `buttons`.
  int highlighted = 0;

  // Add the buttons left to right; the first one starts highlighted.
  if (button_count) {
    gadgets.Add(left_button);
    buttons.at(0) = &left_button;
    button_ids.at(0) = kLeftButton;
    if (button_count > 2) {
      buttons.at(1) = &more_button;
      button_ids.at(1) = kMoreButton;
      gadgets.Add(right_button);
      gadgets.Add(more_button);
      buttons.at(2) = &right_button;
      button_ids.at(2) = kRightButton;
      buttons.at(base::ToSize(highlighted))->TurnOn();
    } else if (button_count == 2) {
      gadgets.Add(right_button);
      buttons.at(1) = &right_button;
      button_ids.at(1) = kRightButton;
      buttons.at(base::ToSize(highlighted))->TurnOn();
    }
  }

  // Draw the paper background, the Soviet or the Allied one, and fade to its
  // palette.
  game::TheMouse().Hide();

  PaletteClass paper_palette;
  const char* paper_file = "SOVPAPER.PCX";
  if (!IsSovietHouse(ThePlayer()->Class->House)) {
    paper_file = "ALIPAPER.PCX";
  }
  engine::gfx::DrawPcxFile(paper_file, TheScreen().hidden_view(),
                           paper_palette);
  TheScreen().hidden_view().BlitTo(TheScreen().visible_view());

  // Maps the font's sixteen colours onto the paper palette's ink.
  static constexpr std::array<uint8_t, 16> kPaperInkColors = {
      0, 1, 12, 13, 4, 5, 6, 7, 8, 9, 10, 255, 252, 253, 14, 248};
  paper_palette.Set(kFadePaletteMedium, ServiceRealTime);

  game::TheKeyboard().Clear();

  // The text types out in the font the button constructors above selected
  // last (each measures itself in kButtonFont), recoloured through
  // kPaperInkColors.
  // That is not the style the page was wrapped in: it sets letters a pixel
  // closer and lines two pixels closer.
  FontStyle typing_font = TextFontStyle(kButtonFont, kButtonFlags);
  std::ranges::copy(kPaperInkColors, typing_font.palette.begin());
  int cursor_x = box_x + 20;
  int cursor_y = box_y + 25;
  // Type the page out. '\r' is a break Format_Window_String() made and '@'
  // one the author wrote; character 20 is Westwood's space-tab code, which is
  // not drawn. A key press stops the pauses at the line breaks. A page can
  // be empty: one cut just before the message's last character, a space.
  for (const char& ch : page) {
    if (ch == '\r' || ch == '@') {
      cursor_x = box_x + 20;
      cursor_y += FontLineHeight(typing_font);

    } else {
      if (ch != 20) {
        TheScreen().visible_view().Print(
            typing_font, std::string_view(&ch, 1), cursor_x, cursor_y,
            game::kTransparentBlack, game::kTransparentBlack);
        cursor_x += CharPixelWidth(typing_font, ch);
      }
    }
    if (ch == '\r' || ch == '@') {
      engine::audio::TheAudio().Play(line_break_sound, 255,
                                     TheOptions().Normalize_Volume(135));
      engine::platform::Countdown<engine::platform::SystemTickSource>
          pause_timer;
      pause_timer.Set(5);
      do {
        ServiceRealTime();
      } while (!game::TheKeyboard().Peek() && pause_timer.HasTimeLeft());
    }
  }

  game::TheMouse().Show();
  game::TheKeyboard().Clear();

  if (!gadgets.empty()) {
    bool waiting = true;
    bool pressed = false;
    while (waiting) {
      if (buttons_need_drawing) {
        buttons_need_drawing = false;

        game::TheMouse().Hide();
        // Redraw the buttons.
        gadgets.DrawAll(view);
        game::TheMouse().Show();
      }

      // Invoke game callback.
      ServiceRealTime();

      // Fetch and process input.
      const engine::window::KeyNumber key = gadgets.Input(view).key;
      switch (static_cast<uint32_t>(key)) {
        case kBriefingButtonFlag | uint32_t{kLeftButton}:
          selection = button_ids.at(0);
          pressed = true;
          break;

        // With three buttons ESC is "MORE"; with fewer it selects 0, which
        // is no button, so it does nothing.
        case KN_ESC:
          if (button_count > 2) {
            selection = button_ids.at(1);
            pressed = true;
          } else {
            selection = button_ids.at(2);
            pressed = true;
          }
          break;

        case kBriefingButtonFlag | uint32_t{kRightButton}:
          selection = kRightButton;
          pressed = true;
          break;

        case kBriefingButtonFlag | uint32_t{kMoreButton}:
          selection = button_ids.at(1);
          pressed = true;
          break;

        case KN_LEFT:
          if (button_count > 1) {
            buttons.at(base::ToSize(highlighted))->TurnOff();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();

            highlighted--;
            if (highlighted < 0) {
              highlighted = button_count - 1;
            }

            buttons.at(base::ToSize(highlighted))->TurnOn();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (button_count > 1) {
            buttons.at(base::ToSize(highlighted))->TurnOff();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();

            highlighted++;
            if (highlighted > button_count - 1) {
              highlighted = 0;
            }

            buttons.at(base::ToSize(highlighted))->TurnOn();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();
          }
          break;

        // `buttons` runs left, "MORE", right when there are three, so the
        // highlighted button's id is not its position.
        case KN_RETURN:
          selection = button_ids.at(base::ToSize(highlighted));
          pressed = true;
          break;

        // A letter key presses the button whose text starts with it.
        default:
          if (!left_text.empty() &&
              left_hotkey ==
                  toupper(engine::window::KeyBuffer::ToAscii(KeyCode(key)))) {
            selection = kLeftButton;
            pressed = true;
          } else if (!right_text.empty() &&
                     right_hotkey == toupper(engine::window::KeyBuffer::ToAscii(
                                         KeyCode(key)))) {
            selection = kRightButton;
            pressed = true;
          } else if (!more_text.empty() &&
                     more_hotkey == toupper(engine::window::KeyBuffer::ToAscii(
                                        KeyCode(key)))) {
            selection = kMoreButton;
            pressed = true;
          }
          break;
      }

      if (pressed) {
        switch (selection) {
          case kLeftButton:
            choice = 1;
            waiting = false;
            break;

          case kRightButton:
            choice = 0;
            waiting = false;
            break;

          case kMoreButton:
            choice = 2;
            waiting = false;
            break;
          default:
            break;
        }

        pressed = false;
      }
    }
  } else {
    game::TheKeyboard().Clear();
  }

  // Handle MORE button - recurse to show next page (no fade on subsequent
  // pages). The next page starts after the space this one was cut at; a page
  // cut with no space in it has none to skip.
  if (choice == more_button_number - 1 && text.size() > page_text.size()) {
    const size_t next_page =
        page_text.size() + (text.at(page_text.size()) == ' ' ? 1 : 0);
    return ShowBriefingMessageBox(text.substr(next_page), left_text_id,
                                  right_text_id,
                                  /*fade_to_black=*/false);
  }

  // Restore the screen.
  game::TheMouse().Hide();
  // Now set the palette, depending on if we're going to show the video or
  // go back to the main menu.
  switch (choice) {
    case 0:
    case 1:
      ThePalettes().black_palette().Set(kFadePaletteMedium, ServiceRealTime);
      TheScreen().visible_view().Clear();
      break;
    default:
      break;
  }
  game::TheMouse().Show();

  Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE));

  // Convert internal button index to the text ID that was clicked.
  return choice == 1 ? left_result_id : right_result_id;
}

void ScenarioClass::SetScenarioName(int number, ScenarioPlayerType player,
                                    game::ScenarioDirType direction,
                                    ScenarioVarType variant) {
  Scenario = number;

  char side_letter = 0;       // character representing player type
  char direction_letter = 0;  // character representing direction type
  char variant_letter = 0;    // character representing variation type

  // The player's side is the house's file-name prefix.
  switch (player) {
    case SCEN_PLAYER_SPAIN:
      side_letter = HouseTypeClass::As_Reference(HOUSE_SPAIN).Prefix;
      break;

    case SCEN_PLAYER_GREECE:
      side_letter = HouseTypeClass::As_Reference(HOUSE_GREECE).Prefix;
      break;

    case SCEN_PLAYER_USSR:
      side_letter = HouseTypeClass::As_Reference(HOUSE_USSR).Prefix;
      break;

    case SCEN_PLAYER_JP:
      side_letter = HouseTypeClass::As_Reference(HOUSE_JP).Prefix;
      break;

    // Multi player scenario.
    case ScenarioPlayerType::SCEN_PLAYER_NONE:
    case ScenarioPlayerType::SCEN_PLAYER_2PLAYER:
    case ScenarioPlayerType::SCEN_PLAYER_MPLAYER:
    default:
      side_letter = HouseTypeClass::As_Reference(HOUSE_MULTI1).Prefix;
      break;
  }

  // The direction, east or west; SCEN_DIR_NONE picks one at random.
  switch (direction) {
    case game::SCEN_DIR_EAST:
      direction_letter = 'E';
      break;

    case game::SCEN_DIR_WEST:
      direction_letter = 'W';
      break;

    default:
    case game::SCEN_DIR_NONE:
      direction_letter = PercentChance(50) ? 'W' : 'E';
      break;
  }

  // The variant letter.
  if (variant == SCEN_VAR_NONE) {
    // Variants are numbered from A with no gaps, so count the files until
    // one is missing, then pick among those.
    int variant_count = 0;  // Variations A.. that exist, in order.
    for (const ScenarioVarType candidate :
         magic_enum::enum_values<ScenarioVarType>()) {
      if (candidate == SCEN_VAR_LOSE) {
        break;
      }
      if (!GameFileExists(absl::StrFormat("SC%c%02d%c%c.INI", side_letter,
                                          number, direction_letter,
                                          'A' + static_cast<int>(candidate)))) {
        break;
      }
      variant_count++;
    }

    if (variant_count == 0) {
      variant_letter = 'X';  // indicates an error
    } else {
      variant_letter =
          static_cast<char>('A' + RandomPick(0, variant_count - 1));
    }
  } else {
    switch (variant) {
      case SCEN_VAR_A:
        variant_letter = 'A';
        break;

      case SCEN_VAR_B:
        variant_letter = 'B';
        break;

      case SCEN_VAR_C:
        variant_letter = 'C';
        break;

      case SCEN_VAR_D:
        variant_letter = 'D';
        break;

      case ScenarioVarType::SCEN_VAR_NONE:
      case ScenarioVarType::SCEN_VAR_LOSE:
      default:
        variant_letter = 'L';
        break;
    }
  }

  // Two digits up to 99; from 100 the number is two base-36 characters,
  // the first always a letter, so the two forms cannot be mistaken.
  if (number < 100) {
    absl::SNPrintF(ScenarioName, sizeof(ScenarioName), "SC%c%02d%c%c.INI",
                   side_letter, number, direction_letter, variant_letter);
  } else {
    const char high_digit = static_cast<char>((number / 36) + 'A');
    char low_digit = static_cast<char>(number % 36);

    if (low_digit < 10) {
      low_digit += '0';
    } else {
      low_digit = static_cast<char>(low_digit - 10 + 'A');
    }

    absl::SNPrintF(ScenarioName, sizeof(ScenarioName), "SC%c%c%c%c%c.INI",
                   side_letter, high_digit, low_digit, direction_letter,
                   variant_letter);
  }
}

// The variants are lettered from 'A' in enum order.
static char VariantLetter(const ScenarioVarType variant) {
  return static_cast<char>('A' + static_cast<int>(variant));
}

void ScenarioClass::AdvanceToNextScenario(const ScenarioVarType variant) {
  std::string name = MissionWithNumber(ScenarioName, Scenario + 1);
  if (variant != SCEN_VAR_NONE) {
    name = MissionWithVariant(name, VariantLetter(variant));
  }
  // This also reads the new number back into Scenario.
  SetScenarioName(name);
}

void ScenarioClass::SetScenarioVariant(const ScenarioVarType variant) {
  base::SafeCopy(ScenarioName,
                 MissionWithVariant(ScenarioName, VariantLetter(variant)));
}

void ScenarioClass::SetScenarioName(const std::string_view name) {
  base::SafeCopy(ScenarioName, name);
  base::At(ScenarioName, std::ssize(ScenarioName) - 1) = '\0';

  // Two digits, or the base-36 pair SetScenarioName() writes from 100 up.
  char digits[3];
  base::CopyBytes(base::ObjectBytes(digits),
                  std::as_bytes(base::Suffix(ScenarioName, 3)), 2);
  base::At(digits, 2) = '\0';
  if (base::At(digits, 0) > '9' || base::At(digits, 1) > '9') {
    char high_digit = base::At(digits, 0);
    char low_digit = base::At(digits, 1);
    if (high_digit <= '9') {
      high_digit -= '0';
    } else {
      high_digit -= 'A';
    }

    if (low_digit <= '9') {
      low_digit -= '0';
    } else {
      low_digit = static_cast<char>(low_digit - 'A' + 10);
    }

    Scenario = (36 * high_digit) + low_digit;
  } else {
    Scenario = base::ParseIntegerOr<int>(digits, 0);
  }
}

namespace {

// Clears `ref` when it names a slot of `heap` that holds no object. `owner`
// and `field` say where it was read from, for the log.
template <class T>
void DropIfUnfilled(T*& ref, game::ObjectHeap<T>& heap, std::string_view owner,
                    std::string_view field) {
  if (ref == nullptr) {
    return;
  }
  const int slot = heap.SlotIndexOf(ref);
  if (!heap.IsAllocated(slot)) {
    DLOG(WARNING) << owner << ": " << field << " names slot " << slot
                  << ", which the scenario never filled";
    ref = nullptr;
  }
}

// Scenario INI files name trigger types by slot index, and a team type's
// trigger is set to its slot while the team types are parsed, before the
// trigger types are read. Once they are, a reference to a slot that is still
// empty would read a zeroed object, so it is dropped instead. (The trigger
// events and actions are read after every team type exists and check their own
// slots.)
void DropUnfilledTypeReferences() {
  auto& team_types = TheObjectHeaps().team_type();
  auto& trigger_types = TheObjectHeaps().trigger_type();
  for (int i = 0; i < team_types.Count(); i++) {
    TeamType& team_type = *team_types.ActiveAt(i);
    TriggerType* trigger = team_type.trigger();
    DropIfUnfilled(trigger, trigger_types, team_type.Name(), "trigger");
    team_type.set_trigger(trigger);
  }
}

}  // namespace

// The order of the reads matters: houses before anything they own, team
// types before the triggers that name them, triggers before the objects that
// carry them, and the map (which sets the theater) before the objects on it.
// ServiceRealTime() between the steps keeps the sound and network alive
// through a long load.
bool ReadScenarioIni(const std::string_view file_name, bool /*unused*/) {
  TheWorld().scenario_init()++;

  ClearScenario();

  // Make sure the CD holding the scenario is in the drive. Only a campaign
  // game or an official multiplayer map needs one: a user's map is on the
  // hard drive, already found (ST 3/1/97), and so is an official map that
  // was downloaded. CD 0 is Allied, 1 Soviet, 2 Counterstrike and 3
  // Aftermath; -1 means any CD.
  if ((TheSession().Type == GAME_NORMAL || TheSession().ScenarioIsOfficial) &&
      !absl::EqualsIgnoreCase(TheScenario().ScenarioName, "download.tmp")) {
    // Scenario 1 is on every CD, except the first ant mission ('A' is the ant
    // campaign's prefix).
    if (TheScenario().Scenario == 1 &&
        base::At(TheScenario().ScenarioName, 2) != 'A') {
      TheGameState().required_cd() = -1;
    } else {
      // A multiplayer map from Counterstrike needs its CD, or Aftermath's,
      // which holds it too; an Aftermath map needs the Aftermath CD. The
      // original multiplayer maps are on every CD.
      if (TheSession().Type != GAME_NORMAL) {
        TheGameState().required_cd() = -1;  // default that any CD will do.
        // If it's a counterstrike mission, require the counterstrike CD, unless
        // the Aftermath CD is already in the drive, in which case, leave it
        // there. Note, this works because this section only tests for
        // multiplayer scenarios.
        if (IsMissionCounterstrike(TheScenario().ScenarioName)) {
          TheGameState().required_cd() = 2;
          if (Is_Aftermath_Installed() ||
              Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60) == 3) {
            TheGameState().required_cd() = 3;
          }
        }
        if (IsMissionAftermath(TheScenario().ScenarioName)) {
          TheGameState().required_cd() = 3;
        }
      } else {
        // A campaign mission numbered 20 or above, and any ant mission, is
        // from an expansion: from 36 up Aftermath, below that Counterstrike.
        if (TheScenario().Scenario >= 20 ||
            base::At(TheScenario().ScenarioName, 2) == 'A') {
          TheGameState().required_cd() = 2;
          if (TheScenario().Scenario >= 36 &&
              base::At(TheScenario().ScenarioName, 2) != 'A') {
            TheGameState().required_cd() = 3;
          }
        } else {
          // A mission of the original game: the Soviet or the Allied CD, by
          // the side in the name.
          if (base::At(TheScenario().ScenarioName, 2) == 'U') {
            TheGameState().required_cd() = 1;
          } else {
            if (base::At(TheScenario().ScenarioName, 2) == 'G') {
              TheGameState().required_cd() = 0;
            }
          }
        }
      }
    }
    // Before asking for a CD swap, put the palette up so the request is not
    // drawn on a black screen. A campaign game asking for an original Red
    // Alert CD clears the screen first instead of leaving the map up. A DVD
    // (index 5) holds every CD.
    const int cd_index = Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60);
    if ((!Using_DVD() || cd_index != 5) &&
        cd_index != TheGameState().required_cd()) {
      if ((TheGameState().required_cd() == 0 ||
           TheGameState().required_cd() == 1) &&
          TheSession().Type == GAME_NORMAL) {
        TheScreen().visible_view().Clear();
      }
      ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
    }
    if (!Force_CD_Available(TheGameState().required_cd())) {
      EmergencyExit(EXIT_FAILURE);
    }
  } else {
    // This is a user scenario so any old CD will do.
    TheGameState().required_cd() = -1;
  }

  engine::file::IniFile ini;
  const auto file = OpenGameFile(file_name);
  if (!file ||
      ini.LoadVerified(*file) == engine::file::IniLoadResult::kFailed) {
    TheWorld().scenario_init()--;
    return false;
  }

  // A digest mismatch is accepted: LoadVerified still loads the data. The
  // original rejected tampered official scenarios here and exempted
  // multiplayer maps 1-24.

  // Undo what the previous scenario may have changed: its name overrides,
  // the shadow regrowth flag, the messages, and the type fields that only
  // some scenarios set (the hard-coded ones here are the values the rules
  // files do not mention).
  TheWorld().name_override() = {};
  TheWorld().name_override_id() = {};
  if (TheSession().Type == GAME_NORMAL) {
    TheSpecialFlags().shadow_grows = false;
  }

  TheSession().Messages.Reset();
  WeaponTypeClass::As_Pointer(WEAPON_FLAMER)->Sound = VOC_NONE;
  InfantryTypeClass::As_Reference(INFANTRY_THIEF).IsDoubleOwned = false;
  InfantryTypeClass::As_Reference(INFANTRY_E4).IsDoubleOwned = false;
  InfantryTypeClass::As_Reference(INFANTRY_SPY).PrimaryWeapon = nullptr;
  InfantryTypeClass::As_Reference(INFANTRY_SPY).SecondaryWeapon = nullptr;
  InfantryTypeClass::As_Reference(INFANTRY_GENERAL).IsBomber = false;
  UnitTypeClass::As_Reference(UNIT_HARVESTER).IsExploding = false;
  UnitTypeClass::As_Reference(UNIT_ANT1).Level = -1;
  UnitTypeClass::As_Reference(UNIT_ANT2).Level = -1;
  UnitTypeClass::As_Reference(UNIT_ANT3).Level = -1;
  BuildingTypeClass::As_Reference(STRUCT_QUEEN).Level = -1;
  BuildingTypeClass::As_Reference(STRUCT_LARVA1).Level = -1;
  BuildingTypeClass::As_Reference(STRUCT_LARVA2).Level = -1;

  // Reset the rules from RULES.INI and the Aftermath rules, so nothing an
  // earlier scenario overrode survives.
  TheRules().General(TheRules().rule_ini());
  TheRules().Recharge(TheRules().rule_ini());
  TheRules().AI(TheRules().rule_ini());
  TheRules().Powerups(TheRules().rule_ini());
  TheRules().Land_Types(TheRules().rule_ini());
  RulesClass::Themes(TheRules().rule_ini());
  TheRules().IQ(TheRules().rule_ini());
  TheRules().Objects(TheRules().rule_ini());
  TheRules().Difficulty(TheRules().rule_ini());
  TheRules().General(TheRules().aftermath_ini());
  TheRules().Recharge(TheRules().aftermath_ini());
  TheRules().AI(TheRules().aftermath_ini());
  TheRules().Powerups(TheRules().aftermath_ini());
  TheRules().Land_Types(TheRules().aftermath_ini());
  RulesClass::Themes(TheRules().aftermath_ini());
  TheRules().IQ(TheRules().aftermath_ini());
  TheRules().Objects(TheRules().aftermath_ini());
  TheRules().Difficulty(TheRules().aftermath_ini());
  // Then apply the rules this scenario overrides.
  TheRules().General(ini);
  TheRules().Recharge(ini);
  TheRules().AI(ini);
  TheRules().Powerups(ini);
  TheRules().Land_Types(ini);
  RulesClass::Themes(ini);
  TheRules().IQ(ini);
  TheRules().Objects(ini);
  TheRules().Difficulty(ini);
  // Init the Scenario CRC value
  TheWorld().scenario_crc() = 0;

  // The [Basic] section: the title, the movies and the scenario's flags. A
  // missing entry keeps what ClearScenario() left.
  constexpr std::string_view kBasic = "Basic";
  base::SafeCopy(TheScenario().Description,
                 ini.GetString(kBasic, "Name", "<none>"));
  TheScenario().IntroMovie =
      GetVQType(ini, kBasic, "Intro", TheScenario().IntroMovie);
  TheScenario().BriefMovie =
      GetVQType(ini, kBasic, "Brief", TheScenario().BriefMovie);
  TheScenario().WinMovie =
      GetVQType(ini, kBasic, "Win", TheScenario().WinMovie);
  TheScenario().LoseMovie =
      GetVQType(ini, kBasic, "Lose", TheScenario().LoseMovie);
  TheScenario().ActionMovie =
      GetVQType(ini, kBasic, "Action", TheScenario().ActionMovie);
  TheScenario().IsToCarryOver =
      ini.GetBool(kBasic, "ToCarryOver", TheScenario().IsToCarryOver);
  TheScenario().IsToInherit =
      ini.GetBool(kBasic, "ToInherit", TheScenario().IsToInherit);
  TheScenario().IsInheritTimer =
      ini.GetBool(kBasic, "TimerInherit", TheScenario().IsInheritTimer);
  TheScenario().IsEndOfGame =
      ini.GetBool(kBasic, "EndOfGame", TheScenario().IsEndOfGame);
  TheScenario().IsTanyaEvac =
      ini.GetBool(kBasic, "CivEvac", TheScenario().IsTanyaEvac);
  TheScenario().TransitTheme = GetThemeType(ini, kBasic, "Theme", THEME_NONE);
  TheWorld().new_ini_format() = ini.GetInt(kBasic, "NewINIFormat", 0);
  TheScenario().CarryOverPercent =
      ini.GetFixed(kBasic, "CarryOverMoney", TheScenario().CarryOverPercent);
  TheScenario().CarryOverPercent.Saturate(1);
  // TODO: behaviour - WriteScenarioIni() writes the cap divided by 100 but
  // this reads it as it is. Every shipped campaign map says CarryOverCap=0, so
  // no money ever carries over, whatever CarryOverMoney says (0.125 to 1 in
  // 32 of 42 maps); the editor most likely wrote a -1 (no limit) as 0.
  TheScenario().CarryOverCap =
      ini.GetInt(kBasic, "CarryOverCap", TheScenario().CarryOverCap);
  TheScenario().IsNoSpyPlane =
      ini.GetBool(kBasic, "NoSpyPlane", TheScenario().IsNoSpyPlane);
  TheScenario().IsSkipScore =
      ini.GetBool(kBasic, "SkipScore", TheScenario().IsSkipScore);
  TheScenario().IsOneTimeOnly =
      ini.GetBool(kBasic, "OneTimeOnly", TheScenario().IsOneTimeOnly);
  TheScenario().IsNoMapSel =
      ini.GetBool(kBasic, "SkipMapSelect", TheScenario().IsNoMapSel);
  TheScenario().IsTruckCrate =
      ini.GetBool(kBasic, "TruckCrate", TheScenario().IsTruckCrate);
  TheScenario().IsMoneyTiberium =
      ini.GetBool(kBasic, "FillSilos", TheScenario().IsMoneyTiberium);
  TheScenario().Percent = ini.GetInt(kBasic, "Percent", TheScenario().Percent);

  // The houses, which own everything read after them.
  HouseClass::Read_INI(ini);
  ServiceRealTime();

  // The team types: the triggers read below refer to them.
  TeamType::ReadIni(ini);
  ServiceRealTime();

  // Pick the player's house, which must be known before any TechnoClass
  // object is created: a campaign map names it, a multiplayer game assigns
  // the houses to the players.
  if (TheSession().Type == GAME_NORMAL) {
    ThePlayer() = HouseClass::As_Pointer(
        GetHousesType(ini, kBasic, "Player", HOUSE_GREECE));
    // A multiplayer map names a multiplayer house as its player. The lobby
    // gives such a house a country to act like; started as a campaign game
    // nothing has, and the tables of each country's art and units end before
    // the multiplayer houses.
    if (ThePlayer()->ActLike >= HOUSE_MULTI1) {
      ThePlayer()->ActLike = HOUSE_GREECE;
    }
    ThePlayer()->Assign_Handicap(TheScenario().Difficulty);
    // The money carried over from the previous mission; a cap of -1 means no
    // limit.
    int carryover_credits = 0;
    if (TheScenario().CarryOverCap != -1) {
      carryover_credits = std::min(
          TheScenario().CarryOverMoney * TheScenario().CarryOverPercent,
          TheScenario().CarryOverCap);
    } else {
      carryover_credits =
          TheScenario().CarryOverMoney * TheScenario().CarryOverPercent;
    }
    ThePlayer()->Credits += carryover_credits;
    ThePlayer()->Control.InitialCredits += carryover_credits;
  } else {
    AssignHouses();
  }
  ThePlayer()->IsHuman = true;
  ThePlayer()->IsPlayerControl = true;

  // The triggers, which the objects read below attach to.
  TriggerType::ReadIni(ini);
  DropUnfilledTypeReferences();
  ServiceRealTime();

  // The map's dimensions and theater.
  TheMap().Read_INI(ini);
  ServiceRealTime();

  // The terrain objects (trees and the like).
  TerrainClass::Read_INI(ini);
  ServiceRealTime();
  // The units, vessels, infantry and buildings of every side.
  UnitClass::Read_INI(ini);
  ServiceRealTime();

  VesselClass::Read_INI(ini);
  ServiceRealTime();

  InfantryClass::Read_INI(ini);
  ServiceRealTime();

  BuildingClass::Read_INI(ini);
  ServiceRealTime();

  // The list of buildings the computer rebuilds its base from.
  TheWorld().base().ReadIni(ini);
  ServiceRealTime();

  // The overlays (walls, ore, crates) and the smudges (craters, scorch
  // marks).
  OverlayClass::Read_INI(ini);
  ServiceRealTime();

  SmudgeClass::Read_INI(ini);
  ServiceRealTime();

  // The briefing: MISSION.INI's, keyed by the scenario's file name, so a
  // translated MISSION.INI can replace it (VG 10/17/96); failing that, the
  // scenario's own [Briefing].
  engine::file::IniFile mission_ini;
  if (const auto mission_file = OpenGameFile("MISSION.INI")) {
    mission_ini.Load(*mission_file);
  }
  base::SafeCopy(TheScenario().BriefingText,
                 mission_ini.GetTextBlock(file_name));

  if (base::At(TheScenario().BriefingText, 0) == '\0') {
    base::SafeCopy(TheScenario().BriefingText, ini.GetTextBlock("Briefing"));
  }
  // A final overpass of the map smooths the ore fields into their proper
  // shapes.
  TheMap().Overpass();
  ServiceRealTime();

  // A multiplayer game's last-minute fixups: remove the computer houses not
  // in play, create the starting units, place the random crates and centre
  // the view on the player's start.
  if (TheSession().Type != GAME_NORMAL) {
    // Must run after every object has been read, since it removes them too;
    // the editor keeps them to edit.
    if (TheSession().Options.AIPlayers + TheSession().Players.Count() <
            TheRules().MaxPlayers &&
        !TheDebugState().map_editor_active()) {
      RemoveUnusedComputerHouses();
    }

    // The starting units go down as in a game, not as scenario objects, so
    // ScenarioInit is dropped for them.
    if (!TheDebugState().map_editor_active()) {
      const int saved_scenario_init =
          TheWorld().scenario_init();  // turn ScenarioInit off
      TheWorld().scenario_init() = 0;
      CreateStartingUnits(ini.GetBool("Basic", "Official", false));
      TheWorld().scenario_init() =
          saved_scenario_init;  // turn ScenarioInit back on
    }

    // Random crates: one a player, kept within the rules' bounds.
    if (TheSession().Options.Goodies) {
      int crate_count =
          std::max(TheRules().CrateMinimum, TheSession().NumPlayers);
      crate_count = std::min(crate_count, TheRules().CrateMaximum);
      for (int index = 0; index < crate_count; index++) {
        TheMap().Place_Random_Crate();
      }
    }

    // Compute my starting location as the average Coord of all my stuff.
    TheMap().Compute_Start_Pos();
  }

  ServiceRealTime();

  // A skirmish with Aftermath installed plays with the Aftermath units.
  if (Is_Aftermath_Installed() && (TheSession().Type == GAME_SKIRMISH)) {
    TheSession().IsAftermath = TheRules().NewUnitsEnabled = true;
  }

  TheWorld().scenario_init()--;
  return true;
}

void WriteScenarioIni(const std::string_view file_name) {
  if constexpr (config::kCheatKeysEnabled) {
    engine::file::IniFile ini;

    // Load the old file first, so the entries the game reads but never
    // writes, which designers maintain by hand, survive.
    if (const auto file = OpenGameFile(file_name)) {
      ini.LoadVerified(*file);
    }

    constexpr std::string_view kBasic = "Basic";
    ini.Clear(kBasic);
    ini.PutString(kBasic, "Name", TheScenario().Description);
    PutVQType(ini, kBasic, "Intro", TheScenario().IntroMovie);
    PutVQType(ini, kBasic, "Brief", TheScenario().BriefMovie);
    PutVQType(ini, kBasic, "Win", TheScenario().WinMovie);
    PutVQType(ini, kBasic, "Lose", TheScenario().LoseMovie);
    PutVQType(ini, kBasic, "Action", TheScenario().ActionMovie);
    PutHousesType(ini, kBasic, "Player", ThePlayer()->Class->House);
    PutThemeType(ini, kBasic, "Theme", TheScenario().TransitTheme);
    ini.PutFixed(kBasic, "CarryOverMoney", TheScenario().CarryOverPercent);
    ini.PutBool(kBasic, "ToCarryOver", TheScenario().IsToCarryOver);
    ini.PutBool(kBasic, "ToInherit", TheScenario().IsToInherit);
    ini.PutBool(kBasic, "TimerInherit", TheScenario().IsInheritTimer);
    ini.PutBool(kBasic, "CivEvac", TheScenario().IsTanyaEvac);
    ini.PutInt(kBasic, "NewINIFormat", 3);
    // TODO: behaviour - see the CarryOverCap read in ReadScenarioIni().
    ini.PutInt(kBasic, "CarryOverCap", TheScenario().CarryOverCap / 100);
    ini.PutBool(kBasic, "EndOfGame", TheScenario().IsEndOfGame);
    ini.PutBool(kBasic, "NoSpyPlane", TheScenario().IsNoSpyPlane);
    ini.PutBool(kBasic, "SkipScore", TheScenario().IsSkipScore);
    ini.PutBool(kBasic, "OneTimeOnly", TheScenario().IsOneTimeOnly);
    ini.PutBool(kBasic, "SkipMapSelect", TheScenario().IsNoMapSel);
    ini.PutBool(kBasic, "Official", true);
    ini.PutBool(kBasic, "FillSilos", TheScenario().IsMoneyTiberium);
    ini.PutBool(kBasic, "TruckCrate", TheScenario().IsTruckCrate);
    ini.PutInt(kBasic, "Percent", TheScenario().Percent);

    HouseClass::Write_INI(ini);
    TeamType::WriteIni(ini);
    TriggerType::WriteIni(ini);
    TheMap().Write_INI(ini);
    TerrainClass::Write_INI(ini);
    UnitClass::Write_INI(ini);
    VesselClass::Write_INI(ini);
    InfantryClass::Write_INI(ini);
    BuildingClass::Write_INI(ini);
    TheWorld().base().WriteIni(ini);
    OverlayClass::Write_INI(ini);
    SmudgeClass::Write_INI(ini);

    if (!std::string_view(TheScenario().BriefingText).empty()) {
      ini.PutTextBlock("Briefing", TheScenario().BriefingText);
    }
    if (const auto out_file = OpenDiskFile(file_name, FileAccess::kWrite)) {
      ini.SaveWithDigest(*out_file);
    }
  }
}

// The house a player gets is their position in colour order: the lowest
// colour plays HOUSE_MULTI1. A player's ID becomes that house, which is also
// the connection ID the network code uses for them.
void AssignHouses() {
  std::array<bool, kMaxPlayers> is_assigned{};
  base::EnumArray<PlayerColorType, bool, 8> color_used{};
  HousesType house_id = HOUSE_NONE;
  HouseClass* house = nullptr;
  int color = 0;

  // The human players, in order of their colours, which are unique.
  for (int i = 0; i < TheSession().Players.Count(); i++) {
    // Find the unassigned player with the lowest colour.
    int player_index = 0;
    PlayerColorType lowest_color = PCOLOR_NONE;
    for (int j = 0; j < TheSession().Players.Count(); j++) {
      if (is_assigned.at(base::ToSize(j))) {
        continue;
      }
      if (lowest_color == PCOLOR_NONE ||
          TheSession().Players.at(j)->Color < lowest_color) {
        lowest_color = TheSession().Players.at(j)->Color;
        player_index = j;
      }
    }

    is_assigned.at(base::ToSize(player_index)) = true;
    color_used.at(TheSession().Players.at(player_index)->Color) = true;

    // Give them the next multiplayer house.
    house_id = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    house = HouseClass::As_Pointer(house_id);
    base::SafeCopy(house->IniName, TheSession().Players.at(player_index)->Name);
    // A second copy that stays put for the whole game -- see InitialName.
    base::SafeCopy(house->InitialName,
                   TheSession().Players.at(player_index)->Name);
    house->IsHuman = true;
    house->Init_Data(TheSession().Players.at(player_index)->Color,
                     TheSession().Players.at(player_index)->House,
                     TheSession().Options.Credits);
    if (player_index == 0) {
      ThePlayer() = house;
    }
    house->Control.TechLevel =
        kBuildLevelTech.at(base::ToSize(TheWorld().build_level()));

    house->Assign_Handicap(TheScenario().Difficulty);

    TheSession().Players.at(player_index)->ID = house_id;
  }

  // The computer players take the houses after the humans'.
  for (int i = static_cast<int>(TheSession().Players.Count());
       i < TheSession().Players.Count() + TheSession().Options.AIPlayers; i++) {
    house_id = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    house = HouseClass::As_Pointer(house_id);
    const HousesType country = PercentChance(50) ? HOUSE_GREECE : HOUSE_USSR;

    // Pick a random colour no one has. There are eight colours and at most
    // eight players, so one is always free.
    while (true) {
      color = RandomPick(0, 7);
      if (!color_used.at(static_cast<PlayerColorType>(color))) {
        break;
      }
    }
    color_used.at(static_cast<PlayerColorType>(color)) = true;

    house->IsHuman = false;
    house->IsStarted = true;

    base::SafeCopy(house->IniName, TextString(TXT_COMPUTER));

    if (TheSession().Type != GAME_NORMAL) {
      house->IQ = TheRules().MaxIQ;
    }

    house->Init_Data(static_cast<PlayerColorType>(color), country,
                     TheSession().Options.Credits);
    house->Control.TechLevel =
        kBuildLevelTech.at(base::ToSize(TheWorld().build_level()));

    // With more than one human, the rules can make the computer a level
    // easier.
    DifficultyLevel difficulty = TheScenario().CDifficulty;

    if (TheSession().Players.Count() > 1 && TheRules().IsCompEasyBonus &&
        difficulty > DifficultyLevel::kEasy) {
      difficulty =
          static_cast<DifficultyLevel>(static_cast<int>(difficulty) - 1);
    }
    house->Assign_Handicap(difficulty);
  }

  // Nobody plays the houses left over.
  for (int i = static_cast<int>(TheSession().Players.Count()) +
               TheSession().Options.AIPlayers;
       i < TheRules().MaxPlayers; i++) {
    house_id = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    house = HouseClass::As_Pointer(house_id);
    if (house != nullptr) {
      house->IsDefeated = true;
    }
  }
}

// AssignHouses() has marked the houses in play, the humans' and then the
// computers', so the first AIPlayers houses not human are the computer
// players and the rest go. Clobber_All() deletes the house itself too.
static void RemoveUnusedComputerHouses() {
  int computer_count = 0;

  for (int i = 0; i < kMaxPlayers; i++) {
    const auto house_id =
        static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    HouseClass* house = HouseClass::As_Pointer(house_id);
    if (!static_cast<bool>(house->IsHuman)) {
      computer_count++;
      if (computer_count > TheSession().Options.AIPlayers) {
        house->Clobber_All();
      }
    }
  }
}

static void CreateStartingUnits(bool is_official_map) {
  // The units each side gets: a row is open from its tech level on, and each
  // count of the row gives one of each type listed (UNIT_NONE gives nothing).
  static constexpr struct {
    int min_level;
    UnitType ally_types[2];
    UnitType soviet_types[2];
  } kUnitsByTechLevel[] = {
      {4, {UNIT_MTANK2, UNIT_LTANK}, {UNIT_MTANK, UNIT_NONE}},
      {5, {UNIT_APC, UNIT_NONE}, {UNIT_V2_LAUNCHER, UNIT_NONE}},
      {8, {UNIT_ARTY, UNIT_JEEP}, {UNIT_MTANK, UNIT_NONE}},
      {10, {UNIT_MTANK2, UNIT_MTANK2}, {UNIT_HTANK, UNIT_NONE}}};
  // # of each type of unit to create
  std::array<int, std::size(kUnitsByTechLevel)> unit_counts{};

  // The infantry, likewise; each count of a row gives that many soldiers.
  static constexpr struct {
    int min_level;
    int ally_count;
    InfantryType ally_type;
    int soviet_count;
    InfantryType soviet_type;
  } kInfantryByTechLevel[] = {
      {0, 1, INFANTRY_E1, 1, INFANTRY_E1},
      {2, 1, INFANTRY_E3, 1, INFANTRY_E2},
      {4, 1, INFANTRY_E3, 1, INFANTRY_E4},
      // Engineers, spies, thieves, medics and dogs were dropped from this
      // table: bug B478, inappropriate infantry given in a bases-off game.
  };
  // # of each type of infantry to create
  std::array<int, std::size(kInfantryByTechLevel)> infantry_counts{};

  Cell start_cell{};   // The house's start position.
  Cell gather_cell{};  // Where the current row's objects are gathered.

  // How many rows of each table are open at this tech level.
  int unit_rows = 0;
  int infantry_rows = 0;
  TechnoClass* object = nullptr;  // newly-created object
  int scaleval = 0;            // value to scale # units or infantry

  // Every house uses the local player's tech level, which comes from the
  // lobby's build level.
  for (int i = 0; i < std::ssize(kUnitsByTechLevel); i++) {
    if (ThePlayer()->Control.TechLevel >=
        base::At(kUnitsByTechLevel, i).min_level) {
      unit_rows = i + 1;
    }
  }
  for (int i = 0; i < std::ssize(kInfantryByTechLevel); i++) {
    if (ThePlayer()->Control.TechLevel >=
        base::At(kInfantryByTechLevel, i).min_level) {
      infantry_rows = i + 1;
    }
  }

  // Two thirds of the lobby's unit count are vehicles, dealt round the open
  // kUnitsByTechLevel rows; the rest are infantry, dealt round the
  // kInfantryByTechLevel rows.
  int total_units =
      TheSession().Options.UnitCount * 2 / 3;  // total # units to create
  if (unit_rows == 0) {
    total_units = 0;
  }

  int row = 0;
  for (int i = 0; i < total_units; i++) {
    unit_counts.at(base::ToSize(row))++;
    row++;
    if (row >= unit_rows) {
      row = 0;
    }
  }

  const int total_infantry = TheSession().Options.UnitCount -
                             total_units;  // total # infantry to create

  row = 0;
  for (int i = 0; i < total_infantry; i++) {
    infantry_counts.at(base::ToSize(row))++;
    row++;
    if (row >= infantry_rows) {
      row = 0;
    }
  }

  // Collect the start positions: the map's first waypoints that are set. The
  // designer should have set the first N, but a missing one is skipped
  // rather than trusted. `taken` marks the ones a house has.
  std::array<bool, 26> taken{};
  std::array<Cell, 26> start_cells{};
  DCHECK(TheRules().MaxPlayers < std::ssize(start_cells));
  int start_cell_count = 0;

  // How many waypoints to draw from. With four players or fewer an official
  // map uses only its first four, so the players start in the positions the
  // designer meant for a small game; an unofficial map uses its first eight.
  int candidate_count =
      std::max(4, static_cast<int>(TheSession().Players.Count()) +
                      TheSession().Options.AIPlayers);
  if (!is_official_map) {
    candidate_count = 8;
  }

  for (int waypoint = 0; waypoint < candidate_count; waypoint++) {
    if (base::At(TheScenario().Waypoint, waypoint) != Cell::None()) {
      start_cells.at(base::ToSize(start_cell_count)) =
          base::At(TheScenario().Waypoint, waypoint);
      taken.at(base::ToSize(start_cell_count)) = false;
      start_cell_count++;
    }
  }

  // Make up each missing waypoint from a random cell that tracked units can
  // reach.
  const int missing_count = candidate_count - start_cell_count;
  if (missing_count > 0) {
    for (int index = 0; index < missing_count; index++) {
      Cell cell = Cell::FromXY(
          TheMap().MapCellX + RandomPick(0, TheMap().MapCellWidth - 1),
          TheMap().MapCellY + RandomPick(0, TheMap().MapCellHeight - 1));

      cell = TheMap().Nearby_Location(cell, SPEED_TRACK);
      start_cells.at(base::ToSize(start_cell_count)) = cell;
      taken.at(base::ToSize(start_cell_count)) = false;
      start_cell_count++;
    }
  }

  // Every multiplayer house still in the game. A computer house gets the same
  // units as a human one, and with bases on the same MCV, though it has no
  // base-building AI to use it.
  int taken_count = 0;
  for (int slot = 0; slot < TheSession().MaxPlayers; slot++) {
    const auto house_id =
        static_cast<HousesType>(static_cast<int>(HOUSE_MULTI1) + slot);
    // RemoveUnusedComputerHouses() has deleted the houses not in play.
    HouseClass* house = HouseClass::As_Pointer(house_id);
    if (house == nullptr) {
      continue;
    }

    // Pick the house's start position. The first house picks one at random;
    // each later one takes the one farthest from those already taken.
    if (taken_count == 0) {
      const int pick = RandomPick(0, start_cell_count - 1);
      start_cell = start_cells.at(base::ToSize(pick));
      taken.at(base::ToSize(pick)) = true;
      taken_count++;
    } else {
      std::array<int, 26> distance_sums{};

      // Score each free waypoint by the sum of its distances to the taken
      // ones.
      for (int index = 0; index < start_cell_count; index++) {
        if (!taken.at(base::ToSize(index))) {
          for (int other = 0; other < start_cell_count; other++) {
            if (taken.at(base::ToSize(other))) {
              distance_sums.at(base::ToSize(index)) +=
                  Distance(start_cells.at(base::ToSize(index)).Center(),
                           start_cells.at(base::ToSize(other)).Center());
            }
          }
        }
      }

      // Take the highest sum: the waypoint farthest from all the taken
      // ones.
      int best = 0;
      int best_score = 0;
      for (int candidate = 0; candidate < start_cell_count; candidate++) {
        if (distance_sums.at(base::ToSize(candidate)) > best_score ||
            best_score == 0) {
          best_score = distance_sums.at(base::ToSize(candidate));
          best = candidate;
        }
      }

      start_cell = start_cells.at(base::ToSize(best));
      taken.at(base::ToSize(best)) = true;
      taken_count++;
    }

    house->Center = start_cell.Center();

    // With bases on, every house also gets an MCV, which carries its flag in
    // capture-the-flag.
    if (TheSession().Options.Bases) {
      scaleval = 1;
      object = base::NewPooled<UnitClass>(UNIT_MCV, house_id);
      if ((!object->Unlimbo(start_cell.Center(), game::Direction::kNorth)) &&
          (!PlaceObjectNear(object, start_cell))) {
        base::DeletePooled(object);
        object = nullptr;
      }

      if (object != nullptr) {
        house->FlagHome = Cell{};
        house->FlagLocation = Target{};
        if (TheSpecialFlags().capture_the_flag) {
          house->Flag_Attach(dynamic_cast<UnitClass*>(object), true);
        }
      }
    } else {
      scaleval = 1;
    }

    // The vehicles, each row gathered round its own point near the start. A
    // computer house's guard their area; a human's just guard.
    for (int i = 0; i < unit_rows; i++) {
      gather_cell = ScatterWithinMap(start_cell, 4);

      for (int copy = 0; copy < unit_counts.at(base::ToSize(i)) * scaleval;
           copy++) {
        if (!IsSovietHouse(house->ActLike)) {
          for (const auto unit_type :
               base::At(kUnitsByTechLevel, i).ally_types) {
            if (unit_type != UNIT_NONE) {
              object = base::NewPooled<UnitClass>(unit_type, house_id);
              if (!PlaceObjectNear(object, gather_cell)) {
                base::DeletePooled(object);
              } else {
                if (!house->IsHuman) {
                  object->Set_Mission(MISSION_GUARD_AREA);
                } else {
                  object->Set_Mission(MISSION_GUARD);
                }
              }
            }
          }
        } else {
          for (const auto unit_type :
               base::At(kUnitsByTechLevel, i).soviet_types) {
            if (unit_type != UNIT_NONE) {
              object = base::NewPooled<UnitClass>(unit_type, house_id);
              if (!PlaceObjectNear(object, gather_cell)) {
                base::DeletePooled(object);
              } else {
                if (!house->IsHuman) {
                  object->Set_Mission(MISSION_GUARD_AREA);
                } else {
                  object->Set_Mission(MISSION_GUARD);
                }
              }
            }
          }
        }
      }
    }

    // The infantry, likewise. Unlimbo() sends infantry hunting, so the
    // mission is set after it.
    for (int i = 0; i < infantry_rows; i++) {
      gather_cell = ScatterWithinMap(start_cell, 4);

      for (int copy = 0; copy < infantry_counts.at(base::ToSize(i)) * scaleval;
           copy++) {
        if (!IsSovietHouse(house->ActLike)) {
          for (int soldier = 0;
               soldier < base::At(kInfantryByTechLevel, i).ally_count;
               soldier++) {
            object = base::NewPooled<InfantryClass>(
                base::At(kInfantryByTechLevel, i).ally_type, house_id);
            if (!PlaceObjectNear(object, gather_cell)) {
              base::DeletePooled(object);
            } else {
              if (!house->IsHuman) {
                object->Set_Mission(MISSION_GUARD_AREA);
              } else {
                object->Set_Mission(MISSION_GUARD);
              }
            }
          }
        } else {
          for (int soldier = 0;
               soldier < base::At(kInfantryByTechLevel, i).soviet_count;
               soldier++) {
            object = base::NewPooled<InfantryClass>(
                base::At(kInfantryByTechLevel, i).soviet_type, house_id);
            if (!PlaceObjectNear(object, gather_cell)) {
              base::DeletePooled(object);
            } else {
              if (!house->IsHuman) {
                object->Set_Mission(MISSION_GUARD_AREA);
              } else {
                object->Set_Mission(MISSION_GUARD);
              }
            }
          }
        }
      }
    }
  }
}

// A cell can take the object when it holds no techno, or when both are
// infantry, which share cells.
bool PlaceObjectNear(ObjectClass* object, Cell cell) {
  TechnoClass* occupant = nullptr;

  // First try to unlimbo the object in the given cell.
  if (TheMap().In_Radar(cell)) {
    occupant = TheMap().at(cell).Cell_Techno();
    if ((!occupant || (occupant->What_Am_I() == RTTI_INFANTRY &&
                       object->What_Am_I() == RTTI_INFANTRY)) &&
        object->Unlimbo(cell.Center(), game::Direction::kNorth)) {
      return true;
    }
  }

  // Then ring by ring, out to 31 cells: the cell that far along each of the
  // eight directions, starting from a random one, and on a second pass the
  // same cells scattered by one, so the objects do not line up along spokes.
  // The nearest free cells fill first.
  for (int distance = 1; distance < 32; distance++) {
    game::Facing facing =
        RandomPick(game::Facing::kNorth,
                   game::Facing::kNorthWest);  // for object placement

    for (int pass = 0; pass < 2; pass++) {
      for (game::Facing step = game::Facing::kNorth;
           step <= game::Facing::kNorthWest; step++) {
        bool skip = false;

        Cell candidate = MoveWithinMap(cell, facing, distance);

        if (pass > 0) {
          candidate = ScatterWithinMap(candidate, 1);
        }

        // The scatter can land back on the centre, which was tried already.
        if (candidate == cell) {
          skip = true;
        }

        if (!skip) {
          occupant = TheMap().at(candidate).Cell_Techno();
          if ((!occupant || (occupant->What_Am_I() == RTTI_INFANTRY &&
                             object->What_Am_I() == RTTI_INFANTRY)) &&
              object->Unlimbo(candidate.Center(), game::Direction::kNorth)) {
            return true;
          }
        }

        facing++;
        if (facing > game::Facing::kNorthWest) {
          facing = game::Facing::kNorth;
        }
      }
    }
  }

  return false;
}

static Cell ScatterWithinMap(Cell cell, int max_distance) {
  int x = cell.x();
  int y = cell.y();

  // The playable map's bounds.
  const int xmin = TheMap().MapCellX;
  const int xmax = xmin + TheMap().MapCellWidth - 1;
  const int ymin = TheMap().MapCellY;
  const int ymax = ymin + TheMap().MapCellHeight - 1;

  const int x_offset = RandomPick(0, max_distance);
  if (PercentChance(50)) {
    x += x_offset;
    x = std::min(x, xmax);
  } else {
    x -= x_offset;
    x = std::max(x, xmin);
  }

  const int y_offset = RandomPick(0, max_distance);
  if (PercentChance(50)) {
    y += y_offset;
    y = std::min(y, ymax);
  } else {
    y -= y_offset;
    y = std::max(y, ymin);
  }

  return Cell::FromXY(x, y);
}

static Cell MoveWithinMap(Cell cell, game::Facing facing, int distance) {
  int x = cell.x();
  int y = cell.y();

  // The playable map's bounds.
  const int xmin = TheMap().MapCellX;
  const int xmax = xmin + TheMap().MapCellWidth - 1;
  const int ymin = TheMap().MapCellY;
  const int ymax = ymin + TheMap().MapCellHeight - 1;

  // North is up, so towards north y falls.
  switch (facing) {
    case game::Facing::kNorth:
      y -= distance;
      break;

    case game::Facing::kNorthEast:
      x += distance;
      y -= distance;
      break;

    case game::Facing::kEast:
      x += distance;
      break;

    case game::Facing::kSouthEast:
      x += distance;
      y += distance;
      break;

    case game::Facing::kSouth:
      y += distance;
      break;

    case game::Facing::kSouthWest:
      x -= distance;
      y += distance;
      break;

    case game::Facing::kWest:
      x -= distance;
      break;

    case game::Facing::kNorthWest:
      x -= distance;
      y -= distance;
      break;
    case game::Facing::kNone:
    default:
      break;
  }

  x = std::clamp(x, xmin, xmax);
  y = std::clamp(y, ymin, ymax);

  return Cell::FromXY(x, y);
}

// The name is SC<side><number><direction><variant>: the side at [2], the
// number at [3..4], the direction at [5] and the variant letter at [6].
ScenarioNameParts ParseScenarioName(const std::string_view name) {
  ScenarioNameParts parts;
  if (name.size() < 7) {
    return parts;
  }

  // The number: two digits, or the base-36 pair used from 100 up.
  const std::string_view number = name.substr(3, 2);
  char high_digit = number.front();
  char low_digit = number.back();
  if (high_digit <= '9' && low_digit <= '9') {
    parts.scenario = base::ParseIntegerOr<int>(number, 0);
  } else {
    if (high_digit <= '9') {
      high_digit -= '0';
    } else {
      if (high_digit >= 'a' && high_digit <= 'z') {
        high_digit -= 'a';
      } else {
        high_digit -= 'A';
      }
    }
    if (low_digit <= '9') {
      low_digit -= '0';
    } else {
      if (low_digit >= 'a' && low_digit <= 'z') {
        low_digit = static_cast<char>(low_digit - 'a' + 10);
      } else {
        low_digit = static_cast<char>(low_digit - 'A' + 10);
      }
    }
    parts.scenario = (36 * high_digit) + low_digit;
  }

  // The side, by the house prefix; anything else reads as the Allies.
  parts.player = SCEN_PLAYER_GREECE;
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_SPAIN).Prefix) {
    parts.player = SCEN_PLAYER_SPAIN;
  }
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_GREECE).Prefix) {
    parts.player = SCEN_PLAYER_GREECE;
  }
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_USSR).Prefix) {
    parts.player = SCEN_PLAYER_USSR;
  }

  // The direction: anything but 'E' reads as west.
  parts.dir = game::SCEN_DIR_EAST;
  if (name.at(5) == 'E') {
    parts.dir = game::SCEN_DIR_EAST;
  } else {
    parts.dir = game::SCEN_DIR_WEST;
  }

  // The variant, lettered from A.
  parts.var = SCEN_VAR_A;
  parts.var = static_cast<ScenarioVarType>(name.at(6) - 'A' +
                                           static_cast<int>(SCEN_VAR_A));
  return parts;
}

}  // namespace ra
