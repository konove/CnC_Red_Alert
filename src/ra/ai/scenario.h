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

// The current scenario's state (Scenario) and the scenario life cycle:
// reading and writing the scenario INI, starting a mission with its movies and
// briefing, the win, lose, draw and restart sequences, and the multiplayer
// setup that hands houses to players and gives them their starting units.

#ifndef CNC_RED_ALERT_RA_AI_SCENARIO_H_
#define CNC_RED_ALERT_RA_AI_SCENARIO_H_

#include <algorithm>
#include <string_view>

#include "absl/base/attributes.h"
#include "base/array.h"
#include "base/fixed.h"
#include "base/random.h"
#include "base/strings/safe_string.h"
#include "engine/platform/platform.h"
#include "engine/platform/timer.h"
#include "game/core/game_clock.h"
#include "game/sim/enums.h"
#include "ra/assets/theme.h"
#include "ra/core/cell.h"
#include "ra/core/defines.h"

class ArchiveReader;
class ArchiveWriter;

namespace ra {

class ObjectClass;

// The state of the scenario being played: what its INI's [Basic] section
// set, the waypoints, the mission timers, the trigger globals and the
// carryover between campaign missions. There is one, TheScenario(); it is
// saved field by field through Serialize().
class Scenario {
 public:
  // The number of bookmarked map views.
  static constexpr int kBookmarkCount = 4;
  // The size of the file name's buffer, its terminator included.
  static constexpr int kFileNameSize =
      engine::platform::kMaxFname + engine::platform::kMaxExt;
  // Waypoints 0..97 are the scenario's lettered waypoints; the last three
  // slots are reserved for the home cell, reinforcement arrivals and special
  // airdrop reinforcements. Each holds a cell, or Cell::None() when it is
  // unassigned. A cell only has a flag saying it carries a waypoint, so
  // finding which one means scanning this array.
  static constexpr int kWaypointCount = 101;
  static constexpr int kLetterWaypointCount = kWaypointCount - 3;
  static constexpr int kSpecialWaypoint = kWaypointCount - 1;
  static constexpr int kReinforcementWaypoint = kWaypointCount - 2;
  static constexpr int kHomeWaypoint = kLetterWaypointCount;

  // Every value is a placeholder until a scenario is read: ReadScenarioIni()
  // fills them in.
  Scenario();

  // Field-wise saved-game state; read and write share this field list.
  template <class Archive>
  void Serialize(Archive& ar);

  // Sets the scenario number and builds the file name as
  // SC<player><NN><dir><variant>.INI. `player` picks the house prefix (any
  // multiplayer kind uses the multiplayer one). SCEN_DIR_NONE picks east or
  // west at random. With SCEN_VAR_NONE a variant is picked at random among the
  // A, B, C... maps that exist, or 'X' when none does; SCEN_VAR_LOSE gives 'L'.
  // Scenarios from 100 up write their number as two base-36 letters instead of
  // two digits. Draws from the synchronized random number generator.
  void SetScenarioName(int number, ScenarioPlayerType player,
                       game::ScenarioDirType direction = game::SCEN_DIR_NONE,
                       ScenarioVarType variant = SCEN_VAR_NONE);

  // Sets the file name to `name` and reads the scenario number back from its
  // fourth and fifth characters.
  void SetScenarioName(std::string_view name);

  // Moves on to the next scenario number of the current campaign, keeping the
  // rest of the name. `variant` picks which of that scenario's maps to play;
  // SCEN_VAR_NONE keeps the current variant letter.
  void AdvanceToNextScenario(ScenarioVarType variant = SCEN_VAR_NONE);

  // Switches to another map of the current scenario.
  void SetScenarioVariant(ScenarioVarType variant);

  // Sets trigger global `global` (0..29) to `value`. A change sets
  // global_changed() and rearms the other event of every trigger that waits on
  // this global, so an elapsed-time event paired with it starts counting
  // again. Returns the previous value, or false when `global` is out of range.
  bool SetGlobal(int global, bool value);

  // Starts the chronosphere flash: the palette fades to black and white over
  // kGrayFadeTime, then back to colour (see UpdateGrayFade()).
  void StartGrayFade();

  // Turns the chronosphere fade round: the palette fades back to colour over
  // kGrayFadeTime from wherever it is.
  void StartColorFade();

