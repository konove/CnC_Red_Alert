/*
**	Command & Conquer(tm)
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

/* $Header:   F:\projects\c&c\vcs\code\init.cpv   2.18   16 Oct 1995 16:50:16
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : INIT.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : January 20, 1992 *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 *   Init_Game -- Main game initialization routine. * Load_Recording_Values --
 *Loads recording values from recording file                       *
 *   Parse_Command_Line -- Parses the command line parameters. *
 *   Play_Intro -- plays the introduction & logo movies * Save_Recording_Values
 *-- Saves recording values to a recording file                       *
 *   Select_Game -- The game's main menu * Version_Number -- Determines the
 *version number.                                          *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/startup/init.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_split.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/pooled.h"
#include "base/strings/number_parse.h"
#include "base/strings/safe_string.h"
#include "engine/audio/audio_mixer.h"
#include "engine/crypto/key_phrase_hash.h"
#include "engine/file/disk_file.h"
#include "engine/file/file_access.h"
#include "engine/file/game_file.h"
#include "engine/file/mix_archive.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/cps_image.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/palette_color.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/net/ipxaddr.h"
#include "engine/platform/file_system.h"
#include "engine/platform/random_seed.h"
#include "engine/platform/timer.h"
#include "engine/stream/byte_stream.h"
#include "engine/window/display.h"
#include "engine/window/error_exit.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/game_clock.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/sim/enums.h"
#include "game/sim/mph.h"
#include "game/sim/occupy_flags.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/ai/prebuilt_base.h"
#include "td/ai/scenario.h"
#include "td/ai/team.h"
#include "td/ai/team_type.h"
#include "td/ai/trigger.h"
#include "td/assets/assets.h"
#include "td/assets/palette.h"
#include "td/assets/palettes.h"
#include "td/assets/screen.h"
#include "td/assets/theme.h"
#include "td/core/config.h"
#include "td/core/defines.h"
#include "td/core/jshell.h"
#include "td/core/object_heaps.h"
#include "td/core/randomstate.h"
#include "td/core/special_flags.h"
#include "td/data/ini.h"
#include "td/debug/debug_state.h"
#include "td/editor/mapedit.h"
#include "td/map/logic.h"
#include "td/map/mouse.h"
#include "td/map/world.h"
#include "td/net/mplayer.h"
#include "td/net/netdlg.h"
#include "td/net/network.h"
#include "td/net/nulldlg.h"
#include "td/net/nullmgr.h"
#include "td/net/session.h"
#include "td/net/tcpip.h"
#include "td/objects/aircraft.h"
#include "td/objects/anim.h"
#include "td/objects/building.h"
#include "td/objects/bullet.h"
#include "td/objects/factory.h"
#include "td/objects/house.h"
#include "td/objects/infantry.h"
#include "td/objects/overlay.h"
#include "td/objects/smudge.h"
#include "td/objects/template.h"
#include "td/objects/terrain.h"
#include "td/objects/type.h"
#include "td/objects/unit.h"
#include "td/saveload/saveload.h"
#include "td/screens/expand.h"
#include "td/screens/goptions.h"
#include "td/screens/intro.h"
#include "td/screens/loaddlg.h"
#include "td/screens/menus.h"
#include "td/screens/score.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"
#include "td/startup/startup.h"
#include "td/startup/startup_options.h"
#include "td/ui/dialog.h"
#include "td/ui/message_dialog.h"
#include "td/ui/msglist.h"

#ifdef _WIN32
#include "base/rect.h"
#include "td/net/internet.h"
#include "td/startup/ccdde.h"
#endif

namespace td {

/****************************************
**	Function prototypes for this module **
*****************************************/
static void Play_Intro(bool for_real = false);

// Exits because the game data is missing or damaged; `problem` says what.
[[noreturn]] static void ExitForGameData(const std::string_view problem) {
  // The message box needs the mouse the game window has confined.
  engine::window::TheDisplay().SetMouseGrab(false);
  engine::window::ExitWithError(
      "Command & Conquer",
      absl::StrCat(problem,
                   "\n\nCopy the game's files beside this program, or name "
                   "their directory with -CD<path>, for example "
                   "-CD\"<Steam library>/steamapps/common/Command & "
                   "Conquer\""));
}

#define ATTRACT_MODE_TIMEOUT 3600  // timeout for attract mode

/***********************************************************************************************
 * Init_Game -- Main game initialization routine. *
 *                                                                                             *
 *    Perform all one-time game initializations here. This includes all *
 *    allocations and table setups. The intro and other one-time startup * tasks
 *are also performed here. *
 *                                                                                             *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Only call this ONCE! *
 *                                                                                             *
 * HISTORY: * 10/07/1992 JLB : Created. *
 *=============================================================================================*/
bool Init_Game() {
  Assets::DiscArchives& archives = TheAssets().disc_archives();
  std::span<const std::byte> temp_mouse_shapes;

  /*
  **	Initialize the game object heaps.
  */
  DLOG(INFO) << "C&C95 - About to enter Units.Set_Heap";
  TheObjectHeaps().unit().Reset(kUnitMax);
  DLOG(INFO) << "C&C95 - About to enter Factories.Set_Heap";
  TheObjectHeaps().factory().Reset(kFactoryMax);
  DLOG(INFO) << "C&C95 - About to enter Terrains.Set_Heap";
  TheObjectHeaps().terrain().Reset(kTerrainMax);
  DLOG(INFO) << "C&C95 - About to enter Templates.Set_Heap";
  TheObjectHeaps().tmplate().Reset(kTemplateMax);
  DLOG(INFO) << "C&C95 - About to enter Smudges.Set_Heap";
  TheObjectHeaps().smudge().Reset(kSmudgeMax);
  DLOG(INFO) << "C&C95 - About to enter Overlays.Set_Heap";
  TheObjectHeaps().overlay().Reset(kOverlayMax);
  DLOG(INFO) << "C&C95 - About to enter Infantry.Set_Heap";
  TheObjectHeaps().infantry().Reset(kInfantryMax);
  DLOG(INFO) << "C&C95 - About to enter Bullets.Set_Heap";
  TheObjectHeaps().bullet().Reset(kBulletMax);
  DLOG(INFO) << "C&C95 - About to enter Buildings.Set_Heap";
  TheObjectHeaps().building().Reset(kBuildingMax);
  DLOG(INFO) << "C&C95 - About to enter Anims.Set_Heap";
  TheObjectHeaps().anim().Reset(kAnimMax);
  DLOG(INFO) << "C&C95 - About to enter Aircraft.Set_Heap";
  TheObjectHeaps().aircraft().Reset(kAircraftMax);
  DLOG(INFO) << "C&C95 - About to enter Triggers.Set_Heap";
  TheObjectHeaps().trigger().Reset(kTriggerMax);
  DLOG(INFO) << "C&C95 - About to enter TeamTypes.Set_Heap";
  TheObjectHeaps().team_type().Reset(kTeamTypeMax);
  DLOG(INFO) << "C&C95 - About to enter Teams.Set_Heap";
  TheObjectHeaps().team().Reset(kTeamMax);
  DLOG(INFO) << "C&C95 - About to enter Houses.Set_Heap";
  TheObjectHeaps().house().Reset(kHouseMax);

  /*
  **	Initialize all the waypoints to invalid values.
  */
  DLOG(INFO) << "C&C95 - About to clear waypoints";
  base::FillBytes(base::ObjectBytes(TheWorld().waypoint()), 0xFF,
                  sizeof(TheWorld().waypoint()));

  /*
  **	Setup the keyboard processor in preparation for the game.
  */
  DLOG(INFO) << "C&C95 - About to do various keyboard inits";
#ifdef FIX_ME_LATER
  Keyboard_Attributes_Off(TRACKEXT | PAUSEON | BREAKON | SCROLLLOCKON |
                          CTRLSON | CTRLCON | PASSBREAKS | FILTERONLY |
                          TASKSWITCHABLE);
#endif  // FIX_ME_LATER
  game::TheKeyboard().Clear();
  game::TheKeyboard().Clear();

  /*
  **	Bootstrap enough of the system so that the error dialog box can
  *sucessfully *	be displayed.
  */
  DLOG(INFO) << "C&C95 - About to register CCLOCAL.MIX";
#ifdef DEMO
  (void)MixArchive::Register("DEMOL.MIX");
  MixArchive::Cache("DEMOL.MIX");
#else
  const int temp = TheGameState().required_cd();
  TheGameState().required_cd() = -2;

  (void)MixArchive::Register("CCLOCAL.MIX");
  MixArchive::Cache("CCLOCAL.MIX");
  DLOG(INFO) << "C&C95 - About to register UPDATE.MIX";
  (void)MixArchive::Register("UPDATE.MIX");
  DLOG(INFO) << "C&C95 - About to register UPDATEC.MIX";
  (void)MixArchive::Register("UPDATEC.MIX");
  MixArchive::Cache("UPDATEC.MIX");

#ifdef JAPANESE
  DLOG(INFO) << "C&C95 - About to register LANGUAGE.MIX";
  (void)MixArchive::Register("LANGUAGE.MIX");
#endif  // JAPANESE

  TheGameState().required_cd() = temp;

#endif
  DLOG(INFO) << "C&C95 - About to load fonts";
  TheAssets().LoadFonts();
  ThePalettes().black_palette() = engine::gfx::Palette();
  ThePalettes().game_palette() = engine::gfx::Palette();
  ThePalettes().original_palette() = engine::gfx::Palette();
  ThePalettes().white_palette() =
      engine::gfx::Palette(engine::gfx::kWhiteColor);

  DLOG(INFO) << "C&C95 - About to set palette";
  ThePalettes().black_palette() =
      engine::gfx::Palette(engine::gfx::kNearBlackColor);
  if (!TheSpecialFlags().from_install) {
    Set_Palette(ThePalettes().black_palette());
  }
  ThePalettes().black_palette() = engine::gfx::Palette();
  if (!TheSpecialFlags().from_install) {
    Set_Palette(ThePalettes().black_palette());
    DLOG(INFO) << "C&C95 - About to clear visible page";
    TheScreen().visible_page().view().Clear();
  }

  Set_Palette(ThePalettes().game_palette());

  DLOG(INFO) << "C&C95 - About to set the mouse shape";
  /*
  ** Since there is no mouse shape currently available we need'
  ** to set one of our own.
  */
  temp_mouse_shapes = MixArchive::RetrieveData("MOUSE.SHP");
  if (!temp_mouse_shapes.empty()) {
    game::TheMouse().SetShape(
        0, 0, engine::gfx::ExtractShapeFrame(temp_mouse_shapes, 0));
  }

  DLOG(INFO) << "C&C95 - About to enter wait for focus loop";
  /*
  ** Process the message loop until we are in focus.
  */
  do {
    DLOG(INFO) << "C&C95 - About to call TheKeyboard().Peek";
    game::TheKeyboard().Peek();
  } while (!TheGameState().in_focus());

  DLOG(INFO) << "C&C95 - About to load the language file";
  TheAssets().LoadStrings();
  if (TheAssets().system_strings().empty()) {
    // Every screen prints from this table, the error dialogs included.
    ExitForGameData("Cannot find the game data.");
  }

  /*
  **	Default palette initialization. Uses the desert palette for convenience,
  **	but only the non terrain specific colors matter.
  */
  if (const auto palfile = OpenGameFile("TEMPERAT.PAL")) {
    if (const auto palette = engine::gfx::ReadVgaPalette(*palfile)) {
      ThePalettes().game_palette() = *palette;
    }
  }

#ifdef DEMO
  /*
  **	Add in any override path specified in the conquer.ini file.
  */
  if (!TheGameState().override_path().empty()) {
    GameFile::Set_Search_Drives(TheGameState().override_path().c_str());
  }
#endif

  SearchPaths::Add(".");  // allow running without CD

  /*
  **	Always try to look at the CD-ROM for data files.
  */
  if (!SearchPaths::HasAny()) {
    // Without a search path there is nowhere to read the data from. The
    // original fell back on the CD drive here, but SDL enumerates no drives,
    // so the scan for the disc had nothing to scan and this always ended in
    // the same error.
    Set_Palette(ThePalettes().game_palette());
    game::TheMouse().Show();
    MessageDialog().Show(TXT_CD_ERROR1, TXT_OK);
    ShutDown();
    exit(EXIT_FAILURE);
  }

  /*
  ** If there are search drives specified then all files are to be
  ** considered local.
  */
  TheGameState().required_cd() = -2;
#ifndef DEMO
  DLOG(INFO) << "C&C95 - About to register addon mixfiles";
  /*
  **	Before all else, cache any additional mixfiles.
  */
  for (const FoundFile& found : FindFiles("SC*.MIX")) {
    // don't cache scores
    if (absl::EqualsIgnoreCase(found.name, "scores.mix")) {
      continue;
    }

    (void)MixArchive::Register(found.name);
    MixArchive::Cache(found.name);
  }
  for (const FoundFile& found : FindFiles("SS*.MIX")) {
    (void)MixArchive::Register(found.name);
  }
#endif  // DEMO

  DLOG(INFO) << "C&C95 - About to register GENERAL.MIX";
  MixArchive::Unregister("GENERAL.MIX");
  archives.general = MixArchive::Register("GENERAL.MIX");

  //	if (!_dos_findfirst("SC*.MIX", _A_NORMAL, &ff)) {
  //		do {
  //			new MixFileClass(ff.name);
  //			MixArchive::Cache(ff.name);
  //		} while(!_dos_findnext(&ff));
  //	}

  /*
  **	Inform the file system of the various MIX files.
  */
#ifdef DEMO
  (void)MixArchive::Register("DEMO.MIX");
  if (GameFile("DEMOM.MIX").IsAvailable()) {
    if (archives.movies == nullptr) {
      archives.movies = MixArchive::Register("DEMOM.MIX");
    }
    TheThemePlayer().ScanThemeFiles();
  }

#else
  DLOG(INFO) << "C&C95 - About to register CONQUER.MIX";
  (void)MixArchive::Register("CONQUER.MIX");
  DLOG(INFO) << "C&C95 - About to register TRANSIT.MIX";
  (void)MixArchive::Register("TRANSIT.MIX");

  DLOG(INFO) << "C&C95 - About to register GENERAL.MIX";
  if (archives.general == nullptr) {
    archives.general = MixArchive::Register("GENERAL.MIX");  // Never cached.
  }

  //	if (GameFile("MOVIES.MIX").IsAvailable()) {
  DLOG(INFO) << "C&C95 - About to register MOVIES.MIX";
  if (archives.movies == nullptr) {
    archives.movies = MixArchive::Register("MOVIES.MIX");  // Never cached.
                                                           //	}
  }

  /*
  **	Register the score mixfile.
  */
  DLOG(INFO) << "C&C95 - About to register SCORES.MIX";
  //	if (GameFile("SCORES.MIX").IsAvailable()) {
  if (archives.score == nullptr) {
    archives.score = MixArchive::Register("SCORES.MIX");
    TheThemePlayer().ScanThemeFiles();
  }
//	}
#endif

  /*
  **	These are sound card specific, but the install program would have
  **	copied the coorect versions to the hard drive.
  */
  DLOG(INFO) << "C&C95 - About to register SPEECH.MIX";
  if (GameFileExists("SPEECH.MIX")) {
    (void)MixArchive::Register("SPEECH.MIX");  // Never cached.
  }
  DLOG(INFO) << "C&C95 - About to register SOUNDS.MIX";
  (void)MixArchive::Register("SOUNDS.MIX");

  if (TheGameState().spawned_from_chat()) {
    TheSpecialFlags().from_wchat = true;
  }

  /*
  **	Play the introduction movies.
  */
  DLOG(INFO) << "C&C95 - About to play the intro movie";
  if (!TheSpecialFlags().from_install && !TheSpecialFlags().from_wchat) {
    Play_Intro(true);
  }

  /*
  **	Wait for a VSync; during the vertical blank, set the game palette & blit
  **	the title screen.  We must ensure no RGB values in the game palette
  *match *	those in the WWLIB's 'CurrentPalette', or the WWLIB palette-set
  *routine *	will skip that color; the VQ player will have changed that color
  *(behind *	WWLIB's back), so it will be incorrect.
  */
  CurrentPalette = engine::gfx::Palette(engine::gfx::kNearBlackColor);

  if (!TheSpecialFlags().from_install) {
    Load_Title_Page(true);
  }

  game::TheMouse().Hide();
  engine::window::TheDisplay().EndFrame();
  if (!TheSpecialFlags().from_install) {
    Set_Palette(ThePalettes().title_palette());
    TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
    game::TheMouse().Show();
  }
  Call_Back();
  //	Window_Dialog_Box(hCCLibrary, "DIALOG_1", MainWindow,
  // MakeProcInstance((FARPROC)Start_Game_Proc, hInstance)); 	if (hCCLibrary)
  // FreeLibrary(hCCLibrary);

#ifdef DEMO
  MixArchive::Cache("DEMO.MIX");
  MixArchive::Cache("SOUNDS.MIX");
#else
  /*
  **	Cache the main game data. This operation can take a very long time.
  */
  if (!MixArchive::Cache("CONQUER.MIX")) {
    ExitForGameData("Cannot read CONQUER.MIX: it is missing or damaged.");
  }
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    MixArchive::Cache("SOUNDS.MIX");
    if (TheSpecialFlags().juvenile_sounds) {
      (void)MixArchive::Register("ZOUNDS.MIX");
      MixArchive::Cache("ZOUNDS.MIX");
    }
  }
  Call_Back();
