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
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

#include "absl/strings/match.h"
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

// The scores, in ThemeType order. The four that are not battle music (the map,
// score, intro and credits scores) repeat until something replaces them and
// belong to no house. The first block came with the game, the next eight with
// Counterstrike and the last eight with Aftermath.
base::EnumArray<ThemeType, ThemeClass::ThemeControl> ThemeClass::_themes = {{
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

// TODO: THEME_QUIET and THEME_PICK_ANOTHER are not THEME_NONE and index the
// table out of bounds; so they do in Set_Theme_Data().
const char* ThemeClass::Base_Name(ThemeType theme) {
  if (theme != THEME_NONE) {
    return _themes.at(theme).Name;
  }
  return "No theme";
}

ThemeClass::ThemeClass() = default;

const char* ThemeClass::Full_Name(ThemeType theme) {
  if (static_cast<unsigned>(theme) < magic_enum::enum_count<ThemeType>()) {
    return TextString(_themes.at(theme).Fullname);
  }
  return nullptr;
}

void ThemeClass::AI() {
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    if (TheGameState().scores_present() && TheOptions().ScoreVolume != 0 &&
        !Still_Playing() && Pending != THEME_NONE) {
      // The choice is left until now so that it follows the options and the
      // scenario as they are when the score starts, not when it was queued.
      if (Pending == THEME_PICK_ANOTHER) {
        Pending = Next_Song(Score);
      }

      // Play_Song() also handles THEME_QUIET, which starts nothing and
      // leaves Score at THEME_QUIET; Next_Song() then answers THEME_QUIET
      // every frame, and the music stays off until a score is queued.
      Play_Song(Pending);
      Pending = THEME_PICK_ANOTHER;
    }
    engine::audio::TheAudio().PumpStreams();
  }
}

ThemeType ThemeClass::Next_Song(ThemeType theme) {
  if (theme == THEME_NONE || theme == THEME_PICK_ANOTHER ||
      (theme != THEME_QUIET && !_themes.at(theme).Repeat &&
       !TheOptions().IsScoreRepeat)) {
    // Both searches below end only at an allowed score other than `theme`.
    // Without one (a rules file that gives the player's side no music, a
    // score mixfile with a single track) it is the same score again, or none.
    const bool has_another = std::ranges::any_of(
        magic_enum::enum_values<ThemeType>(), [theme](const ThemeType other) {
          return other != theme && Is_Allowed(other);
        });
    if (!has_another) {
      return magic_enum::enum_contains(theme) && Is_Allowed(theme) ? theme
                                                                   : THEME_NONE;
    }

    if (TheOptions().IsScoreShuffle) {
      // Shuffle, but never pick the score that was just playing. The pick is
      // not from the simulation's random numbers: what a player hears must
      // not affect a multiplayer game.
      ThemeType newtheme = THEME_NONE;
      do {
        newtheme = LocalRandomPick(magic_enum::enum_values<ThemeType>().front(),
                                   magic_enum::enum_values<ThemeType>().back());
      } while (newtheme == theme || !Is_Allowed(newtheme));
      theme = newtheme;

    } else {
      // Next in table order, wrapping around. From THEME_NONE the increment
      // lands on the first score.
      do {
        theme++;
        if (theme > magic_enum::enum_values<ThemeType>().back()) {
          theme = magic_enum::enum_values<ThemeType>().front();
        }
      } while (!Is_Allowed(theme));
    }
  }
  return theme;
}

void ThemeClass::Queue_Song(ThemeType theme) {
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
  if (Pending == THEME_NONE || Pending == THEME_PICK_ANOTHER ||
      theme == THEME_NONE || theme == THEME_QUIET) {
    Pending = theme;
    // AI() starts the pending score when this one has faded out.
    if (Still_Playing()) {
      engine::audio::TheAudio().FadeOut(Current, kThemeDelay);
    }
  }
}

int ThemeClass::Play_Song(ThemeType theme) {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() && TheOptions().ScoreVolume != 0) {
    // Stop() clears Pending as well, so the caller's score is followed by
    // silence unless AI() made the call and queues the next one.
    // TODO: Stop() does nothing when no score was started (Current is -1), so
    // in that case what was pending stays pending and follows `theme`.
    Stop();
    Score = theme;
    if (theme != THEME_NONE && theme != THEME_QUIET) {
      // 0xFF is full volume; the mixer scales it by the score volume.
      Current = engine::audio::TheAudio().Stream(Theme_File_Name(theme), 0xFF);
    }
  }
  return Current;
}

