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

/* $Header:   F:\projects\c&c\vcs\code\theme.h_v   2.16   16 Oct 1995 16:45:48
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : THEME.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : August 14, 1994 *
 *                                                                                             *
 *                  Last Update : August 14, 1994   [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_TD_ASSETS_THEME_H_
#define CNC_RED_ALERT_TD_ASSETS_THEME_H_

#include <string_view>

#include "base/enum_array.h"
#include "base/installed.h"
#include "td/core/defines.h"

namespace td {

// The scores the game can play, and a request that is not a score. The scores
// are in the order of the table in theme.cc, which they index, and of the
// TXT_THEME_* titles.
enum class Theme {
  // Whatever the repeat and shuffle options choose next.
  kPickAnother = -2,
  // No score.
  kNone = -1,
  kAirstrike = 0,
  kEightyMx = 1,
  kChrg = 2,
  kCrep = 3,
  kDril = 4,
  kDron = 5,
  kFist = 6,
  kRecon = 7,
  kVoice = 8,
  kHeavyG = 9,
  kJ1 = 10,
  kJdiV2 = 11,
  kRadio = 12,
  kRain = 13,
  kAoi = 14,       // Act On Instinct
  kCcThang = 15,   // C&C Thang
  kDie = 16,       // Die!!
  kFwp = 17,       // Fight, Win, Prevail
  kInd = 18,       // Industrial
  kInd2 = 19,      // Industrial 2
  kJustDoIt = 20,  // Just Do It!
  kLineFire = 21,  // In The Line Of Fire
  kMarch = 22,     // March To Your Doom
  kMechMan = 23,   // Mechanical Man
  kNoMercy = 24,   // No Mercy
  kOtp = 25,       // On The Prowl
  kPrp = 26,       // Prepare For Battle
  kRout = 27,      // Reaching Out
  kHeart = 28,
  kStopThem = 29,  // Stop Them
  kTrouble = 30,   // Looks Like Trouble
  kWarfare = 31,   // Warfare
  kBFeared = 32,   // Enemies To Be Feared
  kIAm = 33,       // I Am
  kWin1 = 34,      // Great Shot!
  kMap1 = 35,      // The map screen's score.
  kValkyrie = 36,  // Ride of the Valkyries
};

class ThemePlayer {
 private:
  static const char* FileName(Theme theme);

  int Current{-1};                // Handle to current score.
  Theme Score{Theme::kNone};      // Score number currently being played.
  Theme Pending{Theme::kNone};    // Score to play next.

  struct ThemeControl {
    const char* Name;  // Filename of score.
    int Fullname;      // Text number for full score name.
    int Scenario;      // Scenario when it first becomes available.
    int Duration;      // Duration of theme in seconds.
    bool Normal;       // Allowed in normal game play?
    bool Variation;    // Is there a variation to the score?
    bool Repeat;       // Always repeat this score?
    bool Available;    // Is the score available?
  };

  static base::EnumArray<Theme, ThemeControl> _themes;

  static constexpr int kThemeDelay = kTimerSecond;

 public:
  ThemePlayer();

  static Theme FromName(std::string_view name);
  static int DurationSeconds(Theme theme);
  [[nodiscard]] static const char* Title(Theme theme);
  [[nodiscard]] static const char* BaseName(Theme theme);
  void AI();
  void Queue(Theme theme);
  int PlayNow(Theme theme);
  Theme current_theme() { return Score; }
  void Stop();
  void FadeOut() { Queue(Theme::kNone); }
  [[nodiscard]] bool IsPlaying() const;
  Theme NextTheme(Theme theme);
  [[nodiscard]] static bool IsOnPlayList(Theme index);
  static void ScanThemeFiles();
};

// Returns the music player that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline ThemePlayer& TheThemePlayer() {
  return base::Installed<ThemePlayer>::Get();
}

}  // namespace td

#endif  // CNC_RED_ALERT_TD_ASSETS_THEME_H_