#endif

  //	malloc(2);

  /*
  **	Perform one-time game system initializations.
  */
  Call_Back();
  //	malloc(3);
  TheMap().One_Time();
  //	malloc(4);
  TheWorld().logic().One_Time();
  //	malloc(5);
  TheOptions().One_Time();

  //	malloc(6);

  ObjectTypeClass::One_Time();
  BuildingTypeClass::One_Time();
  BulletTypeClass::One_Time();

  TemplateTypeClass::One_Time();
  OverlayTypeClass::One_Time();
  SmudgeTypeClass::One_Time();
  TerrainTypeClass::One_Time();
  UnitTypeClass::One_Time();

  InfantryTypeClass::One_Time();
  AnimTypeClass::One_Time();
  AircraftTypeClass::One_Time();
  HouseClass::One_Time();

  Call_Back();

  // The loading above leaves the cursor hidden an unknown number of times;
  // from here on the menus own it, visible.
  TheMap().Set_Default_Mouse(MOUSE_NORMAL, false);
  game::TheMouse().ForceShow();
  Call_Back();

#ifndef DEMO
  /*
  **	Load multiplayer scenario descriptions
  */
  Read_Scenario_Descriptions();
#endif

  /*
  **	Initialize the multiplayer score values
  */
  TheSession().games_played() = 0;
  TheSession().score_count() = 0;
  TheSession().current_game() = 0;
  for (auto& i : TheSession().scores()) {
    base::At(i.Name, 0) = '\0';
    i.Wins = 0;
    for (int& kills : i.Kills) {
      kills = -1;  // -1 = this player didn't play this round
    }
  }

  /*
  ** Copy the title screen's palette into the GamePalette & OriginalPalette,
  ** because the options Load routine uses these palettes to set the brightness,
  *etc.
  */
  ThePalettes().game_palette() = ThePalettes().title_palette();
  ThePalettes().original_palette() = ThePalettes().title_palette();

  /*
  **	Read game options, so the GameSpeed is initialized when multiplayer
  ** dialogs are invoked.  (GameSpeed must be synchronized between systems.)
  */
  TheOptions().Load_Settings();

  return true;
}

void Uninit_Game() {
  // The audio thread keeps mixing whatever is playing, straight out of the
  // speech buffer and the MIX archives freed below; stop it first.
  engine::audio::TheAudio().Close();

  MouseClass::ShadowPage.reset();
  TheMap().Free_Cells();

  SearchPaths::Clear();
  MixArchive::Free_All();

  TheObjectHeaps().unit().Reset(0);
  TheObjectHeaps().factory().Reset(0);
  TheObjectHeaps().terrain().Reset(0);
  TheObjectHeaps().tmplate().Reset(0);
  TheObjectHeaps().smudge().Reset(0);
  TheObjectHeaps().overlay().Reset(0);
  TheObjectHeaps().infantry().Reset(0);
  TheObjectHeaps().bullet().Reset(0);
  TheObjectHeaps().building().Reset(0);
  TheObjectHeaps().anim().Reset(0);
  TheObjectHeaps().aircraft().Reset(0);
  TheObjectHeaps().trigger().Reset(0);
  TheObjectHeaps().team_type().Reset(0);
  TheObjectHeaps().team().Reset(0);
  // Reset() drops the objects without destroying them, and the houses own
  // their type tallies.
  TheObjectHeaps().house().DestroyAll();
  TheObjectHeaps().house().Reset(0);
}

extern int ShowCommand;

/***********************************************************************************************
 * Select_Game -- The game's main menu *
 *                                                                                             *
 * INPUT: * fade		if true, will fade the palette in gradually
 **
 *                                                                                             *
 * OUTPUT: * none.
 **
 *                                                                                             *
 * WARNINGS: * none.
 **
 *                                                                                             *
 * HISTORY: * 06/05/1995 BRR : Created. *
 *=============================================================================================*/
extern int Com_Fake_Scenario_Dialog();
extern int Com_Show_Fake_Scenario_Dialog();

// -NEWGAME and -LOADGAME each start one game. The startup path sets this
// when it has acted on the request, so coming back from that game shows the
// menu instead of starting it again.
static bool startup_game_started = false;

