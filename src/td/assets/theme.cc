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

#include "td/assets/theme.h"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>

#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "base/enum_array.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/game_file.h"
#include "magic_enum/magic_enum.hpp"
#include "td/core/defines.h"
#include "td/core/rand.h"
#include "td/core/special_flags.h"
#include "td/data/text.h"
#include "td/debug/debug_state.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"

namespace td {
namespace {

// Whether scores can be played at all: the score mixfile was registered, there
// is a sound device, and sound is not turned off for debugging.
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
  // The campaign scenario that brings the score onto the play list. Only a
  // variation that is not battle music goes by it.
  int first_scenario;
  int duration_seconds;
  // Always on the play list.
  bool battle_music = true;
  // There may be a second recording, NAME.VAR, which the score variations
  // option plays in place of NAME.AUD. The option also brings the score onto
  // the play list.
  bool has_variation = false;
  // Plays again when it ends, whatever the options say.
  bool always_repeats = false;
};

// The scores, in Theme order. The last three repeat until something replaces
// them: the score screen's, the map screen's and one that nothing plays.
constexpr base::EnumArray<Theme, ThemeInfo> kThemes = {{
    {"AIRSTRIK", TXT_THEME_AIRSTRIKE, 0, 200, /*battle_music=*/false},
    {"80MX226M", TXT_THEME_80MX, 0, 248, /*battle_music=*/false},
    {"CHRG226M", TXT_THEME_CHRG, 0, 256},
    {"CREP226M", TXT_THEME_CREP, 0, 222},
    {"DRIL226M", TXT_THEME_DRIL, 0, 272},
    {"DRON226M", TXT_THEME_DRON, 0, 275},
    {"FIST226M", TXT_THEME_FIST, 0, 212},
    {"RECN226M", TXT_THEME_RECON, 0, 261},
    {"VOIC226M", TXT_THEME_VOICE, 0, 306},
    {"HEAVYG", TXT_THEME_HEAVYG, 0, 180},
    {"J1", TXT_THEME_J1, 4, 187},
    {"JDI_V2", TXT_THEME_JDI_V2, 5, 183},
    {"RADIO", TXT_THEME_RADIO, 6, 183},
    {"RAIN", TXT_THEME_RAIN, 7, 156},
    {"AOI", TXT_THEME_AOI, 0, 168, /*battle_music=*/true,
     /*has_variation=*/true},
    {"CCTHANG", TXT_THEME_CCTHANG, 12, 193},
    {"DIE", TXT_THEME_DIE, 11, 162, /*battle_music=*/false},
    {"FWP", TXT_THEME_FWP, 10, 53},
    {"IND", TXT_THEME_IND, 1, 175},
    {"IND2", TXT_THEME_IND2, 1, 38},
    {"JUSTDOIT", TXT_THEME_JUSTDOIT, 9, 142},
    {"LINEFIRE", TXT_THEME_LINEFIRE, 8, 125},
    {"MARCH", TXT_THEME_MARCH, 7, 157},
    {"TARGET", TXT_THEME_TARGET, 0, 173},
    {"NOMERCY", TXT_THEME_NOMERCY, 2, 204},
    {"OTP", TXT_THEME_OTP, 3, 182},
    {"PRP", TXT_THEME_PRP, 4, 211},
    {"ROUT", TXT_THEME_ROUT, 12, 121, /*battle_music=*/false,
     /*has_variation=*/true},
    {"HEART", TXT_THEME_HEART, 5, 206, /*battle_music=*/false,
     /*has_variation=*/true},
    {"STOPTHEM", TXT_THEME_STOPTHEM, 0, 190},
    {"TROUBLE", TXT_THEME_TROUBLE, 6, 191, /*battle_music=*/true,
     /*has_variation=*/true},
    {"WARFARE", TXT_THEME_WARFARE, 0, 182},
    {"BEFEARED", TXT_THEME_BEFEARED, 13, 164, /*battle_music=*/false,
     /*has_variation=*/true},
    {"I_AM", TXT_THEME_IAM, 6, 161, /*battle_music=*/false},
    {"WIN1", TXT_THEME_WIN1, 0, 41, /*battle_music=*/false,
     /*has_variation=*/true, /*always_repeats=*/true},
    {"MAP1", TXT_THEME_WIN1, 0, 61, /*battle_music=*/false,
     /*has_variation=*/false, /*always_repeats=*/true},
    {"VALKYRIE", TXT_THEME_VALK, 0, 306, /*battle_music=*/false,
     /*has_variation=*/false, /*always_repeats=*/true},
}};

}  // namespace

ThemePlayer::ThemePlayer() {
  for (bool& available : available_) {
    available = true;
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
    if (std::string_view(Title(theme)).contains(name)) {
      return theme;
    }
  }

  return Theme::kNone;
}

int ThemePlayer::DurationSeconds(const Theme theme) {
  return kThemes.at(theme).duration_seconds;
}

const char* ThemePlayer::Title(const Theme theme) {
  return Text_String(kThemes.at(theme).title_text_id);
}

