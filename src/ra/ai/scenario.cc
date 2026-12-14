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
#include "base/enum_array.h"
#include "base/fixed.h"
#include "base/flags.h"
#include "base/point.h"
#include "base/strings/safe_string.h"
#include "engine/file/disk_file.h"
#include "engine/file/file_access.h"
#include "engine/file/game_file.h"
#include "engine/file/ini_file.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/carryover.h"
#include "ra/ai/multiplayer_start.h"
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
#include "ra/objects/template.h"
#include "ra/objects/terrain.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/objects/vessel.h"
#include "ra/objects/weapon.h"
#include "ra/screens/briefing.h"
#include "ra/screens/credits_roll.h"
#include "ra/screens/goptions.h"
#include "ra/screens/mapsel.h"
#include "ra/screens/movie.h"
#include "ra/screens/score.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/startup.h"
#include "ra/startup/startup_options.h"
#include "ra/ui/dialog.h"
#include "ra/ui/message_dialog.h"
#include "ra/ui/msglist.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;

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

// The period of the end-game check for an automatic sonar pulse.
static constexpr int64_t kAutoSonarPeriod = int64_t{kTicksPerSecond} * 40;

// Clears the visible screen.
static void ClearScreen() {
  TheScreen().visible_page().view().Clear();
}

// Starts the mission timer from the value carried into the scenario just
// started, if it inherits one. Reading the scenario stopped it.
static void StartInheritedMissionTimer() {
  if (TheScenario().inherits_timer()) {
    TheScenario().mutable_mission_timer().Set(TheScenario().carryover_timer());
    TheScenario().mutable_mission_timer().Start();
  }
}

// Every ending restores the normal cursor, hides it, and fades out the music.
// Clearing the multiplayer game name also stops ServiceRealTime() from
// answering queries about the game.
static void BeginEnding() {
  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheMouse().Hide();
  TheThemePlayer().FadeOut();
  if (TheSession().Type != GAME_NORMAL) {
    base::At(TheSession().GameName, 0) = 0;
  }
}

// Prints `text` across the middle of the tactical view and says `voice` over
// it, then waits until three seconds have passed and the speech is over.
static void Announce(const char* text, const VoxType voice) {
  const int center_x =
      TheMap().TacPixelX + (Lepton_To_Pixel(TheMap().TacLeptonWidth) / 2);
  PixelView& view = TheScreen().visible_view();
  TextPrinter(view, {.scheme = &ThePalettes().color_remaps().at(PCOLOR_RED),
                     .back = game::kTransparentBlack,
                     .font = FontType::kVcr,
                     .flags = TPF_CENTER | TPF_USE_GRAD_PAL | TPF_DROPSHADOW})
      .Print(text, {center_x, 180});
  engine::platform::Countdown<engine::platform::SystemTickSource>
      announcement_timer;
  announcement_timer.Set(int64_t{kTimerSecond} * 3);
  // Let whatever is being said finish before the announcement.
  while (IsSpeaking()) {
    ServiceRealTime();
  }
  Speak(voice);
  while (announcement_timer.HasTimeLeft() || IsSpeaking()) {
    ServiceRealTime();
  }
}