// A single legacy dialog loop; splitting it is a refactor of its own.
// NOLINTNEXTLINE(readability-function-size)
bool Select_Game(bool fade) {
  const StartupOptions& options = TheStartupOptions();

  // A -QUITFRAME run has ended when the game it started (-NEWGAME or
  // -LOADGAME, each started once) brings control back here. Leave rather
  // than wait at the menu for input that never comes.
  const bool startup_game_pending =
      !startup_game_started &&
      (!options.new_game.empty() || options.load_game >= 0);
  if (options.quit_at_frame >= 0 && !startup_game_pending) {
    return false;
  }
  constexpr int kSelTimeout = -1;  // main menu timeout--go into attract mode
#ifdef NEWMENU
  constexpr int kSelNewScenario =
      kSelTimeout + 1;  // Expansion scenario to play.
#endif
  constexpr int kSelStartNewGame = kSelNewScenario + 1;  // start a new game
#ifdef BONUS_MISSIONS
  constexpr int kSelBonusMissions = kSelStartNewGame + 1;
#endif  // BONUS_MISSIONS
  constexpr int kSelInternet = kSelBonusMissions + 1;
  constexpr int kSelLoadMission = kSelInternet + 1;  // load a saved game
  constexpr int kSelMultiplayerGame =
      kSelLoadMission + 1;  // play modem/null-modem/network game
  constexpr int kSelIntro = kSelMultiplayerGame + 1;  // replay the intro
  constexpr int kSelExit = kSelIntro + 1;             // exit to DOS
  constexpr int kSelFame = kSelExit + 1;              // view the hall of fame
  constexpr int kSelNone = kSelFame + 1;  // placeholder default value
  bool gameloaded = false;  // Has the game been loaded from the menu?
  int selection = 0;        // the default selection
  bool process = true;      // false = break out of while loop
  bool display = true;
  engine::platform::Countdown<engine::platform::SystemTickSource> count;
  int cd_index = 0;

  /*
  ** Enable the DDE Server so we can get internet start game packets from WChat
  */
#ifdef _WIN32
  DDEServer.Enable();
#endif

  if (TheSpecialFlags().from_install) {
    {
      display = false;
      game::TheMouse().Show();
    }
  }

  /*
  **	[Re]set any globals that need it, in preparation for a new scenario
  */
  TheGameState().active() = true;
  TheNetwork().do_list().Init();
  TheNetwork().out_list().Init();
  game::TheGameClock().set_frame(0);
  TheGameState().player_wins() = false;
  TheGameState().player_loses() = false;
  TheSession().obi_wan() = false;
  TheDebugState().set_unshroud(false);
  TheMap().Set_Cursor_Shape({});
  TheMap().PendingObjectPtr = nullptr;
  TheMap().PendingObject = nullptr;
  TheMap().PendingHouse = HOUSE_NONE;

  /*
  ** Initialize multiplayer-protocol-specific variables:
  ** If CommProtocol MULTI_E_COMP is used, you must:
  ** Init FrameSendRate to a sensible value (3 is good)
  ** Init MPlayerMaxAhead to an even multiple of FrameSendRate, and it must
  **   be at least 2 * MPlayerMaxAhead
  */
  TheSession().comm_protocol() = COMM_PROTOCOL_SINGLE_NO_COMP;
  if (!TheSpecialFlags().from_wchat) {
    TheSession().frame_send_rate() = 3;
  }

  TheSession().process_ticks() = 0;
  TheSession().process_frames() = 0;
  TheSession().desired_frame_rate() = 30;
  // #if(TIMING_FIX)
  TheNetwork().new_max_ahead_frame1() = 0;
  TheNetwork().new_max_ahead_frame2() = 0;
  // #endif

  /*
  **	Init multiplayer game scores.  Let Wins accumulate; just init the
  *current
  ** Kills for this game.  Kills of -1 means this player didn't play this round.
  */
  for (int i = 0; i < MAX_MULTI_GAMES; i++) {
    base::At(base::At(TheSession().scores(), i).Kills,
             TheSession().current_game()) = -1;
  }

  /*
  **	Set default mouse shape
  */
  TheMap().Set_Default_Mouse(MOUSE_NORMAL, false);

  /*
  **	If the last game we played was a multiplayer game, jump right to that
  **	menu by pre-setting 'selection'.
  */
  if (TheSession().type() == GAME_NORMAL) {
    selection = kSelNone;
  } else {
    selection = kSelMultiplayerGame;
  }

  /*
  **	Main menu processing; only do this if we're not in editor mode.
  */
  if (!TheDebugState().map_editor_active()) {
    /*
    **	Menu selection processing loop
    */
    TheWorld().scenario_init()++;
    TheThemePlayer().Queue(Theme::kMap1);
    TheWorld().scenario_init()--;

    /*
    ** If we're playing back a recording, load all pertinant values & skip
    ** the menu loop.  Hide the now-useless mouse pointer.
    */
    if (TheSession().playback_game()) {
      if (std::unique_ptr<ByteStream> record =
              OpenGameFile(TheSession().record_file_name())) {
        Load_Recording_Values(*record);
        TheSession().record_stream() = std::move(record);
        process = false;
        TheThemePlayer().FadeOut();
      } else {
        TheSession().playback_game() = false;
      }
    }

    /*
    ** Handle case where we were spawned from Wchat
    */
    if (TheGameState().spawned_from_chat()) {
      TheSpecialFlags().from_install =
          false;  // Dont play intro if we were spawned from wchat
      selection = kSelInternet;
      TheThemePlayer().Queue(Theme::kNone);
      TheSession().type() = GAME_INTERNET;
      display = false;
    }

    while (process) {
      if (!startup_game_started && options.new_game.size() >= 5) {
        TheWorld().scenario() = base::ParseIntegerOr<int>(
            std::string_view{options.new_game}.substr(3, 2), 0);
        TheWorld().scen_player() =
            options.new_game.at(2) == 'B' ? SCEN_PLAYER_NOD : SCEN_PLAYER_GDI;
        TheWorld().whom() = TheWorld().scen_player() == SCEN_PLAYER_NOD
                                ? HOUSE_BAD
                                : HOUSE_GOOD;
        TheSession().type() = GAME_NORMAL;
        process = false;
        continue;
      }
      if (!startup_game_started && options.load_game >= 0) {
        const int slot = options.load_game;
        startup_game_started = true;
        if (!Load_Game(slot)) {
          LOG(ERROR) << "-LOADGAME: could not load slot " << slot;
          return false;
        }
        gameloaded = true;
        process = false;
        continue;
      }

      /*
      **	Redraw the title page if needed
      */
      if (display) {
        game::TheMouse().Hide();

        /*
        **	Display the title page; fade it in if this is the first time
        **	through the loop, and the 'fade' flag is true
        */
        Load_Title_Page(true);
        ThePalettes().game_palette() = ThePalettes().title_palette();

        if (fade) {
          Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteSlow,
                          Call_Back);
          fade = false;
        }

        PixelView& view = TheScreen().visible_view();
#ifdef DEMO
        Version_Number();
        TextPrinter(view, {game::kGrey, game::kTransparentBlack,
                           FontType::k6Point, TPF_FULLSHADOW | TPF_RIGHT})
            .Print(absl::StrFormat("DEMO V%s", TheGameState().version_text()),
                   {TheScreen().visible_view().width() - 1,
                    TheScreen().visible_view().height() - 10});
#else
        TextPrinter(view, {game::kGrey, game::kTransparentBlack,
                           FontType::k6Point, TPF_FULLSHADOW | TPF_RIGHT})
            .Print(absl::StrFormat("V.%d%s", Version_Number(),
                                   TheGameState().version_text()),
                   {TheScreen().visible_view().width() - 1,
                    TheScreen().visible_view().height() - 10});
#endif
        display = false;
        game::TheMouse().Show();
      }

      /*
      **	Display menu and fetch selection from player.
      */
      if (TheSpecialFlags().from_install) {
        selection = kSelStartNewGame;
        TheThemePlayer().Queue(Theme::kNone);
      }

#ifdef _WIN32
      /*
      ** Handle case where we were spawned from Wchat
      */
      if (TheSpecialFlags().from_wchat && DDEServer.Get_MPlayer_Game_Info()) {
        Check_From_WChat(NULL);
        selection = kSelMultiplayerGame;
        TheThemePlayer().Queue(Theme::kNone);
        TheSession().type() = GAME_INTERNET;
      } else {
        /*
        ** We werent spawned but we could still receive a DDE packet from wchat
        */
        if (DDEServer.Get_MPlayer_Game_Info()) {
          Check_From_WChat(NULL);
          /*
          ** Make sure top and bottom of screen are clear in 640x480 mode
          */
          if (TheScreen().mode_height() == 480) {
            TheScreen().visible_view().FillRect(base::Rect{0, 0, 640, 40},
                                                game::kTransparentBlack);
            TheScreen().visible_view().FillRect(base::Rect{0, 440, 640, 40},
                                                game::kTransparentBlack);
          }
        }
      }
#endif

      if (selection == kSelNone) {
        //				selection = Main_Menu(0);
        selection = Main_Menu(ATTRACT_MODE_TIMEOUT);
      }
      Call_Back();

      switch (selection) {
#ifdef NEWMENU

        case kSelInternet:
          /*
          ** Only call up the internet menu code if we dont already have connect
          *info from WChat
          */
#ifdef _WIN32
          if (!DDEServer.Get_MPlayer_Game_Info()) {
            DLOG(INFO) << "C&C95 - About to call Internet Menu.";
            if (Do_The_Internet_Menu_Thang() &&
                DDEServer.Get_MPlayer_Game_Info()) {
              DLOG(INFO) << "C&C95 - About to call Check_From_WChat.";
              Check_From_WChat(NULL);
              selection = kSelMultiplayerGame;
              display = false;
              TheSession().type() = GAME_INTERNET;
            } else {
              selection = kSelNone;
              display = true;
            }
          } else {
            DLOG(INFO) << "C&C95 - About to call Check_From_WChat.";
            Check_From_WChat(NULL);
            display = false;
            TheSession().type() = GAME_INTERNET;
            selection = kSelMultiplayerGame;
          }
#endif
          break;

        /*
        **	Pick an expansion scenario.
        */
        case kSelNewScenario:
          TheWorld().carry_over_money() = 0;
          if (Expansion_Dialog()) {
            TheThemePlayer().FadeOut();
            TheSession().type() = GAME_NORMAL;
            process = false;
          } else {
            display = true;
            selection = kSelNone;
          }
          break;

#ifdef BONUS_MISSIONS

        /*
        **	User selected to play a bonus scenario.
        */
        case kSelBonusMissions:
          TheWorld().carry_over_money() = 0;

          /*
          ** Ensure that CD1 or CD2 is in the drive. These missions
          ** are not on the covert CD.
          */
          cd_index = Get_CD_Index(SearchPaths::current_cd_drive(), 1 * 60);
          /*
          ** If cd_index == 2 then its a covert CD
          */
          if (cd_index == 2) {
            TheGameState().required_cd() = 0;
            if (!Force_CD_Available(TheGameState().required_cd())) {
              ShutDown();
              exit(EXIT_FAILURE);
            }
          }

          if (Bonus_Dialog()) {
            TheThemePlayer().FadeOut();
            TheSession().type() = GAME_NORMAL;
            process = false;
          } else {
            display = true;
            selection = kSelNone;
          }
          break;

#endif  // BONUS_MISSIONS

#endif

        /*
        **	SEL_START_NEW_GAME: Play the game
        */
        case kSelStartNewGame:
          TheWorld().carry_over_money() = 0;

#ifdef DEMO
          game::TheMouse().Hide();
          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                          Call_Back);
          engine::gfx::DrawPcxFile("PREPICK.PCX", TheScreen().hidden_view(),
                                   ThePalettes().title_palette());
          TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
          Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                          Call_Back);
          game::TheKeyboard().Clear();
          while (!game::TheKeyboard().Peek()) {
            Call_Back();
          }
          game::TheKeyboard().Read();
          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                          Call_Back);
          game::TheMouse().Show();

          TheWorld().scenario() = 1;
          TheWorld().build_level() = 1;
#else
          TheWorld().scenario() = 1;
          TheWorld().build_level() = 1;
#endif
          TheWorld().scen_player() = SCEN_PLAYER_GDI;
          TheWorld().scen_dir() = game::SCEN_DIR_EAST;
          TheWorld().whom() = HOUSE_GOOD;

#ifndef DEMO
          TheThemePlayer().FadeOut();
          Choose_Side();
#endif

          /*
          ** If user is playing special mode, do NOT change Whom; leave it set
          *to
          ** GDI or NOD.  Ini.cpp will set the player's ActLike to mirror the
          ** Whom value.
          */
          if (TheSpecialFlags().jurassic && TheGameState().thingies_enabled()) {
            TheWorld().scen_player() = SCEN_PLAYER_JP;
            TheWorld().scen_dir() = game::SCEN_DIR_EAST;
          }

          TheSession().type() = GAME_NORMAL;
          process = false;
          break;

        /*
        **	Load a saved game.
        */
        case kSelLoadMission:
          if (LoadOptionsClass(LoadOptionsClass::LOAD).Process()) {
            TheThemePlayer().Queue(Theme::kAoi);
            process = false;
            gameloaded = true;
          } else {
            display = true;
            selection = kSelNone;
          }
          break;

        /*
        **	SEL_MULTIPLAYER_GAME: set 'GameToPlay' to NULL-modem, modem, or
        **	network play.
        */
        case kSelMultiplayerGame:

#ifdef DEMO
          game::TheMouse().Hide();
          Set_Palette(ThePalettes().black_palette());
          engine::gfx::DrawPcxFile("DEMOPIC.PCX", TheScreen().hidden_view(),
                                   ThePalettes().title_palette());
          TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
          Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                          Call_Back);
          game::TheKeyboard().Clear();
          while (!game::TheKeyboard().Peek()) {
            Call_Back();
          }
          game::TheKeyboard().Read();
          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                          Call_Back);
          game::TheMouse().Show();
          display = true;
          fade = true;
          selection = kSelNone;
