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
#include <string>
#include <string_view>

#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "base/bit.h"
#include "base/enum_array.h"
#include "base/fixed.h"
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

// The scores, in Theme order. The four that are not battle music (the map,
// score, intro and credits scores) repeat until something replaces them and
// belong to no house. The first block came with the game, the next eight with
// Counterstrike and the last eight with Aftermath.
base::EnumArray<Theme, ThemePlayer::ThemeEntry> ThemePlayer::themes_ = {{
    {"BIGF226M", TXT_THEME_BIGF, 0, 307, true, false, true, kHouseFlagAllies},
    {"CRUS226M", TXT_THEME_CRUS, 0, 222, true, false, true, kHouseFlagSoviet},
    {"FAC1226M", TXT_THEME_FAC1, 0, 271, true, false, true, kHouseFlagAllies},
    {"FAC2226M", TXT_THEME_FAC2, 0, 328, true, false, true, kHouseFlagSoviet},
    {"HELL226M", TXT_THEME_HELL, 0, 375, true, false, true, kHouseFlagAllies},
    {"RUN1226M", TXT_THEME_RUN1, 0, 312, true, false, true, kHouseFlagSoviet},
    {"SMSH226M", TXT_THEME_SMSH, 0, 272, true, false, true, kHouseFlagAllies},
    {"TREN226M", TXT_THEME_TREN, 0, 312, true, false, true, kHouseFlagSoviet},
    {"WORK226M", TXT_THEME_WORK, 0, 277, true, false, true, kHouseFlagAllies},
    {"AWAIT", TXT_THEME_AWAIT, 0, 259, true, false, true, kHouseFlagAllies},
    {"DENSE_R", TXT_THEME_DENSE_R, 0, 294, true, false, true, kHouseFlagAllies},
    {"FOGGER1A", TXT_THEME_FOGGER1A, 0, 297, true, false, true,
     kHouseFlagAllies},
    {"MUD1A", TXT_THEME_MUD1A, 0, 280, true, false, true, kHouseFlagAllies},
    {"RADIO2", TXT_THEME_RADIO2, 0, 237, true, false, true, kHouseFlagAllies},
    {"ROLLOUT", TXT_THEME_ROLLOUT, 0, 227, true, false, true, kHouseFlagAllies},
    {"SNAKE", TXT_THEME_SNAKE, 0, 277, true, false, true, kHouseFlagAllies},
    {"TERMINAT", TXT_THEME_TERMINAT, 0, 310, true, false, true,
     kHouseFlagAllies},
    {"TWIN", TXT_THEME_TWIN, 0, 229, true, false, true, kHouseFlagAllies},
    {"VECTOR1A", TXT_THEME_VECTOR1A, 0, 252, true, false, true,
     kHouseFlagAllies},
    {"MAP", TXT_THEME_MAP, 0, 63, false, true, true, kHouseFlagNone},
    {"SCORE", TXT_THEME_SCORE, 0, 106, false, true, true, kHouseFlagNone},
    {"INTRO", TXT_THEME_INTRO, 0, 205, false, true, true, kHouseFlagNone},
    {"CREDITS", TXT_THEME_CREDITS, 0, 163, false, true, true, kHouseFlagNone},

    {"2ND_HAND", TXT_THEME_2ND_HAND, 0, 268, true, false, true,
     kHouseFlagAllies},
    {"ARAZOID", TXT_THEME_ARAZOID, 0, 257, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"BACKSTAB", TXT_THEME_BACKSTAB, 0, 278, true, false, true,
     kHouseFlagAllies},
    {"CHAOS2", TXT_THEME_CHAOS2, 0, 250, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"SHUT_IT", TXT_THEME_SHUT_IT, 0, 261, true, false, true, kHouseFlagAllies},
    {"TWINMIX1", TXT_THEME_TWINMIX1, 0, 222, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"UNDER3", TXT_THEME_UNDER3, 0, 246, true, false, true, kHouseFlagAllies},
    {"VR2", TXT_THEME_VR2, 0, 255, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"BOG", TXT_THEME_BOG, 0, 212, true, false, true, kHouseFlagAllies},
    {"FLOAT_V2", TXT_THEME_FLOAT_V2, 0, 274, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"GLOOM", TXT_THEME_GLOOM, 0, 236, true, false, true, kHouseFlagAllies},
    {"GRNDWIRE", TXT_THEME_GRNDWIRE, 0, 228, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"RPT", TXT_THEME_RPT, 0, 275, true, false, true, kHouseFlagAllies},
    {"SEARCH", TXT_THEME_SEARCH, 0, 276, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
    {"TRACTION", TXT_THEME_TRACTION, 0, 237, true, false, true,
     kHouseFlagAllies},
    {"WASTELND", TXT_THEME_WASTELND, 0, 242, true, false, true,
     kHouseFlagSoviet | kHouseFlagSpain},
}};

std::string_view ThemePlayer::BaseName(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return themes_.at(theme).base_name;
  }
  return "No theme";
}