// Scores a multiplayer game, unless a recording is being played back, and
// ends it.
static void EndMultiplayerGame() {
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

// The variants are lettered from 'A' in enum order.
static char VariantLetter(const ScenarioVarType variant) {
  return static_cast<char>('A' + static_cast<int>(variant));
}

namespace {

// Clears `ref` when it names a slot of `heap` that holds no object. `owner`
// and `field` say where it was read from, for the log.
template <class T>
void DropIfUnfilled(T*& ref, game::ObjectHeap<T>& heap,
                    const std::string_view owner,
                    const std::string_view field) {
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

// The other members start empty, zero or stopped from their initializers.
// The shroud timer is not seeded from the rules: the scenario is built before
// Game installs them, and ClearScenario() zeroes it at the start of every
// scenario anyway. LogicClass::AI() refills it from Rule.ShroudRate.
Scenario::Scenario() : auto_sonar_timer_(kAutoSonarPeriod) {
  std::ranges::fill(waypoints_, Cell::None());
}

void Scenario::SetScenarioName(const int number,
                               const ScenarioPlayerType player,
                               const game::ScenarioDirType direction,
                               const ScenarioVarType variant) {
  number_ = number;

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
                                          VariantLetter(candidate)))) {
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
    variant_letter = variant == SCEN_VAR_LOSE ? 'L' : VariantLetter(variant);
  }

  // Two digits up to 99; from 100 the number is two base-36 characters,
  // the first always a letter, so the two forms cannot be mistaken.
  if (number < 100) {
    absl::SNPrintF(file_name_, sizeof(file_name_), "SC%c%02d%c%c.INI",
                   side_letter, number, direction_letter, variant_letter);
  } else {
    const char high_digit = static_cast<char>((number / 36) + 'A');
    char low_digit = static_cast<char>(number % 36);

    if (low_digit < 10) {
      low_digit += '0';
    } else {
      low_digit = static_cast<char>(low_digit - 10 + 'A');
    }

    absl::SNPrintF(file_name_, sizeof(file_name_), "SC%c%c%c%c%c.INI",
                   side_letter, high_digit, low_digit, direction_letter,
                   variant_letter);
  }
}

void Scenario::SetScenarioName(const std::string_view name) {
  base::SafeCopy(file_name_, name);
  const std::string_view stored(file_name_);
  number_ = ParseScenarioNumber(stored.size() > 3 ? stored.substr(3, 2)
                                                  : std::string_view{});
}

void Scenario::AdvanceToNextScenario(const ScenarioVarType variant) {
  std::string name = MissionWithNumber(file_name_, number_ + 1);
  if (variant != SCEN_VAR_NONE) {
    name = MissionWithVariant(name, VariantLetter(variant));
  }
  // This also reads the new number back into number_.
  SetScenarioName(name);
}

void Scenario::SetScenarioVariant(const ScenarioVarType variant) {
  base::SafeCopy(file_name_,
                 MissionWithVariant(file_name_, VariantLetter(variant)));
}

bool Scenario::SetGlobal(const int global, const bool value) {
  if (global < 0 || global >= std::ssize(globals_)) {
    return false;
  }
  const bool previous = base::At(globals_, global);
  if (previous == value) {
    return previous;
  }
  base::At(globals_, global) = value;
  global_changed_ = true;

  // A trigger that waits on this global usually pairs it with an
  // elapsed-time event: rearm that other event, so its time counts from the
  // change.
  const auto waits_on_global = [global](const TriggerEvent& event) {
    return (event.type() == TriggerEventType::kGlobalSet ||
            event.type() == TriggerEventType::kGlobalClear) &&
           event.value() == global;
  };
  for (int index = 0; index < TheObjectHeaps().trigger().Count(); index++) {
    TriggerInstance* trigger = TheObjectHeaps().trigger().ActiveAt(index);
    if (waits_on_global(trigger->type()->event1)) {
      trigger->RearmEvent2();
    }
    if (waits_on_global(trigger->type()->event2)) {
      trigger->RearmEvent1();
    }
  }
  return previous;
}

void Scenario::StartGrayFade() {
  fading_to_gray_ = true;
  fading_to_color_ = false;
  fade_timer_.Set(kGrayFadeTime);
}

// The saturation follows the timer: down to grey as the black-and-white fade
// runs out, then back up as the colour fade does. The last frame of each
// fade still draws, at the end value, before the flag clears.
void Scenario::StartColorFade() {
  fading_to_gray_ = false;
  fading_to_color_ = true;
  fade_timer_.Set(kGrayFadeTime);
}