#else
          switch (TheSession().type()) {
            /*
            **	If 'GameToPlay' isn't already set up for a multiplayer game,
            **	we must prompt the user for which type of multiplayer game
            **	they want.
            */
            case GAME_NORMAL:
              TheSession().type() = Select_MPlayer_Game();
              if (TheSession().type() == GAME_NORMAL) {  // 'Cancel'
                display = true;
                selection = kSelNone;
              }
              break;

            case GAME_NULL_MODEM:
            case GAME_MODEM:
              if (TheNetwork().null_modem().Num_Connections()) {
                TheNetwork().null_modem().Init_Send_Queue();

                if ((TheSession().type() == GAME_NULL_MODEM &&
                     TheNetwork().modem_game_type() == MODEM_NULL_HOST) ||
                    (TheSession().type() == GAME_MODEM &&
                     TheNetwork().modem_game_type() == MODEM_DIALER)) {
                  if (!Com_Scenario_Dialog()) {
                    TheSession().type() = Select_Serial_Dialog();
                    if (TheSession().type() ==
                        GAME_NORMAL) {  // user hit Cancel
                      display = true;
                      selection = kSelNone;
                    }
                  }
                } else {
                  if (!Com_Show_Scenario_Dialog()) {
                    TheSession().type() = Select_Serial_Dialog();
                    if (TheSession().type() ==
                        GAME_NORMAL) {  // user hit Cancel
                      display = true;
                      selection = kSelNone;
                    }
                  }
                }
              } else {
                TheSession().type() = Select_MPlayer_Game();
                if (TheSession().type() == GAME_NORMAL) {  // 'Cancel'
                  display = true;
                  selection = kSelNone;
                }
              }
              break;

#ifdef FORCE_WINSOCK
            /*
            ** Handle being spawned from WChat. Intermnet play based on IPX code
            *now.
            */
            case GAME_INTERNET:
              DLOG(INFO) << "C&C95 - case GAME_INTERNET:";
              if (TheSpecialFlags().from_wchat) {
                // MessageBox (NULL, "About to restore focus to C&C95", "C&C95",
                // MB_OK);
                DLOG(INFO) << "C&C95 - About to give myself focus.";

                DLOG(INFO) << "C&C95 - About to initialise Winsock.";
                if (TheNetwork().winsock().Init()) {
                  DLOG(INFO) << "C&C95 - About to read multiplayer settings.";
                  Read_MultiPlayer_Settings();
                  TheNetwork().is_server() = TheNetwork().westwood_is_host();

                  DLOG(INFO) << "C&C95 - About to set addresses.";
                  TheNetwork().winsock().Set_Host_Address(
                      TheNetwork().westwood_address());

                  DLOG(INFO)
                      << "C&C95 - About to call Start_Server or Start_Client.";
                  if (TheNetwork().is_server()) {
                    TheNetwork().modem_game_type() = INTERNET_HOST;
                    TheNetwork().winsock().Start_Server();
                  } else {
                    TheNetwork().modem_game_type() = INTERNET_JOIN;
                    TheNetwork().winsock().Start_Client();
                  }

                  // #if (0)
                  /*
                  ** Flush out any pending packets from a previous game.
                  */
                  DLOG(INFO) << "C&C95 - About to flush packet queue.";
                  DLOG(INFO) << "C&C95 - Allocating scrap memory.";
                  std::array<std::byte, 1024> temp_buffer{};

                  DLOG(INFO) << "C&C95 - Creating timer class instance.";
                  engine::platform::Countdown<
                      engine::platform::SystemTickSource>
                      ptimer;

                  DLOG(INFO) << "C&C95 - Entering read loop.";
                  while (TheNetwork().winsock().Read(temp_buffer, 1024)) {
                    DLOG(INFO) << "C&C95 - Discarding a packet.";
                    ptimer.Set(30);
                    while (ptimer.Remaining()) {
                    }
                    DLOG(INFO) << "C&C95 - Ready to check for more packets.";
                  }
                  DLOG(INFO) << "C&C95 - About to delete scrap memory.";

                } else {
                  DLOG(INFO) << "C&C95 - Winsock failed to initialise.";
                  TheSession().type() = GAME_NORMAL;
                  selection = kSelExit;
                  TheSpecialFlags().from_wchat = false;
                  break;
                }

                DLOG(INFO) << "C&C95 - About to call Init_Network.";
                Init_Network();

#ifdef _WIN32
                if (DDEServer.Get_MPlayer_Game_Info()) {
                  DLOG(INFO) << "C&C95 - About to call Read_Game_Options.";
                  Read_Game_Options(NULL);
                } else {
                  Read_Game_Options("C&CSPAWN.INI");
                }
#else
                Read_Game_Options("C&CSPAWN.INI");
#endif

                if (TheNetwork().is_server()) {
                  DLOG(INFO) << "C&C95 - About to call Server_Remote_Connect.";
                  if (Server_Remote_Connect()) {
                    DLOG(INFO)
                        << "C&C95 - Server_Remote_Connect returned success.";
                    break;
                  }
                  /*
                   ** We failed to connect to the other player
                   *
                   *   SEND FAILURE PACKET TO WCHAT HERE !!!!!
                   *
                   */
                  TheNetwork().winsock().Close();
                  TheSession().type() = GAME_NORMAL;
                  selection = kSelNone;
#ifdef _WIN32
                  DDEServer.Delete_MPlayer_Game_Info();  // Make sure we dont
                                                         // go round in an
                                                         // infinite loop
#endif
                  // Special.from_wchat = false;
                  break;
                }
                DLOG(INFO) << "C&C95 - About to call Client_Remote_Connect.";
                if (Client_Remote_Connect()) {
                  DLOG(INFO)
                      << "C&C95 - Client_Remote_Connect returned success.";
                  break;
                }
                /*
                 ** We failed to connect to the other player
                 *
                 *   SEND FAILURE PACKET TO WCHAT HERE !!!!!
                 *
                 */
                TheNetwork().winsock().Close();
                TheSession().type() = GAME_NORMAL;
                selection = kSelNone;
#ifdef _WIN32
                DDEServer.Delete_MPlayer_Game_Info();  // Make sure we dont
                                                       // go round in an
                                                       // infinite loop
#endif
                // Special.from_wchat = false;
                break;
              }
              TheSession().type() = Select_MPlayer_Game();
              if (TheSession().type() == GAME_NORMAL) {  // 'Cancel'
                display = true;
                selection = kSelNone;
              }
              break;

#endif  // FORCE_WINSOCK
            case GameType::GAME_IPX:
            default:
              break;
          }

          switch (TheSession().type()) {
            /*
            **	Internet, Modem or Null-Modem
            */
            case GAME_MODEM:
            case GAME_NULL_MODEM:
            case GAME_INTERNET:
              TheThemePlayer().FadeOut();
              TheWorld().scen_player() = SCEN_PLAYER_2PLAYER;
              TheWorld().scen_dir() = game::SCEN_DIR_EAST;
              process = false;
              TheOptions().ScoreVolume = 0;
              break;

            /*
            **	Network (IPX): start a new network game.
            */
            case GAME_IPX:
              /*
              ** Init network system & remote-connect
              */
              if (Init_Network() && Remote_Connect()) {
                TheOptions().ScoreVolume = 0;
                TheWorld().scen_player() = SCEN_PLAYER_MPLAYER;
                TheWorld().scen_dir() = game::SCEN_DIR_EAST;
                process = false;
                TheThemePlayer().FadeOut();
              } else {  // user hit cancel, or init failed
                TheSession().type() = GAME_NORMAL;
                display = true;
                selection = kSelNone;
              }
              break;
            case GameType::GAME_NORMAL:
            default:
              break;
          }
#endif
          break;

        /*
        **	Play a VQ
        */
        case kSelIntro:
          TheThemePlayer().FadeOut();
          TheThemePlayer().Stop();
          Call_Back();

          Force_CD_Available(-1);
          Play_Intro(false);
          game::TheMouse().Hide();

          // verify existence of movie file before playing this sequence.
          if (GameFileExists("TRAILER.VQA")) {
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);
            TheScreen().visible_page().view().Clear();
            if (const auto file = OpenGameFile("ATTRACT2.CPS")) {
              const engine::gfx::CpsImage picture =
                  engine::gfx::ReadCpsImage(*file);
              std::ranges::copy(picture.colors,
                                ThePalettes().title_palette().colors().begin());
              CopyPictureToPage(picture, TheScreen().sys_mem_page());
              TheScreen().sys_mem_page().view().Scale(
                  TheScreen().visible_view(), 0, 0, 0, 0, 320, 199, 640, 398);
              Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                              Call_Back);
            }
            game::TheKeyboard().Clear();
            count.Set(int64_t{kTimerSecond} * 3);
            while (count.Remaining()) {
              Call_Back();
            }
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);

            Play_Movie("TRAILER");  // Red Alert teaser.
          }

          if (GameFileExists("SIZZLE.VQA")) {
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);
            TheScreen().visible_page().view().Clear();
            if (const auto file = OpenGameFile("ATTRACT2.CPS")) {
              const engine::gfx::CpsImage picture =
                  engine::gfx::ReadCpsImage(*file);
              std::ranges::copy(picture.colors,
                                ThePalettes().title_palette().colors().begin());
              CopyPictureToPage(picture, TheScreen().sys_mem_page());
              TheScreen().sys_mem_page().view().Scale(
                  TheScreen().visible_view(), 0, 0, 0, 0, 320, 199, 640, 398);
              Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                              Call_Back);
            }
            game::TheKeyboard().Clear();
            count.Set(int64_t{kTimerSecond} * 3);
            while (count.Remaining()) {
              Call_Back();
            }
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);

            Play_Movie("SIZZLE");  // Red Alert teaser.
          }

          if (GameFileExists("SIZZLE2.VQA")) {
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);
            TheScreen().visible_page().view().Clear();
            if (const auto file = OpenGameFile("ATTRACT2.CPS")) {
              const engine::gfx::CpsImage picture =
                  engine::gfx::ReadCpsImage(*file);
              std::ranges::copy(picture.colors,
                                ThePalettes().title_palette().colors().begin());
              CopyPictureToPage(picture, TheScreen().sys_mem_page());
              TheScreen().sys_mem_page().view().Scale(
                  TheScreen().visible_view(), 0, 0, 0, 0, 320, 199, 640, 398);
              Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                              Call_Back);
            }
            game::TheKeyboard().Clear();
            count.Set(int64_t{kTimerSecond} * 3);
            while (count.Remaining()) {
              Call_Back();
            }
            Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                            Call_Back);

            Play_Movie("SIZZLE2");  // Red Alert teaser.
          }

          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                          Call_Back);
          TheScreen().visible_page().view().Clear();
          if (const auto file = OpenGameFile("ATTRACT2.CPS")) {
            const engine::gfx::CpsImage picture =
                engine::gfx::ReadCpsImage(*file);
            std::ranges::copy(picture.colors,
                              ThePalettes().title_palette().colors().begin());
            CopyPictureToPage(picture, TheScreen().sys_mem_page());
            TheScreen().sys_mem_page().view().Scale(
                TheScreen().visible_view(), 0, 0, 0, 0, 320, 199, 640, 398);
            Fade_Palette_To(ThePalettes().title_palette(), kFadePaletteMedium,
                            Call_Back);
          }
          game::TheKeyboard().Clear();
          count.Set(int64_t{kTimerSecond} * 3);
          while (count.Remaining()) {
            Call_Back();
          }
          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                          Call_Back);

          Play_Movie("CC2TEASE");
          game::TheMouse().Show();

          TheWorld().scenario_init()++;
          TheThemePlayer().PlayNow(Theme::kMap1);
          TheWorld().scenario_init()--;
          display = true;
          fade = true;
          selection = kSelNone;
          break;

        /*
        **	Exit to DOS.
        */
        case kSelExit:
#ifdef JAPANESE
          game::TheMouse().Hide();
#endif
          TheThemePlayer().FadeOut();
          Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteSlow,
                          nullptr);
#ifdef JAPANESE
          TheScreen().visible_page().Clear();
#endif
          return false;

        /*
        **	Display the hall of fame.
        */
        case kSelFame:
          break;

        case kSelTimeout:
          if (std::unique_ptr<ByteStream> record =
                  TheSession().allow_attract()
                      ? OpenGameFile(TheSession().record_file_name())
                      : nullptr) {
            TheSession().playback_game() = true;
            Load_Recording_Values(*record);
            TheSession().record_stream() = std::move(record);
            process = false;
            TheThemePlayer().FadeOut();
          } else {
            selection = kSelNone;
          }
          break;

        default:
          break;
      }
    }
  } else {
    /*
    ** For TheDebugState().map_editor_active() (editor) mode, if JP option is
    * on, set to load that scenario
    */
    TheWorld().scenario() = 1;
    if (TheSpecialFlags().jurassic && TheGameState().thingies_enabled()) {
      TheWorld().scen_player() = SCEN_PLAYER_JP;
      TheWorld().scen_dir() = game::SCEN_DIR_EAST;
    }
  }
  DLOG(INFO) << "C&C95 - About to start game initialisation.";
#ifdef FORCE_WINSOCK
  if (TheSession().type() == GAME_INTERNET) {
    TheSession().comm_protocol() = COMM_PROTOCOL_MULTI_E_COMP;
    if (!TheSpecialFlags().from_wchat) {
      TheSession().frame_send_rate() = 5;  // 3;
    }
  }
#endif  // FORCE_WINSOCK
  /*
  **	Don't carry stray keystrokes into game.
  */
  game::TheKeyboard().Clear();

  /*
  **	Initialize the random number Seed.  For multiplayer, this will have been
  *done
  ** in the connection dialogs.  For single-player games, AND if we're not
  *playing
  ** back a recording, init the Seed to a random value.
  */
  if (TheSession().type() == GAME_NORMAL && !TheSession().playback_game()) {
    TheWorld().seed() = engine::platform::RandomSeed();
  }

  /*
  ** If user has specified a desired random number seed, use it for multiplayer
  *games
  */
  if (TheStartupOptions().custom_seed != 0) {
    TheWorld().seed() = TheStartupOptions().custom_seed;
  }

  /*
  ** Save initialization values if we're recording this game.
  ** This must be done after 'Seed' has been initialized.
  */
  if (TheSession().record_game()) {
    if (std::unique_ptr<ByteStream> record =
            OpenGameFile(TheSession().record_file_name(), FileAccess::kWrite)) {
      Save_Recording_Values(*record);
      TheSession().record_stream() = std::move(record);
    } else {
      TheSession().record_game() = false;
    }
  }

  /*
  **	Initialize the random-number generator.
  */
  // Loading already restored the exact stream positions.
  if (!gameloaded) {
    SeedGameRandom(static_cast<uint32_t>(TheWorld().seed()));
  }

  /*
  **	Load the scenario.  Specify variation 'A' for the editor; for the game,
  **	don't specify a variation, to make 'Set_Scenario_Name()' pick a random
  *one. *	Skip this if we've already loaded a save-game.
  */
  if (!gameloaded) {
    if (!startup_game_started && TheStartupOptions().new_game.size() >= 5) {
      base::SafeCopy(TheWorld().scenario_name(),
                     TheStartupOptions().new_game.c_str());
      startup_game_started = true;
    } else if (TheDebugState().map_editor_active()) {
      Set_Scenario_Name(TheWorld().scenario_name(), TheWorld().scenario(),
                        TheWorld().scen_player(), TheWorld().scen_dir(),
                        SCEN_VAR_A);
    } else {
      Set_Scenario_Name(TheWorld().scenario_name(), TheWorld().scenario(),
                        TheWorld().scen_player(), TheWorld().scen_dir());
    }

    /*
    ** Start_Scenario() changes the palette; so, fade out & clear the screen
    ** before calling it.
    */
    game::TheMouse().Hide();

    if (selection != kSelStartNewGame) {
      Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium,
                      Call_Back);
      TheScreen().hidden_page().view().Clear();
      TheScreen().visible_page().view().Clear();
    }
    game::TheMouse().Show();

    TheSpecialFlags().from_install = 0;
    DLOG(INFO) << "C&C95 - Starting scenario.";
    if (!Start_Scenario(TheWorld().scenario_name())) {
      return false;
    }
    DLOG(INFO) << "C&C95 - Scenario started OK.";
    if (TheStartupOptions().globals_test) {
      TheWorld().score().Score = 101;
      TheWorld().score().NKilled = 2;
      TheWorld().score().GKilled = 3;
      TheWorld().score().CKilled = 4;
      TheWorld().score().NBKilled = 5;
      TheWorld().score().GBKilled = 6;
      TheWorld().score().CBKilled = 7;
      TheWorld().score().NHarvested = 8;
      TheWorld().score().GHarvested = 9;
      TheWorld().score().CHarvested = 10;
      TheWorld().score().ElapsedTime = static_cast<int64_t>(uint64_t{1} << 40);
      TheWorld().base().set_house(HOUSE_GOOD);
      TheWorld().base().ClearNodes();
      TheWorld().base().AddNode(STRUCT_POWER, Cell::FromIndex(1000).Center());
      TheWorld().base().AddNode(STRUCT_REFINERY,
                                Cell::FromIndex(1200).Center());
      TheWorld().current_object().clear();
      if (TheObjectHeaps().unit().Count() < 2) {
        return false;
      }
      TheWorld().current_object().push_back(
          TheObjectHeaps().unit().ActiveAt(1));
      TheWorld().current_object().push_back(
          TheObjectHeaps().unit().ActiveAt(0));
      base::At(TheWorld().waypoint(), 20) = Cell::FromIndex(1234);
      TheWorld().carry_over_money() = 13579;
      TheWorld().carry_over_percent() = 42;
      base::At(TheWorld().views(), 3) = Cell::FromIndex(2345);
      TheWorld().end_count_down() = 700;
    }
    if (TheStartupOptions().map_test) {
      for (int cell_index = 0; cell_index < 16; ++cell_index) {
        const Cell cell = Cell::FromIndex(cell_index);
        if (TheMap().In_Radar(cell)) {
          LOG(ERROR) << "-MAPTEST: fixture cells must be outside the playable map";
          return false;
        }
        TheMap().at(cell).Reset();
      }
      // Isolate fields formerly omitted by the sparse-cell predicate.
      TheMap().at(Cell::FromIndex(0)).IsPlot = true;
      TheMap().at(Cell::FromIndex(1)).IsCursorHere = true;
      TheMap().at(Cell::FromIndex(2)).IsWaypoint = true;
      TheMap().at(Cell::FromIndex(3)).IsRadarCursor = true;
      TheMap().at(Cell::FromIndex(4)).IsFlagged = true;
      TheMap().at(Cell::FromIndex(5)).TIcon = 7;
      TheMap().at(Cell::FromIndex(6)).OverlayData = 3;
      TheMap().at(Cell::FromIndex(7)).SmudgeData = 2;
      TheMap().at(Cell::FromIndex(8)).Owner = HOUSE_GOOD;
      TheMap().at(Cell::FromIndex(9)).InfType = HOUSE_BAD;
      TheMap().at(Cell::FromIndex(10)).Overlay = OVERLAY_BRICK_WALL;
      TheMap().at(Cell::FromIndex(10)).Recalc_Attributes();
      TheMap().at(Cell::FromIndex(10)).Overlay = OVERLAY_NONE;
      auto* trigger = base::NewPooled<TriggerClass>();
      if (!trigger || TheObjectHeaps().unit().Count() == 0) {
        return false;
      }
      trigger->AttachCount = 2;
      TheMap().at(Cell::FromIndex(11)).IsTrigger =
          TheMap().at(Cell::FromIndex(12)).IsTrigger = true;
      base::At(TheWorld().cell_triggers(), 11) =
          base::At(TheWorld().cell_triggers(), 12) = trigger;
      TheMap().at(Cell::FromIndex(13)).OccupierPtr =
          TheObjectHeaps().unit().ActiveAt(0);
      base::At(TheMap().at(Cell::FromIndex(14)).Overlappers, 2) =
          TheObjectHeaps().unit().ActiveAt(0);
      TheMap().at(Cell::FromIndex(15)).Flag = game::OccupyFlags::FromBits(2);
      TheMap().TotalValue = static_cast<int64_t>(uint64_t{1} << 35);
      auto* pending = base::NewPooled<BuildingClass>(STRUCT_POWER,
                                                     ThePlayer()->Class->House);
      if (!pending) {
        return false;
      }
      TheMap().PendingObjectPtr = pending;
      TheMap().PendingObject = &pending->Class_Of();
      TheMap().PendingHouse = ThePlayer()->Class->House;
      TheMap().Set_Cursor_Shape(TheMap().PendingObject->Occupy_List(true));
    }
    if (TheStartupOptions().mobile_test) {
      const HousesType house = ThePlayer()->Class->House;
      auto* vehicle = base::NewPooled<UnitClass>(UNIT_APC, house);
      auto* passenger = base::NewPooled<InfantryClass>(INFANTRY_E1, house);
      auto* plane = base::NewPooled<AircraftClass>(AIRCRAFT_ORCA, house);
      if (!vehicle || !passenger || !plane) {
        LOG(ERROR) << "-MOBILETEST: fixture allocation failed";
        return false;
      }
      // Non-default limbo state supplements the campaign's moving/firing units.
      vehicle->cargo().Attach(passenger);
      vehicle->set_kills(51);
      passenger->set_kills(73);
      plane->set_kills(95);
      vehicle->Flagged = HOUSE_BAD;
      vehicle->Tiberium = 7;
      vehicle->IsHarvesting = true;
      vehicle->IsReturning = true;
      vehicle->IsTurretLockedDown = true;
      vehicle->Reload.Set(173);
      vehicle->SecondaryFacing.SnapTo(game::Direction::kSouthWest);
      base::At(vehicle->Path, 0) = game::Facing::kNorthEast;
      base::At(vehicle->Path, 1) = game::Facing::kEast;
      base::At(vehicle->Path, 2) = game::Facing::kNone;
      vehicle->PathDelay.Set(181);
      vehicle->BaseAttackTimer.Set(217);
      vehicle->TryTryAgain = 3;
      vehicle->ArchiveTarget = plane->As_Target();
      vehicle->NavCom = plane->As_Target();
      vehicle->SuspendedNavCom = passenger->As_Target();
      vehicle->IsNewNavCom = true;
      vehicle->IsPlanningToLook = true;
      vehicle->IsDeploying = true;
      vehicle->IsRotating = true;
      vehicle->IsFiring = true;
      vehicle->IsUnloading = true;
      vehicle->Speed = 103;
      vehicle->Group = 4;
      passenger->Doing = DO_PRONE;
      passenger->Comment.Set(193);
      passenger->IsTechnician = true;
      passenger->IsStoked = true;
      passenger->IsProne = true;
      passenger->IsBoxing = true;
      passenger->Fear = 81;
      plane->SecondaryFacing.SnapTo(game::Direction::kNorth);
      bool launched = false;
      if (TheObjectHeaps().unit().Count() != 0) {
        const Cell start =
            Cell::Containing(TheObjectHeaps().unit().ActiveAt(0)->Coord);
        for (int offset = 1; offset <= 16; ++offset) {
          const Cell cell = start.Offset(offset);
          if (cell.index() < MAP_CELL_TOTAL && TheMap().In_Radar(cell) &&
              plane->Unlimbo(cell.Center(), game::Direction::kEast)) {
            launched = true;
            break;
          }
        }
      }
      if (!launched) {
        LOG(ERROR) << "-MOBILETEST: could not launch aircraft";
        return false;
      }
      plane->Assign_Destination(Target::FromCellIndex(Cell::Containing(
          Coordinate::FromPacked(plane->Coord.packed() + 0x800))));
      plane->Assign_Mission(MISSION_MOVE);
      plane->Set_Speed(123);
    }
    if (TheStartupOptions().building_test) {
      const HousesType house = ThePlayer()->Class->House;
      // Limbo fixtures preserve non-default fields without building AI replacing
      // them before the save. Campaign buildings exercise normal AI separately.
      auto* building = base::NewPooled<BuildingClass>(STRUCT_WEAP, house);
      auto* peer = base::NewPooled<BuildingClass>(STRUCT_REPAIR, house);
      auto* passenger = base::NewPooled<InfantryClass>(INFANTRY_E1, house);
      auto* factory = base::NewPooled<FactoryClass>();
      if (!building || !peer || !passenger || !factory ||
          !factory->Set(UnitTypeClass::As_Reference(UNIT_JEEP), *ThePlayer()) ||
          !factory->Start() ||
          building->Transmit_Message(RADIO_HELLO, peer) != RADIO_ROGER) {
        LOG(ERROR) << "-BUILDINGTEST: could not create linked fixtures";
        return false;
      }
      building->Factory = factory;
      building->cargo().Attach(passenger);
      building->set_kills(75);
      building->PurchasePrice = 1234;
      building->mission_state().set_current(MISSION_REPAIR);
      building->mission_state().set_suspended(MISSION_GUARD);
      building->mission_state().set_queued(MISSION_UNLOAD);
      building->mission_state().set_step(3);
      building->CountDown.Set(175);
      building->PlacementDelay.Set(210);
      building->LastStrength = building->Strength - 20;
      building->WhomToRepay = peer->As_Target();
      building->WhoLastHurtMe = HOUSE_BAD;
      building->BState = game::BSTATE_ACTIVE;
      building->QueueBState = game::BSTATE_IDLE;
      building->IsCaptured = true;
      building->IsRepairing = true;
      building->IsWrenchVisible = true;
      building->IsReadyToCommence = true;
      building->IsGoingToBlow = true;
      building->IsSurvivorless = true;
      building->IsCharging = true;
      building->IsCharged = true;
      building->IsTickedOff = true;
      building->IsCloakable = true;
      building->IsLeader = true;
      building->IsALoaner = true;
      building->IsLocked = true;
      building->IsInRecoilState = true;
      building->IsTethered = true;
      building->IsDiscoveredByComputer = true;
      building->IsALemon = true;
      building->IsSecondShot = true;
      building->Cloak = game::CLOAKING;
      building->CloakingDevice.set_stage(4);
      building->CloakingDevice.SetFramesPerStage(9);
      building->TarCom = peer->As_Target();
      building->SuspendedTarCom = passenger->As_Target();
      building->PrimaryFacing.SnapTo(game::Direction::kSouthWest);
      building->Arm = 19;
      building->Ammo = 11;
      building->target_flash().Start(24);
      building->target_flash().Process();  // 23 left, brightened.
      building->animation().set_stage(7);
      building->animation().SetFramesPerStage(13);
      building->door().Open();
    }
    if (TheStartupOptions().world_test) {
      if (TheObjectHeaps().unit().Count() == 0) {
        LOG(ERROR) << "-WORLDTEST: scenario needs a unit";
        return false;
      }
      UnitClass* owner = TheObjectHeaps().unit().ActiveAt(0);
      // Keep normally short-lived placement objects in limbo across the save.
      auto* ground = base::NewPooled<TemplateClass>(TEMPLATE_CLEAR1);
      auto* overlay = base::NewPooled<OverlayClass>(OVERLAY_CONCRETE);
      auto* smudge = base::NewPooled<SmudgeClass>(SMUDGE_CRATER1);
      auto* terrain = base::NewPooled<TerrainClass>(TERRAIN_TREE1);
      auto* bullet = base::NewPooled<BulletClass>(BULLET_HE);
      auto* trigger = base::NewPooled<TriggerClass>();
      auto* anim =
          base::NewPooled<AnimClass>(ANIM_SMOKE_PUFF, owner->Coord, 90, 10);
      if (!ground || !overlay || !smudge || !terrain || !bullet || !trigger ||
          !anim) {
        LOG(ERROR) << "-WORLDTEST: fixture allocation failed";
        return false;
      }
      trigger->AttachCount = 5;
      ground->Trigger = overlay->Trigger = smudge->Trigger = terrain->Trigger =
          bullet->Trigger = trigger;
      ground->Next = terrain;
      overlay->Next = ground;
      smudge->Next = terrain;
      terrain->Next = owner;
      terrain->animation().set_stage(2);
      terrain->animation().SetFramesPerStage(7);
      bullet->Next = ground;
      bullet->Payback = owner;
      bullet->PrimaryFacing.SnapTo(game::Direction::kSouthEast);
      bullet->flight().Set_Speed(127, game::kMphFast);
      bullet->fuse().Arm(owner->Coord,
                         Coordinate::FromPacked(owner->Coord.packed() + 0x200),
                         95, 5);
      bullet->Assign_Target(owner->As_Target());
      auto* missile = base::NewPooled<BulletClass>(BULLET_SSM);
      const Coordinate destination =
          Coordinate::FromPacked(owner->Coord.packed() + 0x600);
      if (missile == nullptr) {
        return false;
      }
      missile->Payback = owner;
      missile->Assign_Target(
          Target::FromCellIndex(Cell::Containing(destination)));
      if (!missile->Unlimbo(owner->Coord, game::Direction::kEast)) {
        LOG(ERROR) << "-WORLDTEST: could not launch missile";
        return false;
      }
      missile->flight().Set_Speed(127, game::kMphSlow);
      missile->fuse().Arm(owner->Coord, destination, 95, 5);
      missile->Strength = 0;
      anim->Attach_To(owner);
      anim->Owner = owner->House->Class->House;
    }
    if (TheStartupOptions().team_test) {
      UnitClass* member = nullptr;
      for (int i = 0; i < TheObjectHeaps().unit().Count(); ++i) {
        if (TheObjectHeaps().unit().ActiveAt(i)->House == ThePlayer() &&
            !TheObjectHeaps().unit().ActiveAt(i)->IsInLimbo) {
          member = TheObjectHeaps().unit().ActiveAt(i);
          break;
        }
      }
      auto* type = base::NewPooled<TeamType>();
      if (member == nullptr || type == nullptr) {
        LOG(ERROR) << "-TEAMTEST: no member or team type slot";
        return false;
      }
      type->Set_Name("saveteam");
      type->set_house(ThePlayer()->Class->House);
      type->set_max_teams(1);
      type->AddMember({.quantity = 1, .type = member->Class});
      type->AddMission({TeamMissionType::kGuard, 100});
      type->AddMission({TeamMissionType::kLoop, 0});
      auto* team = type->CreateTeam();
      if (team == nullptr || !team->Add(member)) {
        LOG(ERROR) << "-TEAMTEST: could not create a populated team";
        return false;
      }
      team->Force_Active();
      team->SuspendTimer.Set(150);
    }
    if (TheStartupOptions().factory_test) {
      auto* factory = base::NewPooled<FactoryClass>();
      if (factory == nullptr ||
          !factory->Set(UnitTypeClass::As_Reference(UNIT_JEEP), *ThePlayer()) ||
          !factory->Start()) {
        LOG(ERROR) << "-FACTORYTEST: could not start production";
        return false;
      }
    }
  }

  /*
  **	For multiplayer games, initialize the inter-player message system.
  **	Do this after loading the scenario, so the map's upper-left corner is
  **	properly set.
  */
  DLOG(INFO) << "C&C95 - Initialising message system.";
  const int factor = Screen::kLayoutScale;
  TheSession().messages().Init(TheMap().TacPixelX, TheMap().TacPixelY, 6,
                               MAX_MESSAGE_LENGTH, (6 * factor) + 1);

  /*
  **	Hide the SeenBuff; force the map to render one frame.  The caller can
  **	then fade the palette in.
  **	(If we loaded a game, this step will fade out the title screen.  If we
  **	started a scenario, Start_Scenario() will have played a couple of VQ
  **	movies, which will have cleared the screen to black already.)
  */
  DLOG(INFO) << "C&C95 - About to call Call_Back.";
  Call_Back();

  /*
  ** This is desperately sad isnt it?
  */
  game::TheMouse().Hide();
  game::TheMouse().Hide();
  game::TheMouse().Hide();
  game::TheMouse().Hide();

  Fade_Palette_To(ThePalettes().black_palette(), kFadePaletteMedium, Call_Back);
  TheScreen().hidden_page().view().Clear();
  TheScreen().visible_page().view().Clear();
  TheMap().Flag_To_Redraw();
  Call_Back();
  TheMap().Render();

  /*
  ** Special hack initialization of 'MPlayerMaxAhead' to accommodate the
  ** compression protocol technology.
  */
