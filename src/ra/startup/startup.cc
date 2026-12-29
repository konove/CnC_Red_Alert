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

// Red Alert's process entry point and exit paths: main() sets up the
// library systems, reads the options needed before the window exists, and
// hands over to RunGame(); ShutDownEngine() and EmergencyExit() tear it all
// down again.
//
// Originally STARTUP.CPP by Joe L. Bostic, October 1994.

#include "ra/startup/startup.h"

#include <cstdlib>

#include "absl/base/no_destructor.h"
#include "engine/audio/audio_mixer.h"
#include "engine/gfx/pixel_buffer.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/startup/game.h"

// The test that links this file defines RA_NO_ENTRY_POINT; these headers
// serve only main() and the two helpers it calls.
#ifndef RA_NO_ENTRY_POINT
#include <algorithm>
#include <array>  // IWYU pragma: keep (WinMain)
#include <cstdint>
#include <cstring>  // IWYU pragma: keep (strstr() in WinMain)
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/base/log_severity.h"
#include "absl/log/globals.h"
#include "absl/log/initialize.h"
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/bytes_of.h"
#include "engine/file/disk_file.h"
#include "engine/file/file_access.h"
#include "engine/file/ini_file.h"
#include "engine/file/search_paths.h"
#include "engine/gfx/text_window.h"
#include "engine/net/ipxaddr.h"
#include "engine/net/ipxmgr.h"
#include "engine/net/nullconn.h"
#include "engine/platform/file_system.h"
#include "engine/platform/win32/win32_registry.h"
#include "engine/platform/win32/win32_system.h"
#include "engine/platform/win32/win32_types.h"
#include "engine/window/display.h"
#include "engine/window/scripted_player.h"
#include "game/ui/standard_colors.h"
#include "ra/assets/installation.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/core/special_flags.h"
#include "ra/data/language.h"
#include "ra/debug/debug_state.h"
#include "ra/map/world.h"
#include "ra/net/network.h"
#include "ra/net/session.h"
#include "ra/screens/goptions.h"
#include "ra/screens/movie.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/init.h"
#include "ra/startup/scripted_run.h"
#include "ra/startup/startup_options.h"
#include "ra/startup/winstub.h"
#endif  // RA_NO_ENTRY_POINT