  // Advances the palette fade StartGrayFade() started. Called once a game
  // frame.
  void UpdateGrayFade();

  // Returns true if `waypoint` is an index into the waypoints, the three
  // reserved slots included.
  static constexpr bool IsWaypoint(const int waypoint) {
    return waypoint >= 0 && waypoint < kWaypointCount;
  }
  // Returns true if `waypoint` is one the scenario's designer places and
  // names by its letters, which leaves out the three reserved slots.
  static constexpr bool IsLetterWaypoint(const int waypoint) {
    return waypoint >= 0 && waypoint < kLetterWaypointCount;
  }

  // The random number generator of the game logic. Every machine of a network
  // game draws from it in the same order, so it must stay in sync.
  [[nodiscard]] const RandomClass& sync_rng() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return sync_rng_;
  }
  RandomClass& mutable_sync_rng() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return sync_rng_;
  }

  // The difficulty of the human player.
  [[nodiscard]] DifficultyLevel difficulty() const { return difficulty_; }
  void set_difficulty(const DifficultyLevel value) { difficulty_ = value; }

  // The difficulty of the computer players.
  [[nodiscard]] DifficultyLevel computer_difficulty() const {
    return computer_difficulty_;
  }
  void set_computer_difficulty(const DifficultyLevel value) {
    computer_difficulty_ = value;
  }

  // Reset at the start of each mission, so it holds the mission's elapsed
  // time.
  [[nodiscard]] const engine::platform::Stopwatch<game::FrameTickSource>&
  elapsed_time() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return elapsed_time_;
  }
  engine::platform::Stopwatch<game::FrameTickSource>& mutable_elapsed_time()
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return elapsed_time_;
  }

  // Waypoint `index` (IsWaypoint()), or Cell::None() when it is unassigned.
  [[nodiscard]] Cell waypoint(const int index) const {
    return base::At(waypoints_, index);
  }
  void set_waypoint(const int index, const Cell cell) {
    base::At(waypoints_, index) = cell;
  }
  // Unassigns every waypoint.
  void ClearWaypoints() { std::ranges::fill(waypoints_, Cell::None()); }

  // The mission countdown shown on the game screen. Triggers start, stop,
  // change and test it to make a mission time-limited.
  [[nodiscard]] const engine::platform::Countdown<game::FrameTickSource>&
  mission_timer() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return mission_timer_;
  }
  engine::platform::Countdown<game::FrameTickSource>& mutable_mission_timer()
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return mission_timer_;
  }

  // When it runs out, the shroud (if regrowth is on) grows back one step.
  [[nodiscard]] const engine::platform::Countdown<game::FrameTickSource>&
  shroud_timer() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return shroud_timer_;
  }
  engine::platform::Countdown<game::FrameTickSource>& mutable_shroud_timer()
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return shroud_timer_;
  }

  // The scenario number, read back from the file name.
  [[nodiscard]] int number() const { return number_; }
  void set_number(const int value) { number_ = value; }

  // The theater of the scenario's map.
  [[nodiscard]] TheaterType theater() const { return theater_; }
  void set_theater(const TheaterType value) { theater_ = value; }

  // The scenario's file name, e.g. "SCG01EA.INI".
  [[nodiscard]] std::string_view file_name() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return file_name_;
  }
  void set_file_name(const std::string_view text) {
    base::SafeCopy(file_name_, text);
  }
  // Character `index` of the file name, '\0' past its end.
  [[nodiscard]] char file_name_at(const int index) const {
    return base::At(file_name_, index);
  }

  // The scenario's title, from [Basic] Name.
  [[nodiscard]] std::string_view title() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return title_;
  }
  void set_title(const std::string_view text) { base::SafeCopy(title_, text); }

  // Played before the briefing movie when the mission starts.
  [[nodiscard]] VQType intro_movie() const { return intro_movie_; }
  void set_intro_movie(const VQType value) { intro_movie_ = value; }

  // The briefing. Without one, the briefing text is shown instead.
  [[nodiscard]] VQType briefing_movie() const { return briefing_movie_; }
  void set_briefing_movie(const VQType value) { briefing_movie_ = value; }

  // Played when the mission is won.
  [[nodiscard]] VQType win_movie() const { return win_movie_; }
  void set_win_movie(const VQType value) { win_movie_ = value; }

  // Played when the mission is lost.
  [[nodiscard]] VQType lose_movie() const { return lose_movie_; }
  void set_lose_movie(const VQType value) { lose_movie_ = value; }

  // Played right after the briefing, just before the game.
  [[nodiscard]] VQType action_movie() const { return action_movie_; }
  void set_action_movie(const VQType value) { action_movie_ = value; }

  // The full briefing text, shown again when the player asks to restate the
  // mission objectives.
  [[nodiscard]] std::string_view briefing_text() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return briefing_text_;
  }
  void set_briefing_text(const std::string_view text) {
    base::SafeCopy(briefing_text_, text);
  }

  // The theme started with the action movie; it keeps playing into the game.
  // Theme::kNone queues the first theme instead.
  [[nodiscard]] Theme action_theme() const { return action_theme_; }
  void set_action_theme(const Theme value) { action_theme_ = value; }

  // The fraction of carryover_credits() the next scenario's player starts
  // with.
  [[nodiscard]] Fixed carryover_fraction() const { return carryover_fraction_; }
  void set_carryover_fraction(const Fixed value) {
    carryover_fraction_ = value;
  }

  // The credits the player had at the end of the previous scenario.
  [[nodiscard]] int carryover_credits() const { return carryover_credits_; }
  void set_carryover_credits(const int value) { carryover_credits_ = value; }

  // The most money that carries over whatever carryover_fraction() says; -1
  // means no limit.
  [[nodiscard]] int carryover_cap() const { return carryover_cap_; }
  void set_carryover_cap(const int value) { carryover_cap_ = value; }

  // How far, in percent, the computer's base is to be built up at the start.
  [[nodiscard]] int base_percent() const { return base_percent_; }
  void set_base_percent(const int value) { base_percent_ = value; }

  // Trigger global `index` (0..29): flags triggers set and test, kept for the
  // whole mission.
  [[nodiscard]] bool global(const int index) const {
    return base::At(globals_, index);
  }
  // Clears every global, without the trigger handling SetGlobal() does.
  void ClearGlobals() { std::ranges::fill(globals_, false); }

  // Bookmarked map view `index` (0..kBookmarkCount - 1).
  [[nodiscard]] Cell bookmark(const int index) const {
    return base::At(bookmarks_, index);
  }
  void set_bookmark(const int index, const Cell cell) {
    base::At(bookmarks_, index) = cell;
  }
  // Points every bookmark at `cell`.
  void ResetBookmarks(const Cell cell) { std::ranges::fill(bookmarks_, cell); }

  // The number of intact bridges in the current game.
  [[nodiscard]] int bridge_count() const { return bridge_count_; }
  void set_bridge_count(const int value) { bridge_count_ = value; }

  // The mission timer carried into the next scenario (when it inherits the
  // timer) and restored when the scenario restarts.
  [[nodiscard]] int carryover_timer() const { return carryover_timer_; }
  void set_carryover_timer(const int value) { carryover_timer_ = value; }

  // Set when a bridge is destroyed, for the triggers that wait on one.
  [[nodiscard]] bool bridge_changed() const { return bridge_changed_; }
  void set_bridge_changed(const bool value) { bridge_changed_ = value; }

  // Set when a global changes, so the global-change trigger events are
  // checked.
  [[nodiscard]] bool global_changed() const { return global_changed_; }
  void set_global_changed(const bool value) { global_changed_ = value; }

  // Whether the buildings and units of this scenario are recorded at the end
  // for a later scenario to recreate.
  [[nodiscard]] bool carries_over() const { return carries_over_; }
  void set_carries_over(const bool value) { carries_over_ = value; }

  // Whether this scenario starts by recreating the objects an earlier one
  // recorded.
  [[nodiscard]] bool inherits_objects() const { return inherits_objects_; }
  void set_inherits_objects(const bool value) { inherits_objects_ = value; }

  // Whether Tanya or a civilian entering a transport is evacuated.
  [[nodiscard]] bool evacuates_civilians() const {
    return evacuates_civilians_;
  }
  void set_evacuates_civilians(const bool value) {
    evacuates_civilians_ = value;
  }

  // Whether the chronosphere palette fade runs back towards colour.
  [[nodiscard]] bool fading_to_color() const { return fading_to_color_; }

  // Whether this is the side's last mission: winning it plays the ending and
  // the credits.
  [[nodiscard]] bool is_last_mission() const { return is_last_mission_; }
  void set_is_last_mission(const bool value) { is_last_mission_ = value; }

  // Whether the mission countdown carries over from the previous scenario.
  [[nodiscard]] bool inherits_timer() const { return inherits_timer_; }
  void set_inherits_timer(const bool value) { inherits_timer_ = value; }

  // Whether the spy plane stays unavailable even where it would otherwise
  // appear.
  [[nodiscard]] bool no_spy_plane() const { return no_spy_plane_; }
  void set_no_spy_plane(const bool value) { no_spy_plane_ = value; }

  // Whether the score screen (and the "mission accomplished" voice) is
  // skipped when the scenario is won.
  [[nodiscard]] bool skips_score() const { return skips_score_; }
  void set_skips_score(const bool value) { skips_score_ = value; }

  // Whether winning returns to the main menu instead of going on to another
  // scenario.
  [[nodiscard]] bool is_one_time_only() const { return is_one_time_only_; }
  void set_is_one_time_only(const bool value) { is_one_time_only_ = value; }

  // Whether the map selection is skipped: the next scenario is this one's
  // variant B.
  [[nodiscard]] bool skips_map_selection() const {
    return skips_map_selection_;
  }
  void set_skips_map_selection(const bool value) {
    skips_map_selection_ = value;
  }

  // Whether trucks drop wood crates when they explode.
  [[nodiscard]] bool trucks_drop_crates() const { return trucks_drop_crates_; }
  void set_trucks_drop_crates(const bool value) { trucks_drop_crates_ = value; }

  // Whether the starting money is put in the silos as ore.
  [[nodiscard]] bool fills_silos() const { return fills_silos_; }
  void set_fills_silos(const bool value) { fills_silos_ = value; }

  // The period of the end-game check for an automatic sonar pulse, which
  // reveals a player who has nothing but submarines left.
  [[nodiscard]] const engine::platform::Countdown<game::FrameTickSource>&
  auto_sonar_timer() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return auto_sonar_timer_;
  }
  engine::platform::Countdown<game::FrameTickSource>& mutable_auto_sonar_timer()
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return auto_sonar_timer_;
  }

  // Whether the local player of a two-player game has offered a draw.
  [[nodiscard]] bool local_proposes_draw() const {
    return local_proposes_draw_;
  }
  void set_local_proposes_draw(const bool value) {
    local_proposes_draw_ = value;
  }

  // Whether the other player of a two-player game has offered a draw.
  [[nodiscard]] bool other_proposes_draw() const {
    return other_proposes_draw_;
  }
  void set_other_proposes_draw(const bool value) {
    other_proposes_draw_ = value;
  }

 private:
  RandomClass sync_rng_;
  DifficultyLevel difficulty_{DifficultyLevel::kNormal};
  DifficultyLevel computer_difficulty_{DifficultyLevel::kNormal};
  engine::platform::Stopwatch<game::FrameTickSource> elapsed_time_;
  Cell waypoints_[kWaypointCount]{};
  engine::platform::Countdown<game::FrameTickSource> mission_timer_;
  engine::platform::Countdown<game::FrameTickSource> shroud_timer_;
  int number_{1};
  TheaterType theater_{THEATER_TEMPERATE};
  char file_name_[kFileNameSize]{};
  char title_[kDescripMax]{};
  VQType intro_movie_{VQ_NONE};
  VQType briefing_movie_{VQ_NONE};
  VQType win_movie_{VQ_NONE};
  VQType lose_movie_{VQ_NONE};
  VQType action_movie_{VQ_NONE};
  char briefing_text_[1024]{};
  Theme action_theme_{Theme::kNone};
  // The house the player was to be. Obsolete: only the save game holds it.
  HousesType player_house_{HOUSE_GREECE};
  Fixed carryover_fraction_;
  int carryover_credits_{0};
  int carryover_cap_{0};
  int base_percent_{0};
  bool globals_[30]{};
  Cell bookmarks_[kBookmarkCount]{};
  int bridge_count_{0};
  int carryover_timer_{0};
  bool bridge_changed_ : 1 {false};
  bool global_changed_ : 1 {false};
  bool carries_over_ : 1 {false};
  bool inherits_objects_ : 1 {false};
  bool evacuates_civilians_ : 1 {false};
  bool fading_to_gray_ : 1 {false};
  bool fading_to_color_ : 1 {false};
  bool is_last_mission_ : 1 {false};
  bool inherits_timer_ : 1 {false};
  bool no_spy_plane_ : 1 {false};
  bool skips_score_ : 1 {false};
  bool is_one_time_only_ : 1 {false};
  bool skips_map_selection_ : 1 {false};
  bool trucks_drop_crates_ : 1 {false};
  bool fills_silos_ : 1 {false};
  engine::platform::Countdown<game::FrameTickSource> fade_timer_;
  engine::platform::Countdown<game::FrameTickSource> auto_sonar_timer_;
  bool local_proposes_draw_ = false;
  bool other_proposes_draw_ = false;
};