#ifdef FORCE_WINSOCK
  if (TheSession().comm_protocol() == COMM_PROTOCOL_MULTI_E_COMP &&
      TheSession().type() != GAME_NORMAL) {
    if (!TheSpecialFlags().from_wchat) {
      TheSession().max_ahead() = TheSession().frame_send_rate() * 3;  // 2;
    } else {
      TheSession().max_ahead() = TheNetwork().chat_max_ahead();
      TheSession().frame_send_rate() = TheNetwork().chat_send_rate();
    }
  }
#endif  // FORCE_WINSOCK

  if (TheDebugState().map_editor_active()) {
    while (game::TheMouse().hide_count() > 1) {
      game::TheMouse().Show();
    }
  }

  return true;
}

/***********************************************************************************************
 * Play_Intro -- plays the introduction & logo movies *
 *                                                                                             *
 * INPUT: * for_real			if true, this function plays the "real"
 *intro; otherwise, it plays		  * a delicious smorgasbord of visual
 *delights, guaranteed to titillate		  * the ocular & auditory nerve
 *pathways.
 ** Well, it plays movies, anyway.
 **
 *                                                                                             *
 * OUTPUT: * none.
 **
 *                                                                                             *
 * WARNINGS: * none.
 **
 *                                                                                             *
 * HISTORY: * 06/06/1995 BRR : Created. *
 *=============================================================================================*/