ThemePlayer::ThemePlayer() = default;

const char* ThemePlayer::Title(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return TextString(themes_.at(theme).title_text_id);
  }
  return nullptr;
}

void ThemePlayer::AI() {
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    if (TheGameState().scores_present() && TheOptions().ScoreVolume != 0 &&
        !IsPlaying() && pending_theme_ != Theme::kNone) {
      // The choice is left until now so that it follows the options and the
      // scenario as they are when the score starts, not when it was queued.
      if (pending_theme_ == Theme::kPickAnother) {
        pending_theme_ = NextTheme(current_theme_);
      }

      // PlayNow() also handles Theme::kQuiet, which starts nothing and
      // leaves current_theme_ at Theme::kQuiet; NextTheme() then answers
      // Theme::kQuiet every frame, and the music stays off until a score is
      // queued.
      PlayNow(pending_theme_);
      pending_theme_ = Theme::kPickAnother;
    }
    engine::audio::TheAudio().PumpStreams();
  }
}

Theme ThemePlayer::NextTheme(Theme theme) {
  if (theme == Theme::kNone || theme == Theme::kPickAnother ||
      (theme != Theme::kQuiet && !themes_.at(theme).always_repeats &&
       !TheOptions().IsScoreRepeat)) {
    // Both searches below end only at an allowed score other than `theme`.
    // Without one (a rules file that gives the player's side no music, a
    // score mixfile with a single track) it is the same score again, or none.
    const bool has_another = std::ranges::any_of(
        magic_enum::enum_values<Theme>(), [theme](const Theme other) {
          return other != theme && IsOnPlayList(other);
        });
    if (!has_another) {
      return magic_enum::enum_contains(theme) && IsOnPlayList(theme)
                 ? theme
                 : Theme::kNone;
    }

    if (TheOptions().IsScoreShuffle) {
      // Shuffle, but never pick the score that was just playing. The pick is
      // not from the simulation's random numbers: what a player hears must
      // not affect a multiplayer game.
      Theme candidate = Theme::kNone;
      do {
        candidate = LocalRandomPick(magic_enum::enum_values<Theme>().front(),
                                    magic_enum::enum_values<Theme>().back());
      } while (candidate == theme || !IsOnPlayList(candidate));
      theme = candidate;

    } else {
      // Next in table order, wrapping around. From Theme::kNone the increment
      // lands on the first score.
      do {
        theme++;
        if (theme > magic_enum::enum_values<Theme>().back()) {
          theme = magic_enum::enum_values<Theme>().front();
        }
      } while (!IsOnPlayList(theme));
    }
  }
  return theme;
}

