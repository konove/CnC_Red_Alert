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

// The current scenario's state (ScenarioClass) and the scenario life cycle:
// reading and writing the scenario INI, starting a mission with its movies and
// briefing, the win, lose, draw and restart sequences, and the multiplayer
// setup that hands houses to players and gives them their starting units.

#ifndef CNC_RED_ALERT_RA_AI_SCENARIO_H_
#define CNC_RED_ALERT_RA_AI_SCENARIO_H_

#include <string_view>

#include "base/fixed.h"
#include "base/random.h"
#include "engine/platform/platform.h"
#include "engine/platform/timer.h"
#include "game/core/game_clock.h"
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
class ScenarioClass {
 public:
  // Field-wise saved-game state; read and write share this field list.
  template <class Archive>
  void Serialize(Archive& ar);

  // Every value is a placeholder until a scenario is read: ReadScenarioIni()
  // fills them in.
  ScenarioClass();

  // Sets Scenario and builds ScenarioName as SC<player><NN><dir><variant>.INI.
  // `player` picks the house prefix (any multiplayer kind uses the
  // multiplayer one). SCEN_DIR_NONE picks east or west at random. With
  // SCEN_VAR_NONE a variant is picked at random among the A, B, C... maps that
  // exist, or 'X' when none does; SCEN_VAR_LOSE gives 'L'. Scenarios from 100
  // up write their number as two base-36 letters instead of two digits.
  // Draws from the synchronized random number generator.
  void SetScenarioName(int number, ScenarioPlayerType player,
                       game::ScenarioDirType direction = game::SCEN_DIR_NONE,
                       ScenarioVarType variant = SCEN_VAR_NONE);

  // Sets ScenarioName to `name` and reads the scenario number back from its
  // fourth and fifth characters.
  void SetScenarioName(std::string_view name);

  // Moves on to the next scenario number of the current campaign, keeping the
  // rest of the name. `variant` picks which of that scenario's maps to play;
  // SCEN_VAR_NONE keeps the current variant letter.
  void AdvanceToNextScenario(ScenarioVarType variant = SCEN_VAR_NONE);

  // Switches to another map of the current scenario.
  void SetScenarioVariant(ScenarioVarType variant);

  // Sets trigger global `global` (0..29) to `value`. A change marks
  // IsGlobalChanged and rearms the other event of every trigger that waits on
  // this global, so an elapsed-time event paired with it starts counting
  // again. Returns the previous value, or false when `global` is out of range.
  bool SetGlobal(int global, bool value);

  // Starts the chronosphere flash: the palette fades to black and white over
  // kGrayFadeTime, then back to colour (see UpdateGrayFade()).
  void StartGrayFade();

  // Advances the palette fade StartGrayFade() started. Called once a game
  // frame.
  void UpdateGrayFade();

  // The random number generator of the game logic. Every machine of a network
  // game draws from it in the same order, so it must stay in sync.
  RandomClass sync_rng_;

  // The difficulty of the human player and of the computer players.
  DifficultyLevel Difficulty{DifficultyLevel::kNormal};
  DifficultyLevel CDifficulty{DifficultyLevel::kNormal};

  // Reset at the start of each mission, so it holds the mission's elapsed
  // time.
  engine::platform::Stopwatch<game::FrameTickSource> ElapsedTime;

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
  // Returns true if `waypoint` is an index into Waypoint, the three reserved
  // slots included.
  static constexpr bool IsWaypoint(const int waypoint) {
    return waypoint >= 0 && waypoint < kWaypointCount;
  }
  // Returns true if `waypoint` is one the scenario's designer places and
  // names by its letters, which leaves out the three reserved slots.
  static constexpr bool IsLetterWaypoint(const int waypoint) {
    return waypoint >= 0 && waypoint < kLetterWaypointCount;
  }
  Cell Waypoint[kWaypointCount]{};

  // The mission countdown shown on the game screen. Triggers start, stop,
  // change and test it to make a mission time-limited.
  engine::platform::Countdown<game::FrameTickSource> MissionTimer;

  // When it runs out, the shroud (if regrowth is on) grows back one step.
  engine::platform::Countdown<game::FrameTickSource> ShroudTimer;

  // The scenario number, read back from ScenarioName.
  int Scenario{1};

  TheaterType Theater{THEATER_TEMPERATE};

  // The scenario's file name, e.g. "SCG01EA.INI".
  char ScenarioName[engine::platform::kMaxFname + engine::platform::kMaxExt]{};

  // The scenario's title, from [Basic] Name.
  char Description[kDescripMax]{};

  // Played before the briefing movie when the mission starts.
  VQType IntroMovie{VQ_NONE};

  // The briefing. Without one, the briefing text is shown instead.
  VQType BriefMovie{VQ_NONE};

  // Played when the mission is won.
  VQType WinMovie{VQ_NONE};

  // Played when the mission is lost.
  VQType LoseMovie{VQ_NONE};

  // Played right after the briefing, just before the game.
  VQType ActionMovie{VQ_NONE};

  // The full briefing text, shown again when the player asks to restate the
  // mission objectives.
  char BriefingText[1024]{};