static void Play_Intro(bool for_real) {
  const bool playright = !engine::window::IsCtrlDown();
  static int _counter = -1;
  static const char* _names[] = {
#ifdef DEMO
      "LOGO",

#else

      "INTRO2",
      // #ifdef CHEAT_KEYS
      "GDIEND1", "GDIEND2", "GDIFINA", "GDIFINB", "AIRSTRK", "AKIRA", "BANNER",
      "BCANYON", "BKGROUND", "BOMBAWAY", "BOMBFLEE", "BURDET1", "BURDET2",
      "CC2TEASE", "CONSYARD", "DESFLEES", "DESKILL", "DESOLAT", "DESSWEEP",
      "FLAG", "FLYY", "FORESTKL", "GAMEOVER", "GDI1", "GDI10", "GDI11", "GDI12",
      "GDI13", "GDI14", "GDI15", "GDI2", "GDI3", "GDI3LOSE", "GDI4A", "GDI4B",
      "GDI5", "GDI6", "GDI7", "GDI8A", "GDI8B", "GDI9", "GDILOSE", "GUNBOAT",
      "HELLVALY", "INSITES", "KANEPRE", "LANDING", "LOGO", "NAPALM", "NITEJUMP",
      "NOD1", "NOD10A", "NOD10B", "NOD11", "NOD12", "NOD13", "NOD1PRE", "NOD2",
      "NOD3", "NOD4A", "NOD4B", "NOD5", "NOD6", "NOD7A", "NOD7B", "NOD8",
      "NOD9", "NODEND1", "NODEND2", "NODEND3", "NODEND4", "NODFINAL",
      "NODFLEES", "NODLOSE", "NODSWEEP", "NUKE", "OBEL", "PARATROP", "PINTLE",
      "PLANECRA", "PODIUM", "REFINT", "RETRO", "SABOTAGE", "SAMDIE", "SAMSITE",
      "SEIGE", "SETHPRE", "SPYCRASH", "STEALTH", "SUNDIAL", "TANKGO",
      "TANKKILL", "TBRINFO1", "TBRINFO2", "TBRINFO3", "TIBERFX", "TRTKIL_D",
      "TURTKILL", "VISOR",
// #endif
#endif
      nullptr};

  game::TheKeyboard().Clear();
  if (for_real) {
    game::TheMouse().Hide();
    Play_Movie("LOGO", Theme::kNone, false);
    game::TheMouse().Show();
  } else {
    if (!TheDebugState().developer_mode()) {
      _counter = 0;
    } else {
      if (playright) {
        _counter++;
      }
      if (_counter == -1) {
        _counter = 0;
      }
    }
    game::TheMouse().Hide();
    Play_Movie(base::At(_names, _counter), Theme::kNone);
    game::TheMouse().Show();
    if (!base::At(_names, _counter)) {
      _counter = -1;
    }
  }
}

// Split out of Parse_Command_Line() so the std::optional below does not make
// clang-tidy run its optional-access dataflow over that whole function.
std::optional<engine::net::IPXAddressClass> ParseDestNet(
    const std::string_view address) {
  engine::net::NetNumType net;
  engine::net::NetNodeType node;

  /*
  ** Scan the command-line string, pulling off each address piece
  */
  int i = 0;
  for (const std::string_view piece :
       absl::StrSplit(address, '.', absl::SkipEmpty())) {
    const auto byte = base::ParseHex<uint8_t>(piece);
    if (!byte || i >= 10) {
      i = 0;  // Reject the address instead of accepting a partial network.
      break;
    }
    if (i < 4) {
      base::At(net, i) = *byte;  // fill NetNum
    } else {
      base::At(node, i - 4) = *byte;  // fill NetNode
    }
    i++;
  }

  if (i < 4) {
    return std::nullopt;
  }
  // The node becomes a broadcast address, so packets reach every machine on
  // the network across the bridge.
  base::FillBytes(base::ObjectBytes(node), 0xff, 6);
  return engine::net::IPXAddressClass(net, node);
}

// Returns the IPX socket "-SOCKET<offset>" asks for: 0x4000 plus an offset in
// [0, 0x4000). Anything else leaves the socket alone.
static std::optional<uint16_t> ParseSocketArgument(
    std::string_view offset_text) {
  const auto offset = base::ParseInteger<int>(offset_text);
  if (!offset || *offset < 0 || *offset >= 0x4000) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(*offset + 0x4000);
}

// The two helpers below exist for the same reason ParseDestNet() does: an
// optional touched anywhere in Parse_Command_Line() makes clang-tidy run its
// optional-access dataflow over that whole function, which costs ~8 seconds of
// analysis on this file.
static void ApplyDestNet(const std::string_view address,
                         StartupOptions& options) {
  // A malformed address leaves any earlier one alone.
  const std::optional<engine::net::IPXAddressClass> bridge_net =
      ParseDestNet(address);
  if (bridge_net.has_value()) {
    options.bridge_net = bridge_net;
  }
}

static void ApplySocket(const std::string_view offset_text,
                        StartupOptions& options) {
  // An out-of-range offset leaves any earlier one alone.
  const std::optional<uint16_t> socket = ParseSocketArgument(offset_text);
  if (socket.has_value()) {
    options.socket = socket;
  }
}

std::optional<StartupOptions> Parse_Command_Line(
    const std::span<const std::string_view> arguments) {
  StartupOptions options;

  for (const std::string_view argument : arguments) {
    const std::string string = absl::AsciiStrToUpper(argument);

    if (string.starts_with("-SEED")) {
      options.custom_seed =
          base::ParseIntegerOr<uint16_t>(string.substr(5), options.custom_seed);
      continue;
    }
    // -SCRIPT<file>: play the keys and clicks of a script file, for checks
    // of the screens nobody is there to click through. The argument as
    // given keeps the case of the path.
    if (string.starts_with("-SCRIPT")) {
      options.script = argument.substr(7);
      continue;
    }
    // -PLAYTEST: turn the developers' keys on, as the play-test pass phrases
    // do, in a build that has them. For scripts, which need Alt-W to win a
    // mission and reach what comes after it.
    if (string == "-PLAYTEST") {
      if constexpr (config::kCheatKeysEnabled) {
        options.playtest = true;
        options.developer_mode = true;
      }
      continue;
    }
    // -EDITOR: start in the scenario editor, as the editor's pass phrases
    // do, in a build that has one. For scripts, which cannot be given a
    // phrase to keep.
    if (string == "-EDITOR") {
      if constexpr (config::kScenarioEditorEnabled) {
        options.map_editor_active = true;
        options.unshroud = true;
        options.developer_mode = true;
      }
      continue;
    }
    if (string.starts_with("-NEWGAME")) {
      options.new_game = string.substr(8);
      if (options.new_game.size() < 3) {
        return std::nullopt;
      }
      continue;
    }
    if (string.starts_with("-LOADGAME")) {
      options.load_game = base::ParseIntegerOr<int>(string.substr(9), -1);
      continue;
    }
    if (string.starts_with("-QUITFRAME")) {
      options.quit_at_frame = base::ParseIntegerOr<int>(string.substr(10), -1);
      continue;
    }
    if (string.starts_with("-SAVESLOT")) {
      options.save_slot = base::ParseIntegerOr<int>(string.substr(9), -1);
      continue;
    }
    if (std::string_view(string) == "-GLOBALTEST") {
      options.globals_test = true;
      continue;
    }
    if (std::string_view(string) == "-MAPTEST") {
      options.map_test = true;
      continue;
    }
    if (std::string_view(string) == "-MOBILETEST") {
      options.mobile_test = true;
      continue;
    }
    if (std::string_view(string) == "-BUILDINGTEST") {
      options.building_test = true;
      continue;
    }
    if (std::string_view(string) == "-WORLDTEST") {
      options.world_test = true;
      continue;
    }
    if (std::string_view(string) == "-TEAMTEST") {
      options.team_test = true;
      continue;
    }
    if (std::string_view(string) == "-FACTORYTEST") {
      options.factory_test = true;
      continue;
    }
    if (std::string_view(string) == "-NOMOVIES") {
      options.no_movies = true;
      continue;
    }

    /*
    **	Print usage text only if requested.
    */
    if (absl::EqualsIgnoreCase("/?", string) ||
        absl::EqualsIgnoreCase("-?", string) ||
        absl::EqualsIgnoreCase("-h", string) ||
        absl::EqualsIgnoreCase("/h", string)) {
      /*
      **	Unrecognized command line parameter... Display usage
      **	and then exit.
      */
#ifdef GERMAN
      puts(
          "Command & Conquer (c) 1995,1996 Westwood Studios\r\n"
          "Parameter:\r\n"
          //						"  -CD<Pfad> = Suchpfad
          // für Daten-Dateien festlegen.\r\n"
          "  -DESTNET  = Netzwerkkennung des Zielrechners festlegen\r\n"
          "              (Syntax: DESTNETxx.xx.xx.xx)\r\n"
          "  -SOCKET   = Kennung des Netzwerk-Sockets (0 - 16383)\n"
          "  -STEALTH  = Namen im Mehrspieler-Modus verstecken "
          "(\"Boss-Modus\")\r\n"
          "  -MESSAGES = Mitteilungen von außerhalb des Spiels zulassen\r\n"
          //					"  -ELITE    = Fortgeschrittene
          // KI und Gefechtstechniken.\r\n"
          "\r\n");
#else
#ifdef FRENCH
      puts(
          "Command & Conquer (c) 1995, Westwood Studios\r\n"
          "Paramètres:\r\n"
          //						"  -CD<chemin d'accès> =
          // Recherche des fichiers dans le\r\n"
          // " répertoire indiqué.\r\n"
          "  -DESTNET  = Spécifier le numéro de réseau du système de "
          "destination\r\n"
          "              (Syntaxe: DESTNETxx.xx.xx.xx)\r\n"
          "  -SOCKET   = ID poste réseau (0 à 16383)\r\n"
          "  -STEALTH  = Cacher les noms en mode multijoueurs (\"Mode "
          "Boss\")\r\n"
          "  -MESSAGES = Autorise les messages extérieurs à ce jeu.\r\n"
          "\r\n");
#else
      puts(
          "Command & Conquer (c) 1995, 1996 Westwood Studios\r\n"
          "Parameters:\r\n"
#ifdef NEVER
          "  CHEAT     = Enable debug keys.\r\n"
          "  -EDITOR    = Enable scenario editor.\r\n"
#endif
          //						"  -CD<path> = Set
          // search path for data files.\r\n"
          "  -DESTNET  = Specify Network Number of destination system\r\n"
          "              (Syntax: DESTNETxx.xx.xx.xx)\r\n"
          "  -SOCKET   = Network Socket ID (0 - 16383)\n"
          "  -STEALTH  = Hide multiplayer names (\"Boss mode\")\r\n"
          "  -MESSAGES = Allow messages from outside this game.\r\n"
          "  -o        = Enable compatability with version 1.07.\r\n"
#ifdef JAPANESE
          "  -ENGLISH  = Enable English keyboard compatibility.\r\n"
#endif
//					"  -ELITE    = Advanced AI and combat
// characteristics.\r\n"
#ifdef NEVER
          "  -O[options]= Special control options;\r\n"
          "     1 : Tiberium grows.\r\n"
          "     2 : Tiberium grows and spreads.\r\n"
          "     A : Aggressive player unit defense enabled.\r\n"
          "     B : Bargraphs always displayed.\r\n"
          "     C : Capture the flag mode.\r\n"
          "     E : Elite defense mode disable (attacker advantage).\r\n"
          "     D : Deploy reversal allowed for construction yard.\r\n"
          "     F : Fleeing from direct immediate threats is enabled.\r\n"
          "     H : Hussled recharge time.\r\n"
          "     G : Growth for Tiberium slowed in multiplay.\r\n"
          "     I : Inert weapons -- no damage occurs.\r\n"
          "     J : 7th grade sound effects.\r\n"
          "     N : Name the civilians and buildings.\r\n"
          "     P : Path algorithm displayed as it works.\r\n"
          "     Q : Quiet mode (no sound).\r\n"
          "     R : Road pieces are not added to buildings.\r\n"
          "     T : Three point turns for wheeled vehicles.\r\n"
          "     U : U can target and burn trees.\r\n"
          "     V : Show target selection by opponent.\r\n"
          "     X : Make a recording of a multiplayer game.\r\n"
          "     Y : Play a recording of a multiplayer game.\r\n"
          "     Z : Disaster containment team.\r\n"
#endif
          "\r\n");
#endif
#endif
      return std::nullopt;
    }

    bool processed = true;
    switch (HashKeyPhrase(string)) {
      /*
      **	Signal that easy mode is active.
      */
      case PARM_EASY:
        options.easy = true;
        options.hard = false;
        break;

      /*
      **	Signal that hard mode is active.
      */
      case PARM_HARD:
        options.easy = false;
        options.hard = true;
        break;

      case PARM_PLAYTEST:
        if constexpr (config::kVirginCheatKeysEnabled) {
          options.playtest = true;
        }
        break;

      case PARM_CHEATERIK:
      case PARM_CHEATADAM:
      case PARM_CHEATMIKE:
      case PARM_CHEATDAVID:
      case PARM_CHEATPHIL:
      case PARM_CHEATBILL:
      case PARM_CHEAT_STEVET:
        options.playtest = true;
        options.developer_mode = true;
        break;

      case PARM_EDITORBILL:
      case PARM_EDITORERIK:
        options.map_editor_active = true;
        options.unshroud = true;
        options.developer_mode = true;
        break;

      case PARM_SPECIAL:
        options.jurassic = true;
        break;

      /*
      ** Special flag - is C&C being run from the install program?
      */
      case PARM_INSTALL:
#ifndef DEMO
        options.from_install = true;
#endif
        break;

      default:
        processed = false;
        break;
    }
    if (processed) {
      continue;
    }

    if constexpr (config::kCheatKeysEnabled) {
      /*
      **	Scenario Editor Mode
      */
      if (absl::EqualsIgnoreCase(string, "-CHECKMAP")) {
        options.check_map = true;
        continue;
      }
    }

    /*
    **	Older version override.
    */
    if (absl::EqualsIgnoreCase(string, "-O") ||
        absl::EqualsIgnoreCase(string, "-0")) {
      options.compatibility_v107 = true;
      continue;
    }

    /*
    **	File search path override.
    */
    if (string.contains("-CD")) {
      // The original argument keeps the case of the path for Unix.
      options.search_paths.emplace_back(argument.substr(3));
      continue;
    }
#ifdef JAPANESE
    /*
    ** Enable english-compatible keyboard
    */
    if (absl::EqualsIgnoreCase(string, "-ENGLISH")) {
      options.force_english = true;
      continue;
    }
#endif

    /*
    **	Specify destination connection for network play
    */
    if (string.contains("-DESTNET")) {
      ApplyDestNet(std::string_view(string).substr(8), options);
      continue;
    }

    /*
    **	Specify socket ID, as an offset from 0x4000.
    */
    if (string.contains("-SOCKET")) {
      ApplySocket(
          std::string_view(string).substr(std::string_view("-SOCKET").size()),
          options);
      continue;
    }

    /*
    **	Set the Net Stealth option
    */
    if (string.contains("-STEALTH")) {
      options.net_stealth = true;
      continue;
    }

    /*
    **	Set the Net Protection option
    */
    if (string.contains("-MESSAGES")) {
      options.outside_messages = true;
      continue;
    }

    /*
    **	Allow "attract" mode
    */
    if (string.contains("-ATTRACT")) {
      options.attract = true;
      continue;
    }

    /*
    ** Disable mouse grabbing for debugging
    */
    if (string.contains("-NOMOUSEGRAB")) {
      options.no_mouse_grab = true;
      continue;
    }

    /*
    ** Set screen to 640x480 instead of 640x400
    */
    if (string.contains("-480")) {
      options.tall_screen = true;
      continue;
    }

    /*
    ** Check for spawn from WChat
    */
    if (string.contains("-WCHAT")) {
      options.spawned_from_wchat = true;
    }

    /*
    ** Allow use of MMX instructions
    */
    if (string.contains("-MMX")) {
      options.mmx_available = true;
      continue;
    }

    if constexpr (config::kCheatKeysEnabled) {
      /*
      **	Allow solo net play
      */
      if (absl::EqualsIgnoreCase(string, "-HANSOLO")) {
        options.solo_net_play = true;
        continue;
      }
    }

#ifdef NEVER
    /*
    **	Handle the prog init differently in this case.
    */
    if (string.contains("-V")) {
      continue;
    }
#endif

#ifdef FIX_ME_LATER
    /*
    ** look for passed-in video mode to default to
    */
    if (absl::StartsWithIgnoreCase(string, "-V")) {
      Set_Video_Mode(
          MCGA_MODE);  // do this to get around first_time variable...
      Set_Original_Video_Mode(atoi(string + 2));
      continue;
    }
#endif  // FIX_ME_LATER

    /*
    **	Special command line control parsing.
    */
    if (string.starts_with("-X")) {
      for (const char code : std::string_view(string).substr(2)) {
        switch (toupper(code)) {
          /*
          **	Inert weapons -- no units take damage.
          */
          case 'I':
            if constexpr (config::kCheatKeysEnabled) {
              options.inert_weapons = true;
            }
            break;

          /*
          **	Hussled recharge timer.
          */
          case 'H':
            if constexpr (config::kCheatKeysEnabled) {
              options.speed_build = true;
            }
            break;

          /*
          **	Turn on super-record mode, which thrashes your disk terribly,
          ** but is really really cool.  Well, sometimes it is, anyway.
          ** At least, it can be.  Once in a while.
          ** This flag tells the recording system to flush the file to disk
          ** every frame, so the recording survives a crash.
          */
          case 'S':
            if constexpr (config::kCheatKeysEnabled) {
              options.super_record = true;
            }
            break;

          /*
          **	"Record" a multi-player game
          */
          case 'X':
            if constexpr (config::kCheatKeysEnabled) {
              options.record = true;
            }
            break;

          /*
          **	"Play Back" a multi-player game
          */
          case 'Y':
            if constexpr (config::kCheatKeysEnabled) {
              options.playback = true;
            }
            break;

          /*
          **	Quiet mode override control.
          */
          case 'Q':
            options.quiet = true;
            break;

          /*
          **	Target selection by human opponent (network/modem play) will
          **	be visible to the player?
          */
          case 'V':
            if constexpr (config::kCheatKeysEnabled) {
              options.visible_target = true;
            }
            break;

          default:
#ifdef GERMAN
            puts("Ungültiger Parameter.\n");
#else
#ifdef FRENCH
            puts("Commande d'option invalide.\n");
#else
            puts("Invalid option switch.\n");
#endif
#endif
            return std::nullopt;
        }
      }

      continue;
    }
  }
  return options;
}