// The parts of a scenario file name ("SCG01EA.INI").
struct ScenarioNameParts {
  int scenario = 0;
  ScenarioPlayerType player = SCEN_PLAYER_NONE;
  game::ScenarioDirType dir = game::SCEN_DIR_NONE;
  ScenarioVarType var = SCEN_VAR_NONE;
};

// Splits a scenario file name into its number, side, direction and variant.
// A name shorter than seven characters gives the defaults: 0 and no side,
// direction or variant.
ScenarioNameParts ParseScenarioName(std::string_view name);

// Rebuilds the state a save game does not hold: the bridge count and the
// movement zones, and the terrain overpass unless `is_multiplayer` says this is
// a multiplayer game (the overpass draws random numbers, and machines that
// saved on different frames would fall out of sync).
void RebuildAfterLoad(bool is_multiplayer);

// Clears the old scenario and reads scenario `name` (with the Aftermath rules
// for an Aftermath multiplayer game), then fills in the state that follows
// from it. Shows a message box and returns false when it cannot be read.
bool LoadScenario(std::string_view name);

// Reads scenario `name` and starts it: the intro and briefing movies (or the
// briefing text when there is no briefing movie), then the action movie with
// its theme. `briefing` is false when restarting, which skips the movies.
// Returns false when the scenario cannot be read.
bool StartScenario(std::string_view name, bool briefing = true);

