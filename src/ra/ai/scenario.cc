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
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/enum_array.h"
#include "base/flags.h"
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
#include "engine/platform/platform.h"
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
static void Remove_AI_Players();

// Gives every multiplayer house its starting position and units, and an MCV
// when bases are on. The units come from tables by tech level, the Allied or
// the Soviet list by the side the house acts like. `official` keeps the start
// positions to the first four waypoints when there are four players or fewer;
// an unofficial map picks among the first eight.
static void Create_Units(bool official);

// Returns `cell` moved by up to `maxdist` cells at random along each axis,
// kept on the map. Draws from the synchronized random number generator.
static Cell Clip_Scatter(Cell cell, int maxdist);

// Returns `cell` moved `dist` cells towards `facing`, kept on the map.
static Cell Clip_Move(Cell cell, game::Facing facing, int dist);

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

// Paces the mission briefing: each line is left up for three seconds, or
// until the speech playing over it finishes. Only this file shows briefings.
static engine::platform::Countdown<engine::platform::SystemTickSource>
    speech_timer;

// The tech level each multiplayer build level (the lobby's 1..10) gives a
// house; the two are not the same scale.
static int build_tech[11] = {
    2, 2,  // Tech level 0 and 1 are the same (tech 0 is never used).
    4, 5, 7, 8, 9, 10, 11, 12, 13};

ScenarioClass::ScenarioClass()
    :

      MissionTimer(0),
      // Not seeded from the rules: Scen is built before Game installs them,
      // and Clear_Scenario() zeroes this at the start of every scenario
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

void ScenarioClass::Do_BW_Fade() {
  IsFadingBW = true;
  IsFadingColor = false;
  FadeTimer.Set(kGrayFadeTime);
}

// The saturation follows the timer: down to grey as the black-and-white fade
// runs out, then back up as the colour fade does. The last frame of each
// fade still draws, at the end value, before the flag clears.
void ScenarioClass::Do_Fade_AI() {
  if (IsFadingColor) {
    if (FadeTimer.IsFinished()) {
      IsFadingColor = false;
    }
    const Fixed newsat =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(kGrayFadeTime - FadeTimer.Remaining()),
              static_cast<int>(kGrayFadeTime));
    TheOptions().ShowPalette(newsat);
  }
  if (IsFadingBW) {
    if (FadeTimer.IsFinished()) {
      IsFadingBW = false;
    }
    const Fixed newsat =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(FadeTimer.Remaining()), kGrayFadeTime);
    TheOptions().ShowPalette(newsat);
    // Grey reached: turn round and fade back to colour.
    if (!IsFadingBW) {
      IsFadingColor = true;
      FadeTimer.Set(kGrayFadeTime);
    }
  }
}

bool ScenarioClass::Set_Global_To(int global, bool value) {
  // The unsigned cast turns a negative index into a huge one, so one
  // comparison rejects both ends.
  if (static_cast<unsigned>(global) < std::ssize(TheScenario().GlobalFlags)) {
    const bool previous = base::At(GlobalFlags, global);
    if (previous != value) {
      base::At(GlobalFlags, global) = value;
      IsGlobalChanged = true;

      // A trigger that waits on this global usually pairs it with an
      // elapsed-time event: rearm that other event, so its time counts from
      // the change.
      for (int index = 0; index < TheObjectHeaps().trigger().Count(); index++) {
        TriggerInstance* tp = TheObjectHeaps().trigger().ActiveAt(index);
        if ((tp->type()->event1.type() == TriggerEventType::kGlobalSet ||
             tp->type()->event1.type() == TriggerEventType::kGlobalClear) &&
            tp->type()->event1.value() == global) {
          tp->RearmEvent2();
        }
        if ((tp->type()->event2.type() == TriggerEventType::kGlobalSet ||
             tp->type()->event2.type() == TriggerEventType::kGlobalClear) &&
            tp->type()->event2.value() == global) {
          tp->RearmEvent1();
        }
      }
    }
    return previous;
  }
  return false;
}