void Scenario::UpdateGrayFade() {
  if (fading_to_color_) {
    if (fade_timer_.IsFinished()) {
      fading_to_color_ = false;
    }
    const Fixed saturation =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(kGrayFadeTime - fade_timer_.Remaining()),
              kGrayFadeTime);
    TheOptions().ShowPalette(saturation);
  }
  if (fading_to_gray_) {
    if (fade_timer_.IsFinished()) {
      fading_to_gray_ = false;
    }
    const Fixed saturation =
        TheOptions().Get_Saturation() *
        Fixed(static_cast<int>(fade_timer_.Remaining()), kGrayFadeTime);
    TheOptions().ShowPalette(saturation);
    // Grey reached: turn round and fade back to colour.
    if (!fading_to_gray_) {
      fading_to_color_ = true;
      fade_timer_.Set(kGrayFadeTime);
    }
  }
}

// The name is SC<side><number><direction><variant>: the side at [2], the
// number at [3..4], the direction at [5] and the variant letter at [6].
ScenarioNameParts ParseScenarioName(const std::string_view name) {
  ScenarioNameParts parts;
  if (name.size() < 7) {
    return parts;
  }

  parts.scenario = ParseScenarioNumber(name.substr(3, 2));

  // The side, by the house prefix; anything else reads as the Allies.
  parts.player = SCEN_PLAYER_GREECE;
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_SPAIN).Prefix) {
    parts.player = SCEN_PLAYER_SPAIN;
  }
  if (name.at(2) == HouseTypeClass::As_Reference(HOUSE_USSR).Prefix) {
    parts.player = SCEN_PLAYER_USSR;
  }

  // The direction: anything but 'E' reads as west.
  parts.dir = name.at(5) == 'E' ? game::SCEN_DIR_EAST : game::SCEN_DIR_WEST;

  // The variant, lettered from A.
  parts.var = static_cast<ScenarioVarType>(name.at(6) - 'A' +
                                           static_cast<int>(SCEN_VAR_A));
  return parts;
}

void RebuildAfterLoad(const bool is_multiplayer) {
  if (!is_multiplayer) {
    TheMap().Overpass();
  }
  TheScenario().set_bridge_count(TheMap().Intact_Bridge_Count());
  TheMap().Zone_Reset(kZoneFlagAll);
}

// The INI read and DeriveScenarioState() run with ScenarioInit raised, which
// tells
// the object code that it is placing a scenario rather than playing one.
bool LoadScenario(const std::string_view name) {
  ClearScenario();
  TheWorld().scenario_init()++;
  if (!ReadScenarioIni(name)) {
    ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
    game::TheMouse().Show();
    MessageDialog().Show(TXT_UNABLE_READ_SCENARIO);
    game::TheMouse().Hide();
    // Left raised, the rest of the session would play as if a scenario were
    // being placed: TeamType would ignore its team limit, for one.
    TheWorld().scenario_init()--;
    return false;
  }

  // An Aftermath multiplayer game plays by MPLAYER.INI's rules on top of the
  // scenario's, and that file is on the Aftermath CD.
  if (TheSession().Type != GAME_NORMAL && TheSession().IsAftermath) {
    // CD index 3 is the Aftermath CD; index 5 is the DVD, which holds
    // everything.
    const int cd_index = Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60);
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
  TheWorld().scenario_init()--;
  return true;
}

bool StartScenario(const std::string_view name, const bool briefing) {
  TheThemePlayer().Stop();
  TheWorld().is_tanya_dead() = TheWorld().save_tanya();
  if (!LoadScenario(name)) {
    return false;
  }

  // LoadScenario() has made sure the scenario's CD is in; from here on any
  // CD will do.
  TheGameState().required_cd() = -1;

  if (briefing) {
    ClearScreen();
    Play_Movie(TheScenario().intro_movie());
    Play_Movie(TheScenario().briefing_movie());
  }

  // Without a briefing movie (none named, or its file missing), the briefing
  // text stands in for it.
  // Not in a -QUITFRAME run: nobody is there to read the mission and press
  // OK, and the run would wait at the box until it was killed.
  if (TheSession().Type == GAME_NORMAL &&
      TheStartupOptions().quit_at_frame < 0 && !HasBriefingMovie()) {
    // A movie may have hidden the mouse; the box needs it.
    game::TheMouse().ForceShow();
    RestateMission();
  }

  if (briefing) {
    ClearScreen();
    Play_Movie(TheScenario().action_movie(), TheScenario().action_theme());
  }

  if (TheScenario().action_theme() == Theme::kNone) {
    TheThemePlayer().Queue(magic_enum::enum_values<Theme>().front());
  }

  // Apply the options now that LoadScenario() has set up the palette they
  // adjust.
  TheOptions().Set();

  return true;
}