namespace ra {

// The one Game; main() creates it and ShutDown() destroys it. nullptr before
// main() and after ShutDown(). The pointer itself is never destroyed: a Game
// still alive at a bare exit() is left to the OS, because tearing it down from
// a static destructor reaches SDL after its video driver has unloaded.
// A null unique_ptr cannot throw.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization)
static absl::NoDestructor<std::unique_ptr<Game>> game;

void ShutDown() {
  // Everything ShutDownEngine() takes down belongs to the Game, so there is
  // nothing to do before one is built or after one is gone. A test that
  // reaches an error exit without a Game gets here too.
  if (*game == nullptr) {
    return;
  }

  ShutDownEngine();
  game->reset();
}

// The test that links this file defines RA_NO_ENTRY_POINT: it needs
// ShutDown() and ShutDownEngine(), but not main().
#ifndef RA_NO_ENTRY_POINT

// Hands what the command line asked for to whatever owns it. The screen
// mode, the IPX socket and the bridge network wait for ReadConfigOptions(),
// because the config file asks for them too.
// Fills in the window rows engine_gfx holds the storage for. The first two are
// the screen and the error window, and the system needs them where they
// are.
static void InitWindowList() {
  static constexpr int kRows[kWindowCount][8] = {
      // xbyte, ypixel, bytewid, pixelht, fg, bg, cursor x, cursor y
      {0, 0, 40 * 16, 400, game::kWhite.value(), game::kBlack.value(), 0,
       0},  // Screen.
      {1 * 8, 75, 38 * 8, 100, game::kWhite.value(), game::kBlack.value(), 0,
       0},  // Error message.
      {0, 0, 40 * 16, 400, game::kWhite.value(), game::kLightGrey.value(), 0,
       0},  // Tactical map.
      {12 * 8, 199 - 42, 16 * 8, 42, game::kLightGrey.value(),
       game::kGrey.value(), 0, 0},           // Initial menu.
      {0, 0, 0, 0, 0, 0, 0, 0},              // Sidebar clipping.
      {5 * 8, 30, 30 * 8, 140, 0, 0, 0, 0},  // Scenario editor.
      {0, 0, 0, 0, game::kWhite.value(), game::kBlack.value(), 0,
       0},  // Partial object draw.
  };
  base::CopyBytes(base::ObjectBytes(WindowList), base::ObjectBytes(kRows),
                  sizeof(WindowList));
}

static void ApplyStartupOptions(const StartupOptions& options) {
  for (const std::string& path : options.search_paths) {
    SearchPaths::Add(path);
  }

  DebugState& debug_state = TheDebugState();
  debug_state.set_developer_mode(options.developer_mode);
  debug_state.set_playtest(options.playtest);
  debug_state.set_map_editor_active(options.map_editor_active);
  debug_state.set_unshroud(options.unshroud);
  debug_state.set_quiet(options.quiet);
  debug_state.set_print_events(options.print_events);
  debug_state.set_check_map(options.check_map);
  debug_state.set_check_heaps(options.check_heaps);

  TheSpecialFlags().from_install = options.from_install;
  TheSpecialFlags().inert_weapons = options.inert_weapons;
  TheSpecialFlags().speed_build = options.speed_build;

  TheSession().NetStealth = options.net_stealth;
  TheSession().NetProtect = !options.outside_messages;
  TheSession().Attract = options.attract;
  TheSession().Record = options.record;
  TheSession().Play = options.play;

  if (options.disable_fades) {
    PaletteClass::DisableFades();
  }
  bNoMovies = options.no_movies;
  engine::window::TheDisplay().set_mouse_grab_disabled(options.no_mouse_grab);
}

// Reads the config-file options that have to be known before the window and
// the network exist: the screen height, the IPX socket and a bridge network.
// The command line wins wherever it asked for the same thing.
static void ReadConfigOptions(const engine::file::IniFile& ini,
                              const StartupOptions& options) {
  // Resolution=yes and -480 both ask for a 480-line mode; Screen::Init()
  // letterboxes the 400-line game area inside it.
  TheScreen().set_mode_height(
      options.tall_screen || ini.GetBool("Options", "Resolution", false)
          ? 480
          : Screen::kHeight);

  // Socket is an offset into the dynamic IPX socket range 0x4000-0x7FFF,
  // letting several games share a network without seeing each other.
  if (options.socket.has_value()) {
    TheNetwork().ipx().Set_Socket(*options.socket);
  } else {
    const int socket = ini.GetInt("Options", "Socket", 0);
    if (socket > 0 && socket < 0x4000) {
      TheNetwork().ipx().Set_Socket(static_cast<uint16_t>(0x4000 + socket));
    }
  }

  // DestNet names a network on the far side of an IPX bridge.
  std::optional<engine::net::IPXAddressClass> bridge_net = options.bridge_net;
  if (!bridge_net.has_value()) {
    const std::string dest_net = ini.GetString("Options", "DestNet", "");
    if (!dest_net.empty()) {
      bridge_net = ParseDestNet(dest_net);
    }
  }
  if (bridge_net.has_value()) {
    TheSession().IsBridge = 1;
    TheSession().BridgeNet = *bridge_net;
  }
}

// Parses the command line, checks the machine can run the game, opens the
// window, sound and video, then runs the game until the player quits.
// Returns the process exit status.
#ifdef _WIN32
static int Run(HINSTANCE instance, char* command_line, int command_show)
#else   // _WIN32
static int Run(const int argc, char* argv[])
#endif  // _WIN32
{
  absl::InitializeLog();
  absl::SetStderrThreshold(absl::LogSeverityAtLeast::kInfo);

#ifdef _WIN32

  // Westwood's own network share: refuse to run a build straight off it.
  if (strstr(command_line, "f:\\projects\\c&c0") != NULL ||
      strstr(command_line, "F:\\PROJECTS\\C&C0") != NULL) {
    MessageBox(0, "Playing off of the network is not allowed.", "Red Alert",
               MB_OK | MB_ICONSTOP);
    return (EXIT_FAILURE);
  }

  std::array<char, 260> path_to_exe{};
  GetModuleFileName(instance, path_to_exe.data(), path_to_exe.size());
  const std::filesystem::path program_path = path_to_exe.data();

  // The C runtime has split the command line already. Unlike splitting it at
  // the spaces, that keeps a quoted -CD"<path>" with spaces in one piece.
  const std::span raw_arguments(__argv, static_cast<size_t>(__argc));
  const std::vector<std::string_view> arguments(raw_arguments.begin() + 1,
                                                raw_arguments.end());

#else  // _WIN32

  // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
  const std::span raw_arguments(argv, static_cast<size_t>(argc));
  const std::filesystem::path program_path = raw_arguments.front();
  const std::vector<std::string_view> arguments(raw_arguments.begin() + 1,
                                                raw_arguments.end());

#endif  // _WIN32

  // The display is part of the Game, which is built before the command line
  // is parsed, so the one switch that changes its kind is looked for here.
  // A script that plays a network game leaves the clock alone, and so keeps
  // the ordinary window; see StartScriptedRun().
  const auto has_switch = [&arguments](const std::string_view name) {
    return std::ranges::any_of(
        arguments, [name](const std::string_view argument) {
          return absl::StartsWithIgnoreCase(argument, name);
        });
  };
  const bool scripted = has_switch("-SCRIPT") && !has_switch("-NETGAME");
  *game = std::make_unique<Game>(
      scripted ? engine::window::DisplayKind::kScriptedWindow
               : engine::window::DisplayKind::kWindow);

  // Run from the executable's directory, so the relative paths to the config
  // file and the local MIX files resolve however the game was launched.
  const auto exe_dir = program_path.parent_path();

  if (!exe_dir.empty()) {
    std::filesystem::current_path(exe_dir);
  }

  // Westwood Online's own installer left these behind. None of it can
  // happen here, but it is what the WOL build did on startup.
  if constexpr (config::kWolapiEnabled) {
    // The version 3 patch shipped wolsetup.exe to install the "Shared
    // Internet Components"; the registry value says it has finished.
    WIN32_FIND_DATA find_data{};
    HANDLE setup_exe = FindFirstFile("wolsetup.exe", &find_data);
    const bool setup_exe_found = (setup_exe != INVALID_HANDLE_VALUE);
    FindClose(setup_exe);
    HKEY wol_key = nullptr;
    RegOpenKeyEx(HKEY_LOCAL_MACHINE, Game_Registry_Key(), 0, KEY_READ,
                 &wol_key);
    DWORD install_complete = 0;
    DWORD value_size = sizeof(DWORD);
    // Once setup has finished, delete the setup exe, and drop the registry
    // value only once the exe is gone, so a failed delete is retried next
    // launch.
    if (RegQueryValueEx(wol_key, "WolapiInstallComplete", nullptr, nullptr,
                        base::BytesOf(install_complete),
                        &value_size) == ERROR_SUCCESS &&
        (!setup_exe_found || DeleteFile("wolsetup.exe"))) {
      RegDeleteValue(wol_key, "WolapiInstallComplete");
    }
    RegCloseKey(wol_key);

    // The 1.08 patch left a loose conquer.eng in the game directory, and the
    // patch to this version had trouble deleting it. It must not be there:
    // the Aftermath MIX files now carry the string overrides it used to, and
    // a loose file would shadow them.
    if (FindFirstFile("conquer.eng", &find_data) != INVALID_HANDLE_VALUE) {
      DeleteFile("conquer.eng");
    }
  }

  // The parser writes no game state, so these defaults come first and
  // ApplyStartupOptions() lays the command line over them.
  TheWorld().whom() = HOUSE_GOOD;

  const std::optional<StartupOptions> options = Parse_Command_Line(arguments);
  if (!options.has_value()) {
    // The usage text or the invalid-option message has been printed.
    ShutDown();
    return EXIT_SUCCESS;
  }
  InitWindowList();
  (*game)->set_startup_options(*options);
  ApplyStartupOptions(*options);

  // Refuse to start without 8 MB free for save games and the config file.
  if (FreeDiskSpace() < kInitFreeDiskSpace) {
    absl::PrintF("%s", kLanguageText.insufficient_disk);
    absl::PrintF("%s\n",
                 MustHaveDiskSpaceText(kInitFreeDiskSpace / (1024 * 1024)));
    ShutDown();
    return EXIT_FAILURE;
  }

  // The original installer wrote the config file. Without one, start from
  // an empty file: every option has a default. Probe writability now, before
  // there is a window to report failure from; the write open below creates
  // the file.
  if (!FindExistingFile(kConfigFileName).has_value() &&
      !OpenDiskFile(kConfigFileName, FileAccess::kWrite)) {
    // The config file could neither be opened nor created. There is no
    // window yet to read a key from, so report and leave.
    absl::PrintF("%s\n", kLanguageText.setup_first);
    ShutDown();
    return EXIT_FAILURE;
  }

  engine::file::IniFile ini;
  if (const auto config_file = OpenDiskFile(kConfigFileName)) {
    ini.Load(*config_file);
  }

  // Sets the mode height, so it has to come before the window is opened.
  ReadConfigOptions(ini, *options);

  Create_Main_Window(nullptr, 0, Screen::kWidth, TheScreen().mode_height());
  // 22050 Hz mono. A scripted run stays silent: sound plays in real time on
  // a thread of its own, and the screens that wait for a voice or a tune to
  // end would wait a different number of frames every run.
  TheGameState().sound_on() =
      options->script.empty() &&
      engine::audio::TheAudio().Open(11025 * 2, /*stereo=*/false);

  if (!TheScreen().Init()) {
    ShutDown();
    return EXIT_FAILURE;
  }

  if (!options->script.empty() &&
      !StartScriptedRun(options->script,
                        /*real_time=*/options->net_game != 0)) {
    ShutDown();
    return EXIT_FAILURE;
  }

  TheOptions().Adjust_Variables_For_Resolution();

  // The full-screen and editor windows cover the visible viewport, whose
  // size is only known now that the video mode is set.
  base::At(WindowList[0], kWindowWidth) = TheScreen().visible_view().width();
  base::At(WindowList[0], kWindowHeight) = TheScreen().visible_view().height();
  base::At(WindowList[static_cast<int>(WINDOW_EDITOR)], kWindowWidth) =
      TheScreen().visible_view().width();
  base::At(WindowList[static_cast<int>(WINDOW_EDITOR)], kWindowHeight) =
      TheScreen().visible_view().height();

  engine::window::TheDisplay().SetMouseGrab(true);

  // SDL enumerates no CD drives, so there is no drive letter to record. -1
  // rather than 0 keeps "?:\" in the search path list: SearchPaths::Scan()
  // drops that placeholder when the CD drive is 0, and the bootstrap in
  // init.cc reports a missing CD and quits when the list comes back empty.
  SearchPaths::SetCdDrive(-1);
  SearchPaths::SetCdProbe(&Get_CD_Index);

  // from_install means "first launch after installing": play the intro
  // movie. The installer used to write PlayIntro=yes; with no entry it
  // still defaults to yes, so a fresh install sees the movie once.
  //
  // A first launch starts the campaign in place of the menu, which would
  // override a game named on the command line. Such a run is not a first
  // launch, and leaves PlayIntro alone for the one that is.
  if (StartsGameDirectly(*options)) {
    TheSpecialFlags().from_install = false;
  } else if (!TheSpecialFlags().from_install) {
    TheSpecialFlags().from_install = ini.GetBool("Intro", "PlayIntro", true);
  }
  ThePalettes().set_slow_palette(ini.GetBool("Options", "SlowPalette", false));

  // Whatever happens next, the intro has now been shown once: write
  // PlayIntro=no so later launches go straight to the menu. Tiberian
  // Dawn forbids skipping this first-run intro with <ESC>; Red Alert
  // shipped allowing it.
  if (TheSpecialFlags().from_install) {
    TheGameState().breakout_allowed() = true;
    ini.PutBool("Intro", "PlayIntro", false);
    if (const auto config_file =
            OpenDiskFile(kConfigFileName, FileAccess::kWrite)) {
      ini.Save(*config_file);
    }
  }

  try {
    RunGame();
  } catch (const engine::window::ScriptOverrun& overrun) {
    // A -SCRIPT run whose script ended with the game still waiting.
    absl::FPrintF(stderr, "-SCRIPT: %s\n", overrun.what());
    ShutDown();
    return EXIT_FAILURE;
  }

  TheScreen().visible_page().view().Clear();
  TheScreen().hidden_page().view().Clear();
  ShutDown();
  return EXIT_SUCCESS;
}

#endif  // RA_NO_ENTRY_POINT

void ShutDownEngine() {
  engine::audio::TheAudio().Close();
  engine::window::TheDisplay().SetMouseGrab(false);
}

[[noreturn]] void EmergencyExit(const int exit_code) {
  // Blank the screen first, so nothing glitches while the window loses focus
  // on the way out.
  TheScreen().visible_page().view().Clear();
  TheScreen().hidden_page().view().Clear();
  ThePalettes().black_palette().Set();
  ShutDown();
  exit(exit_code);
}

}  // namespace ra

#ifndef RA_NO_ENTRY_POINT
#ifdef _WIN32
int PASCAL WinMain(HINSTANCE instance, HINSTANCE, char* command_line,
                   int command_show) {
  return ra::Run(instance, command_line, command_show);
}
#else   // _WIN32
int main(const int argc, char* argv[]) { return ra::Run(argc, argv); }
#endif  // _WIN32
#endif  // RA_NO_ENTRY_POINT