bool Start_Scenario(char* name, bool briefing) {
  TheTheme().Stop();
  TheWorld().is_tanya_dead() = TheWorld().save_tanya();
  if (!Read_Scenario(name)) {
    return false;
  }

  // Read_Scenario() has made sure the scenario's CD is in; from here on any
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
  char buffer[25];
  if (TheScenario().BriefMovie != VQ_NONE) {
    absl::SNPrintF(buffer, sizeof(buffer), "%s.VQA",
                   VQName.at(TheScenario().BriefMovie));
  }
  // Not in a -QUITFRAME run: nobody is there to read the mission and press
  // OK, and the run would wait at the box until it was killed.
  if (TheSession().Type == GAME_NORMAL &&
      TheStartupOptions().quit_at_frame < 0 &&
      (TheScenario().BriefMovie == VQ_NONE || !GameFileExists(buffer))) {
    // A movie may have hidden the mouse; the box needs it.
    game::TheMouse().ForceShow();
    Restate_Mission();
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

  // Apply the options now that Read_Scenario() has set up the palette they
  // adjust.
  TheOptions().Set();

  return true;
}

// The INI read and Fill_In_Data() run with ScenarioInit raised, which tells
// the object code that it is placing a scenario rather than playing one.
bool Read_Scenario(char* name) {
  Clear_Scenario();
  TheWorld().scenario_init()++;
  if (Read_Scenario_INI(name)) {
    // An Aftermath multiplayer game plays by MPLAYER.INI's rules on top of the
    // scenario's, and that file is on the Aftermath CD.
    bool readini = false;
    switch (TheSession().Type) {
      case GAME_NORMAL:
        readini = false;
        break;
      case GAME_SKIRMISH:
      case GAME_INTERNET:
      case GameType::GAME_MODEM:
      case GameType::GAME_NULL_MODEM:
      case GameType::GAME_IPX:
      default:
        readini = TheSession().IsAftermath;
        break;
    }
    if (readini) {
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
      if (const auto fc = OpenGameFile("MPLAYER.INI"); fc && ini.Load(*fc)) {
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
    Fill_In_Data();
  } else {
    ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
    game::TheMouse().Show();
    WWMessageBox().Process(TXT_UNABLE_READ_SCENARIO);
    game::TheMouse().Hide();
    // TODO: bug - returns with ScenarioInit still raised (by this function and
    // by Read_Scenario_INI()), so the rest of the session plays as if a
    // scenario were being placed: TeamType ignores its team limit, for one.
    return false;
  }
  TheWorld().scenario_init()--;
  return true;
}

void Fill_In_Data() {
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
    TriggerType* tp = TheObjectHeaps().trigger_type().ActiveAt(index);

    DCHECK(tp != nullptr);

    if (base::Any(tp->AttachesTo() & TriggerAttachment::kMap)) {
      TheWorld().map_triggers().push_back(FindOrMakeTrigger(tp));
    }
    if (base::Any(tp->AttachesTo() & TriggerAttachment::kGeneral)) {
      TheWorld().logic_triggers().push_back(FindOrMakeTrigger(tp));
    }
    if (base::Any(tp->AttachesTo() & TriggerAttachment::kHouse)) {
      TheWorld().house_triggers().at(tp->house).push_back(
          FindOrMakeTrigger(tp));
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
    const TriggerType* tp = TheObjectHeaps().trigger_type().ActiveAt(index);
    if (tp->action1->type() == TriggerActionType::kAllowWin ||
        (tp->action_control != MULTI_ONLY &&
         tp->action2->type() == TriggerActionType::kAllowWin)) {
      HouseClass::As_Pointer(tp->house)->Blockage++;
    }
  }

  // Fill the silos from the starting money, if the scenario asks for it.
  // TODO: behaviour - this takes the silos' whole free capacity out of the
  // credits however few there are, so a house with less money than storage
  // starts in debt.
  if (TheScenario().IsMoneyTiberium) {
    for (const HousesType house : magic_enum::enum_values<HousesType>()) {
      HouseClass* hptr = HouseClass::As_Pointer(house);
      if (hptr != nullptr) {
        const int tomove = static_cast<int>(hptr->Capacity - hptr->Tiberium);
        hptr->Credits -= tomove;
        hptr->Tiberium += tomove;
      }
    }
  }

  // Count all non-destroyed bridges on the map.
  TheScenario().BridgeCount = TheMap().Intact_Bridge_Count();

  MapEditClass::All_To_Look(true);
}

void Post_Load_Game(int load_multi) {
  if (!load_multi) {
    TheMap().Overpass();
  }
  TheScenario().BridgeCount = TheMap().Intact_Bridge_Count();
  TheMap().Zone_Reset(kZoneFlagAll);
}

void Clear_Scenario() {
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

void Do_Win() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();
  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int x =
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
        .Print(TXT_SCENARIO_WON, {x, 180});
    speech_timer.Set(int64_t{kTimerSecond} * 3);
    // Let whatever is being said finish before the announcement.
    while (IsSpeaking()) {
    }
    Speak(VOX_ACCOMPLISHED);
    while (speech_timer.HasTimeLeft() || IsSpeaking()) {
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
  Start_Scenario(TheScenario().ScenarioName);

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

void Do_Lose() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();

  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);

  // Announce the loss.
  PixelView& view = TheScreen().visible_view();
  TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                     game::kTransparentBlack, FontType::kVcr,
                     TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
      .Print(TXT_SCENARIO_LOST, {x, 180});
  speech_timer.Set(int64_t{kTimerSecond} * 3);
  // Let whatever is being said finish before the announcement.
  while (IsSpeaking()) {
  }
  Speak(VOX_FAIL);
  while (speech_timer.HasTimeLeft() || IsSpeaking()) {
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
    Start_Scenario(TheScenario().ScenarioName, false);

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

// Follows Do_Win() and Do_Lose(); only a multiplayer game can end in a draw.
void Do_Draw() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();

  TheTheme().Queue_Song(THEME_QUIET);

  // Clear a multiplayer game's name, so ServiceRealTime() stops answering
  // game queries for it.
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }

  // The horizontal centre of the tactical view, for the announcement.
  const int x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);

  // Announce the draw.
  PixelView& view = TheScreen().visible_view();
  TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_RED),
                     game::kTransparentBlack, FontType::kVcr,
                     TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
      .Print(TXT_WOL_DRAW, {x, 180});
  speech_timer.Set(int64_t{kTimerSecond} * 3);
  // Let whatever is being said finish before the announcement.
  while (IsSpeaking()) {
  }
  Speak(VOX_CONTROL_EXIT);
  while (speech_timer.HasTimeLeft() || IsSpeaking()) {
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

void Do_Restart() {
  // Started before the restart, so the time spent loading counts towards it.
  engine::platform::Countdown<engine::platform::SystemTickSource> timer;
  timer.Set(int64_t{kTicksPerSecond} * 4);
  TheTheme().Queue_Song(THEME_QUIET);

  WWMessageBox().Process(TXT_RESTARTING, TXT_NONE);

  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheKeyboard().Clear();
  Start_Scenario(TheScenario().ScenarioName, false);

  // Start the mission timer from the value carried into this scenario.
  if (TheScenario().IsInheritTimer) {
    TheScenario().MissionTimer.Set(TheScenario().CarryOverTimer);
    TheScenario().MissionTimer.Start();
  }

  // Keep the "restarting" message up for at least four seconds.
  while (timer.HasTimeLeft()) {
    ServiceRealTime();
  }
  game::TheKeyboard().Clear();

  TheMap().Render();
}

BriefingAction Restate_Mission() {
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
  const int resume_btn = has_video ? TXT_RESUME_MISSION : TXT_OK;
  const int video_btn = has_video ? TXT_VIDEO : TXT_NONE;

  // Display mission briefing.
  const int clicked =
      ShowBriefingMessageBox(TheScenario().BriefingText, resume_btn, video_btn);
  if (clicked == video_btn && has_video) {
    return BriefingAction::kPlayVideo;
  }

  return BriefingAction::kResume;
}

// The briefing box's button ids. A click comes back from the gadget list as
// the id with kBriefingButtonFlag set.
static constexpr int kButton1 = 1;
static constexpr int kButton2 = 2;
static constexpr int kButton3 = 3;
static constexpr uint32_t kBriefingButtonFlag =
    0x8000;  // Set in a pressed button's key.

// Maximum characters to display per page of briefing text.
static constexpr size_t kMaxCharsPerPage = 512;

// Button 1 is on the left, button 2 on the right and button 3 ("MORE") in
// the middle. The box types the page out a character at a time, with a
// click and a short pause at each line break, then waits for a button.
int ShowBriefingMessageBox(std::string_view msg, int left_btn, int right_btn,
                           bool fade_to_black) {
  if (fade_to_black) {
    ThePalettes().black_palette().Set(kFadePaletteMedium, ServiceRealTime);
  }

  // 1 for button 1, 0 for button 2, 2 for button 3.
  int retval = 0;

  // Track which text ID each button position represents after shifting.
  int left_btn_text_id = left_btn;
  const int right_btn_text_id = right_btn;
  int selection = 0;
  // The buttons in their left-to-right order, which the arrow keys walk, and
  // the id of each.
  game::TextButton* buttons[3];
  bool display = true;  // The buttons need drawing.
  int realval[5];
  int morebutton = 3;  // Which button says "MORE": 3, or 1 once moved to 2.

  // A button with an empty text is not shown.
  std::string_view b1txt = TextString(left_btn);
  std::string_view b2txt = TextString(right_btn);
  std::string_view b3txt = [] {
    if (config::kIsFrench) {
      return "SUITE";
    }
    if (config::kIsGerman) {
      return "MEHR";
    }
    return "MORE";
  }();

  const auto briefsnd = MixArchive::RetrieveData("BRIEFING.AUD");

  Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_TYPE));

  // If the message fits on one page, hide the "MORE" button.
  if (msg.size() < kMaxCharsPerPage) {
    b3txt = {};
  }

  // With no text for button one, button two's text moves to it.
  if (b1txt.empty()) {
    b1txt = b2txt;
    b2txt = {};
    left_btn_text_id = right_btn;  // Button 1 now shows right_btn's text.
  }

  // With no text for button two, button three's text (always "MORE") moves
  // to it, and so does the "more" role.
  if (b2txt.empty() && !b3txt.empty()) {
    b2txt = b3txt;
    b3txt = {};
    morebutton = 1;
  }

  PixelView& view = TheScreen().visible_view();
  // The buttons and the page of text are both laid out in this font.
  const FontStyle font =
      TextFontStyle(FontType::k6PointGradient, TPF_USE_GRAD_PAL);
  // Size the buttons and note each one's first letter, its hotkey. All the
  // buttons are as wide as the widest, and at least 80 pixels.
  char b1char = '\0';
  char b2char = '\0';
  char b3char = '\0';
  int bwidth = 0;
  int bheight = 0;
  int numbuttons = 0;
  if (!b1txt.empty()) {
    b1char = static_cast<char>(toupper(b1txt.front()));

    bheight = FontLineHeight(font) + 2;
    bwidth = std::max(StringPixelWidth(font, b1txt) + 8, 80);
    if (!b2txt.empty()) {
      numbuttons = 2;
      b2char = static_cast<char>(toupper(b2txt.front()));
      bwidth = std::max(StringPixelWidth(font, b2txt) + 8, bwidth);

      if (!b3txt.empty()) {
        numbuttons = 3;
        b3char = static_cast<char>(toupper(b3txt.front()));
        bwidth = std::max(StringPixelWidth(font, b3txt) + 8, bwidth);
      }

    } else {
      numbuttons = 1;
    }
  }

  // Determine the portion of text to display on this page.
  // If text is longer than one page, truncate at the last space.
  std::string_view page_text = msg.substr(0, kMaxCharsPerPage - 1);
  if (page_text.size() < msg.size()) {
    const size_t last_space = page_text.rfind(' ');
    if (last_space != std::string_view::npos) {
      page_text = page_text.substr(0, last_space);
    }
  }

  // Buffer for Format_Window_String which modifies the string for word wrap.
  char buffer[kMaxCharsPerPage];
  // Copy to mutable buffer for Format_Window_String (which inserts newlines).
  page_text.copy(buffer, page_text.size());
  base::At(buffer, page_text.size()) = '\0';
  int width = 0;
  int height = 0;
  Format_Window_String(font, buffer, 300, width, height);
  // Room for the margins, and for the row of buttons when there is one.
  height += numbuttons == 0 ? 30 : 60;

  const int x = (view.width() - width) / 2;
  const int y = (view.height() - height) / 2;

  // Build all three buttons; only the ones with a text join the list. A lone
  // button 1 is centred.
  game::TextButton button1(
      kUiSkin, kButton1, b1txt, kButtonFont, kButtonFlags,
      base::Point{x + (numbuttons == 1 ? (width - bwidth) / 2 : 10),
                  y + height - (bheight + 5)},
      bwidth);

  game::TextButton button2(
      kUiSkin, kButton2, b2txt, kButtonFont, kButtonFlags,
      base::Point{x + width - (bwidth + 10), y + height - (bheight + 5)},
      bwidth);

  game::TextButton button3(kUiSkin, kButton3, b3txt, kButtonFont, kButtonFlags,
                           base::Point{0, y + height - (bheight + 5)});
  button3.SetPosition(
      base::Point{x + ((width - button3.width()) / 2), button3.y()});

  game::GadgetList buttonlist;
  // The highlighted button, as an index into `buttons`.
  int curbutton = 0;

  // Add the buttons left to right; the first one starts highlighted.
  if (numbuttons) {
    buttonlist.Add(button1);
    base::At(buttons, 0) = &button1;
    base::At(realval, 0) = kButton1;
    if (numbuttons > 2) {
      base::At(buttons, 1) = &button3;
      base::At(realval, 1) = kButton3;
      buttonlist.Add(button2);
      buttonlist.Add(button3);
      base::At(buttons, 2) = &button2;
      base::At(realval, 2) = kButton2;
      base::At(buttons, curbutton)->TurnOn();
    } else if (numbuttons == 2) {
      buttonlist.Add(button2);
      base::At(buttons, 1) = &button2;
      base::At(realval, 1) = kButton2;
      base::At(buttons, curbutton)->TurnOn();
    }
  }

  // Draw the paper background, the Soviet or the Allied one, and fade to its
  // palette.
  game::TheMouse().Hide();

  PaletteClass temp;
  const char* filename = "SOVPAPER.PCX";
  if (!IsSovietHouse(ThePlayer()->Class->House)) {
    filename = "ALIPAPER.PCX";
  }
  engine::gfx::DrawPcxFile(filename, TheScreen().hidden_view(), temp);
  TheScreen().hidden_view().BlitTo(TheScreen().visible_view());

  // Maps the font's sixteen colours onto the paper palette's ink.
  static const unsigned char _scorepal[] = {0, 1, 12, 13,  4,   5,   6,  7,
                                            8, 9, 10, 255, 252, 253, 14, 248};
  temp.Set(kFadePaletteMedium, ServiceRealTime);

  int bufindex = 0;

  game::TheKeyboard().Clear();

  // The text types out in the font the button constructors above selected
  // last (each measures itself in kButtonFont), recoloured through _scorepal.
  // That is not the style the page was wrapped in: it sets letters a pixel
  // closer and lines two pixels closer.
  FontStyle typed = TextFontStyle(kButtonFont, kButtonFlags);
  std::ranges::copy(_scorepal, typed.palette.begin());
  int xprint = x + 20;
  int yprint = y + 25;
  // Type the page out. '\r' is a break Format_Window_String() made and '@'
  // one the author wrote; character 20 is Westwood's space-tab code, which is
  // not drawn. A key press stops the pauses at the line breaks. The loop
  // reads the first character before testing for the end, hence the
  // non-empty `msg`.
  do {
    char bufprint[2];
    base::At(bufprint, 1) = 0;
    base::At(bufprint, 0) = base::At(buffer, bufindex);
    if (base::At(bufprint, 0) == '\r' || base::At(bufprint, 0) == '@') {
      xprint = x + 20;
      yprint += FontLineHeight(typed);

    } else {
      if (base::At(bufprint, 0) != 20) {
        TheScreen().visible_view().Print(typed, bufprint, xprint, yprint,
                                         game::kTransparentBlack,
                                         game::kTransparentBlack);
        xprint += CharPixelWidth(typed, base::At(bufprint, 0));
      }
    }
    if (base::At(bufprint, 0) == '\r' || base::At(bufprint, 0) == '@') {
      engine::audio::TheAudio().Play(briefsnd, 255,
                                     TheOptions().Normalize_Volume(135));
      engine::platform::Countdown<engine::platform::SystemTickSource> cd;
      cd.Set(5);
      do {
        ServiceRealTime();
      } while (!game::TheKeyboard().Peek() && cd.HasTimeLeft());
    }
  } while (base::At(buffer, ++bufindex));

  game::TheMouse().Show();
  game::TheKeyboard().Clear();

  if (!buttonlist.empty()) {
    bool process = true;  // loop while true
    bool pressed = false;
    while (process) {
      if (display) {
        display = false;

        game::TheMouse().Hide();
        // Redraw the buttons.
        buttonlist.DrawAll(view);
        game::TheMouse().Show();
      }

      // Invoke game callback.
      ServiceRealTime();

      // Fetch and process input.
      const engine::window::KeyNumber input =
          buttonlist.Input(view).key;  // user input
      switch (static_cast<uint32_t>(input)) {
        case kBriefingButtonFlag | uint32_t{kButton1}:
          selection = base::At(realval, 0);
          pressed = true;
          break;

        // TODO: bug - with two buttons or fewer realval[2] was never set, so
        // ESC selects an uninitialized value.
        case KN_ESC:
          if (numbuttons > 2) {
            selection = base::At(realval, 1);
            pressed = true;
          } else {
            selection = base::At(realval, 2);
            pressed = true;
          }
          break;

        case kBriefingButtonFlag | uint32_t{kButton2}:
          selection = kButton2;
          pressed = true;
          break;

        case kBriefingButtonFlag | uint32_t{kButton3}:
          selection = base::At(realval, 1);
          pressed = true;
          break;

        case KN_LEFT:
          if (numbuttons > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton--;
            if (curbutton < 0) {
              curbutton = numbuttons - 1;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (numbuttons > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton++;
            if (curbutton > numbuttons - 1) {
              curbutton = 0;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        // TODO: bug - `buttons` runs button 1, 3, 2 when there are three, so
        // with "MORE" highlighted this selects button 2, and with button 2
        // highlighted it selects "MORE". The id is realval[curbutton].
        case KN_RETURN:
          selection = curbutton + kButton1;
          pressed = true;
          break;

        // Check 'input' to see if it's the 1st char of button text
        default:
          if (!b1txt.empty() &&
              b1char ==
                  toupper(engine::window::KeyBuffer::ToAscii(KeyCode(input)))) {
            selection = kButton1;
            pressed = true;
          } else if (!b2txt.empty() &&
                     b2char == toupper(engine::window::KeyBuffer::ToAscii(
                                   KeyCode(input)))) {
            selection = kButton2;
            pressed = true;
          } else if (!b3txt.empty() &&
                     b3char == toupper(engine::window::KeyBuffer::ToAscii(
                                   KeyCode(input)))) {
            selection = kButton3;
            pressed = true;
          }
          break;
      }

      if (pressed) {
        switch (selection) {
          case kButton1:
            retval = 1;
            process = false;
            break;

          case kButton2:
            retval = 0;
            process = false;
            break;

          case kButton3:
            retval = 2;
            process = false;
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
  // pages).
  // TODO: bug - the + 1 skips the space the page was cut at, but a page cut
  // with no space in it loses its next character instead.
  if (retval == morebutton - 1 && msg.size() > page_text.size()) {
    return ShowBriefingMessageBox(msg.substr(page_text.size() + 1), left_btn,
                                  right_btn, /*fade_to_black=*/false);
  }

  // Restore the screen.
  game::TheMouse().Hide();
  // Now set the palette, depending on if we're going to show the video or
  // go back to the main menu.
  switch (retval) {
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
  return retval == 1 ? left_btn_text_id : right_btn_text_id;
}

void ScenarioClass::Set_Scenario_Name(int scenario, ScenarioPlayerType player,
                                      game::ScenarioDirType dir,
                                      ScenarioVarType var) {
  Scenario = scenario;

  char c_player = 0;  // character representing player type
  char c_dir = 0;     // character representing direction type
  char c_var = 0;     // character representing variation type
  char fname[engine::platform::kMaxFname + engine::platform::kMaxExt];

  // The player's side is the house's file-name prefix.
  switch (player) {
    case SCEN_PLAYER_SPAIN:
      c_player = HouseTypeClass::As_Reference(HOUSE_SPAIN).Prefix;
      break;

    case SCEN_PLAYER_GREECE:
      c_player = HouseTypeClass::As_Reference(HOUSE_GREECE).Prefix;
      break;

    case SCEN_PLAYER_USSR:
      c_player = HouseTypeClass::As_Reference(HOUSE_USSR).Prefix;
      break;

    case SCEN_PLAYER_JP:
      c_player = HouseTypeClass::As_Reference(HOUSE_JP).Prefix;
      break;

    // Multi player scenario.
    case ScenarioPlayerType::SCEN_PLAYER_NONE:
    case ScenarioPlayerType::SCEN_PLAYER_2PLAYER:
    case ScenarioPlayerType::SCEN_PLAYER_MPLAYER:
    default:
      c_player = HouseTypeClass::As_Reference(HOUSE_MULTI1).Prefix;
      break;
  }

  // The direction, east or west; SCEN_DIR_NONE picks one at random.
  switch (dir) {
    case game::SCEN_DIR_EAST:
      c_dir = 'E';
      break;

    case game::SCEN_DIR_WEST:
      c_dir = 'W';
      break;

    default:
    case game::SCEN_DIR_NONE:
      c_dir = PercentChance(50) ? 'W' : 'E';
      break;
  }

  // The variant letter.
  if (var == SCEN_VAR_NONE) {
    // Variants are numbered from A with no gaps, so count the files until
    // one is missing, then pick among those.
    int available = 0;  // Variations A.. that exist, in order.
    for (const ScenarioVarType candidate :
         magic_enum::enum_values<ScenarioVarType>()) {
      if (candidate == SCEN_VAR_LOSE) {
        break;
      }
      absl::SNPrintF(fname, sizeof(fname), "SC%c%02d%c%c.INI", c_player,
                     scenario, c_dir, 'A' + static_cast<int>(candidate));
      if (!GameFileExists(fname)) {
        break;
      }
      available++;
    }

    if (available == 0) {
      c_var = 'X';  // indicates an error
    } else {
      c_var = static_cast<char>('A' + RandomPick(0, available - 1));
    }
  } else {
    switch (var) {
      case SCEN_VAR_A:
        c_var = 'A';
        break;

      case SCEN_VAR_B:
        c_var = 'B';
        break;

      case SCEN_VAR_C:
        c_var = 'C';
        break;

      case SCEN_VAR_D:
        c_var = 'D';
        break;

      case ScenarioVarType::SCEN_VAR_NONE:
      case ScenarioVarType::SCEN_VAR_LOSE:
      default:
        c_var = 'L';
        break;
    }
  }

  // Two digits up to 99; from 100 the number is two base-36 characters,
  // the first always a letter, so the two forms cannot be mistaken.
  if (scenario < 100) {
    absl::SNPrintF(ScenarioName, sizeof(ScenarioName), "SC%c%02d%c%c.INI",
                   c_player, scenario, c_dir, c_var);
  } else {
    const char first = static_cast<char>((scenario / 36) + 'A');
    char second = static_cast<char>(scenario % 36);

    if (second < 10) {
      second += '0';
    } else {
      second = static_cast<char>(second - 10 + 'A');
    }

    absl::SNPrintF(ScenarioName, sizeof(ScenarioName), "SC%c%c%c%c%c.INI",
                   c_player, first, second, c_dir, c_var);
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
  Set_Scenario_Name(name.c_str());
}

void ScenarioClass::SetScenarioVariant(const ScenarioVarType variant) {
  base::SafeCopy(ScenarioName,
                 MissionWithVariant(ScenarioName, VariantLetter(variant)));
}

void ScenarioClass::Set_Scenario_Name(const char* name) {
  if (name != nullptr) {
    base::SafeCopy(ScenarioName, name);
    base::At(ScenarioName, std::ssize(ScenarioName) - 1) = '\0';

    // Two digits, or the base-36 pair Set_Scenario_Name() writes from 100 up.
    char buf[3];
    base::CopyBytes(base::ObjectBytes(buf),
                    std::as_bytes(base::Suffix(ScenarioName, 3)), 2);
    base::At(buf, 2) = '\0';
    if (base::At(buf, 0) > '9' || base::At(buf, 1) > '9') {
      char first = base::At(buf, 0);
      char second = base::At(buf, 1);
      if (first <= '9') {
        first -= '0';
      } else {
        first -= 'A';
      }

      if (second <= '9') {
        second -= '0';
      } else {
        second = static_cast<char>(second - 'A' + 10);
      }

      Scenario = (36 * first) + second;
    } else {
      Scenario = base::ParseIntegerOr<int>(buf, 0);
    }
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
bool Read_Scenario_INI(const char* fname, bool /*unused*/) {
  TheWorld().scenario_init()++;

  Clear_Scenario();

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
  const auto file = OpenGameFile(fname);
  if (!file ||
      ini.LoadVerified(*file) == engine::file::IniLoadResult::kFailed) {
    // TODO: bug - returns with ScenarioInit still raised; see Read_Scenario().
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
  // missing entry keeps what Clear_Scenario() left.
  const char* const BASIC = "Basic";
  base::SafeCopy(TheScenario().Description,
                 ini.GetString(BASIC, "Name", "<none>"));
  TheScenario().IntroMovie =
      GetVQType(ini, BASIC, "Intro", TheScenario().IntroMovie);
  TheScenario().BriefMovie =
      GetVQType(ini, BASIC, "Brief", TheScenario().BriefMovie);
  TheScenario().WinMovie = GetVQType(ini, BASIC, "Win", TheScenario().WinMovie);
  TheScenario().LoseMovie =
      GetVQType(ini, BASIC, "Lose", TheScenario().LoseMovie);
  TheScenario().ActionMovie =
      GetVQType(ini, BASIC, "Action", TheScenario().ActionMovie);
  TheScenario().IsToCarryOver =
      ini.GetBool(BASIC, "ToCarryOver", TheScenario().IsToCarryOver);
  TheScenario().IsToInherit =
      ini.GetBool(BASIC, "ToInherit", TheScenario().IsToInherit);
  TheScenario().IsInheritTimer =
      ini.GetBool(BASIC, "TimerInherit", TheScenario().IsInheritTimer);
  TheScenario().IsEndOfGame =
      ini.GetBool(BASIC, "EndOfGame", TheScenario().IsEndOfGame);
  TheScenario().IsTanyaEvac =
      ini.GetBool(BASIC, "CivEvac", TheScenario().IsTanyaEvac);
  TheScenario().TransitTheme = GetThemeType(ini, BASIC, "Theme", THEME_NONE);
  TheWorld().new_ini_format() = ini.GetInt(BASIC, "NewINIFormat", 0);
  TheScenario().CarryOverPercent =
      ini.GetFixed(BASIC, "CarryOverMoney", TheScenario().CarryOverPercent);
  TheScenario().CarryOverPercent.Saturate(1);
  // TODO: behaviour - Write_Scenario_INI() writes the cap divided by 100 but
  // this reads it as it is. Every shipped campaign map says CarryOverCap=0, so
  // no money ever carries over, whatever CarryOverMoney says (0.125 to 1 in
  // 32 of 42 maps); the editor most likely wrote a -1 (no limit) as 0.
  TheScenario().CarryOverCap =
      ini.GetInt(BASIC, "CarryOverCap", TheScenario().CarryOverCap);
  TheScenario().IsNoSpyPlane =
      ini.GetBool(BASIC, "NoSpyPlane", TheScenario().IsNoSpyPlane);
  TheScenario().IsSkipScore =
      ini.GetBool(BASIC, "SkipScore", TheScenario().IsSkipScore);
  TheScenario().IsOneTimeOnly =
      ini.GetBool(BASIC, "OneTimeOnly", TheScenario().IsOneTimeOnly);
  TheScenario().IsNoMapSel =
      ini.GetBool(BASIC, "SkipMapSelect", TheScenario().IsNoMapSel);
  TheScenario().IsTruckCrate =
      ini.GetBool(BASIC, "TruckCrate", TheScenario().IsTruckCrate);
  TheScenario().IsMoneyTiberium =
      ini.GetBool(BASIC, "FillSilos", TheScenario().IsMoneyTiberium);
  TheScenario().Percent = ini.GetInt(BASIC, "Percent", TheScenario().Percent);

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
        GetHousesType(ini, BASIC, "Player", HOUSE_GREECE));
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
    int carryover = 0;
    if (TheScenario().CarryOverCap != -1) {
      carryover = std::min(
          TheScenario().CarryOverMoney * TheScenario().CarryOverPercent,
          TheScenario().CarryOverCap);
    } else {
      carryover = TheScenario().CarryOverMoney * TheScenario().CarryOverPercent;
    }
    ThePlayer()->Credits += carryover;
    ThePlayer()->Control.InitialCredits += carryover;
  } else {
    Assign_Houses();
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
  engine::file::IniFile mini;
  if (const auto fc = OpenGameFile("MISSION.INI")) {
    mini.Load(*fc);
  }
  base::SafeCopy(TheScenario().BriefingText, mini.GetTextBlock(fname));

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
      Remove_AI_Players();
    }

    // The starting units go down as in a game, not as scenario objects, so
    // ScenarioInit is dropped for them.
    if (!TheDebugState().map_editor_active()) {
      const int save_init =
          TheWorld().scenario_init();  // turn ScenarioInit off
      TheWorld().scenario_init() = 0;
      Create_Units(ini.GetBool("Basic", "Official", false));
      TheWorld().scenario_init() = save_init;  // turn ScenarioInit back on
    }

    // Random crates: one a player, kept within the rules' bounds.
    if (TheSession().Options.Goodies) {
      int count = std::max(TheRules().CrateMinimum, TheSession().NumPlayers);
      count = std::min(count, TheRules().CrateMaximum);
      for (int index = 0; index < count; index++) {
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

void Write_Scenario_INI(const char* fname) {
  if constexpr (config::kCheatKeysEnabled) {
    engine::file::IniFile ini;

    // Load the old file first, so the entries the game reads but never
    // writes, which designers maintain by hand, survive.
    if (const auto file = OpenGameFile(fname)) {
      ini.LoadVerified(*file);
    }

    static const char* const BASIC = "Basic";
    ini.Clear(BASIC);
    ini.PutString(BASIC, "Name", TheScenario().Description);
    PutVQType(ini, BASIC, "Intro", TheScenario().IntroMovie);
    PutVQType(ini, BASIC, "Brief", TheScenario().BriefMovie);
    PutVQType(ini, BASIC, "Win", TheScenario().WinMovie);
    PutVQType(ini, BASIC, "Lose", TheScenario().LoseMovie);
    PutVQType(ini, BASIC, "Action", TheScenario().ActionMovie);
    PutHousesType(ini, BASIC, "Player", ThePlayer()->Class->House);
    PutThemeType(ini, BASIC, "Theme", TheScenario().TransitTheme);
    ini.PutFixed(BASIC, "CarryOverMoney", TheScenario().CarryOverPercent);
    ini.PutBool(BASIC, "ToCarryOver", TheScenario().IsToCarryOver);
    ini.PutBool(BASIC, "ToInherit", TheScenario().IsToInherit);
    ini.PutBool(BASIC, "TimerInherit", TheScenario().IsInheritTimer);
    ini.PutBool(BASIC, "CivEvac", TheScenario().IsTanyaEvac);
    ini.PutInt(BASIC, "NewINIFormat", 3);
    // TODO: behaviour - see the CarryOverCap read in Read_Scenario_INI().
    ini.PutInt(BASIC, "CarryOverCap", TheScenario().CarryOverCap / 100);
    ini.PutBool(BASIC, "EndOfGame", TheScenario().IsEndOfGame);
    ini.PutBool(BASIC, "NoSpyPlane", TheScenario().IsNoSpyPlane);
    ini.PutBool(BASIC, "SkipScore", TheScenario().IsSkipScore);
    ini.PutBool(BASIC, "OneTimeOnly", TheScenario().IsOneTimeOnly);
    ini.PutBool(BASIC, "SkipMapSelect", TheScenario().IsNoMapSel);
    ini.PutBool(BASIC, "Official", true);
    ini.PutBool(BASIC, "FillSilos", TheScenario().IsMoneyTiberium);
    ini.PutBool(BASIC, "TruckCrate", TheScenario().IsTruckCrate);
    ini.PutInt(BASIC, "Percent", TheScenario().Percent);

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
    if (const auto rawfile = OpenDiskFile(fname, FileAccess::kWrite)) {
      ini.SaveWithDigest(*rawfile);
    }
  }
}

// The house a player gets is their position in colour order: the lowest
// colour plays HOUSE_MULTI1. A player's ID becomes that house, which is also
// the connection ID the network code uses for them.
void Assign_Houses() {
  int assigned[kMaxPlayers];
  base::EnumArray<PlayerColorType, bool, 8> color_used{};
  HousesType house = HOUSE_NONE;
  HouseClass* housep = nullptr;
  int color = 0;

  for (int i = 0; i < kMaxPlayers; i++) {
    base::At(assigned, i) = 0;
    color_used.at(static_cast<PlayerColorType>(i)) = false;
  }

  // The human players, in order of their colours, which are unique.
  for (int i = 0; i < TheSession().Players.Count(); i++) {
    // Find the unassigned player with the lowest colour.
    int index = 0;
    PlayerColorType lowest_color = PCOLOR_NONE;
    for (int j = 0; j < TheSession().Players.Count(); j++) {
      if (base::At(assigned, j)) {
        continue;
      }
      if (lowest_color == PCOLOR_NONE ||
          TheSession().Players.at(j)->Color < lowest_color) {
        lowest_color = TheSession().Players.at(j)->Color;
        index = j;
      }
    }

    base::At(assigned, index) = 1;
    color_used.at(TheSession().Players.at(index)->Color) = true;

    // Give them the next multiplayer house.
    house = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    housep = HouseClass::As_Pointer(house);
    base::SafeCopy(housep->IniName, TheSession().Players.at(index)->Name);
    // A second copy that stays put for the whole game -- see InitialName.
    base::SafeCopy(housep->InitialName, TheSession().Players.at(index)->Name);
    housep->IsHuman = true;
    housep->Init_Data(TheSession().Players.at(index)->Color,
                      TheSession().Players.at(index)->House,
                      TheSession().Options.Credits);
    if (index == 0) {
      ThePlayer() = housep;
    }
    housep->Control.TechLevel = base::At(build_tech, TheWorld().build_level());

    housep->Assign_Handicap(TheScenario().Difficulty);

    TheSession().Players.at(index)->ID = house;
  }

  // The computer players take the houses after the humans'.
  for (int i = static_cast<int>(TheSession().Players.Count());
       i < TheSession().Players.Count() + TheSession().Options.AIPlayers; i++) {
    house = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    housep = HouseClass::As_Pointer(house);
    const HousesType pref_house = PercentChance(50) ? HOUSE_GREECE : HOUSE_USSR;

    // Pick a random colour no one has. There are eight colours and at most
    // eight players, so one is always free.
    while (true) {
      color = RandomPick(0, 7);
      if (!color_used.at(static_cast<PlayerColorType>(color))) {
        break;
      }
    }
    color_used.at(static_cast<PlayerColorType>(color)) = true;

    housep->IsHuman = false;
    housep->IsStarted = true;

    base::SafeCopy(housep->IniName, TextString(TXT_COMPUTER));

    if (TheSession().Type != GAME_NORMAL) {
      housep->IQ = TheRules().MaxIQ;
    }

    housep->Init_Data(static_cast<PlayerColorType>(color), pref_house,
                      TheSession().Options.Credits);
    housep->Control.TechLevel = base::At(build_tech, TheWorld().build_level());

    // With more than one human, the rules can make the computer a level
    // easier.
    DifficultyLevel difficulty = TheScenario().CDifficulty;

    if (TheSession().Players.Count() > 1 && TheRules().IsCompEasyBonus &&
        difficulty > DifficultyLevel::kEasy) {
      difficulty =
          static_cast<DifficultyLevel>(static_cast<int>(difficulty) - 1);
    }
    housep->Assign_Handicap(difficulty);
  }

  // Nobody plays the houses left over.
  for (int i = static_cast<int>(TheSession().Players.Count()) +
               TheSession().Options.AIPlayers;
       i < TheRules().MaxPlayers; i++) {
    house = static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    housep = HouseClass::As_Pointer(house);
    if (housep != nullptr) {
      housep->IsDefeated = true;
    }
  }
}

// Assign_Houses() has marked the houses in play, the humans' and then the
// computers', so the first AIPlayers houses not human are the computer
// players and the rest go. Clobber_All() deletes the house itself too.
static void Remove_AI_Players() {
  int aicount = 0;

  for (int i = 0; i < kMaxPlayers; i++) {
    const auto house =
        static_cast<HousesType>(i + static_cast<int>(HOUSE_MULTI1));
    HouseClass* housep = HouseClass::As_Pointer(house);
    if (!static_cast<bool>(housep->IsHuman)) {
      aicount++;
      if (aicount > TheSession().Options.AIPlayers) {
        housep->Clobber_All();
      }
    }
  }
}

static void Create_Units(bool official) {
  // The units each side gets: a row is open from its tech level on, and each
  // count of the row gives one of each type listed (UNIT_NONE gives nothing).
  static const struct {
    int MinLevel;
    UnitType AllyType[2];
    UnitType SovietType[2];
  } utable[] = {{4, {UNIT_MTANK2, UNIT_LTANK}, {UNIT_MTANK, UNIT_NONE}},
                {5, {UNIT_APC, UNIT_NONE}, {UNIT_V2_LAUNCHER, UNIT_NONE}},
                {8, {UNIT_ARTY, UNIT_JEEP}, {UNIT_MTANK, UNIT_NONE}},
                {10, {UNIT_MTANK2, UNIT_MTANK2}, {UNIT_HTANK, UNIT_NONE}}};
  static int num_units[std::size(utable)];  // # of each type of unit to create

  // The infantry, likewise; each count of a row gives that many soldiers.
  static const struct {
    int MinLevel;
    int AllyCount;
    InfantryType AllyType;
    int SovietCount;
    InfantryType SovietType;
  } itable[] = {
      {0, 1, INFANTRY_E1, 1, INFANTRY_E1},
      {2, 1, INFANTRY_E3, 1, INFANTRY_E2},
      {4, 1, INFANTRY_E3, 1, INFANTRY_E4},
      // Engineers, spies, thieves, medics and dogs were dropped from this
      // table: bug B478, inappropriate infantry given in a bases-off game.
  };
  static int
      num_infantry[std::size(itable)];  // # of each type of infantry to create

  Cell centroid{};  // The house's start position.
  Cell centerpt{};  // Where the current row's objects are gathered.

  int u_limit = 0;             // Number of utable rows open at this tech level.
  int i_limit = 0;             // Number of itable rows open at this tech level.
  TechnoClass* obj = nullptr;  // newly-created object
  int scaleval = 0;            // value to scale # units or infantry

  // Every house uses the local player's tech level, which comes from the
  // lobby's build level.
  for (int i = 0; i < std::ssize(utable); i++) {
    if (ThePlayer()->Control.TechLevel >= base::At(utable, i).MinLevel) {
      u_limit = i + 1;
    }
  }
  for (int i = 0; i < std::ssize(itable); i++) {
    if (ThePlayer()->Control.TechLevel >= base::At(itable, i).MinLevel) {
      i_limit = i + 1;
    }
  }

  // Two thirds of the lobby's unit count are vehicles, dealt round the open
  // utable rows; the rest are infantry, dealt round the itable rows.
  int tot_units =
      TheSession().Options.UnitCount * 2 / 3;  // total # units to create
  if (u_limit == 0) {
    tot_units = 0;
  }

  for (int i = 0; i < u_limit; i++) {
    base::At(num_units, i) = 0;
  }

  int j = 0;
  for (int i = 0; i < tot_units; i++) {
    base::At(num_units, j)++;
    j++;
    if (j >= u_limit) {
      j = 0;
    }
  }

  const int tot_infantry =
      TheSession().Options.UnitCount - tot_units;  // total # infantry to create

  for (int i = 0; i < i_limit; i++) {
    base::At(num_infantry, i) = 0;
  }

  j = 0;
  for (int i = 0; i < tot_infantry; i++) {
    base::At(num_infantry, j)++;
    j++;
    if (j >= i_limit) {
      j = 0;
    }
  }

  // Collect the start positions: the map's first waypoints that are set. The
  // designer should have set the first N, but a missing one is skipped
  // rather than trusted. `taken` marks the ones a house has.
  bool taken[26];
  Cell waypts[26];
  DCHECK(TheRules().MaxPlayers < std::ssize(waypts));
  int num_waypts = 0;

  // How many waypoints to draw from. With four players or fewer an official
  // map uses only its first four, so the players start in the positions the
  // designer meant for a small game; an unofficial map uses its first eight.
  int look_for = std::max(4, static_cast<int>(TheSession().Players.Count()) +
                                 TheSession().Options.AIPlayers);
  if (!official) {
    look_for = 8;
  }

  for (int waycount = 0; waycount < look_for; waycount++) {
    if (base::At(TheScenario().Waypoint, waycount) != Cell::None()) {
      base::At(waypts, num_waypts) = base::At(TheScenario().Waypoint, waycount);
      base::At(taken, num_waypts) = false;
      num_waypts++;
    }
  }

  // Make up each missing waypoint from a random cell that tracked units can
  // reach.
  const int deficiency = look_for - num_waypts;
  if (deficiency > 0) {
    for (int index = 0; index < deficiency; index++) {
      Cell trycell = Cell::FromXY(
          TheMap().MapCellX + RandomPick(0, TheMap().MapCellWidth - 1),
          TheMap().MapCellY + RandomPick(0, TheMap().MapCellHeight - 1));

      trycell = TheMap().Nearby_Location(trycell, SPEED_TRACK);
      base::At(waypts, num_waypts) = trycell;
      base::At(taken, num_waypts) = false;
      num_waypts++;
    }
  }

  // Every multiplayer house still in the game. A computer house gets the same
  // units as a human one, and with bases on the same MCV, though it has no
  // base-building AI to use it.
  int numtaken = 0;
  for (int slot = 0; slot < TheSession().MaxPlayers; slot++) {
    const auto house =
        static_cast<HousesType>(static_cast<int>(HOUSE_MULTI1) + slot);
    // Remove_AI_Players() has deleted the houses not in play.
    HouseClass* hptr = HouseClass::As_Pointer(house);
    if (hptr == nullptr) {
      continue;
    }

    // Pick the house's start position. The first house picks one at random;
    // each later one takes the one farthest from those already taken.
    if (numtaken == 0) {
      const int pick = RandomPick(0, num_waypts - 1);
      centroid = base::At(waypts, pick);
      base::At(taken, pick) = true;
      numtaken++;
    } else {
      int score[26];
      base::FillBytes(base::ObjectBytes(score), '\0', sizeof(score));

      // Score each free waypoint by the sum of its distances to the taken
      // ones.
      for (int index = 0; index < num_waypts; index++) {
        if (!base::At(taken, index)) {
          for (int trypoint = 0; trypoint < num_waypts; trypoint++) {
            if (base::At(taken, trypoint)) {
              base::At(score, index) +=
                  Distance(base::At(waypts, index).Center(),
                           base::At(waypts, trypoint).Center());
            }
          }
        }
      }

      // Take the highest score: the waypoint farthest from all the taken
      // ones.
      int best = 0;
      int bestvalue = 0;
      for (int searchindex = 0; searchindex < num_waypts; searchindex++) {
        if (base::At(score, searchindex) > bestvalue || bestvalue == 0) {
          bestvalue = base::At(score, searchindex);
          best = searchindex;
        }
      }

      centroid = base::At(waypts, best);
      base::At(taken, best) = true;
      numtaken++;
    }

    hptr->Center = centroid.Center();

    // With bases on, every house also gets an MCV, which carries its flag in
    // capture-the-flag.
    if (TheSession().Options.Bases) {
      scaleval = 1;
      obj = base::NewPooled<UnitClass>(UNIT_MCV, house);
      if ((!obj->Unlimbo(centroid.Center(), game::Direction::kNorth)) &&
          (!Scan_Place_Object(obj, centroid))) {
        base::DeletePooled(obj);
        obj = nullptr;
      }

      if (obj != nullptr) {
        hptr->FlagHome = Cell{};
        hptr->FlagLocation = Target{};
        if (TheSpecialFlags().capture_the_flag) {
          hptr->Flag_Attach(dynamic_cast<UnitClass*>(obj), true);
        }
      }
    } else {
      scaleval = 1;
    }

    // The vehicles, each row gathered round its own point near the start. A
    // computer house's guard their area; a human's just guard.
    for (int i = 0; i < u_limit; i++) {
      centerpt = Clip_Scatter(centroid, 4);

      for (j = 0; j < base::At(num_units, i) * scaleval; j++) {
        if (!IsSovietHouse(hptr->ActLike)) {
          for (const auto k : base::At(utable, i).AllyType) {
            if (k != UNIT_NONE) {
              obj = base::NewPooled<UnitClass>(k, house);
              if (!Scan_Place_Object(obj, centerpt)) {
                base::DeletePooled(obj);
              } else {
                if (!hptr->IsHuman) {
                  obj->Set_Mission(MISSION_GUARD_AREA);
                } else {
                  obj->Set_Mission(MISSION_GUARD);
                }
              }
            }
          }
        } else {
          for (const auto k : base::At(utable, i).SovietType) {
            if (k != UNIT_NONE) {
              obj = base::NewPooled<UnitClass>(k, house);
              if (!Scan_Place_Object(obj, centerpt)) {
                base::DeletePooled(obj);
              } else {
                if (!hptr->IsHuman) {
                  obj->Set_Mission(MISSION_GUARD_AREA);
                } else {
                  obj->Set_Mission(MISSION_GUARD);
                }
              }
            }
          }
        }
      }
    }

    // The infantry, likewise. Unlimbo() sends infantry hunting, so the
    // mission is set after it.
    for (int i = 0; i < i_limit; i++) {
      centerpt = Clip_Scatter(centroid, 4);

      for (j = 0; j < base::At(num_infantry, i) * scaleval; j++) {
        if (!IsSovietHouse(hptr->ActLike)) {
          for (int k = 0; k < base::At(itable, i).AllyCount; k++) {
            obj = base::NewPooled<InfantryClass>(base::At(itable, i).AllyType,
                                                 house);
            if (!Scan_Place_Object(obj, centerpt)) {
              base::DeletePooled(obj);
            } else {
              if (!hptr->IsHuman) {
                obj->Set_Mission(MISSION_GUARD_AREA);
              } else {
                obj->Set_Mission(MISSION_GUARD);
              }
            }
          }
        } else {
          for (int k = 0; k < base::At(itable, i).SovietCount; k++) {
            obj = base::NewPooled<InfantryClass>(base::At(itable, i).SovietType,
                                                 house);
            if (!Scan_Place_Object(obj, centerpt)) {
              base::DeletePooled(obj);
            } else {
              if (!hptr->IsHuman) {
                obj->Set_Mission(MISSION_GUARD_AREA);
              } else {
                obj->Set_Mission(MISSION_GUARD);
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
bool Scan_Place_Object(ObjectClass* obj, Cell cell) {
  TechnoClass* techno = nullptr;

  // First try to unlimbo the object in the given cell.
  if (TheMap().In_Radar(cell)) {
    techno = TheMap().at(cell).Cell_Techno();
    if ((!techno || (techno->What_Am_I() == RTTI_INFANTRY &&
                     obj->What_Am_I() == RTTI_INFANTRY)) &&
        obj->Unlimbo(cell.Center(), game::Direction::kNorth)) {
      return true;
    }
  }

  // Then ring by ring, out to 31 cells: the cell that far along each of the
  // eight directions, starting from a random one, and on a second pass the
  // same cells scattered by one, so the objects do not line up along spokes.
  // The nearest free cells fill first.
  for (int dist = 1; dist < 32; dist++) {
    game::Facing rot =
        RandomPick(game::Facing::kNorth,
                   game::Facing::kNorthWest);  // for object placement

    for (int tryval = 0; tryval < 2; tryval++) {
      for (game::Facing fcounter = game::Facing::kNorth;
           fcounter <= game::Facing::kNorthWest; fcounter++) {
        bool skipit = false;

        Cell newcell = Clip_Move(cell, rot, dist);

        if (tryval > 0) {
          newcell = Clip_Scatter(newcell, 1);
        }

        // The scatter can land back on the centre, which was tried already.
        if (newcell == cell) {
          skipit = true;
        }

        if (!skipit) {
          techno = TheMap().at(newcell).Cell_Techno();
          if ((!techno || (techno->What_Am_I() == RTTI_INFANTRY &&
                           obj->What_Am_I() == RTTI_INFANTRY)) &&
              obj->Unlimbo(newcell.Center(), game::Direction::kNorth)) {
            return true;
          }
        }

        rot++;
        if (rot > game::Facing::kNorthWest) {
          rot = game::Facing::kNorth;
        }
      }
    }
  }

  return false;
}

static Cell Clip_Scatter(Cell cell, int maxdist) {
  int x = cell.x();
  int y = cell.y();

  // The playable map's bounds.
  const int xmin = TheMap().MapCellX;
  const int xmax = xmin + TheMap().MapCellWidth - 1;
  const int ymin = TheMap().MapCellY;
  const int ymax = ymin + TheMap().MapCellHeight - 1;

  const int xdist = RandomPick(0, maxdist);
  if (PercentChance(50)) {
    x += xdist;
    x = std::min(x, xmax);
  } else {
    x -= xdist;
    x = std::max(x, xmin);
  }

  const int ydist = RandomPick(0, maxdist);
  if (PercentChance(50)) {
    y += ydist;
    y = std::min(y, ymax);
  } else {
    y -= ydist;
    y = std::max(y, ymin);
  }

  return Cell::FromXY(x, y);
}

static Cell Clip_Move(Cell cell, game::Facing facing, int dist) {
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
      y -= dist;
      break;

    case game::Facing::kNorthEast:
      x += dist;
      y -= dist;
      break;

    case game::Facing::kEast:
      x += dist;
      break;

    case game::Facing::kSouthEast:
      x += dist;
      y += dist;
      break;

    case game::Facing::kSouth:
      y += dist;
      break;

    case game::Facing::kSouthWest:
      x -= dist;
      y += dist;
      break;

    case game::Facing::kWest:
      x -= dist;
      break;

    case game::Facing::kNorthWest:
      x -= dist;
      y -= dist;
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
void Disect_Scenario_Name(const char* name_data, int& scenario,
                          ScenarioPlayerType& player,
                          game::ScenarioDirType& dir, ScenarioVarType& var) {
  if (name_data == nullptr) {
    return;
  }

  const std::string_view name(name_data);
  if (name.size() < 7) {
    return;
  }

  // The number: two digits, or the base-36 pair used from 100 up.
  char buf[3];
  base::SafeCopy(buf, name.substr(3, 2));
  base::At(buf, 2) = '\0';
  char first = base::At(buf, 0);
  char second = base::At(buf, 1);
  if (first <= '9' && second <= '9') {
    scenario = base::ParseIntegerOr<int>(buf, 0);
  } else {
    if (first <= '9') {
      first -= '0';
    } else {
      if (first >= 'a' && first <= 'z') {
        first -= 'a';
      } else {
        first -= 'A';
      }
    }
    if (second <= '9') {
      second -= '0';
    } else {
      if (second >= 'a' && second <= 'z') {
        second = static_cast<char>(second - 'a' + 10);
      } else {
        second = static_cast<char>(second - 'A' + 10);
      }
    }
    scenario = (36 * first) + second;
  }

  // The side, by the house prefix; anything else reads as the Allies.
  player = SCEN_PLAYER_GREECE;
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_SPAIN).Prefix) {
    player = SCEN_PLAYER_SPAIN;
  }
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_GREECE).Prefix) {
    player = SCEN_PLAYER_GREECE;
  }
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_USSR).Prefix) {
    player = SCEN_PLAYER_USSR;
  }

  // The direction: anything but 'E' reads as west.
  dir = game::SCEN_DIR_EAST;
  if (name.at(5) == 'E') {
    dir = game::SCEN_DIR_EAST;
  } else {
    dir = game::SCEN_DIR_WEST;
  }

  // The variant, lettered from A.
  var = SCEN_VAR_A;
  var = static_cast<ScenarioVarType>(name.at(6) - 'A' +
                                     static_cast<int>(SCEN_VAR_A));
}

}  // namespace ra
