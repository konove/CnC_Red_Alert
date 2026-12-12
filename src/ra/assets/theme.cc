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

#include "ra/assets/theme.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>

#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "base/bit.h"
#include "base/enum_array.h"
#include "base/fixed.h"  // IWYU pragma: keep
#include "engine/audio/audio_mixer.h"
#include "engine/file/game_file.h"
#include "magic_enum/magic_enum.hpp"
#include "ra/ai/scenario.h"
#include "ra/core/defines.h"
#include "ra/core/random_pick.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
#include "ra/screens/goptions.h"
#include "ra/startup/game_state.h"

namespace ra {
namespace {

// Whether scores can be played at all: the score mixfile was found, there is
// a sound device, and sound is not turned off for debugging.
bool MusicIsOn() {
  return TheGameState().scores_present() &&
         engine::audio::TheAudio().is_open() && !TheDebugState().quiet();
}

// Whether a score started now would be heard.
bool CanStartScore() { return MusicIsOn() && TheOptions().ScoreVolume != 0; }

// What the game's data says about a theme.
struct ThemeInfo {
  // File name of the score without the extension; its name in INI files.
  std::string_view base_name;
  int title_text_id;
  int duration_seconds;
  // The houses that may hear it, a bit per HousesType, and whether it is
  // battle music rather than a menu or screen score: where the play list
  // starts, before a rules file changes it.
  uint32_t owner_houses;
  bool battle_music = true;
  // Plays again when it ends, whatever the options say.
  bool always_repeats = false;
};

// The scores, in Theme order. The four that are not battle music (the map,
// score, intro and credits scores) repeat until something replaces them and
// belong to no house. The first block came with the game, the next eight with
// Counterstrike and the last eight with Aftermath.
constexpr base::EnumArray<Theme, ThemeInfo> kThemes = {{
    {"BIGF226M", TXT_THEME_BIGF, 307, kHouseFlagAllies},
    {"CRUS226M", TXT_THEME_CRUS, 222, kHouseFlagSoviet},
    {"FAC1226M", TXT_THEME_FAC1, 271, kHouseFlagAllies},
    {"FAC2226M", TXT_THEME_FAC2, 328, kHouseFlagSoviet},
    {"HELL226M", TXT_THEME_HELL, 375, kHouseFlagAllies},
    {"RUN1226M", TXT_THEME_RUN1, 312, kHouseFlagSoviet},
    {"SMSH226M", TXT_THEME_SMSH, 272, kHouseFlagAllies},
    {"TREN226M", TXT_THEME_TREN, 312, kHouseFlagSoviet},
    {"WORK226M", TXT_THEME_WORK, 277, kHouseFlagAllies},
    {"AWAIT", TXT_THEME_AWAIT, 259, kHouseFlagAllies},
    {"DENSE_R", TXT_THEME_DENSE_R, 294, kHouseFlagAllies},
    {"FOGGER1A", TXT_THEME_FOGGER1A, 297, kHouseFlagAllies},
    {"MUD1A", TXT_THEME_MUD1A, 280, kHouseFlagAllies},
    {"RADIO2", TXT_THEME_RADIO2, 237, kHouseFlagAllies},
    {"ROLLOUT", TXT_THEME_ROLLOUT, 227, kHouseFlagAllies},
    {"SNAKE", TXT_THEME_SNAKE, 277, kHouseFlagAllies},
    {"TERMINAT", TXT_THEME_TERMINAT, 310, kHouseFlagAllies},
    {"TWIN", TXT_THEME_TWIN, 229, kHouseFlagAllies},
    {"VECTOR1A", TXT_THEME_VECTOR1A, 252, kHouseFlagAllies},
    {"MAP", TXT_THEME_MAP, 63, kHouseFlagNone, /*battle_music=*/false,
     /*always_repeats=*/true},
    {"SCORE", TXT_THEME_SCORE, 106, kHouseFlagNone, /*battle_music=*/false,
     /*always_repeats=*/true},
    {"INTRO", TXT_THEME_INTRO, 205, kHouseFlagNone, /*battle_music=*/false,
     /*always_repeats=*/true},
    {"CREDITS", TXT_THEME_CREDITS, 163, kHouseFlagNone, /*battle_music=*/false,
     /*always_repeats=*/true},

    {"2ND_HAND", TXT_THEME_2ND_HAND, 268, kHouseFlagAllies},
    {"ARAZOID", TXT_THEME_ARAZOID, 257, kHouseFlagSoviet | kHouseFlagSpain},
    {"BACKSTAB", TXT_THEME_BACKSTAB, 278, kHouseFlagAllies},
    {"CHAOS2", TXT_THEME_CHAOS2, 250, kHouseFlagSoviet | kHouseFlagSpain},
    {"SHUT_IT", TXT_THEME_SHUT_IT, 261, kHouseFlagAllies},
    {"TWINMIX1", TXT_THEME_TWINMIX1, 222, kHouseFlagSoviet | kHouseFlagSpain},
    {"UNDER3", TXT_THEME_UNDER3, 246, kHouseFlagAllies},
    {"VR2", TXT_THEME_VR2, 255, kHouseFlagSoviet | kHouseFlagSpain},

    {"BOG", TXT_THEME_BOG, 212, kHouseFlagAllies},
    {"FLOAT_V2", TXT_THEME_FLOAT_V2, 274, kHouseFlagSoviet | kHouseFlagSpain},
    {"GLOOM", TXT_THEME_GLOOM, 236, kHouseFlagAllies},
    {"GRNDWIRE", TXT_THEME_GRNDWIRE, 228, kHouseFlagSoviet | kHouseFlagSpain},
    {"RPT", TXT_THEME_RPT, 275, kHouseFlagAllies},
    {"SEARCH", TXT_THEME_SEARCH, 276, kHouseFlagSoviet | kHouseFlagSpain},
    {"TRACTION", TXT_THEME_TRACTION, 237, kHouseFlagAllies},
    {"WASTELND", TXT_THEME_WASTELND, 242, kHouseFlagSoviet | kHouseFlagSpain},
}};

// Returns the table's row for `theme`, or nullptr for a value that is not a
// score.
const ThemeInfo* FindInfo(const Theme theme) {
  return magic_enum::enum_contains(theme) ? &kThemes.at(theme) : nullptr;
}

}  // namespace

ThemePlayer::ThemePlayer() {
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    play_list_.at(theme).battle_music = kThemes.at(theme).battle_music;
    play_list_.at(theme).owner_houses = kThemes.at(theme).owner_houses;
  }
}