/***********************************************************************************************
 * Version_Number -- Determines the version number. *
 *                                                                                             *
 *    This routine will determine the version number by analyzing the date and
 *teim that the   * program was compiled and then generating a unique version
 *number based on it. The        * version numbers are guaranteed to be larger
 *for later dates.                             *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with the version number. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/24/1995 JLB : Created. *
 *=============================================================================================*/
int Version_Number() {

#ifdef FRENCH
  absl::SNPrintF(TheGameState().version_text(),
                 sizeof(TheGameState().version_text()),
                 ".02");        // Win95 french version number
#endif                          // FRENCH

#ifdef GERMAN
  absl::SNPrintF(TheGameState().version_text(),
                 sizeof(TheGameState().version_text()),
                 ".01");        // Win95 german version number
#endif                          // GERMAN

#ifdef JAPANESE
  absl::SNPrintF(TheGameState().version_text(),
                 sizeof(TheGameState().version_text()),
                 ".01");        // Win95 german version number
#endif                          // GERMAN

#if !(defined(FRENCH) || defined(GERMAN) || defined(JAPANESE))
  absl::SNPrintF(TheGameState().version_text(),
                 sizeof(TheGameState().version_text()),
                 ".07");        // Win95 USA version number
#endif                          // FRENCH | GERMAN

  char version[16];
  base::FillBytes(base::ObjectBytes(version), 0, sizeof(version));
  if (const auto file = OpenDiskFile("VERSION.TXT")) {
    file->ReadObject(version);
  }
  base::SafeAppend(
      TheGameState().version_text(),
      std::string_view(version,
                       static_cast<size_t>(std::ranges::find(version, '\0') -
                                           std::begin(version))));

#ifdef FRENCH
  return (1);  // Win95 french version number
#endif         // FRENCH

#ifdef GERMAN
  return (1);  // Win95 german version number
#endif         // GERMAN

#ifdef JAPANESE
  return (1);  // Win95 german version number
#endif         // GERMAN

#if !(defined(FRENCH) || defined(GERMAN) || defined(JAPANESE))
  return 1;  // Win95 USA version number
#endif       // FRENCH | GERMAN
}

/***************************************************************************
 * Save_Recording_Values -- Saves recording values to a recording file     *
 *                                                                         *
 * INPUT:                                                                  *
 *      file   the open recording                                          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/15/1995 BRR : Created.                                             *
 *=========================================================================*/
void Save_Recording_Values(ByteStream& file) {
  file.WriteObject(TheSession().type());
  file.WriteObject(TheNetwork().modem_game_type());
  file.WriteObject(TheWorld().build_level());
  file.WriteObject(TheSession().player_name());
  file.WriteObject(TheSession().preferred_color());
  file.WriteObject(TheSession().color_index());
  file.WriteObject(TheSession().house());
  file.WriteObject(TheSession().local_id());
  file.WriteObject(TheSession().player_count());
  file.WriteObject(TheSession().bases());
  file.WriteObject(TheSession().credits());
  file.WriteObject(TheSession().tiberium());
  file.WriteObject(TheSession().crates());
  file.WriteObject(TheSession().ghosts());
  file.WriteObject(TheSession().unit_count());
  file.WriteObject(TheSession().player_ids());
  file.WriteObject(TheSession().player_houses());
  file.WriteObject(TheWorld().seed());
  file.WriteObject(TheWorld().scenario());
  file.WriteObject(TheWorld().scen_player());
  file.WriteObject(TheWorld().scen_dir());
  file.WriteObject(TheWorld().whom());
  file.WriteObject(TheSpecialFlags());
  file.WriteObject(TheOptions());
  file.WriteObject(TheSession().frame_send_rate());
  file.WriteObject(TheSession().comm_protocol());

  if (TheSession().super_record() && !file.Flush()) {
    DLOG(WARNING) << "Save_Recording_Values: Flush failed, disk may be full";
  }
}

/***************************************************************************
 * Load_Recording_Values -- Loads recording values from recording file     *
 *                                                                         *
 * INPUT:                                                                  *
 *      file   the open recording                                          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/15/1995 BRR : Created.                                             *
 *=========================================================================*/
void Load_Recording_Values(ByteStream& file) {
  Read_MultiPlayer_Settings();

  file.ReadObject(TheSession().type());
  file.ReadObject(TheNetwork().modem_game_type());
  file.ReadObject(TheWorld().build_level());
  file.ReadObject(TheSession().player_name());
  file.ReadObject(TheSession().preferred_color());
  file.ReadObject(TheSession().color_index());
  file.ReadObject(TheSession().house());
  file.ReadObject(TheSession().local_id());
  file.ReadObject(TheSession().player_count());
  file.ReadObject(TheSession().bases());
  file.ReadObject(TheSession().credits());
  file.ReadObject(TheSession().tiberium());
  file.ReadObject(TheSession().crates());
  file.ReadObject(TheSession().ghosts());
  file.ReadObject(TheSession().unit_count());
  file.ReadObject(TheSession().player_ids());
  file.ReadObject(TheSession().player_houses());
  file.ReadObject(TheWorld().seed());
  file.ReadObject(TheWorld().scenario());
  file.ReadObject(TheWorld().scen_player());
  file.ReadObject(TheWorld().scen_dir());
  file.ReadObject(TheWorld().whom());
  file.ReadObject(TheSpecialFlags());
  file.ReadObject(TheOptions());
  file.ReadObject(TheSession().frame_send_rate());
  file.ReadObject(TheSession().comm_protocol());
}

/***********************************************************************************************
 * Load_Title_Page -- Load the background art for the title page. *
 *                                                                                             *
 *    This routine will load the background art in a machine independent format.
 *There is      * different art required for the hi-res and lo-res versions of
 *the game.                   *
 *                                                                                             *
 * INPUT:   visible  -- Should the title page art be copied to the visible page
 *by this        * routine? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   Be sure the mouse is hidden if the image is to be copied to the
 *visible page.   *
 *                                                                                             *
 * HISTORY: * 06/03/1996 JLB : Created. *
 *=============================================================================================*/
void Load_Title_Page(bool visible) {
  engine::gfx::DrawPcxFile("HTITLE.PCX", TheScreen().hidden_view(),
                           ThePalettes().title_palette());

  if (visible) {
    TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
  }
}

}  // namespace td