  // The theme started with the action movie; it keeps playing into the game.
  // THEME_NONE queues the first theme instead.
  ThemeType TransitTheme{THEME_NONE};

  // The house the player was to be. Obsolete: only the save game holds it.
  HousesType PlayerHouse{HOUSE_GREECE};

  // The fraction of CarryOverMoney the next scenario's player starts with.
  Fixed CarryOverPercent;

  // The credits the player had at the end of the previous scenario.
  int CarryOverMoney{0};

  // The most money that carries over whatever CarryOverPercent says; -1 means
  // no limit.
  int CarryOverCap{0};

  // How far, in percent, the computer's base is to be built up at the start.
  int Percent{0};

  // The trigger globals: flags triggers set and test, kept for the whole
  // mission.
  bool GlobalFlags[30]{};

  // The four bookmarked map views.
  Cell Views[4]{};

  // The number of intact bridges in the current game.
  int BridgeCount{0};

  // The mission timer carried into the next scenario (when it has
  // IsInheritTimer set) and restored when the scenario restarts.
  int CarryOverTimer{0};

  // Set when a bridge is destroyed, for the triggers that wait on one.
  bool IsBridgeChanged : 1 {false};

  // Set when a global changes, so the global-change trigger events are
  // checked.
  bool IsGlobalChanged : 1 {false};

  // Whether the buildings and units of this scenario are recorded at the end
  // for a later scenario to recreate.
  bool IsToCarryOver : 1 {false};

  // Whether this scenario starts by recreating the objects an earlier one
  // recorded.
  bool IsToInherit : 1 {false};

  // Whether Tanya or a civilian entering a transport is evacuated.
  bool IsTanyaEvac : 1 {false};

  // The direction of the chronosphere palette fade: towards black and white,
  // or back towards colour.
  bool IsFadingBW : 1 {false};
  bool IsFadingColor : 1 {false};

  // Whether this is the side's last mission: winning it plays the ending and
  // the credits.
  bool IsEndOfGame : 1 {false};

  // Whether the mission countdown carries over from the previous scenario.
  bool IsInheritTimer : 1 {false};

  // Whether the spy plane stays unavailable even where it would otherwise
  // appear.
  bool IsNoSpyPlane : 1 {false};

  // Whether the score screen (and the "mission accomplished" voice) is skipped
  // when the scenario is won.
  bool IsSkipScore : 1 {false};

  // Whether winning returns to the main menu instead of going on to another
  // scenario.
  bool IsOneTimeOnly : 1 {false};

  // Whether the map selection is skipped: the next scenario is this one's
  // variant B.
  bool IsNoMapSel : 1 {false};

  // Whether trucks drop wood crates when they explode.
  bool IsTruckCrate : 1 {false};

  // Whether the starting money is put in the silos as ore.
  bool IsMoneyTiberium : 1 {false};

  // Times the chronosphere fade. Its remaining time is the share of the
  // options' saturation the palette fades towards.
  engine::platform::Countdown<game::FrameTickSource> FadeTimer;

  // The period of the end-game check for an automatic sonar pulse, which
  // reveals a player who has nothing but submarines left.
  engine::platform::Countdown<game::FrameTickSource> AutoSonarTimer;

  // Whether the local player, or the other player, of a two-player game has
  // offered a draw.
  bool bLocalProposesDraw = false;
  bool bOtherProposesDraw = false;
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

// Result of displaying the mission briefing dialog.
enum class BriefingAction {
  kPlayVideo,  // User requested to watch the briefing video.
  kResume,     // User chose to resume/continue without video.
};

// Displays the mission briefing text and optionally offers to replay the
// briefing video.
//
// If a briefing video is available, shows "Video" and "Resume" buttons.
// If no video exists, shows only an "OK" button.
BriefingAction RestateMission();

// The first page of a briefing and the text that follows it.
struct BriefingPage {
  std::string_view page;
  // Empty when the text fits on the page, or when nothing but the space it
  // was cut at follows.
  std::string_view rest;
};

// Splits `text` into its first page and the rest. A page holds up to 511
// characters; text that runs on is cut at the last space of those, which
// neither part keeps, or at 511 when there is none. Both parts point into
// `text`.
BriefingPage SplitBriefingPage(std::string_view text);

// Shows a briefing message box with up to two buttons. Long text is
// automatically paginated with a "MORE" button. Fades to black on first page.
// Returns the text ID of the button that was clicked (left_text_id or
// right_text_id).
int ShowBriefingMessageBox(std::string_view text, int left_text_id,
                           int right_text_id, bool fade_to_black = true);

extern template void ScenarioClass::Serialize<ArchiveWriter>(ArchiveWriter&);
extern template void ScenarioClass::Serialize<ArchiveReader>(ArchiveReader&);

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

// Gives each human player a multiplayer house in order of their colours, the
// computer players the houses after them with a random free colour, and marks
// the houses left over as defeated. Sets ThePlayer() to the local player's
// house (player 0). Expects the session's player list and every house to
// exist.
void AssignHouses();

// Places `object` on `cell` or the nearest free cell around it. Returns whether
// it was placed.
bool PlaceObjectNear(ObjectClass* object, Cell cell);

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_AI_SCENARIO_H_