void ClearScenario() {
  TheScenario().mutable_mission_timer().Set(0);
  TheScenario().mutable_mission_timer().Stop();
  TheScenario().mutable_elapsed_time().Reset();
  TheScenario().mutable_shroud_timer().Set(0);
  TheScenario().set_intro_movie(VQ_NONE);
  TheScenario().set_briefing_movie(VQ_NONE);
  TheScenario().set_win_movie(VQ_NONE);
  TheScenario().set_lose_movie(VQ_NONE);
  TheScenario().set_action_movie(VQ_NONE);
  TheScenario().set_no_spy_plane(false);
  TheScenario().set_evacuates_civilians(false);
  TheScenario().set_is_last_mission(false);
  TheScenario().set_inherits_timer(false);
  TheScenario().set_carries_over(false);
  TheScenario().set_skips_score(false);
  TheScenario().set_is_one_time_only(false);
  TheScenario().set_trucks_drop_crates(false);
  TheScenario().set_fills_silos(false);
  TheScenario().set_skips_map_selection(false);
  TheScenario().set_carryover_cap(0);
  TheScenario().set_carryover_fraction(Fixed(0));
  TheScenario().set_action_theme(Theme::kNone);
  TheScenario().set_base_percent(0);

  TheScenario().ClearGlobals();

  TheWorld().map_triggers().clear();
  TheWorld().logic_triggers().clear();

  for (auto& triggers : TheWorld().house_triggers()) {
    triggers.clear();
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

  TheScenario().ClearWaypoints();

  // For endgame auto-sonar pulse.
  TheWorld().auto_sonar_pulse() = false;

  // Stalemate games.
  TheScenario().set_local_proposes_draw(false);
  TheScenario().set_other_proposes_draw(false);
}

void EndInDefeat() {
  BeginEnding();

  Announce(TextString(TXT_SCENARIO_LOST), VOX_FAIL);

  // A multiplayer game ends here, with its score.
  if (TheSession().Type != GAME_NORMAL) {
    EndMultiplayerGame();
    return;
  }

  ClearScreen();
  DLOG(INFO) << "Trying to play lose movie";
  Play_Movie(TheScenario().lose_movie());

  // Offer to play the same scenario again ("Yes" is the first button, so
  // Process() returns 0 for it). A recording being played back just ends.
  ThePalettes().game_palette().Set();
  game::TheMouse().Show();
  if (!TheSession().Play &&
      !MessageDialog().Show(TXT_TO_REPLAY, TXT_YES, TXT_NO)) {
    game::TheMouse().Hide();
    game::TheKeyboard().Clear();
    StartScenario(TheScenario().file_name(), false);

    StartInheritedMissionTimer();

    TheMap().Render();
  } else {
    game::TheMouse().Hide();
    TheGameState().active() = false;
  }

  ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
  game::TheMouse().Show();
}

void EndInVictory() {
  BeginEnding();

  // Announce the win, unless this campaign mission skips the score (the ant
  // missions announce it anyway).
  if (TheSession().Type != GAME_NORMAL || !TheScenario().skips_score() ||
      TheWorld().ants_enabled()) {
    TheMap().Flag_To_Redraw(true);
    TheMap().Render();
    Announce(TextString(TXT_SCENARIO_WON), VOX_ACCOMPLISHED);
  }

  // A multiplayer game ends here, with its score.
  if (TheSession().Type != GAME_NORMAL) {
    EndMultiplayerGame();
    return;
  }

  ClearScreen();
  Play_Movie(TheScenario().win_movie());

  game::TheKeyboard().Clear();

  TheWorld().save_tanya() = TheWorld().is_tanya_dead();
  TheScenario().set_carryover_timer(
      static_cast<int>(TheScenario().mission_timer().Remaining()));

  // A recording being played back has no ending screens.
  if (!TheSession().Play) {
    if (!TheScenario().skips_score()) {
      TheWorld().score().Presentation();
    }

    // A one-time-only mission goes straight back to the menu; the side's last
    // mission plays its ending and the credits first.
    if (TheScenario().is_one_time_only() || TheScenario().is_last_mission()) {
      if (!TheScenario().is_one_time_only()) {
        Play_Movie(ThePlayer()->ActLike == HOUSE_USSR ? VQ_SOVFINAL
                                                      : VQ_ALLYEND);
        ShowCredits();
      }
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
    } else if (TheScenario().skips_map_selection()) {
      TheScenario().SetScenarioVariant(SCEN_VAR_B);
    } else {
      TheScenario().AdvanceToNextScenario(ChooseMissionVariant());
    }

    game::TheKeyboard().Clear();
  }

  TheScenario().set_carryover_credits(static_cast<int>(ThePlayer()->Credits));

  // Record the scenario's objects for a later scenario to recreate.
  if (TheScenario().carries_over()) {
    // Only one list is kept, so this scenario's replaces any earlier one.
    TheWorld().carryover().clear();
    RecordCarryover(TheObjectHeaps().building());
    RecordCarryover(TheObjectHeaps().unit());
    RecordCarryover(TheObjectHeaps().infantry());
    RecordCarryover(TheObjectHeaps().vessel());
  }

  // The file name now names the next scenario.
  StartScenario(TheScenario().file_name());

  StartInheritedMissionTimer();

  TheMap().Render();
  ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
  game::TheMouse().Show();
}

// Follows EndInVictory() and EndInDefeat(); only a multiplayer game can end in
// a draw.
void EndInDraw() {
  BeginEnding();

  Announce(TXT_WOL_DRAW, VOX_CONTROL_EXIT);

  EndMultiplayerGame();
}

void RestartMission() {
  // Started before the restart, so the time spent loading counts towards it.
  engine::platform::Countdown<engine::platform::SystemTickSource> message_timer;
  message_timer.Set(int64_t{kTicksPerSecond} * 4);
  TheThemePlayer().FadeOut();

  MessageDialog().Show(TXT_RESTARTING, TXT_NONE);

  TheMap().Set_Default_Mouse(MOUSE_NORMAL);
  game::TheKeyboard().Clear();
  StartScenario(TheScenario().file_name(), false);

  StartInheritedMissionTimer();

  // Keep the "restarting" message up for at least four seconds.
  while (message_timer.HasTimeLeft()) {
    ServiceRealTime();
  }
  game::TheKeyboard().Clear();

  TheMap().Render();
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
    TheScenario().ResetBookmarks(
        TheScenario().waypoint(Scenario::kHomeWaypoint));
    TheMap().Set_Tactical_Position(TheScenario()
                                       .waypoint(Scenario::kHomeWaypoint)
                                       .Offset(-(MAP_CELL_W * 8) - 10)
                                       .Center());
  }

  // Distribute the triggers to the working lists of what they attach to.
  for (int index = 0; index < TheObjectHeaps().trigger_type().Count();
       index++) {
    TriggerType* trigger_type = TheObjectHeaps().trigger_type().ActiveAt(index);

    DCHECK(trigger_type != nullptr);

    HouseClass* const house = HouseClass::As_Pointer(trigger_type->house);
    const TriggerAttachment attachments = trigger_type->AttachesTo();
    const bool on_map = base::Any(attachments & TriggerAttachment::kMap);
    const bool on_logic = base::Any(attachments & TriggerAttachment::kGeneral);
    const bool on_house =
        house != nullptr && base::Any(attachments & TriggerAttachment::kHouse);
    if (on_map || on_logic || on_house) {
      TriggerInstance* const trigger = FindOrMakeTrigger(trigger_type);
      if (trigger == nullptr) {
        // A full heap leaves no trigger to fire or release a win blockage.
        continue;
      }
      if (on_map) {
        TheWorld().map_triggers().push_back(trigger);
      }
      if (on_logic) {
        TheWorld().logic_triggers().push_back(trigger);
      }
      if (on_house) {
        TheWorld().house_triggers().at(trigger_type->house).push_back(trigger);
      }
    }

    // Count "allow win" once per type, including types attached only to
    // objects or cells. The second action only runs outside MULTI_ONLY.
    if (house != nullptr &&
        (trigger_type->action1->type() == TriggerActionType::kAllowWin ||
         (trigger_type->action_control != MULTI_ONLY &&
          trigger_type->action2->type() == TriggerActionType::kAllowWin))) {
      house->Blockage++;
    }
  }

  TheWorld().scenario_init()--;

  // Reveal the ring of cells just outside the playable map, so its edge
  // shows no wall of shroud.
  const auto reveal = [](const int x, const int y) {
    CellClass& cell = TheMap().at(Cell::FromXY(x, y));
    cell.IsVisible = cell.IsMapped = true;
  };
  for (int x = TheMap().MapCellX - 1;
       x < TheMap().MapCellX + TheMap().MapCellWidth + 1; x++) {
    reveal(x, TheMap().MapCellY - 1);
    reveal(x, TheMap().MapCellY + TheMap().MapCellHeight);
  }
  for (int y = TheMap().MapCellY;
       y < TheMap().MapCellY + TheMap().MapCellHeight; y++) {
    reveal(TheMap().MapCellX - 1, y);
    reveal(TheMap().MapCellX + TheMap().MapCellWidth, y);
  }

  // Recreate the objects an earlier scenario carried over.
  if (TheScenario().inherits_objects()) {
    for (const auto& object : TheWorld().carryover()) {
      object.Recreate();
    }
  }

  // Fill the silos from the starting money, if the scenario asks for it.
  // TODO: behaviour - this takes the silos' whole free capacity out of the
  // credits however few there are, so a house with less money than storage
  // starts in debt.
  if (TheScenario().fills_silos()) {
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
  TheScenario().set_bridge_count(TheMap().Intact_Bridge_Count());

  MapEditClass::All_To_Look(true);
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
    ini.PutString(kBasic, "Name", TheScenario().title());
    PutVQType(ini, kBasic, "Intro", TheScenario().intro_movie());
    PutVQType(ini, kBasic, "Brief", TheScenario().briefing_movie());
    PutVQType(ini, kBasic, "Win", TheScenario().win_movie());
    PutVQType(ini, kBasic, "Lose", TheScenario().lose_movie());
    PutVQType(ini, kBasic, "Action", TheScenario().action_movie());
    PutHousesType(ini, kBasic, "Player", ThePlayer()->Class->House);
    PutThemeType(ini, kBasic, "Theme", TheScenario().action_theme());
    ini.PutFixed(kBasic, "CarryOverMoney", TheScenario().carryover_fraction());
    ini.PutBool(kBasic, "ToCarryOver", TheScenario().carries_over());
    ini.PutBool(kBasic, "ToInherit", TheScenario().inherits_objects());
    ini.PutBool(kBasic, "TimerInherit", TheScenario().inherits_timer());
    ini.PutBool(kBasic, "CivEvac", TheScenario().evacuates_civilians());
    ini.PutInt(kBasic, "NewINIFormat", 3);
    // TODO: behaviour - see the CarryOverCap read in ReadScenarioIni().
    ini.PutInt(kBasic, "CarryOverCap", TheScenario().carryover_cap() / 100);
    ini.PutBool(kBasic, "EndOfGame", TheScenario().is_last_mission());
    ini.PutBool(kBasic, "NoSpyPlane", TheScenario().no_spy_plane());
    ini.PutBool(kBasic, "SkipScore", TheScenario().skips_score());
    ini.PutBool(kBasic, "OneTimeOnly", TheScenario().is_one_time_only());
    ini.PutBool(kBasic, "SkipMapSelect", TheScenario().skips_map_selection());
    ini.PutBool(kBasic, "Official", true);
    ini.PutBool(kBasic, "FillSilos", TheScenario().fills_silos());
    ini.PutBool(kBasic, "TruckCrate", TheScenario().trucks_drop_crates());
    ini.PutInt(kBasic, "Percent", TheScenario().base_percent());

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

    if (!std::string_view(TheScenario().briefing_text()).empty()) {
      ini.PutTextBlock("Briefing", TheScenario().briefing_text());
    }
    if (const auto out_file = OpenDiskFile(file_name, FileAccess::kWrite)) {
      ini.SaveWithDigest(*out_file);
    }
  }
}