Theme ThemePlayer::FromName(const std::string_view name) {
  if (name.empty()) {
    return Theme::kNone;
  }

  // The file name first: it is unique, and it is what the INI files hold.
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    if (absl::EqualsIgnoreCase(kThemes.at(theme).base_name, name)) {
      return theme;
    }
  }

  // Then a piece of the title, which need not be unique: the first score in
  // table order wins.
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    if (TextStringView(kThemes.at(theme).title_text_id).contains(name)) {
      return theme;
    }
  }

  return Theme::kNone;
}

Theme ThemePlayer::NextTheme(const Theme theme) const {
  // Silence stays silent, and a score that repeats plays again. One whose
  // file is missing or would not play is not asked for a second time: AI()
  // would open and reject it every frame.
  if (theme == Theme::kQuiet ||
      (magic_enum::enum_contains(theme) && play_list_.at(theme).available &&
       (kThemes.at(theme).always_repeats || TheOptions().IsScoreRepeat))) {
    return theme;
  }

  // The scores to move on to, in table order.
  auto others = magic_enum::enum_values<Theme>() |
                std::views::filter([this, theme](const Theme other) {
                  return other != theme && IsOnPlayList(other);
                });
  // There may be none: a rules file that gives the player's side no music, a
  // score mixfile with a single track. Then it is the same score again if
  // that one may play.
  if (others.empty()) {
    return IsOnPlayList(theme) ? theme : Theme::kNone;
  }

  if (TheOptions().IsScoreShuffle) {
    // The pick is not from the simulation's random numbers: what a player
    // hears must not affect a multiplayer game.
    const int count = static_cast<int>(std::ranges::distance(others));
    return *std::ranges::next(others.begin(), LocalRandomPick(0, count - 1));
  }

  // The next one down the table, wrapping around. The requests sort before
  // every score, so after Theme::kNone comes the first.
  const auto next = std::ranges::find_if(
      others, [theme](const Theme other) { return other > theme; });
  return next != others.end() ? *next : others.front();
}

bool ThemePlayer::IsOnPlayList(const Theme theme) const {
  // Theme::kNone and the other requests have no table entry to check.
  if (!magic_enum::enum_contains(theme)) {
    return false;
  }

  const PlayListEntry& entry = play_list_.at(theme);

  // A score whose file is missing cannot be played at all.
  if (!entry.available) {
    return false;
  }

  // The menu and screen scores are started by name, never from the play list.
  if (!entry.battle_music) {
    return false;
  }

  // Each side has its own music. Before the player's house is known (the
  // menus) every side's scores pass.
  if (ThePlayer() != nullptr &&
      (base::Bit<uint32_t>(ThePlayer()->ActLike) & entry.owner_houses) == 0) {
    return false;
  }

  // A campaign unlocks scores as it goes. A skirmish or multiplayer game has
  // no place in the campaign, so there everything is unlocked.
  if (TheSession().Type == GAME_NORMAL &&
      TheScenario().number() < entry.first_scenario) {
    return false;
  }

  return true;
}

