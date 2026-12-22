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

// The music player: the table of scores, the one that is playing and the one
// queued to follow it.

#ifndef CNC_RED_ALERT_TD_ASSETS_THEME_H_
#define CNC_RED_ALERT_TD_ASSETS_THEME_H_

#include <string>
#include <string_view>

#include "base/enum_array.h"
#include "base/installed.h"
#include "td/core/defines.h"

namespace td {

// The scores the game can play. They are in the order of kThemes in theme.cc,
// which they index, and of the TXT_THEME_* titles.
enum class Theme {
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

// Plays the game's scores, one at a time, through the audio mixer.
//
// Queue() is the usual way to change the music. It fades the current score
// out, and AI(), which the main loop calls every frame, starts the queued one
// when the fade has finished. The music then carries on down the play list by
// itself.
//
// Example:
//   TheThemePlayer().Queue(Theme::kMap1);  // fades into the map score
//   TheThemePlayer().AI();                 // every frame
class ThemePlayer {
 public:
  // Starts with every score available.
  ThemePlayer();

  // Returns the score whose file name, without extension and in any case, is
  // `name`; failing that, the first whose title in the current language
  // contains `name` exactly as written. Theme::kNone if there is none or `name`
  // is empty.
  static Theme FromName(std::string_view name);

  // Returns the length of the score in seconds, as the table has it. `theme`
  // must be a score.
  [[nodiscard]] static int DurationSeconds(Theme theme);

  // Returns the score's title in the current language. `theme` must be a score.
  [[nodiscard]] static const char* Title(Theme theme);

  // Returns the score's file name without the extension, which is also its
  // name in the INI files. Theme::kNone is "No theme", which is what the
  // scenario editor writes for a mission without a theme of its own.
  [[nodiscard]] static std::string_view BaseName(Theme theme);

  // Starts the pending score once the current one has ended, and keeps the
  // mixer's streamed scores fed. Call it every frame.
  void AI();

  // Fades the current score out and has `theme` follow it; Theme::kNone plays
  // nothing afterwards. Does nothing while another score is queued, without the
  // scores or an open mixer, or, unless `theme` is Theme::kNone, at zero score
  // volume.
  void Queue(Theme theme);

  // Fades the current score out and has the play list carry on with the score
  // NextTheme() chooses. Does nothing when Queue() of a score would do nothing.
  void QueueNext();

  // Fades the music out and plays nothing afterwards. Like Queue(), does
  // nothing while another score is queued.
  void FadeOut() { Queue(Theme::kNone); }

  // Cuts the current score off and starts `theme` now; Theme::kNone only cuts
  // it off. Queue() is the gentle way. A score whose file turns out not to be
  // one the mixer can stream starts nothing and is not played again until the
  // next ScanThemeFiles(). Does nothing without the scores, an open mixer or
  // some score volume.
  void PlayNow(Theme theme);

  // The score last started. It is not cleared when the score ends or fades
  // out; ask IsPlaying() for that. Theme::kNone after Stop().
  [[nodiscard]] Theme current_theme() const { return current_theme_; }

  // Cuts the score last started off, and forgets it and what was to follow it,
  // so that AI() starts nothing. Does nothing if none was started since the
  // last Stop(): a score that is only queued still plays.
  void Stop();

  // Whether the score last started still sounds, its fade-out included.
  [[nodiscard]] bool IsPlaying() const;

  // Returns the score to play after `theme`: the same one if it always repeats
  // or the repeat option is on, and its file is there and has not failed to
  // play; otherwise another score on the play list, picked at random when
  // shuffling and in table order when not. Theme::kNone means there was no
  // score before. With no other score on the play list it is `theme` again if
  // that is on it, else Theme::kNone.
  [[nodiscard]] Theme NextTheme(Theme theme) const;

  // Whether `theme` belongs on the play list now: its file is there and has
  // not failed to play, and it is battle music or, with the score variations
  // turned on, one of the variations the campaign has reached. False for
  // Theme::kNone.
  [[nodiscard]] bool IsOnPlayList(Theme theme) const;

  // Marks each score as available or not by whether its file can be found.
  // Call it whenever the score mixfile is registered.
  void ScanThemeFiles();

 private:
  // What AI() does once the current score has ended.
  enum class Pending {
    // Leaves it at that.
    kNothing,
    // Plays queued_theme_.
    kQueuedTheme,
    // Plays what NextTheme() chooses.
    kNextTheme,
  };

  // How long a score takes to fade out when another is queued, in the mixer's
  // 60ths of a second.
  static constexpr int kFadeOutTicks = kTimerSecond;

  // Returns the file the score is streamed from: its variation
  // ("AOI.VAR") if it has one, the variations are on and the file exists, else
  // the score proper ("AOI.AUD"). `theme` must be a score.
  static std::string FileName(Theme theme);

  // Fades the current score out and has `pending` follow it, with `theme` for
  // Pending::kQueuedTheme.
  void FadeInto(Pending pending, Theme theme = Theme::kNone);

  // Mixer handle of the score last started; -1 if there is none. It is not
  // reset when the score ends or fades out by itself.
  int stream_handle_{-1};
  // The score last started; Theme::kNone after Stop().
  Theme current_theme_{Theme::kNone};
  Pending pending_{Pending::kNothing};
  // The score to start when pending_ is Pending::kQueuedTheme.
  Theme queued_theme_{Theme::kNone};
  // Whether the score's file was found by ScanThemeFiles() and PlayNow() has
  // not found it unplayable since.
  base::EnumArray<Theme, bool> available_{};
};

// Returns the music player that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline ThemePlayer& TheThemePlayer() {
  return base::Installed<ThemePlayer>::Get();
}

}  // namespace td

#endif  // CNC_RED_ALERT_TD_ASSETS_THEME_H_
