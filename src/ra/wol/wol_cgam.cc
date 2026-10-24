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

//	Wol_CGam.cpp - Create game dialog.
//	ajw 09/9/98

#include <cstring>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "base/strings/format.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/sleep.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/gauge.h"
#include "game/ui/input.h"
#include "game/ui/text_button.h"
#include "ra/assets/installation.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/startup/conquer.h"
#include "ra/ui/bigcheck.h"
#include "ra/ui/dialog.h"
#include "ra/ui/message_dialog.h"
#include "ra/ui/seditdlg.h"
#include "ra/ui/statbtn.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wol_main.h"
#include "ra/wol/wolapiob.h"
#include "ra/wol/wolstrng.h"

namespace ra {

// extern char* LoadShpFile( const char* szShpFile );

//***********************************************************************************************
CREATEGAMEINFO WOL_CreateGame_Dialog(WolapiObject* pWO) {
  CREATEGAMEINFO cgiReturn{};
  cgiReturn.bCreateGame = false;
  cgiReturn.iPlayerMax = 2;
  cgiReturn.bTournament = false;
  cgiReturn.bPrivate = false;
  cgiReturn.GameKind = CREATEGAMEINFO::RAGAME;
  *cgiReturn.szPassword = 0;

  bool bEscapeDown = false;
  bool bReturnDown = false;

  /*
  **	Dialog & button dimensions
  */
  const int d_dialog_w = 300;  // dialog width
  const int d_dialog_h = 270;  // dialog height
  const int d_dialog_x = ((640 - d_dialog_w) / 2);
  const int d_dialog_y = ((400 - d_dialog_h) / 2);
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);  // coord of x-center

  const int d_margin = 14;  // margin width/height

  const int d_gaugeplayers_w = 140;
  const int d_gaugeplayers_h = 18;
  const int d_gaugeplayers_x = d_dialog_cx - (d_gaugeplayers_w / 2);
  const int d_gaugeplayers_y = d_dialog_y + d_margin + 42;

  const int d_checktourn_w = 150;
  const int d_checktourn_h = 18;
  const int d_checktourn_x = d_dialog_cx - (d_checktourn_w / 2);
  const int d_checktourn_y = d_gaugeplayers_y + d_gaugeplayers_h + 10;

  const int d_checkpriv_w = d_checktourn_w;
  const int d_checkpriv_h = 18;
  const int d_checkpriv_x = d_checktourn_x;
  const int d_checkpriv_y = d_checktourn_y + d_checktourn_h + 10;

  const int d_checkra_w = d_checktourn_w;
  const int d_checkra_h = 18;
  const int d_checkra_x = d_checktourn_x;
  const int d_checkra_y = d_checkpriv_y + d_checkpriv_h + 20;

  const int d_checkcs_w = d_checktourn_w;
  const int d_checkcs_h = 18;
  const int d_checkcs_x = d_checktourn_x;
  const int d_checkcs_y = d_checkra_y + d_checkra_h + 5;

  const int d_checkam_w = d_checktourn_w;
  const int d_checkam_h = 18;
  const int d_checkam_x = d_checktourn_x;
  const int d_checkam_y = d_checkcs_y + d_checkcs_h + 5;

  const int d_ok_w = 60;
  const int d_ok_h = 26;
  const int d_ok_x = d_dialog_x + (d_dialog_w / 3) - (d_ok_w / 2);
  const int d_ok_y = d_dialog_y + d_dialog_h - d_ok_h - d_margin;

  const int d_cancel_w = 80;
  const int d_cancel_x = d_dialog_x + ((d_dialog_w * 2) / 3) - (d_cancel_w / 2);
  const int d_cancel_y = d_ok_y;

  /*
  **	Button enumerations
  */
  constexpr int kButtonOk = 100;
  constexpr int kButtonCancel = 101;
  constexpr int kGaugePlayercount = 102;
  constexpr int kCheckTournament = 103;
  constexpr int kCheckPrivacy = 104;
  constexpr int kCheckRa = 105;
  constexpr int kCheckCs = 106;
  constexpr int kCheckAm = 107;

  /*
  **	Buttons
  */
  game::GadgetList commands;  // the button list