std::string_view ThemePlayer::BaseName(const Theme theme) {
  const ThemeInfo* info = FindInfo(theme);
  return info != nullptr ? info->base_name : "No theme";
}

const char* ThemePlayer::Title(const Theme theme) {
  const ThemeInfo* info = FindInfo(theme);
  return info != nullptr ? TextString(info->title_text_id) : nullptr;
}

void ThemePlayer::PlayNow(const Theme theme) {
  if (!CanStartScore()) {
    return;
  }

  // Stop() clears pending_theme_ as well, so the caller's score is followed
  // by silence unless AI() made the call and queues the next one.
  Stop();
  current_theme_ = theme;
  if (magic_enum::enum_contains(theme)) {
    const std::string file_name = FileName(theme);
    // 0xFF is full volume; the mixer scales it by the score volume.
    stream_handle_ = engine::audio::TheAudio().Stream(file_name, 0xFF);
    // A score that found no channel is worth another try, and gets one from
    // AI(). A file that cannot be streamed is not: with the score repeating,
    // AI() would open and reject it every frame.
    if (stream_handle_ == -1 &&
        !engine::audio::AudioMixer::IsScoreFile(file_name)) {
      play_list_.at(theme).available = false;
    }
  }
}

// TODO: stream_handle_ outlives its score. A mixer handle is a channel number,
// and once the score has ended or faded out a sound effect can be given the
// same channel; until the next score starts, this then reports the effect, and
// Queue() and Stop() fade or cut it. After Queue(Theme::kNone) nothing
// starts a score, so the handle stays stale for as long as the silence lasts.
bool ThemePlayer::IsPlaying() const {
  return MusicIsOn() && stream_handle_ != -1 &&
         engine::audio::TheAudio().IsPlaying(stream_handle_);
}

int ThemePlayer::DurationSeconds(const Theme theme) {
  const ThemeInfo* info = FindInfo(theme);
  return info != nullptr ? info->duration_seconds : 0;
}

void ThemePlayer::ScanThemeFiles() {
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    play_list_.at(theme).available = GameFileExists(FileName(theme));
  }
}

void ThemePlayer::AI() {
  if (CanStartScore() && pending_theme_ != Theme::kNone && !IsPlaying()) {
    // The choice is left until now so that it follows the options and the
    // scenario as they are when the score starts, not when it was queued.
    if (pending_theme_ == Theme::kPickAnother) {
      pending_theme_ = NextTheme(current_theme_);
    }

    // PlayNow() also handles Theme::kQuiet, which starts nothing and leaves
    // current_theme_ at Theme::kQuiet; NextTheme() then answers Theme::kQuiet
    // every frame, and the music stays off until a score is queued.
    PlayNow(pending_theme_);
    pending_theme_ = Theme::kPickAnother;
  }

  // The mixer is fed even without the score mixfile.
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    engine::audio::TheAudio().PumpStreams();
  }
}

void ThemePlayer::Queue(const Theme theme) {
  // At zero volume nothing would be heard. The request is dropped, not kept
  // for when the volume comes back up.
  if (!CanStartScore()) {
    return;
  }

  // The first score queued wins: a second one must not replace it before it
  // has played. A request for silence always gets through.
  if (pending_theme_ == Theme::kNone || pending_theme_ == Theme::kPickAnother ||
      theme == Theme::kNone || theme == Theme::kQuiet) {
    pending_theme_ = theme;
    // AI() starts the pending score when this one has faded out.
    if (IsPlaying()) {
      engine::audio::TheAudio().FadeOut(stream_handle_, kFadeOutTicks);
    }
  }
}

void ThemePlayer::SetThemeControl(const Theme theme, const int first_scenario,
                                  const uint32_t owner_houses) {
  if (magic_enum::enum_contains(theme)) {
    PlayListEntry& entry = play_list_.at(theme);
    entry.battle_music = true;
    entry.first_scenario = first_scenario;
    entry.owner_houses = owner_houses;
  }
}

void ThemePlayer::Stop() {
  // With the sound off the mixer is left alone, and so is the record of what
  // it may still be playing.
  if (!MusicIsOn()) {
    return;
  }

  if (stream_handle_ != -1) {
    engine::audio::TheAudio().Stop(stream_handle_);
    stream_handle_ = -1;
  }
  // Also when no score was started: one that is only queued must not start.
  current_theme_ = Theme::kNone;
  pending_theme_ = Theme::kNone;
}

std::string ThemePlayer::FileName(const Theme theme) {
  return absl::StrCat(kThemes.at(theme).base_name, ".AUD");
}

}  // namespace ra
