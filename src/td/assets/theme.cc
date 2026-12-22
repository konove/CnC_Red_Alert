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

/* $Header:   F:\projects\c&c\vcs\code\theme.cpv   2.18   16 Oct 1995 16:51:10
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : THEME.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : August 14, 1994 *
 *                                                                                             *
 *                  Last Update : May 29, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * ThemePlayer::ScanThemeFiles -- Scans all scores for
 * availability. * ThemePlayer::AI -- Process the theme engine and restart
 * songs. * ThemePlayer::BaseName -- Fetches the base filename for the theme
 * specified.
 ** ThemePlayer::FromName -- Determines theme number from specified name. *
 *   ThemePlayer::Title -- Retrieves the full score name. *
 *   ThemePlayer::IsOnPlayList -- Checks to see if the specified theme is legal.
 * * ThemePlayer::NextTheme -- Calculates the next song number to play. *
 *   ThemePlayer::PlayNow -- Starts the specified song play NOW. *
 *   ThemePlayer::Queue -- Queues the song to the play queue. *
 *   ThemePlayer::IsPlaying -- Determines if music is still playing. *
 *   ThemePlayer::Stop -- Stops the current theme from playing. *
 *   ThemePlayer::ThemePlayer -- Default constructor for the theme manager
 * class.
 ** ThemePlayer::FileName -- Constructs a filename for the specified
 *theme.             * ThemePlayer::DurationSeconds -- Caclulates the length of
 * the song (in seconds).               *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/assets/theme.h"

#include <filesystem>
#include <string>
#include <string_view>

#include "absl/strings/match.h"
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

/*
**	These are the actual filename list for the theme sample files.
*/
base::EnumArray<Theme, ThemePlayer::ThemeControl> ThemePlayer::_themes = {{
    {"AIRSTRIK", TXT_THEME_AIRSTRIKE, 0, 200, false, false, false, true},
    {"80MX226M", TXT_THEME_80MX, 0, 248, false, false, false, true},
    {"CHRG226M", TXT_THEME_CHRG, 0, 256, true, false, false, true},
    {"CREP226M", TXT_THEME_CREP, 0, 222, true, false, false, true},
    {"DRIL226M", TXT_THEME_DRIL, 0, 272, true, false, false, true},
    {"DRON226M", TXT_THEME_DRON, 0, 275, true, false, false, true},
    {"FIST226M", TXT_THEME_FIST, 0, 212, true, false, false, true},
    {"RECN226M", TXT_THEME_RECON, 0, 261, true, false, false, true},
    {"VOIC226M", TXT_THEME_VOICE, 0, 306, true, false, false, true},
    {"HEAVYG", TXT_THEME_HEAVYG, 0, 180, true, false, false, true},
    {"J1", TXT_THEME_J1, 4, 187, true, false, false, true},
    {"JDI_V2", TXT_THEME_JDI_V2, 5, 183, true, false, false, true},
    {"RADIO", TXT_THEME_RADIO, 6, 183, true, false, false, true},
    {"RAIN", TXT_THEME_RAIN, 7, 156, true, false, false, true},
    {"AOI", TXT_THEME_AOI, 0, 168, true, true, false, true},
    {"CCTHANG", TXT_THEME_CCTHANG, 12, 193, true, false, false, true},
    {"DIE", TXT_THEME_DIE, 11, 162, false, false, false, true},
    {"FWP", TXT_THEME_FWP, 10, 53, true, false, false, true},
    {"IND", TXT_THEME_IND, 1, 175, true, false, false, true},
    {"IND2", TXT_THEME_IND2, 1, 38, true, false, false, true},
    {"JUSTDOIT", TXT_THEME_JUSTDOIT, 9, 142, true, false, false, true},
    {"LINEFIRE", TXT_THEME_LINEFIRE, 8, 125, true, false, false, true},
    {"MARCH", TXT_THEME_MARCH, 7, 157, true, false, false, true},
    {"TARGET", TXT_THEME_TARGET, 0, 173, true, false, false, true},
    {"NOMERCY", TXT_THEME_NOMERCY, 2, 204, true, false, false, true},
    {"OTP", TXT_THEME_OTP, 3, 182, true, false, false, true},
    {"PRP", TXT_THEME_PRP, 4, 211, true, false, false, true},
    {"ROUT", TXT_THEME_ROUT, 12, 121, false, true, false, true},
    {"HEART", TXT_THEME_HEART, 5, 206, false, true, false, true},
    {"STOPTHEM", TXT_THEME_STOPTHEM, 0, 190, true, false, false, true},
    {"TROUBLE", TXT_THEME_TROUBLE, 6, 191, true, true, false, true},
    {"WARFARE", TXT_THEME_WARFARE, 0, 182, true, false, false, true},
    {"BEFEARED", TXT_THEME_BEFEARED, 13, 164, false, true, false, true},
    {"I_AM", TXT_THEME_IAM, 6, 161, false, false, false, true},
    {"WIN1", TXT_THEME_WIN1, 0, 41, false, true, true, true},
    {"MAP1", TXT_THEME_WIN1, 0, 61, false, false, true, true},
    {"VALKYRIE", TXT_THEME_VALK, 0, 306, false, false, true, true},
}};