  game::TextButton OkBtn(kUiSkin, kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
                         base::Point{d_ok_x, d_ok_y}, d_ok_w);
  game::TextButton CancelBtn(kUiSkin, kButtonCancel, TXT_CANCEL, kButtonFont,
                             kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                             d_cancel_w);

  StaticButtonClass PlayerCountStatic(
      0, "               ", kTextFont, kTextFlags,
      base::Point{d_gaugeplayers_x, d_gaugeplayers_y - 16});
  game::Gauge PlayerCountGauge(kUiSkin, kGaugePlayercount,
                               base::Rect{d_gaugeplayers_x, d_gaugeplayers_y,
                                          d_gaugeplayers_w, d_gaugeplayers_h});

  if (pWO->bEgg8Player) {
    PlayerCountGauge.SetMaximum(6);
  } else {
    PlayerCountGauge.SetMaximum(2);
  }
  PlayerCountGauge.SetValue(cgiReturn.iPlayerMax - 2);

  BigCheckBoxClass TournamentCheck(kCheckTournament,
                                   base::Rect{d_checktourn_x, d_checktourn_y,
                                              d_checktourn_w, d_checktourn_h},
                                   TXT_WOL_CG_TOURNAMENT,
                                   FontType::k6PointGradient, TPF_NOSHADOW,
                                   cgiReturn.bTournament);

  BigCheckBoxClass PrivacyCheck(
      kCheckPrivacy,
      base::Rect{d_checkpriv_x, d_checkpriv_y, d_checkpriv_w, d_checkpriv_h},
      TXT_WOL_CG_PRIVACY, FontType::k6PointGradient, TPF_NOSHADOW,
      cgiReturn.bPrivate);

  BigCheckBoxClass RA_Check(
      kCheckRa, base::Rect{d_checkra_x, d_checkra_y, d_checkra_w, d_checkra_h},
      TXT_WOL_CG_RAGAME, FontType::k6PointGradient, TPF_NOSHADOW,
      cgiReturn.GameKind == CREATEGAMEINFO::RAGAME);
  BigCheckBoxClass CS_Check(
      kCheckCs, base::Rect{d_checkcs_x, d_checkcs_y, d_checkcs_w, d_checkcs_h},
      TXT_WOL_CG_CSGAME, FontType::k6PointGradient, TPF_NOSHADOW,
      cgiReturn.GameKind == CREATEGAMEINFO::CSGAME);
  BigCheckBoxClass AM_Check(
      kCheckAm, base::Rect{d_checkam_x, d_checkam_y, d_checkam_w, d_checkam_h},
      TXT_WOL_CG_AMGAME, FontType::k6PointGradient, TPF_NOSHADOW,
      cgiReturn.GameKind == CREATEGAMEINFO::AMGAME);

  if (!Is_Counterstrike_Installed()) {
    CS_Check.Disable();
  }

  if (!Is_Aftermath_Installed()) {
    AM_Check.Disable();
  }

  /*
  **	Initialize.
  */
  PixelView& view = TheScreen().visible_view();

  /*
  **	Create the button list.
  */
  commands.Add(OkBtn);
  commands.Add(CancelBtn);
  commands.Add(PlayerCountStatic);
  commands.Add(PlayerCountGauge);
  commands.Add(TournamentCheck);
  commands.Add(PrivacyCheck);
  commands.Add(RA_Check);
  commands.Add(CS_Check);
  commands.Add(AM_Check);

  PlayerCountStatic.Set_Text(
      base::FormatRuntime(TXT_WOL_CG_PLAYERS, cgiReturn.iPlayerMax).c_str());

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
    ServiceRealTime();

