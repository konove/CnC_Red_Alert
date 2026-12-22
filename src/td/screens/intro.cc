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

/* $Header:   F:\projects\c&c\vcs\code\intro.cpv   1.6   16 Oct 1995 16:50:18
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : INTRO.H *
 *                                                                                             *
 *                   Programmer : Barry W. Green *
 *                                                                                             *
 *                   Start Date : May 8, 1995 *
 *                                                                                             *
 *                  Last Update : May 8, 1995  [BWG] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/screens/intro.h"

#include <cstddef>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "base/rect.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/game_file.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/palette_color.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/wsa_animation.h"
#include "engine/platform/timer.h"
#include "engine/video/game_file_vqa_io.h"
#include "engine/video/mixer_vqa_audio.h"
#include "engine/video/vqa/vqa_player.h"
#include "engine/window/display.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/assets/palette.h"
#include "td/assets/palettes.h"
#include "td/assets/presentation.h"
#include "td/assets/screen.h"
#include "td/assets/theme.h"
#include "td/core/defines.h"
#include "td/core/jshell.h"
#include "td/core/special_flags.h"
#include "td/debug/debug_state.h"
#include "td/map/world.h"
#include "td/screens/movie_screen.h"
#include "td/screens/score.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"

namespace td {

#ifndef DEMO

// Opens a movie without playing it, to be shown on screen and heard on audio
// (nullptr for none). The io object, the screen and the audio device must
// outlive the player. Returns nullopt if the movie cannot be opened.
static std::optional<VqaPlayer> Open_Movie(GameFileVqaIo& io,
                                           MovieScreen& screen,
                                           MixerVqaAudio* audio,
                                           const char* name) {
  auto player = VqaPlayer::Open(io, name, screen, audio);
  if (!player.has_value()) {
    return std::nullopt;
  }
  return std::move(*player);
}

/***********************************************************************************************
 * Choose_Side -- play the introduction movies, select house *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS: *
 *                                                                                             *
 * HISTORY: * 5/08/1995 BWG : Created. *
 *=============================================================================================*/