/***********************************************************************************************
 * ThemePlayer::BaseName -- Fetches the base filename for the theme specified. *
 *                                                                                             *
 *    This routine is used to retrieve a pointer to the base filename for the
 *theme            * specified. *
 *                                                                                             *
 * INPUT:   theme -- The theme number to convert into a base filename. *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the base filename for the theme specified.
 *If the        * theme number is invalid, then a pointer to "No Theme" is
 *returned instead.         *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/29/1995 JLB : Created. *
 *=============================================================================================*/
const char* ThemePlayer::BaseName(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return _themes.at(theme).Name;
  }
  return "No theme";
}

/***********************************************************************************************
 * ThemePlayer::ThemePlayer -- Default constructor for the theme manager class.
 * *
 *                                                                                             *
 *    This is the default constructor for the theme class object. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. *
 *=============================================================================================*/
ThemePlayer::ThemePlayer() = default;

/***********************************************************************************************
 * ThemePlayer::Title -- Retrieves the full score name. *
 *                                                                                             *
 *    This routine will fetch and return with a pointer to the full name of the
 *theme          * specified. *
 *                                                                                             *
 * INPUT:   theme -- The theme to fetch the full name for. *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the full name for this score. This pointer
 *may point to  * EMS memory. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. *
 *=============================================================================================*/
const char* ThemePlayer::Title(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return Text_String(_themes.at(theme).Fullname);
  }
  return nullptr;
}

/***********************************************************************************************
 * ThemePlayer::AI -- Process the theme engine and restart songs. *
 *                                                                                             *
 *    This is a maintenance function that will restart an appropriate theme if
 *the current one * has finished. This routine should be called frequently. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. * 01/23/1995 JLB : Picks new song just
 *as it is about to play it.                           *
 *=============================================================================================*/
void ThemePlayer::AI() {
  if (engine::audio::TheAudio().is_open() && !TheDebugState().quiet()) {
    if (TheGameState().scores_present() && TheOptions().ScoreVolume &&
        !IsPlaying() && Pending != Theme::kNone) {
      /*
      **	If the pending song needs to be picked, then pick it now.
      */
      if (Pending == Theme::kPickAnother) {
        Pending = NextTheme(Score);
      }

      /*
      **	Start the song playing and then flag it so that a new song will
      **	be picked when this one ends.
      */
      PlayNow(Pending);
      Pending = Theme::kPickAnother;
    }
    engine::audio::TheAudio().PumpStreams();
  }
}

/***********************************************************************************************
 * ThemePlayer::NextTheme -- Calculates the next song number to play. *
 *                                                                                             *
 *    use this routine to figure out what song number to play. It examines the
 *option settings * for repeat and shuffle so that it can return the correct
 *value.                          *
 *                                                                                             *
 * INPUT:   theme -- The origin (last) index. The new value is related to this
 *for all but     * the shuffling method of play. *
 *                                                                                             *
 * OUTPUT:  Returns with the song number for the next song to play. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. * 01/19/1995 JLB : Will not play the
 *same song twice when in shuffle mode.                  *
 *=============================================================================================*/
Theme ThemePlayer::NextTheme(Theme theme) {
  if (theme == Theme::kNone) {
    theme = NextTheme(Theme::kPickAnother);
  } else {
    // Screen scores can repeat outside the normal play list, but only
    // while their files are available.
    if (theme == Theme::kPickAnother || !_themes.at(theme).Available ||
        (!_themes.at(theme).Repeat && !TheOptions().IsScoreRepeat)) {
      // Both searches below end only at an allowed score other than `theme`.
      // Without one (a score mixfile with a single track, or none that the
      // scenario has unlocked) it is the same score again, or none.
      bool has_another = false;
      for (const Theme other : magic_enum::enum_values<Theme>()) {
        if (other != theme && IsOnPlayList(other)) {
          has_another = true;
          break;
        }
      }
      if (!has_another) {
        return theme >= Theme::kAirstrike && IsOnPlayList(theme) ? theme
                                                                 : Theme::kNone;
      }

      if (TheOptions().IsScoreShuffle) {
        /*
        **	Shuffle the theme, but never pick the same theme that was just
        **	playing.
        */
        Theme newtheme = Theme::kNone;
        do {
          newtheme = Sim_Random_Pick(Theme::kAirstrike, Theme::kBFeared);
        } while (newtheme == theme || !IsOnPlayList(newtheme));
        theme = newtheme;

      } else {
        /*
        **	Sequential score playing.
        */
        // From Theme::kPickAnother the increment lands on Theme::kNone, which
        // IsOnPlayList() lets through; the list starts at its first score.
        do {
          theme = theme >= Theme::kAirstrike && theme < Theme::kBFeared
                      ? static_cast<Theme>(static_cast<int>(theme) + 1)
                      : Theme::kAirstrike;
        } while (!IsOnPlayList(theme));
      }
    }
  }
  return theme;
}

