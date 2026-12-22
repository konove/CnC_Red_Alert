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

// The scores the game can play. They are in the order of kThemes in theme.cc,
// which they index, and of the TXT_THEME_* titles; saved games and trigger
// actions store the numbers.
enum class Theme {
  // No score.
  kNone = -1,
  kBigf = 0,
  kCrus = 1,
  kFac1 = 2,
  kFac2 = 3,
  kHell = 4,
  kRun1 = 5,
  kSmsh = 6,
  kTren = 7,
  kWork = 8,
  kAwait = 9,
  kDenseR = 10,
  kFogger1a = 11,
  kMud1a = 12,
  kRadio2 = 13,
  kRollout = 14,
  kSnake = 15,
  kTerminat = 16,
  kTwin = 17,
  kVector1a = 18,

  kMap = 19,
  kScore = 20,
  kIntro = 21,
  kCredits = 22,

  kSecondHand = 23,
  kArazoid = 24,
  kBackstab = 25,
  kChaos2 = 26,
  kShutIt = 27,
  kTwinmix1 = 28,
  kUnder3 = 29,
  kVr2 = 30,

  kBog = 31,
  kFloatV2 = 32,
  kGloom = 33,
  kGrndwire = 34,
  kRpt = 35,
  kSearch = 36,
  kTraction = 37,
  kWastelnd = 38
};

// Plays the game's scores, one at a time, through the audio mixer.
//
// Queue() is the usual way to change the music. It fades the current
// score out, and AI(), which the main loop calls every frame, starts the queued
// one when the fade has finished. The music then carries on down the play list
// by itself.
//
// Which scores are on the play list is the player's own state:
// ScanThemeFiles() and SetThemeControl() change it.
//
// Example:
//   TheThemePlayer().Queue(Theme::kMap);  // fades into the map score
//   TheThemePlayer().AI();                   // every frame
class ThemePlayer {
 public:
  // Starts with every score available. Only battle music is on the play list.
  ThemePlayer();

  // Returns the score whose file name, without extension and in any case, is
  // `name`; failing that, the first whose title in the current language
  // contains `name` exactly as written. Theme::kNone if there is none or `name`
  // is empty.
  static Theme FromName(std::string_view name);

  // Returns the score to play after `theme`: the same one if it always repeats
  // or the repeat option is on, and its file is there and has not failed to
  // play; otherwise another allowed score, picked at random when shuffling and
  // in table order when not. Theme::kNone means there was no score before.
  // With no other score allowed it is `theme` again if that is allowed, else
  // Theme::kNone.
  [[nodiscard]] Theme NextTheme(Theme theme) const;

  // The score last started. It is not cleared when the score ends; ask
  // IsPlaying() for that. Theme::kNone after Stop() or a fade to silence.
  [[nodiscard]] Theme current_theme() const { return current_theme_; }

  // Whether `theme` belongs on the play list now: its file is there and has
  // not failed to play, it is battle music, the player's side may hear it and,
  // in a campaign, the scenario has reached it. Never true for a value that is
  // not a score.
  [[nodiscard]] bool IsOnPlayList(Theme theme) const;

  // Returns the score's file name without the extension, which is also its
  // name in the INI files. Theme::kNone is "No theme", which is what the
  // scenario editor writes for a mission without a theme of its own.
  [[nodiscard]] static std::string_view BaseName(Theme theme);

  // Returns the score's title in the current language. `theme` must be a score.
  [[nodiscard]] static const char* Title(Theme theme);

  // Cuts the current score off and starts `theme` now; Theme::kNone only cuts
  // it off. Queue() is the gentle way. A score whose file turns out not to be
  // one the mixer can stream starts nothing and is not played again until the
  // next ScanThemeFiles(). Does nothing without an open mixer or some score
  // volume.
  void PlayNow(Theme theme);

  // Whether the score last started still sounds, its fade-out included.
  [[nodiscard]] bool IsPlaying() const;