// The order of the reads matters: houses before anything they own, team
// types before the triggers that name them, triggers before the objects that
// carry them, and the map (which sets the theater) before the objects on it.
// ServiceRealTime() between the steps keeps the sound and network alive
// through a long load.
bool ReadScenarioIni(const std::string_view file_name) {
  TheWorld().scenario_init()++;

  ClearScenario();

  // Make sure the CD holding the scenario is in the drive. Only a campaign
  // game or an official multiplayer map needs one: a user's map is on the
  // hard drive, already found (ST 3/1/97), and so is an official map that
  // was downloaded. CD 0 is Allied, 1 Soviet, 2 Counterstrike and 3
  // Aftermath; -1 means any CD.
  if ((TheSession().Type == GAME_NORMAL || TheSession().ScenarioIsOfficial) &&
      !absl::EqualsIgnoreCase(TheScenario().file_name(), "download.tmp")) {
    const char side = TheScenario().file_name_at(2);
    const bool is_ant_mission = side == 'A';
    int& required_cd = TheGameState().required_cd();
    if (TheScenario().number() == 1 && !is_ant_mission) {
      // Scenario 1 is on every CD, except the first ant mission ('A' is the
      // ant campaign's prefix).
      required_cd = -1;
    } else if (TheSession().Type != GAME_NORMAL) {
      // A multiplayer map from Counterstrike needs its CD, or Aftermath's,
      // which holds it too, so an Aftermath CD already in the drive stays
      // there; an Aftermath map needs the Aftermath CD. The original
      // multiplayer maps are on every CD.
      required_cd = -1;
      if (IsMissionCounterstrike(TheScenario().file_name())) {
        required_cd =
            Is_Aftermath_Installed() ||
                    Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60) == 3
                ? 3
                : 2;
      }
      if (IsMissionAftermath(TheScenario().file_name())) {
        required_cd = 3;
      }
    } else if (TheScenario().number() >= 20 || is_ant_mission) {
      // A campaign mission numbered 20 or above, and any ant mission, is
      // from an expansion: from 36 up Aftermath, below that Counterstrike.
      required_cd = TheScenario().number() >= 36 && !is_ant_mission ? 3 : 2;
    } else if (side == 'U') {
      // A mission of the original game: the Soviet or the Allied CD, by the
      // side in the name.
      required_cd = 1;
    } else if (side == 'G') {
      required_cd = 0;
    }
    // Before asking for a CD swap, put the palette up so the request is not
    // drawn on a black screen. A campaign game asking for an original Red
    // Alert CD clears the screen first instead of leaving the map up. A DVD
    // (index 5) holds every CD.
    const int cd_index = Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60);
    if ((!Using_DVD() || cd_index != 5) && cd_index != required_cd) {
      if ((required_cd == 0 || required_cd == 1) &&
          TheSession().Type == GAME_NORMAL) {
        TheScreen().visible_view().Clear();
      }
      ThePalettes().game_palette().Set(kFadePaletteFast, ServiceRealTime);
    }
    if (!Force_CD_Available(required_cd)) {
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
  TheScenario().set_title(ini.GetString(kBasic, "Name", "<none>"));
  TheScenario().set_intro_movie(
      GetVQType(ini, kBasic, "Intro", TheScenario().intro_movie()));
  TheScenario().set_briefing_movie(
      GetVQType(ini, kBasic, "Brief", TheScenario().briefing_movie()));
  TheScenario().set_win_movie(
      GetVQType(ini, kBasic, "Win", TheScenario().win_movie()));
  TheScenario().set_lose_movie(
      GetVQType(ini, kBasic, "Lose", TheScenario().lose_movie()));
  TheScenario().set_action_movie(
      GetVQType(ini, kBasic, "Action", TheScenario().action_movie()));
  TheScenario().set_carries_over(
      ini.GetBool(kBasic, "ToCarryOver", TheScenario().carries_over()));
  TheScenario().set_inherits_objects(
      ini.GetBool(kBasic, "ToInherit", TheScenario().inherits_objects()));
  TheScenario().set_inherits_timer(
      ini.GetBool(kBasic, "TimerInherit", TheScenario().inherits_timer()));
  TheScenario().set_is_last_mission(
      ini.GetBool(kBasic, "EndOfGame", TheScenario().is_last_mission()));
  TheScenario().set_evacuates_civilians(
      ini.GetBool(kBasic, "CivEvac", TheScenario().evacuates_civilians()));
  TheScenario().set_action_theme(
      GetThemeType(ini, kBasic, "Theme", Theme::kNone));
  TheWorld().new_ini_format() = ini.GetInt(kBasic, "NewINIFormat", 0);
  TheScenario().set_carryover_fraction(ini.GetFixed(
      kBasic, "CarryOverMoney", TheScenario().carryover_fraction()));
  TheScenario().carryover_fraction().Saturate(1);
  // TODO: behaviour - WriteScenarioIni() writes the cap divided by 100 but
  // this reads it as it is. Every shipped campaign map says CarryOverCap=0, so
  // no money ever carries over, whatever CarryOverMoney says (0.125 to 1 in
  // 32 of 42 maps); the editor most likely wrote a -1 (no limit) as 0.
  TheScenario().set_carryover_cap(
      ini.GetInt(kBasic, "CarryOverCap", TheScenario().carryover_cap()));
  TheScenario().set_no_spy_plane(
      ini.GetBool(kBasic, "NoSpyPlane", TheScenario().no_spy_plane()));
  TheScenario().set_skips_score(
      ini.GetBool(kBasic, "SkipScore", TheScenario().skips_score()));
  TheScenario().set_is_one_time_only(
      ini.GetBool(kBasic, "OneTimeOnly", TheScenario().is_one_time_only()));
  TheScenario().set_skips_map_selection(ini.GetBool(
      kBasic, "SkipMapSelect", TheScenario().skips_map_selection()));
  TheScenario().set_trucks_drop_crates(
      ini.GetBool(kBasic, "TruckCrate", TheScenario().trucks_drop_crates()));
  TheScenario().set_fills_silos(
      ini.GetBool(kBasic, "FillSilos", TheScenario().fills_silos()));
  TheScenario().set_base_percent(
      ini.GetInt(kBasic, "Percent", TheScenario().base_percent()));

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
    ThePlayer()->Assign_Handicap(TheScenario().difficulty());
    // The money carried over from the previous mission; a cap of -1 means no
    // limit.
    int carryover_credits =
        TheScenario().carryover_credits() * TheScenario().carryover_fraction();
    if (TheScenario().carryover_cap() != -1) {
      carryover_credits =
          std::min(carryover_credits, TheScenario().carryover_cap());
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
  TheScenario().set_briefing_text(mission_ini.GetTextBlock(file_name));

  if (TheScenario().briefing_text().empty()) {
    TheScenario().set_briefing_text(ini.GetTextBlock("Briefing"));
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
      CreateStartingUnits(ini.GetBool(kBasic, "Official", false));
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

}  // namespace ra