/***********************************************************************************************
 * ThemePlayer::Queue -- Queues the song to the play queue. *
 *                                                                                             *
 *    This routine will cause the current song to fade and the specified song to
 *start. This   * is the normal and friendly method of changing the current
 *song.                          *
 *                                                                                             *
 * INPUT:   theme -- The song to start playing. If -1 is pssed in, then just the
 *current song  * is faded. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. *
 *=============================================================================================*/
void ThemePlayer::Queue(Theme theme) {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() &&
      (Pending == Theme::kNone || Pending == Theme::kPickAnother)) {
    if (!TheOptions().ScoreVolume && theme != Theme::kNone) {
      return;
    }

    Pending = theme;
    engine::audio::TheAudio().FadeOut(Current, kThemeDelay);
  }
}

/***********************************************************************************************
 * ThemePlayer::PlayNow -- Starts the specified song play NOW. *
 *                                                                                             *
 *    This routine is used to start the specified theme playing right now. If
 *there is already * a theme playing, it is cut short so that this one may
 *start.                             *
 *                                                                                             *
 * INPUT:   theme -- The theme number to start playing. *
 *                                                                                             *
 * OUTPUT:  Returns with the sample play handle. *
 *                                                                                             *
 * WARNINGS:   This cuts off any current song in a abrubt manner. Only use this
 *routine when   * necessary. *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. *
 *=============================================================================================*/
int ThemePlayer::PlayNow(Theme theme) {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      !TheDebugState().quiet() && TheOptions().ScoreVolume) {
    Stop();
    Score = theme;
    if (theme >= Theme::kAirstrike) {
      const std::string_view file_name = FileName(theme);
      Current = engine::audio::TheAudio().Stream(file_name, 0xFF);
      // A busy mixer may have a free channel next frame. Only drop a
      // score if its file would fail even with a channel available.
      if (Current == -1 && !engine::audio::AudioMixer::IsScoreFile(file_name)) {
        _themes.at(theme).Available = false;
      }
    }
  }
  return Current;
}

/***********************************************************************************************
 * ThemePlayer::FileName -- Constructs a filename for the specified theme.
 **
 *                                                                                             *
 *    This routine will construct (into a static buffer) a filename that matches
 *the theme     * number specified. This constructed filename is returned as a
 *pointer. The filename will  * remain valid until the next call to this
 *routine.                                        *
 *                                                                                             *
 * INPUT:   theme -- The theme number to convert to a filename. *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the constructed filename for the specified
 *theme number. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. * 05/09/1995 JLB : Theme variation
 *support.                                                 *
 *=============================================================================================*/
const char* ThemePlayer::FileName(Theme theme) {
  // Assigned on every call: a static initializer would keep the name of the
  // first score ever asked for.
  static std::string name;
  if (_themes.at(theme).Variation && TheSpecialFlags().score_variations) {
    name = std::filesystem::path(_themes.at(theme).Name)
               .replace_extension(".VAR")
               .string();
    if (GameFileExists(name)) {
      return name.data();
    }
  }
  name = std::filesystem::path(_themes.at(theme).Name)
             .replace_extension(".AUD")
             .string();

  return name.data();
}

/***********************************************************************************************
 * ThemePlayer::DurationSeconds -- Caclulates the length of the song (in
 * seconds). *
 *                                                                                             *
 *    Use this routine to calculate the length of the song. The length is
 *determined by        * reading the header of the song and dividing the sample
 *rate into the sample length.      *
 *                                                                                             *
 * INPUT:   theme -- The song number to examine to find its length. *
 *                                                                                             *
 * OUTPUT:  Returns with the length of the specified theme. This length is in
 *the form of      * seconds. *
 *                                                                                             *
 * WARNINGS:   This routine goes to disk to fetch this information. Don't call
 *frivolously.    *
 *                                                                                             *
 * HISTORY: * 01/16/1995 JLB : Created. *
 *=============================================================================================*/