std::string_view ThemePlayer::BaseName(const Theme theme) {
  return theme == Theme::kNone ? "No theme" : kThemes.at(theme).base_name;
}

void ThemePlayer::AI() {
  if (pending_ != Pending::kNothing && CanStartScore() && !IsPlaying()) {
    // The choice is left until now so that it follows the options and the
    // scenario as they are when the score starts, not when it was queued.
    PlayNow(pending_ == Pending::kQueuedTheme ? queued_theme_
                                              : NextTheme(current_theme_));
    pending_ = Pending::kNextTheme;
  }

  // The mixer is fed even without the score mixfile.
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    engine::audio::TheAudio().PumpStreams();
  }
}

void ThemePlayer::Queue(const Theme theme) {
  if (theme == Theme::kNone) {
    // Unlike a score, silence can be asked for at zero volume.
    if (MusicIsOn()) {
      FadeInto(Pending::kNothing);
    }
  } else if (CanStartScore()) {
    // At zero volume the request is dropped, not kept for when the volume
    // comes back up.
    FadeInto(Pending::kQueuedTheme, theme);
  }
}

void ThemePlayer::QueueNext() {
  if (CanStartScore()) {
    FadeInto(Pending::kNextTheme);
  }
}

void ThemePlayer::PlayNow(const Theme theme) {
  if (!CanStartScore()) {
    return;
  }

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
      available_.at(theme) = false;
    }
  }
}

void ThemePlayer::Stop() {
  if (stream_handle_ == -1) {
    return;
  }

  // The mixer ignores the handle of a score that has ended.
  engine::audio::TheAudio().Stop(stream_handle_);
  stream_handle_ = -1;
  current_theme_ = Theme::kNone;
  pending_ = Pending::kNothing;
}

bool ThemePlayer::IsPlaying() const {
  return engine::audio::TheAudio().IsPlaying(stream_handle_);
}

Theme ThemePlayer::NextTheme(const Theme theme) const {
  // A score that repeats plays again. One whose file is missing or would not
  // play is not asked for a second time: AI() would open and reject it every
  // frame.
  if (magic_enum::enum_contains(theme) && available_.at(theme) &&
      (kThemes.at(theme).always_repeats || TheOptions().IsScoreRepeat)) {
    return theme;
  }

  // The scores to move on to, in table order.
  auto others = magic_enum::enum_values<Theme>() |
                std::views::filter([this, theme](const Theme other) {
                  return other != theme && IsOnPlayList(other);
                });
  // There may be none, with a score mixfile of a single track. Then it is the
  // same score again if that one may play.
  if (others.empty()) {
    return IsOnPlayList(theme) ? theme : Theme::kNone;
  }

  if (TheOptions().IsScoreShuffle) {
    // The number comes from the table that serves this machine's effects, not
    // from the simulation's: what a player hears must not affect a multiplayer
    // game. The remainder is used because Sim_Random_Pick() rounds, which gives
    // the first and last choice half the chance of the others.
    const int count = static_cast<int>(std::ranges::distance(others));
    return *std::ranges::next(others.begin(), Sim_Random() % count);
  }

  // The next one down the table, wrapping around. Theme::kNone sorts before
  // every score, so after it comes the first.
  const auto next = std::ranges::find_if(
      others, [theme](const Theme other) { return other > theme; });
  return next != others.end() ? *next : others.front();
}

bool ThemePlayer::IsOnPlayList(const Theme theme) const {
  // Theme::kNone has no table entry to check.
  if (!magic_enum::enum_contains(theme) || !available_.at(theme)) {
    return false;
  }

  const ThemeInfo& info = kThemes.at(theme);
  if (info.battle_music) {
    return true;
  }

  // The score screen's music has a variation too, but stays off the list.
  if (!TheSpecialFlags().score_variations || !info.has_variation ||
      theme == Theme::kWin1) {
    return false;
  }

  // A campaign unlocks the variations as it goes. A multiplayer game has no
  // place in the campaign, so there all of them are unlocked.
  return TheSession().type() != GAME_NORMAL ||
         info.first_scenario <= TheWorld().scenario();
}

void ThemePlayer::ScanThemeFiles() {
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    available_.at(theme) = GameFileExists(FileName(theme));
  }
}

std::string ThemePlayer::FileName(const Theme theme) {
  const ThemeInfo& info = kThemes.at(theme);
  if (info.has_variation && TheSpecialFlags().score_variations) {
    std::string variation = absl::StrCat(info.base_name, ".VAR");
    if (GameFileExists(variation)) {
      return variation;
    }
  }
  return absl::StrCat(info.base_name, ".AUD");
}

void ThemePlayer::FadeInto(const Pending pending, const Theme theme) {
  // The first score queued wins: another request must not replace it before it
  // has played.
  if (pending_ == Pending::kQueuedTheme) {
    return;
  }

  pending_ = pending;
  queued_theme_ = theme;
  // The mixer ignores a handle whose score has ended.
  engine::audio::TheAudio().FadeOut(stream_handle_, kFadeOutTicks);
}

}  // namespace td