    /*
    **	Refresh display if needed.
    */
    if (display) {
      /*
      **	Display the dialog box.
      */
      game::TheMouse().Hide();
      Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
      Draw_Caption(view, TXT_WOL_CG_TITLE, d_dialog_x, d_dialog_y, d_dialog_w);
      //			Fancy_Text_Print( TXT_WOL_CG_PLAYERS,
      // d_gaugeplayers_x - 2*2, d_gaugeplayers_y,
      //								Get_Color_Scheme(),
      // TBLACK, kTpfText | TPF_RIGHT );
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
    if (engine::window::KeyBuffer::IsDown(engine::window::KN_ESC)) {
      bEscapeDown = true;
    } else if (bEscapeDown) {
      input = engine::window::ButtonKey(kButtonCancel);
      bEscapeDown = false;
    }
    if (engine::window::KeyBuffer::IsDown(engine::window::KN_RETURN)) {
      bReturnDown = true;
    } else if (bReturnDown) {
      input = engine::window::ButtonKey(kButtonOk);
      bReturnDown = false;
    }

    /*
    **	Process input.
    */

    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonOk):
        cgiReturn.bCreateGame = true;
        process = false;
        break;

      case engine::window::ButtonKey(kButtonCancel):
        process = false;
        break;

      case engine::window::ButtonKey(kGaugePlayercount):
        if (PlayerCountGauge.value() != 0 && cgiReturn.bTournament) {
          MessageDialog().Show(TXT_WOL_TOURNAMENTPLAYERLIMIT);
          PlayerCountGauge.SetValue(0);
          display = true;
        }
        cgiReturn.iPlayerMax = PlayerCountGauge.value() + 2;
        PlayerCountStatic.Set_Text(
            base::FormatRuntime(TXT_WOL_CG_PLAYERS, cgiReturn.iPlayerMax)
                .c_str());
        PlayerCountStatic.DrawIfNeeded(view);
        break;

      case engine::window::ButtonKey(kCheckTournament):
        cgiReturn.bTournament = TournamentCheck.is_on();
        if (cgiReturn.bTournament) {
          PlayerCountGauge.SetValue(0);
          //					PlayerCountGauge.Disable();
          cgiReturn.iPlayerMax = 2;
          PlayerCountStatic.Set_Text(
              base::FormatRuntime(TXT_WOL_CG_PLAYERS, cgiReturn.iPlayerMax)
                  .c_str());
          PlayerCountStatic.DrawIfNeeded(view);
        }
        //				else
        //					PlayerCountGauge.Enable();
        break;

      case engine::window::ButtonKey(kCheckPrivacy):
        cgiReturn.bPrivate = PrivacyCheck.is_on();
        break;

      case engine::window::ButtonKey(kCheckRa):
        if (RA_Check.is_on()) {
          //	Box was checked.
          CS_Check.TurnOff();
          AM_Check.TurnOff();
          cgiReturn.GameKind = CREATEGAMEINFO::RAGAME;
        } else {
          //	Box was unchecked. Has no effect.
          RA_Check.TurnOn();
        }
        break;
      case engine::window::ButtonKey(kCheckCs):
        if (CS_Check.is_on()) {
          //	Box was checked.
          RA_Check.TurnOff();
          AM_Check.TurnOff();
          cgiReturn.GameKind = CREATEGAMEINFO::CSGAME;
        } else {
          //	Box was unchecked. Has no effect.
          CS_Check.TurnOn();
        }
        break;
      case engine::window::ButtonKey(kCheckAm):
        if (AM_Check.is_on()) {
          //	Box was checked.
          RA_Check.TurnOff();
          CS_Check.TurnOff();
          cgiReturn.GameKind = CREATEGAMEINFO::AMGAME;
        } else {
          //	Box was unchecked. Has no effect.
          AM_Check.TurnOn();
        }
        break;

      default:
        break;
    }
  }

  if (cgiReturn.bCreateGame && cgiReturn.bPrivate) {
    //	Get a password for the channel.
                                 // call, for god's sake.
    SimpleEditDlgClass EditDlg(300, TXT_WOL_CREATEPRIVGAMETITLE,
                               TXT_WOL_PASSPROMPT, WOL_CHANKEY_LEN_MAX);
    pWO->bPump_In_Call_Back = true;
    if (std::string_view(EditDlg.Show()) == TextString(TXT_OK) &&
        *EditDlg.szEdit) {
      base::SafeCopy(cgiReturn.szPassword, EditDlg.szEdit);
    } else {
      cgiReturn.bCreateGame = false;  //	Cancel creation.
    }
    pWO->bPump_In_Call_Back = false;
  }

  return cgiReturn;
}

}  // namespace ra