int ThemePlayer::DurationSeconds(Theme theme) {
  if (magic_enum::enum_contains(theme)) {
    return _themes.at(theme).Duration;
  }
  return 0;
}

/***********************************************************************************************
 * ThemePlayer::Stop -- Stops the current theme from playing. *
 *                                                                                             *
 *    Use this routine to stop the current theme. After this routine is called,
 *no more music  * will play until the Start() function is called. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/08/1994 JLB : Created. *
 *=============================================================================================*/
void ThemePlayer::Stop() {
  if ((TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
       !TheDebugState().quiet()) &&
      (Current != -1)) {
    engine::audio::TheAudio().Stop(Current);
    Current = -1;
    Score = Theme::kNone;
    Pending = Theme::kNone;
  }
}

/***********************************************************************************************
 * ThemePlayer::IsPlaying -- Determines if music is still playing. *
 *                                                                                             *
 *    Use this routine to determine if music is still playing. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  bool; Is the music still audible? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/20/1994 JLB : Created. *
 *=============================================================================================*/
bool ThemePlayer::IsPlaying() const {
  if (TheGameState().scores_present() && engine::audio::TheAudio().is_open() &&
      Current != -1 && !TheDebugState().quiet()) {
    return engine::audio::TheAudio().IsPlaying(Current);
  }
  return false;
}

/***********************************************************************************************
 * ThemePlayer::IsOnPlayList -- Checks to see if the specified theme is legal. *
 *                                                                                             *
 *    Use this routine to determine if a theme is allowed to be played. A theme
 *is not allowed * if the scenario is too early for that score, or the score
 *only is allowed in special     * cases. *
 *                                                                                             *
 * INPUT:   index -- The score the check to see if it is allowed to play. *
 *                                                                                             *
 * OUTPUT:  Is the specified score allowed to play in the normal score playlist?
 **
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 05/09/1995 JLB : Created. *
 *=============================================================================================*/
bool ThemePlayer::IsOnPlayList(Theme index) {
  if (index == Theme::kNone) {
    return true;
  }

  if (!_themes.at(index).Available) {
    return false;
  }

  return _themes.at(index).Normal ||
         (TheSpecialFlags().score_variations && _themes.at(index).Variation &&
          index != Theme::kWin1 &&
          (TheSession().type() != GAME_NORMAL ||
           _themes.at(index).Scenario <= TheWorld().scenario()));
}

/***********************************************************************************************
 * ThemePlayer::FromName -- Determines theme number from specified name. *
 *                                                                                             *
 *    Use this routine to convert a name (either the base filename of the theme,
 *or a partial  * substring of the full name) into the matching Theme value.
 *Typical use of this is    * when parsing the INI file for theme control
 *values.                                      *
 *                                                                                             *
 * INPUT:   name  -- Base filename of theme or a partial substring of
 *the full      * theme name. *
 *                                                                                             *
 * OUTPUT:  Returns with the matching theme number. If no match could be found,
 *then           * Theme::kNone is returned. *
 *                                                                                             *
 * WARNINGS:   If a filename is specified the comparison is case insensitive.
 *When scanning    * the full theme name, the comparison is case sensitive. *
 *                                                                                             *
 * HISTORY: * 05/29/1995 JLB : Created. *
 *=============================================================================================*/
Theme ThemePlayer::FromName(std::string_view name) {
  if (!name.empty()) {
    /*
    **	First search for an exact name match with the filename
    **	of the theme. This is guaranteed to be unique.
    */
    for (const Theme theme : magic_enum::enum_values<Theme>()) {
      if (absl::EqualsIgnoreCase(_themes.at(theme).Name, name)) {
        return theme;
      }
    }

    /*
    **	If the filename scan failed to find a match, then scan for
    **	a substring within the full name of the score. This might
    **	yeild a match, but is not guaranteed to be unique.
    */
    for (const Theme theme : magic_enum::enum_values<Theme>()) {
      if (std::string_view(Text_String(_themes.at(theme).Fullname))
              .contains(name)) {
        return theme;
      }
    }
  }

  return Theme::kNone;
}

/***********************************************************************************************
 * ThemePlayer::ScanThemeFiles -- Scans all scores for availability. *
 *                                                                                             *
 *    This routine should be called whenever a score mixfile is registered. It
 *will scan       * to see if any score is unavailable. If this is the case,
 *then the score will be so       * flagged in order not to appear on the play
 *list. This condition is likely to occur       * when expansion mission disks
 *contain a different score mix than the release version.     *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/04/1996 JLB : Created. *
 *=============================================================================================*/
void ThemePlayer::ScanThemeFiles() {
  for (const Theme theme : magic_enum::enum_values<Theme>()) {
    _themes.at(theme).Available = GameFileExists(FileName(theme));
  }
}

}  // namespace td