  // Returns the length of the score in seconds, as the table has it. `theme`
  // must be a score.
  [[nodiscard]] static int DurationSeconds(Theme theme);

  // Marks each score as available or not by whether its file can be found.
  // Call it whenever the score mixfile is registered: an expansion disc may
  // carry a different set of scores.
  void ScanThemeFiles();

  // Starts the pending score once the current one has ended. Call it every
  // frame. The caller feeds the score to the mixer with
  // AudioMixer::PumpStreams().
  void AI();

  // Fades the music out and keeps it silent until a score is queued or
  // started. Replaces a score that is already queued. Does nothing without an
  // open mixer or some score volume.
  void FadeOut();

  // Fades the current score out and has `theme` follow it. Theme::kNone fades
  // it out, drops a score that is already queued and plays nothing afterwards,
  // but unlike FadeOut() lets QueueNext() start the music again. A score that
  // is already queued is not replaced by another score. Does nothing without
  // an open mixer or some score volume.
  void Queue(Theme theme);

  // Fades the current score out and has the play list carry on with the score
  // NextTheme() chooses. Leaves a queued score, and the silence after
  // FadeOut(), as they are. Does nothing without an open mixer or some score
  // volume.
  void QueueNext();

  // Applies a [ThemeControl] entry, making `theme` battle music for the given
  // houses (a bit per HousesType) starting at `first_scenario`. Screen scores
  // added this way still repeat until replaced. `theme` must be a score.
  void SetThemeControl(Theme theme, int first_scenario, uint32_t owner_houses);

  // Cuts the current score off and forgets which score was playing and which
  // was pending, so that AI() starts nothing.
  void Stop();

 private:
  // What AI() does once the current score has ended.
  enum class Pending {
    // Leaves it at that.
    kNothing,
    // Plays queued_theme_.
    kQueuedTheme,
    // Plays what NextTheme() chooses.
    kNextTheme,
    // Turns the music off until a score is queued or started.
    kSilence,
  };

  // What the files on disk and the rules make of a theme's place on the play
  // list.
  struct PlayListEntry {
    // Its file was found by ScanThemeFiles() and PlayNow() has not found it
    // unplayable since.
    bool available = true;
    // Includes screen scores named in [ThemeControl].
    bool battle_music = true;
    // First campaign scenario that may play it.
    int first_scenario = 0;
    // The houses that may hear it, a bit per HousesType.
    uint32_t owner_houses = 0;
  };

  // How long a score takes to fade out when another is queued, in the mixer's
  // 60ths of a second.
  static constexpr int kFadeOutTicks = kTimerSecond;

  // Returns the file the score is streamed from ("BIGF226M.AUD"). `theme`
  // must be a score.
  static std::string FileName(Theme theme);

  // Whether a score or a silence is waiting that another score must not
  // replace.
  [[nodiscard]] bool HasRequestPending() const {
    return pending_ == Pending::kQueuedTheme || pending_ == Pending::kSilence;
  }

  // Fades the current score out and has `pending` follow it, with `theme` for
  // Pending::kQueuedTheme. Does nothing without an open mixer or some score
  // volume.
  void FadeInto(Pending pending, Theme theme = Theme::kNone);

  // Mixer handle of the score last started; -1 if there is none. It is not
  // reset when the score ends or fades out by itself.
  int stream_handle_{-1};
  // The score last started; Theme::kNone after Stop().
  Theme current_theme_{Theme::kNone};
  Pending pending_{Pending::kNothing};
  // The score to start when pending_ is Pending::kQueuedTheme.
  Theme queued_theme_{Theme::kNone};
  // A fade to silence has finished, and no score was started since.
  bool silenced_{false};
  base::EnumArray<Theme, PlayListEntry> play_list_{};
};

// Returns the music player that Game installed. CHECK-fails outside a
// Game's lifetime unless a test installed its own.
inline ThemePlayer& TheThemePlayer() {
  return base::Installed<ThemePlayer>::Get();
}

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_ASSETS_THEME_H_