void Choose_Side() {
  static const unsigned char yellowpal[] = {0x0,  0xC9, 0xBA, 0x93, 0x61, 0xEE,
                                            0xee, 0x0,  0x0,  0x0,  0x0,  0x0,
                                            0x0,  0x0,  0x0,  0x0};
  static const unsigned char redpal[] = {0x0,  0xa8, 0xd9, 0xda, 0xe1, 0xd4,
                                         0xDA, 0x0,  0xE1, 0x0,  0x0,  0x0,
                                         0x0,  0x0,  0xD4, 0x0};
  static const unsigned char _graypal[] = {0x0,  0x17, 0x10, 0x12, 0x14, 0x1c,
                                           0x12, 0x1c, 0x14, 0x0,  0x0,  0x0,
                                           0x0,  0x0,  0x1C, 0x0};

  // The io objects, the screen and the audio device must outlive the open
  // players.
  MixerVqaAudio movie_audio(engine::audio::TheAudio());
  MixerVqaAudio* const audio =
      !TheDebugState().quiet() && engine::audio::TheAudio().is_open()
          ? &movie_audio
          : nullptr;
  MovieScreen movie_screen;
  GameFileVqaIo gdibrief_io;
  GameFileVqaIo nodbrief_io;
  std::optional<VqaPlayer> gdibrief;
  std::optional<VqaPlayer> nodbrief;
  std::span<const std::byte> speech;
  bool speechplaying = false;
  int setpalette = 0;

  Presentation show;
  int frame = 0;
  int endframe = 255;
  bool lettersdone = false;

  game::TheMouse().Hide();

  Call_Back();

  std::vector<std::byte> staticaud;
  if (const auto file = OpenGameFile("STRUGGLE.AUD")) {
    staticaud = LoadAllocData(*file);
  }
  std::vector<std::byte> speechg;
  if (const auto file = OpenGameFile("GDI_SLCT.AUD")) {
    speechg = LoadAllocData(*file);
  }
  std::vector<std::byte> speechn;
  if (const auto file = OpenGameFile("NOD_SLCT.AUD")) {
    speechn = LoadAllocData(*file);
  }

  //	staticaud = MixArchive::RetrieveData("STRUGGLE.AUD");
  //	speechg = MixArchive::RetrieveData("GDI_SLCT.AUD");
  //	speechn = MixArchive::RetrieveData("NOD_SLCT.AUD");

  if (TheSpecialFlags().from_install) {
    {
      TheScreen().visible_page().view().Clear();
      TheGameState().preserve_movie_screen() = true;
      Play_Movie("INTRO2", Theme::kNone, false);
    }
    TheGameState().breakout_allowed() = true;
  }

  WsaAnimation anim("CHOOSE.WSA", &ThePalettes().title_palette());
  Call_Back();

  nodbrief = Open_Movie(nodbrief_io, movie_screen, audio, "NOD1PRE.VQA");
  Call_Back();
  gdibrief = Open_Movie(gdibrief_io, movie_screen, audio, "GDI1.VQA");

  TheScreen().hidden_page().view().Clear();
  show.page().view().Clear();
  TheScreen().sys_mem_page().view().Clear();
  // if (!Special.from_install) {
  TheScreen().visible_page().view().Clear();
  Set_Palette(ThePalettes().title_palette());
  //} else {
  // setpalette = 1;
  //}

  int statichandle = engine::audio::TheAudio().Play(staticaud, 255, 64);
  engine::platform::Countdown<engine::platform::SystemTickSource> sample_timer;
  sample_timer.Set(0x3f);
  Alloc_Object(
      std::make_unique<ScorePrintClass>(show, TXT_GDI_NAME, 0, 180, yellowpal));
#ifdef FRENCH
  Alloc_Object(std::make_unique<ScorePrintClass>(show, TXT_GDI_NAME2, 0, 187,
                                                 yellowpal));
#endif
  Alloc_Object(
      std::make_unique<ScorePrintClass>(show, TXT_NOD_NAME, 180, 180, redpal));

#ifdef GERMAN
  Alloc_Object(std::make_unique<ScorePrintClass>(show, TXT_SEL_TRANS, 57, 190,
                                                 _graypal));
#else
#ifdef FRENCH
  Alloc_Object(std::make_unique<ScorePrintClass>(show, TXT_SEL_TRANS, 103, 194,
                                                 _graypal));
#else
  Alloc_Object(std::make_unique<ScorePrintClass>(show, TXT_SEL_TRANS, 103, 190,
                                                 _graypal));
#endif
#endif
  game::TheKeyboard().Clear();

  game::TheMouse().ForceShow();

  while (
      endframe != frame ||
      (speechplaying && engine::audio::TheAudio().IsPlaying(speech.data()))) {
    anim.DrawFrame(TheScreen().sys_mem_page().view(), frame++);
    if (setpalette) {
      engine::window::TheDisplay().EndFrame();
      Set_Palette(ThePalettes().title_palette());
      setpalette = 0;
    }
    TheScreen().sys_mem_page().view().BlitTo(
        show.page().view(), base::Rect{0, 22, 320, 156}, 0, 22);

    /*
    ** If the sample has stopped or is about to then restart it
    */
    if (!engine::audio::TheAudio().IsPlaying(staticaud.data()) ||
        !sample_timer.Remaining()) {
      engine::audio::TheAudio().Stop(statichandle);
      statichandle = engine::audio::TheAudio().Play(staticaud, 255, 64);
      sample_timer.Set(0x3f);
    }
    Call_Back_Delay(show, 3);  // delay only if haven't clicked

    /* keep the mouse hidden until the letters are thru printing */
    if (!lettersdone) {
      lettersdone = true;
      for (const auto& ScoreObj : ScoreObjs) {
        if (ScoreObj) {
          lettersdone = false;
        }
      }
      if (lettersdone) {
        game::TheMouse().Show();
      }
    }
    if (frame >= anim.frame_count()) {
      frame = 0;
    }
    engine::window::InputEvent click;
    if (game::TheKeyboard().Peek() && endframe == 255) {
      click = game::TheKeyboard().Read();
    }
    if (click.button == engine::window::MouseButton::kLeft && click.y > 96 &&
        click.y < 300) {
      if (click.x > 36 && click.x < 296) {
        // Chose GDI
        TheWorld().whom() = HOUSE_GOOD;
        TheWorld().scen_player() = SCEN_PLAYER_GDI;
        endframe = 0;
        engine::audio::TheAudio().Play(speechg);
        speechplaying = true;
        speech = speechg;

      } else if (click.x > 320 && click.x < 600) {
        // Chose Nod
        endframe = 14;
        TheWorld().whom() = HOUSE_BAD;
        TheWorld().scen_player() = SCEN_PLAYER_NOD;
        engine::audio::TheAudio().Play(speechn);
        speechplaying = true;
        speech = speechn;
      }
    }
  }

  game::TheMouse().Hide();
  anim.Close();

  // erase the "choose side" text
  show.page().view().FillRect(base::Rect{0, 180, 320, 20},
                              game::kTransparentBlack);
  TheScreen().visible_view().FillRect(base::Rect{0, 360, 640, 40},
                                      game::kTransparentBlack);
  show.ShowPage();
  TheScreen().sys_mem_page().view().Clear();

  game::TheKeyboard().Clear();

  /*
  ** Skip the briefings if we're in special mode.
  */
  if (TheSpecialFlags().jurassic && TheGameState().thingies_enabled()) {
    nodbrief.reset();
    gdibrief.reset();
  }

  /* play the scenario 1 briefing movie, closing the other side's */
  std::optional<VqaPlayer>& briefing =
      TheWorld().whom() == HOUSE_GOOD ? gdibrief : nodbrief;
  std::optional<VqaPlayer>& other =
      TheWorld().whom() == HOUSE_GOOD ? nodbrief : gdibrief;
  other.reset();
  if (briefing.has_value()) {
    briefing->Run();
    briefing.reset();
  }

  /* get rid of all the animating objects */
  Clear_Score_Objects();

  if (TheWorld().whom() == HOUSE_GOOD) {
    /*
    ** Make sure the screen's fully clear after the movie plays
    */
    TheScreen().visible_page().view().Clear();
    ThePalettes().black_palette() =
        engine::gfx::Palette(engine::gfx::kNearBlackColor);
    Set_Palette(ThePalettes().black_palette());
    ThePalettes().black_palette() = engine::gfx::Palette();
  } else {
    TheGameState().preserve_movie_screen() = true;
  }
  engine::audio::TheAudio().Stop(statichandle);
}
#endif

}  // namespace td