void ThemePlayer::Queue(Theme theme) {
  // Without the score mixfile there is nothing to queue.
  if (!TheGameState().scores_present()) {
    return;
  }

  // Nor without a sound device, or with sound turned off for debugging.
  if (!engine::audio::TheAudio().is_open() || TheDebugState().quiet()) {
    return;
  }

  // At zero volume nothing would be heard. The request is dropped, not kept
  // for when the volume comes back up.
  if (TheOptions().ScoreVolume == 0) {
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

int ThemePlayer::PlayNow(Theme theme) {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() && TheOptions().ScoreVolume != 0) {
    // Stop() clears pending_theme_ as well, so the caller's score is followed
    // by silence unless AI() made the call and queues the next one.
    // TODO: Stop() does nothing when no score was started (stream_handle_ is
    // -1), so in that case what was pending stays pending and follows `theme`.
    Stop();
    current_theme_ = theme;
    if (theme != Theme::kNone && theme != Theme::kQuiet) {
      // 0xFF is full volume; the mixer scales it by the score volume.
      stream_handle_ = engine::audio::TheAudio().Stream(FileName(theme), 0xFF);
    }
  }
  return stream_handle_;
}

std::string ThemePlayer::FileName(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return absl::StrCat(themes_.at(theme).base_name, ".AUD");
  }

  return "";
}

int ThemePlayer::DurationSeconds(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return themes_.at(theme).duration_seconds;
  }
  return 0;
}

void ThemePlayer::Stop() {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() && stream_handle_ != -1) {
    engine::audio::TheAudio().Stop(stream_handle_);
    stream_handle_ = -1;
    current_theme_ = Theme::kNone;
    pending_theme_ = Theme::kNone;
  }
}

// TODO: stream_handle_ outlives its score. A mixer handle is a channel number,
// and once the score has ended or faded out a sound effect can be given the
// same channel; until the next score starts, this then reports the effect, and
// Queue() and Stop() fade or cut it. After Queue(Theme::kNone) nothing
// starts a score, so the handle stays stale for as long as the silence lasts.
bool ThemePlayer::IsPlaying() const {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      stream_handle_ != -1 && !TheDebugState().quiet()) {
    return engine::audio::TheAudio().IsPlaying(stream_handle_);
  }
  return false;
}

bool ThemePlayer::IsOnPlayList(Theme theme) {
  // Theme::kNone and the other requests have no table entry to check.
  if (!magic_enum::enum_contains(theme)) {
    return true;
  }

  // A score whose file is missing cannot be played at all.
  if (!themes_.at(theme).available) {
    return false;
  }

  // The menu and screen scores are started by name, never from the play list.
  if (!themes_.at(theme).battle_music) {
    return false;
  }

  // Each side has its own music. Before the player's house is known (the
  // menus) every side's scores pass.
  if (ThePlayer() != nullptr && (base::Bit<uint32_t>(ThePlayer()->ActLike) &
                                 themes_.at(theme).owner_houses) == 0) {
    return false;
  }

  // A campaign unlocks scores as it goes. A skirmish or multiplayer game has
  // no place in the campaign, so there everything is unlocked.
  if (TheSession().Type == GAME_NORMAL &&
      TheScenario().number() < themes_.at(theme).first_scenario) {
    return false;
  }

  return true;
}

Theme ThemePlayer::FromName(const std::string_view name) {
  if (!name.empty()) {
    // The file name first: it is unique, and it is what the INI files hold.
    for (const Theme theme : magic_enum::enum_values<Theme>()) {
      if (absl::EqualsIgnoreCase(themes_.at(theme).base_name, name)) {
        return theme;
      }
    }

    // Then a piece of the title, which need not be unique: the first score
    // in table order wins.
    for (const Theme theme : magic_enum::enum_values<Theme>()) {
      if (std::string_view(TextString(themes_.at(theme).title_text_id))
              .contains(name)) {
        return theme;
      }
    }
  }

  return Theme::kNone;
}

void ThemePlayer::ScanThemeFiles() {
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    themes_.at(theme).available = GameFileExists(FileName(theme));
  }
}

void ThemePlayer::SetThemeControl(Theme theme, int first_scenario,
                                  uint32_t owner_houses) {
  if (magic_enum::enum_contains(theme)) {
    themes_.at(theme).battle_music = true;
    themes_.at(theme).first_scenario = first_scenario;
    themes_.at(theme).owner_houses = owner_houses;
  }
}

}  // namespace ra