// Throws away everything the current scenario created, ready for the next
// one to be read: the scenario's flags and timers, the triggers, the map and
// every object.
void ClearScenario();

// Ends the mission in defeat: announces it, plays the losing movie and offers
// a replay, which restarts the scenario. In a multiplayer game it scores the
// game and ends it instead.
void EndInDefeat();

// Ends the mission in victory: announces it, plays the winning movie and the
// score screen, then the map selection, and starts the next scenario with the
// player's money and any carried-over objects. The last mission of a side
// plays the ending and the credits instead; a one-time-only mission returns to
// the menu. In a multiplayer game it scores the game and ends it instead.
void EndInVictory();

// Ends a multiplayer game in a draw: stops the game, shows the "battle
// control terminated" screen and scores it as neither a win nor a loss.
void EndInDraw();

// Restarts the mission from its beginning after the player asked to, with
// the mission timer it started with.
void RestartMission();

// Fills in what a freshly read scenario implies but does not hold: the
// buildables, the movement zones, the starting view, the trigger lists, the
// revealed ring around the map, the carried-over objects, the houses' "allow
// win" counts, the silos' ore and the bridge count.
void DeriveScenarioState();

extern template void Scenario::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void Scenario::Serialize<ArchiveReader>(ArchiveReader&);

// Writes the current scenario to `file_name` for the scenario editor, keeping
// the entries of an existing file this does not write. Does nothing in a
// build without the cheat keys.
void WriteScenarioIni(std::string_view file_name);

// Clears the current scenario and reads scenario `file_name`: makes sure the CD
// that holds it is in the drive, reapplies the rules with the scenario's
// overrides, then reads the houses, team types, triggers, map, objects, base
// and briefing. In a multiplayer game it then hands the houses to the players,
// gives them their starting units and places the crates. Returns false when
// the file cannot be read.
bool ReadScenarioIni(std::string_view file_name);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_SCENARIO_H_