const char* ThemeClass::Theme_File_Name(ThemeType theme) {
  if (static_cast<unsigned>(theme) < magic_enum::enum_count<ThemeType>()) {
    static std::string name;
    name = std::filesystem::path(_themes.at(theme).Name)
               .replace_extension(".AUD")
               .string();
    return name.data();
  }

  return "";
}

int ThemeClass::Track_Length(ThemeType theme) {
  if (static_cast<unsigned>(theme) < magic_enum::enum_count<ThemeType>()) {
    return _themes.at(theme).Duration;
  }
  return 0;
}

void ThemeClass::Stop() {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() && Current != -1) {
    engine::audio::TheAudio().Stop(Current);
    Current = -1;
    Score = THEME_NONE;
    Pending = THEME_NONE;
  }
}

// TODO: Current outlives its score. A mixer handle is a channel number, and
// once the score has ended or faded out a sound effect can be given the same
// channel; until the next score starts, this then reports the effect, and
// Queue_Song() and Stop() fade or cut it. After Queue_Song(THEME_NONE) nothing
// starts a score, so the handle stays stale for as long as the silence lasts.
bool ThemeClass::Still_Playing() const {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      Current != -1 && !TheDebugState().quiet()) {
    return engine::audio::TheAudio().IsPlaying(Current);
  }
  return false;
}

bool ThemeClass::Is_Allowed(ThemeType index) {
  // THEME_NONE and the other requests have no table entry to check.
  if (static_cast<unsigned>(index) >= magic_enum::enum_count<ThemeType>()) {
    return true;
  }

  // A score whose file is missing cannot be played at all.
  if (!_themes.at(index).Available) {
    return false;
  }

  // The menu and screen scores are started by name, never from the play list.
  if (!_themes.at(index).Normal) {
    return false;
  }

  // Each side has its own music. Before the player's house is known (the
  // menus) every side's scores pass.
  if (ThePlayer() != nullptr && (base::Bit<uint32_t>(ThePlayer()->ActLike) &
                                 _themes.at(index).Owner) == 0) {
    return false;
  }

  // A campaign unlocks scores as it goes. A skirmish or multiplayer game has
  // no place in the campaign, so there everything is unlocked.
  if (TheSession().Type == GAME_NORMAL &&
      TheScenario().number() < _themes.at(index).Scenario) {
    return false;
  }

  return true;
}

ThemeType ThemeClass::From_Name(const std::string_view name) {
  if (!name.empty()) {
    // The file name first: it is unique, and it is what the INI files hold.
    for (const ThemeType theme : magic_enum::enum_values<ThemeType>()) {
      if (absl::EqualsIgnoreCase(_themes.at(theme).Name, name)) {
        return theme;
      }
    }

    // Then a piece of the title, which need not be unique: the first score
    // in table order wins.
    for (const ThemeType theme : magic_enum::enum_values<ThemeType>()) {
      if (std::string_view(TextString(_themes.at(theme).Fullname))
              .contains(name)) {
        return theme;
      }
    }
  }

  return THEME_NONE;
}

void ThemeClass::Scan() {
  for (const ThemeType theme : magic_enum::enum_values<ThemeType>()) {
    _themes.at(theme).Available = GameFileExists(Theme_File_Name(theme));
  }
}

void ThemeClass::Set_Theme_Data(ThemeType theme, int scenario,
                                uint32_t owners) {
  if (theme != THEME_NONE) {
    _themes.at(theme).Normal = true;
    _themes.at(theme).Scenario = scenario;
    _themes.at(theme).Owner = owners;
  }
}

}  // namespace ra
