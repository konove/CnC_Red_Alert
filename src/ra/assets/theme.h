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

// The music player: the table of scores, the one that is playing and the one
// queued to follow it.

#ifndef CNC_RED_ALERT_RA_ASSETS_THEME_H_
#define CNC_RED_ALERT_RA_ASSETS_THEME_H_

#include <string_view>

#include "base/enum_array.h"
#include "base/installed.h"
#include "ra/core/defines.h"

namespace ra {

// Plays the game's scores, one at a time, through the audio mixer.
//
// A score is named by its ThemeType. Three negative values are requests rather
// than scores: THEME_NONE (nothing), THEME_QUIET (fade out and stay silent) and
// THEME_PICK_ANOTHER (whatever the repeat and shuffle options choose next).
//
// Queue_Song() is the usual way to change the music. It fades the current
// score out, and AI(), which the main loop calls every frame, starts the queued
// one when the fade has finished. AI() then queues THEME_PICK_ANOTHER, so the
// music carries on down the play list by itself.
//
// The table of scores is shared by every ThemeClass; Scan() and
// Set_Theme_Data() change it.
//
// Example:
//   TheTheme().Queue_Song(THEME_MAP);  // fades into the map score
//   TheTheme().AI();                   // every frame
class ThemeClass {
 private:
  // Returns the file the score is streamed from ("BIGF226M.AUD"), or "" for a
  // value that is not a score. It points to a static buffer that the next call
  // overwrites.
  static const char* Theme_File_Name(ThemeType theme);

  // Mixer handle of the score last started; -1 if there is none. It is not
  // reset when the score ends or fades out by itself.
  int Current{-1};
  // The score last started. THEME_QUIET once a fade to silence has finished,
  // THEME_NONE after Stop().
  ThemeType Score{THEME_NONE};
  // What AI() starts when the current score has ended; THEME_NONE keeps the
  // silence.
  ThemeType Pending{THEME_NONE};

  struct ThemeControl {
    const char* Name;  // File name of the score, without the extension.
    int Fullname;      // Text id of the score's title.
    int Scenario;      // First campaign scenario that may play it.
    int Duration;      // Length in seconds.
    bool Normal;       // Battle music, as opposed to a menu or screen score.
    bool Repeat;       // Plays again when it ends, whatever the options say.
    bool Available;    // Its file was found by Scan().
    uint32_t Owner;    // The houses that may hear it, a bit per HousesType.
  };

  static base::EnumArray<ThemeType, ThemeControl> _themes;

  // How long a score takes to fade out when another is queued, in the mixer's
  // 60ths of a second.
  static constexpr int kThemeDelay = kTimerSecond;

 public:
  ThemeClass();

  // Returns the score whose file name, without extension and in any case, is
  // `name`; failing that, the first whose title in the current language
  // contains `name` exactly as written. THEME_NONE if there is none or `name`
  // is empty.
  static ThemeType From_Name(std::string_view name);

  // Returns the score to play after `theme`: the same one if it always repeats
  // or the repeat option is on, otherwise another allowed score, picked at
  // random when shuffling and in table order when not. THEME_NONE and
  // THEME_PICK_ANOTHER mean there was no score before. THEME_QUIET is returned
  // as it is, which is what keeps the music off after a fade-out. With no other
  // score allowed it is `theme` again if that is allowed, else THEME_NONE.
  [[nodiscard]] static ThemeType Next_Song(ThemeType theme);

  // The score last started. It is not cleared when the score ends; ask
  // Still_Playing() for that. THEME_QUIET after a fade to silence, THEME_NONE
  // after Stop().
  [[nodiscard]] ThemeType What_Is_Playing() const { return Score; }

  // Whether `index` belongs on the play list now: its file is there, it is
  // battle music, the player's side may hear it and, in a campaign, the
  // scenario has reached it. A value that is not a score is allowed.
  [[nodiscard]] static bool Is_Allowed(ThemeType index);

  // Whether `theme` is battle music rather than a menu or screen score.
  [[nodiscard]] static bool Is_Regular(ThemeType theme) {
    return theme != THEME_NONE && _themes.at(theme).Normal;
  }

  // Returns the score's file name without the extension, which is also its
  // name in the INI files, or "No theme" for a value that is not a score.
  [[nodiscard]] static const char* Base_Name(ThemeType theme);

  // Returns the score's title in the current language, or nullptr for a value
  // that is not a score.
  [[nodiscard]] static const char* Full_Name(ThemeType theme);

  // Cuts the current score off and starts `theme` now; THEME_NONE and
  // THEME_QUIET only cut it off. Queue_Song() is the gentle way. Does nothing
  // without the scores, an open mixer or some score volume. Returns the mixer
  // handle of the score, or -1 if it could not be started.
  int Play_Song(ThemeType theme);

  // Whether the score last started still sounds, its fade-out included.
  [[nodiscard]] bool Still_Playing() const;

  // Returns the length of the score in seconds, as the table has it, or 0 for
  // a value that is not a score.
  [[nodiscard]] static int Track_Length(ThemeType theme);

  // Marks each score as available or not by whether its file can be found.
  // Call it whenever the score mixfile is registered: an expansion disc may
  // carry a different set of scores.
  static void Scan();

  // Starts the pending score once the current one has ended, and keeps the
  // mixer's streamed scores fed. Call it every frame.
  void AI();

  // Fades the music out and keeps it silent until a score is queued.
  void Fade_Out() { Queue_Song(THEME_QUIET); }

  // Fades the current score out and has `theme` follow it. THEME_NONE and
  // THEME_QUIET fade it out and play nothing afterwards; only THEME_QUIET
  // shows in What_Is_Playing(). A score that is already queued is not replaced
  // by another score. Does nothing without the scores, an open mixer or some
  // score volume.
  void Queue_Song(ThemeType theme);

  // Overrides the first scenario that may play `theme` and the houses that may
  // hear it (a bit per HousesType), and makes it battle music. This is what a
  // line of the rules' [ThemeControl] section does. Does nothing for a value
  // that is not a score.
  static void Set_Theme_Data(ThemeType theme, int scenario, uint32_t owners);

  // Cuts the current score off and forgets which score was playing and which
  // was pending, so that AI() starts nothing.
  void Stop();
};

// Returns the music player that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline ThemeClass& TheTheme() { return base::Installed<ThemeClass>::Get(); }

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_ASSETS_THEME_H_
