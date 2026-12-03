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

#include <cstdint>
#include <string>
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
// Queue() is the usual way to change the music. It fades the current
// score out, and AI(), which the main loop calls every frame, starts the queued
// one when the fade has finished. AI() then queues THEME_PICK_ANOTHER, so the
// music carries on down the play list by itself.
//
// The table of scores is shared by every ThemePlayer; ScanThemeFiles() and
// SetThemeControl() change it.
//
// Example:
//   TheThemePlayer().Queue(THEME_MAP);  // fades into the map score
//   TheThemePlayer().AI();                   // every frame
class ThemePlayer {
 private:
  // Returns the file the score is streamed from ("BIGF226M.AUD"), or "" for a
  // value that is not a score.
  static std::string FileName(ThemeType theme);

  // Mixer handle of the score last started; -1 if there is none. It is not
  // reset when the score ends or fades out by itself.
  int stream_handle_{-1};
  // The score last started. THEME_QUIET once a fade to silence has finished,
  // THEME_NONE after Stop().
  ThemeType current_theme_{THEME_NONE};
  // What AI() starts when the current score has ended; THEME_NONE keeps the
  // silence.
  ThemeType pending_theme_{THEME_NONE};

  // One row of the table of scores.
  struct ThemeEntry {
    // File name of the score without the extension; its name in INI files.
    std::string_view base_name;
    int title_text_id;
    // First campaign scenario that may play it.
    int first_scenario;
    int duration_seconds;
    // Battle music, as opposed to a menu or screen score.
    bool battle_music;
    // Plays again when it ends, whatever the options say.
    bool always_repeats;
    // Its file was found by ScanThemeFiles().
    bool available;
    // The houses that may hear it, a bit per HousesType.
    uint32_t owner_houses;
  };

  static base::EnumArray<ThemeType, ThemeEntry> themes_;

  // How long a score takes to fade out when another is queued, in the mixer's
  // 60ths of a second.
  static constexpr int kFadeOutTicks = kTimerSecond;

 public:
  ThemePlayer();

  // Returns the score whose file name, without extension and in any case, is
  // `name`; failing that, the first whose title in the current language
  // contains `name` exactly as written. THEME_NONE if there is none or `name`
  // is empty.
  static ThemeType FromName(std::string_view name);

  // Returns the score to play after `theme`: the same one if it always repeats
  // or the repeat option is on, otherwise another allowed score, picked at
  // random when shuffling and in table order when not. THEME_NONE and
  // THEME_PICK_ANOTHER mean there was no score before. THEME_QUIET is returned
  // as it is, which is what keeps the music off after a fade-out. With no other
  // score allowed it is `theme` again if that is allowed, else THEME_NONE.
  [[nodiscard]] static ThemeType NextTheme(ThemeType theme);

  // The score last started. It is not cleared when the score ends; ask
  // IsPlaying() for that. THEME_QUIET after a fade to silence, THEME_NONE
  // after Stop().
  [[nodiscard]] ThemeType current_theme() const { return current_theme_; }

  // Whether `theme` belongs on the play list now: its file is there, it is
  // battle music, the player's side may hear it and, in a campaign, the
  // scenario has reached it. A value that is not a score is allowed.
  [[nodiscard]] static bool IsOnPlayList(ThemeType theme);

  // Whether `theme` is battle music rather than a menu or screen score.
  [[nodiscard]] static bool Is_Regular(ThemeType theme) {
    return theme != THEME_NONE && themes_.at(theme).battle_music;
  }

  // Returns the score's file name without the extension, which is also its
  // name in the INI files, or "No theme" for a value that is not a score.
  [[nodiscard]] static std::string_view BaseName(ThemeType theme);

  // Returns the score's title in the current language, or nullptr for a value
  // that is not a score.
  [[nodiscard]] static const char* Title(ThemeType theme);

  // Cuts the current score off and starts `theme` now; THEME_NONE and
  // THEME_QUIET only cut it off. Queue() is the gentle way. Does nothing
  // without the scores, an open mixer or some score volume. Returns the mixer
  // handle of the score, or -1 if it could not be started.
  int PlayNow(ThemeType theme);

  // Whether the score last started still sounds, its fade-out included.
  [[nodiscard]] bool IsPlaying() const;

  // Returns the length of the score in seconds, as the table has it, or 0 for
  // a value that is not a score.
  [[nodiscard]] static int DurationSeconds(ThemeType theme);

  // Marks each score as available or not by whether its file can be found.
  // Call it whenever the score mixfile is registered: an expansion disc may
  // carry a different set of scores.
  static void ScanThemeFiles();

  // Starts the pending score once the current one has ended, and keeps the
  // mixer's streamed scores fed. Call it every frame.
  void AI();

  // Fades the music out and keeps it silent until a score is queued.
  void FadeOut() { Queue(THEME_QUIET); }

  // Fades the current score out and has `theme` follow it. THEME_NONE and
  // THEME_QUIET fade it out and play nothing afterwards; only THEME_QUIET
  // shows in current_theme(). A score that is already queued is not replaced
  // by another score. Does nothing without the scores, an open mixer or some
  // score volume.
  void Queue(ThemeType theme);

  // Overrides the first scenario that may play `theme` and the houses that may
  // hear it (a bit per HousesType), and makes it battle music. This is what a
  // line of the rules' [ThemeControl] section does. Does nothing for a value
  // that is not a score.
  static void SetThemeControl(ThemeType theme, int first_scenario,
                              uint32_t owner_houses);

  // Cuts the current score off and forgets which score was playing and which
  // was pending, so that AI() starts nothing.
  void Stop();
};

// Returns the music player that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline ThemePlayer& TheThemePlayer() {
  return base::Installed<ThemePlayer>::Get();
}

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_ASSETS_THEME_H_
