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

//	Wol_Opt.cpp - WW online options dialog.
//	ajw 09/1/98

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/sleep.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/text_button.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/startup/conquer.h"
#include "ra/ui/bigcheck.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wol_main.h"
#include "ra/wol/wolapiob.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;
// #include "ra/wol/woldebug.h"

//***********************************************************************************************
bool WOL_Options_Dialog(WolapiObject* pWO, bool bCalledFromGame) {
  //	Returns true only if called from inside game, and the game ended on us
  // unexpectedly.
  bool bReturn = false;

  bool bEscapeDown = false;
  bool bReturnDown = false;

  bool bIgnoreReturnDown = false;
  if (engine::window::KeyBuffer::IsDown(KN_RETURN)) {
    //	The return key is already down, as we enter the dialog.
    //	Until it comes up again, ignore this fact, so that we don't act on a
    // return press that's not valid.
    bIgnoreReturnDown = true;
  }

  /*
  **	Dialog & button dimensions
  */
  const int d_list_w = config::kIsGerman ? 360 : 330;

  const int d_dialog_w = d_list_w + 80;  // dialog width
  const int d_dialog_h = 180;            // dialog height
  const int d_dialog_x = ((640 - d_dialog_w) / 2);
  const int d_dialog_y = ((400 - d_dialog_h) / 2);
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // coord of x-center

  const int d_margin = 14;  // margin width/height

  //	int d_list_w = 100 * 2;
  const int d_list_h = 14;
  const int d_list_x = d_dialog_cx - (d_list_w / 2);
  const int d_list_y = d_dialog_y + d_margin + 24;

  const int d_ok_w = 80;
  const int d_ok_h = 26;
  const int d_ok_x = d_dialog_cx - (d_ok_w / 2);
  const int d_ok_y = d_dialog_y + d_dialog_h - d_ok_h - d_margin;

  /*
  **	Button enumerations
  */
  constexpr int kButtonOk = 100;
  constexpr int kCheckFind = 101;
  constexpr int kCheckPage = 102;
  constexpr int kCheckLanguage = 103;
  constexpr int kCheckAllgames = 104;
  constexpr int kCheckRankam = 105;

  /*
  **	Buttons
  */
  game::GadgetList commands;  // the button list

  game::TextButton OkBtn(kUiSkin, kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
                         base::Point{d_ok_x, d_ok_y}, d_ok_w);

  BigCheckBoxClass FindCheck(kCheckFind,
                             base::Rect{d_list_x, d_list_y, d_list_w, d_list_h},
                             TXT_WOL_OPTFIND, FontType::k6PointGradient,
                             TPF_NOSHADOW, pWO->bFindEnabled);
  BigCheckBoxClass PageCheck(
      kCheckPage,
      base::Rect{d_list_x, d_list_y + d_list_h + 2, d_list_w, d_list_h},
      TXT_WOL_OPTPAGE, FontType::k6PointGradient, TPF_NOSHADOW,
      pWO->bPageEnabled);
  BigCheckBoxClass LanguageCheck(
      kCheckLanguage,
      base::Rect{d_list_x, d_list_y + (2 * (d_list_h + 2)), d_list_w, d_list_h},
      TXT_WOL_OPTLANGUAGE, FontType::k6PointGradient, TPF_NOSHADOW,
      pWO->bLangFilter);
  BigCheckBoxClass GamescopeCheck(
      kCheckAllgames,
      base::Rect{d_list_x, d_list_y + (3 * (d_list_h + 2)), d_list_w, d_list_h},
      TXT_WOL_OPTGAMESCOPE, FontType::k6PointGradient, TPF_NOSHADOW,
      !pWO->bAllGamesShown);
  BigCheckBoxClass RankAMCheck(
      kCheckRankam,
      base::Rect{d_list_x, d_list_y + (4 * (d_list_h + 2)), d_list_w, d_list_h},
      TXT_WOL_OPTRANKAM, FontType::k6PointGradient, TPF_NOSHADOW,
      !pWO->bShowRankRA);

  /*
  **	Initialize.
  */
  PixelView& view = TheScreen().visible_view();

  /*
  **	Create the button list.
  */
  commands.Add(OkBtn);
  commands.Add(FindCheck);
  commands.Add(PageCheck);
  commands.Add(LanguageCheck);
  commands.Add(GamescopeCheck);
  commands.Add(RankAMCheck);

  /*
  **	Main Processing Loop.
  */
  game::TheKeyboard().Clear();
  bool display = true;
  bool process = true;
  while (process) {
    /*
    **	Invoke game callback.
    */
    if (!bCalledFromGame) {
      ServiceRealTime();
    } else {
      if (RunFrame())  //	Game ended on us in the background.
      {
        process = false;
        bReturn = true;
      }
    }

    /*
    **	Refresh display if needed.
    */
    if (display) {
      /*
      **	Display the dialog box.
      */
      game::TheMouse().Hide();
      Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
      Draw_Caption(view, TXT_WOL_OPTTITLE, d_dialog_x, d_dialog_y, d_dialog_w);
      commands.FlagToRedraw();
      game::TheMouse().Show();
      display = false;
    }

    //	Force mouse visible, as some beta testers report unexplicable
    // disappearing cursors.
    game::TheMouse().ForceShow();
    //	Be nice to other apps.
    engine::platform::SleepMs(50);

    /*
    **	Get user input.
    */
    engine::window::KeyNumber input = commands.Input(view).key;

    //	My hack for triggering escape and return on key up instead of down...
    //	The problem that was occurring was that the calling dialog would act on
    // the key up, 	though this dialog handled the key down. ajw
    if (engine::window::KeyBuffer::IsDown(KN_ESC)) {
      bEscapeDown = true;
    } else if (bEscapeDown) {
      input = engine::window::ButtonKey(kButtonOk);
      bEscapeDown = false;
    }
    if (engine::window::KeyBuffer::IsDown(KN_RETURN)) {
      if (!bIgnoreReturnDown) {
        bReturnDown = true;
      }
    } else {
      bIgnoreReturnDown = false;
      if (bReturnDown) {
        input = engine::window::ButtonKey(kButtonOk);
        bReturnDown = false;
      }
    }

    /*
    **	Process input.
    */

    // An Esc that is not held any more acts at once: a tap over before it
    // was seen above, or the cancel WOL requests through
    // game::GadgetList::RequestCancel(). Like Esc, it closes the dialog as OK.
    if (input == KN_ESC && !engine::window::KeyBuffer::IsDown(KN_ESC)) {
      input = engine::window::ButtonKey(kButtonOk);
    }
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonOk):
        process = false;
        break;

      case engine::window::ButtonKey(kCheckFind):
      case engine::window::ButtonKey(kCheckPage):
      case engine::window::ButtonKey(kCheckLanguage):
      case engine::window::ButtonKey(kCheckAllgames):
        pWO->SetOptions(FindCheck.is_on(), PageCheck.is_on(),
                        LanguageCheck.is_on(), !GamescopeCheck.is_on());
        break;

      case engine::window::ButtonKey(kCheckRankam):
        pWO->bShowRankRA = !RankAMCheck.is_on();
        pWO->bMyRecordUpdated = true;
        pWO->bShowRankUpdated = true;
        break;

      default:
        break;
    }
  }
  return bReturn;
}

}  // namespace ra
