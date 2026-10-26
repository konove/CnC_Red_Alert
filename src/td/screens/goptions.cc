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

/* $Header:   F:\projects\c&c\vcs\code\goptions.cpv   2.17   16 Oct 1995
 * 16:50:26   JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : OPTIONS.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : June 8, 1994 *
 *                                                                                             *
 *                  Last Update : July 27, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * OptionsClass::Process -- Handles all the options graphic
 *interface.                       * Draw_Caption -- Draws a caption on a dialog
 *box.                                          *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/screens/goptions.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/file/game_file.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_color.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/gfx/text_window.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "td/ai/scenario.h"
#include "td/assets/palette.h"
#include "td/assets/palettes.h"
#include "td/assets/screen.h"
#include "td/assets/theme.h"
#include "td/core/defines.h"
#include "td/core/jshell.h"
#include "td/data/text.h"
#include "td/editor/mapedit.h"
#include "td/map/tab.h"
#include "td/map/world.h"
#include "td/net/event.h"
#include "td/net/mplayer.h"
#include "td/net/network.h"
#include "td/net/queue.h"
#include "td/net/session.h"
#include "td/screens/gamedlg.h"
#include "td/screens/loaddlg.h"
#include "td/startup/conquer.h"
#include "td/startup/game_state.h"
#include "td/startup/init.h"
#include "td/ui/confdlg.h"
#include "td/ui/dialog.h"
#include "td/ui/message_dialog.h"
#include "td/ui/ui_skin.h"

namespace td {

using enum engine::window::KeyNumber;

void GameOptionsClass::Adjust_Variables_For_Resolution() {
  const int factor = TheScreen().visible_view().width() == 320 ? 1 : 2;

  option_box_ = base::Rect::CenteredIn((216 + 8) * factor, 100 * factor,
                                       TheScreen().visible_view().width(),
                                       TheScreen().visible_view().height());
  ButtonWidth = 130 * factor;
  OButtonHeight = 9 * factor;
  CaptionYPos = 5 * factor;
  ButtonY = 21 * factor;
  Border1Len = 72 * factor;
  Border2Len = 16 * factor;
  ButtonResumeY = option_box_.height() - (15 * factor);
}
/***********************************************************************************************
 * OptionsClass::Process -- Handles all the options graphic interface. *
 *                                                                                             *
 *    This routine is the main control for the visual representation of the
 *options            * screen. It handles the visual overlay and the player
 *input.                              *
 *                                                                                             *
 * INPUT:      none *
 *                                                                                             *
 * OUTPUT:     none *
 *                                                                                             *
 * WARNINGS:      none *
 *                                                                                             *
 * HISTORY:     12/31/1994 MML : Created. * 06/23/1995 JLB : Handles restating
 *the mission objective.                                 * 07/27/1995 JLB :
 *Adjusts menu for multiplay mode.                                         *
 *=============================================================================================*/
// Not const: runs the dialog, which can load, save or quit the game.
// NOLINTNEXTLINE(readability-make-member-function-const)
void GameOptionsClass::Process() {
  static const struct {
    int ID;          // Button ID to use.
    int Text;        // Text number to use for this button.
    bool Multiplay;  // Allowed in multiplayer version?
  } _constants[] = {
      {kButtonLoad, TXT_LOAD_MISSION, false},
      {kButtonSave, TXT_SAVE_MISSION, false},
      {kButtonDelete, TXT_DELETE_MISSION, true},
      {kButtonGame, TXT_GAME_CONTROLS, true},
      {kButtonQuit, TXT_QUIT_MISSION, true},
      {kButtonResume, TXT_RESUME_MISSION, true},
      {kButtonRestate, TXT_RESTATE_MISSION, false},
  };

  /*
  **	Variables.
  */
  game::GadgetList buttons;
  // Own every gadget linked into `buttons`: the dialog's text buttons, then
  // the two catch-all click regions behind them.
  std::vector<std::unique_ptr<game::TextButton>> text_buttons;
  std::vector<std::unique_ptr<game::Gadget>> gadgets;
  int selection = 0;
  bool pressed = false;
  int curbutton = 6;
  int y = 0;
  game::TextButton*
      buttonsel[sizeof(_constants) / sizeof(base::At(_constants, 0))];

  PixelView& view = TheScreen().visible_view();

  /*
  **	Build the button list for all of the buttons for this dialog.
  */
  int maxwidth = 0;
  const int resfactor = TheScreen().visible_view().width() == 320 ? 1 : 2;

  for (int index = 0; index < std::ssize(_constants);
       index++) {
    int text = base::At(_constants, index).Text;
    base::At(buttonsel, index) = nullptr;

    if (TheSession().type() != GAME_NORMAL &&
        !base::At(_constants, index).Multiplay) {
      base::At(buttonsel, index) = nullptr;
      continue;
    }

    if (TheSession().type() != GAME_NORMAL && text == TXT_DELETE_MISSION) {
      text = TXT_RESIGN;
    }

    if (index < 5) {
      y = option_box_.y() + ButtonY + ((OButtonHeight + 2) * index);
    } else {
      y = option_box_.y() + ButtonResumeY;
    }

    game::TextButton* const g =
        text_buttons
            .emplace_back(std::make_unique<game::TextButton>(
                kUiSkin, static_cast<unsigned>(base::At(_constants, index).ID),
                text, FontType::k6PointGradient, TPF_NOSHADOW,
                base::Point{0, y}))
            .get();

    maxwidth = std::max(g->width(), maxwidth);
    buttons.Add(*g);

    base::At(buttonsel, index) = g;
  }

  base::At(buttonsel, curbutton - 1)->TurnOn();

  /*
  **	Force all button lengths to match the maximum length of the widest
  *button.
  */
  for (game::Gadget* const g : buttons.gadgets()) {
    g->set_width(std::max(maxwidth, 90 * resfactor));
    g->SetPosition(base::Point{
        option_box_.x() + ((option_box_.width() - g->width()) / 2), g->y()});
  }
#ifdef FRENCH
  buttonsel[kButtonResume - 1]->Width = 104 * resfactor;
#else
  base::At(buttonsel, kButtonResume - 1)->set_width(90 * resfactor);
#endif
  game::TextButton* const resume = base::At(buttonsel, kButtonResume - 1);
  resume->SetPosition(
      base::Point{option_box_.x() + (5 * resfactor), resume->y()});

  if (TheSession().type() == GAME_NORMAL) {
    game::TextButton* const restate = base::At(buttonsel, kButtonRestate - 1);
    restate->set_width(90 * resfactor);
    restate->SetPosition(
        base::Point{option_box_.right() - (restate->width() + (5 * resfactor)),
                    restate->y()});
  }

  /*
  **	This causes left mouse button clicking within the confines of the dialog
  *to *	be ignored if it wasn't recognized by any other button or slider.
  */
  buttons.Add(*gadgets.emplace_back(std::make_unique<game::Gadget>(
      option_box_, game::Gadget::InputFlags::kLeftPress)));

  /*
  **	This cause a right click anywhere or a left click outside the dialog
  *region *	to be equivalent to clicking on the return to game button.
  */
  buttons.Add(*gadgets.emplace_back(std::make_unique<game::Control>(
      kButtonResume,
      base::Rect{0, 0, TheScreen().visible_view().width(),
                 TheScreen().visible_view().height()},
      game::Gadget::InputFlags::kLeftPress |
          game::Gadget::InputFlags::kRightPress)));

  game::TheKeyboard().Clear();

  /*
  **	Main Processing Loop.
  */
  bool display = true;
  bool process = true;
  pressed = false;
  while (process) {

    /*
    **	Invoke game callback.
    */
    if (TheSession().type() == GAME_NORMAL) {
      Call_Back();
    } else {
      if (Main_Loop()) {
        process = false;
      }
    }

    /*
    **	Refresh display if needed.
    */
    if (display) {
      /*
      **	Redraw the map.
      */
      TheScreen().hidden_page().view().Clear();
      TheMap().Flag_To_Redraw(true);
      TheMap().Render();

      /*
      **	Reset up the window.  Window x-coords are in bytes not pixels.
      */
      Set_Window(static_cast<int>(WINDOW_EDITOR), option_box_.x(),
                 option_box_.y(), option_box_.width(), option_box_.height());
      game::TheMouse().Hide();

      /*
      **	Draw the background.
      */
      Window_Box(view, WINDOW_EDITOR,
                 BOXSTYLE_GREEN_BORDER);  // has border, raised up

      /*
      **	Draw the arrows border if requested.
      */
      Draw_Caption(view, TXT_OPTIONS, option_box_.x(), option_box_.y(),
                   option_box_.width());

      /*
      **	Display the version number at the bottom of the dialog box.
      */
#ifdef DEMO
      Version_Number();
      TextPrinter(view, {game::kGrey, game::kTransparentBlack,
                         FontType::k6Point, TPF_NOSHADOW | TPF_RIGHT})
          .Print(
              absl::StrFormat("DEMO%s", ScenarioName),
              {((WindowList[static_cast<int>(WINDOW_EDITOR)][kWindowX] +
                 WindowList[static_cast<int>(WINDOW_EDITOR)][kWindowWidth])
                << 3) -
                   3 * resfactor,
               WindowList[static_cast<int>(WINDOW_EDITOR)][kWindowY] +
                   WindowList[static_cast<int>(WINDOW_EDITOR)][kWindowHeight] -
                   ((TheSession().type() == GAME_NORMAL) ? (32 * resfactor)
                                                         : (24 * resfactor))});
#else
      TextPrinter(view, {game::kGrey, game::kTransparentBlack,
                         FontType::k6Point, TPF_NOSHADOW | TPF_RIGHT})
          .Print(
              absl::StrFormat("%s\rV.%d%s", TheWorld().scenario_name(),
                              Version_Number(), TheGameState().version_text()),
              {((base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
                          kWindowX) +
                 base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
                          kWindowWidth)) *
                8) -
                   (3 * resfactor),
               base::At(base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
                        kWindowY) +
                   base::At(
                       base::At(WindowList, static_cast<int>(WINDOW_EDITOR)),
                       kWindowHeight) -
                   (TheSession().type() == GAME_NORMAL ? 32 * resfactor
                                                       : 24 * resfactor)});
#endif

      buttons.DrawAll(view);
      TabClass::Hilite_Tab(view, 0);
      game::TheMouse().Show();
      display = false;
    }

    /*
    **	Get user input.
    */
    const engine::window::KeyNumber input = buttons.Input(view).key;

    /*
    **	Process Input.
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonRestate):
        selection = kButtonRestate;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonLoad):
        selection = kButtonLoad;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonSave):
        selection = kButtonSave;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonDelete):
        selection = kButtonDelete;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonQuit):
        selection = kButtonQuit;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonGame):
        selection = kButtonGame;
        pressed = true;
        break;

      case KN_ESC:
      case engine::window::ButtonKey(kButtonResume):
        selection = kButtonResume;
        pressed = true;
        break;

      case KN_UP:
        base::At(buttonsel, curbutton - 1)->TurnOff();
        base::At(buttonsel, curbutton - 1)->FlagToRedraw();
        curbutton--;
        if (TheSession().type() == GAME_NORMAL) {
          if (curbutton < kButtonLoad) {
            curbutton = kButtonCount - 1;
          }
        } else {
          if (curbutton < kButtonDelete) {
            curbutton = kButtonResume;
            //						curbutton =
            //(kButtonCount-1);
          }
        }
        base::At(buttonsel, curbutton - 1)->TurnOn();
        base::At(buttonsel, curbutton - 1)->FlagToRedraw();
        break;

      case KN_DOWN:
        base::At(buttonsel, curbutton - 1)->TurnOff();
        base::At(buttonsel, curbutton - 1)->FlagToRedraw();
        curbutton++;
        if (TheSession().type() == GAME_NORMAL) {
          if (curbutton >= kButtonCount) {
            curbutton = kButtonLoad;
          }
        } else {
          if (curbutton > kButtonResume) {
            curbutton = kButtonDelete;
          }
        }
        base::At(buttonsel, curbutton - 1)->TurnOn();
        base::At(buttonsel, curbutton - 1)->FlagToRedraw();
        break;

      case KN_RETURN:
        base::At(buttonsel, curbutton - 1)->ShowPressed();
        base::At(buttonsel, curbutton - 1)->DrawIfNeeded(view, true);
        selection = curbutton;
        pressed = true;
        break;

      default:
        break;
    }

    if (pressed) {
      base::At(buttonsel, curbutton - 1)->TurnOff();
      base::At(buttonsel, curbutton - 1)->FlagToRedraw();
      curbutton = selection;
      base::At(buttonsel, curbutton - 1)->TurnOn();
      base::At(buttonsel, curbutton - 1)->FlagToRedraw();

      switch (selection) {
        case kButtonRestate:
          display = true;
#ifdef JAPANESE
          if (!Restate_Mission(ScenarioName, TXT_VIDEO,
                               TXT_TAB_BUTTON_CONTROLS)) {
#else
          if (!Restate_Mission(TheWorld().scenario_name(), TXT_VIDEO,
                               TXT_OPTIONS)) {
#endif
            TheGameState().breakout_allowed() = true;
            char buffer[25];
            absl::SNPrintF(buffer, sizeof(buffer), "%s.VQA",
                           TheWorld().brief_movie());
            if (GameFileExists(buffer)) {
              Play_Movie(TheWorld().brief_movie());
            } else {
              Play_Movie(TheWorld().action_movie());
            }
            // BreakoutAllowed = false;
            ThePalettes().black_palette() =
                engine::gfx::Palette(engine::gfx::kNearBlackColor);
            Set_Palette(ThePalettes().black_palette());
            ThePalettes().black_palette() = engine::gfx::Palette();
            Set_Palette(ThePalettes().black_palette());
            TheMap().Flag_To_Redraw(true);
            TheTheme().Queue_Song(THEME_PICK_ANOTHER);
            process = false;
          }
          break;

        case kButtonLoad:
          display = true;
          if (LoadOptionsClass(LoadOptionsClass::LOAD).Process()) {
            process = false;
          }
          break;

        case kButtonSave:
          display = true;
          LoadOptionsClass(LoadOptionsClass::SAVE).Process();
          break;

        case kButtonDelete:
          display = true;
          if (TheSession().type() != GAME_NORMAL) {
            if (Surrender_Dialog()) {
              TheNetwork().out_list().Add(EventClass(EventClass::DESTRUCT));
            }
            process = false;
          } else {
            LoadOptionsClass(LoadOptionsClass::WWDELETE).Process();
          }
          break;

        case kButtonQuit:
          if (TheSession().type() == GAME_NORMAL) {
#ifdef JAPANESE
            switch (MessageDialog().Show(TXT_CONFIRM_EXIT, TXT_YES, TXT_NO,
                                         TXT_RESTART)) {
#else
            switch (MessageDialog().Show(TXT_CONFIRM_EXIT, TXT_ABORT,
                                         TXT_CANCEL, TXT_RESTART)) {
#endif
              case 2:
                display = true;
                break;

              case 0:
                process = false;
                Queue_Exit();
                break;

              case 1:
                TheGameState().player_restarts() = true;
                process = false;
                break;
              default:
                break;
            }
          } else {
            if (ConfirmationClass::Process(TXT_CONFIRM_EXIT)) {
              process = false;
              Queue_Exit();
            } else {
              display = true;
            }
          }
          break;

        case kButtonGame:
          display = true;
          GameControlsClass::Process();
          break;

        case kButtonResume:
          // Save_Settings();
          process = false;
          display = true;
          break;

        default:
          break;
      }

      pressed = false;
      base::At(buttonsel, curbutton - 1)->ShowRaised();
      // buttonsel[curbutton-1]->TurnOff();
      base::At(buttonsel, curbutton - 1)->TurnOn();
      base::At(buttonsel, curbutton - 1)->FlagToRedraw();
    }
  }

  /*
  **	Clean up and re-enter the game.
  */
  for (const auto& button : text_buttons) {
    button->ClearFocus();
  }
  for (const auto& gadget : gadgets) {
    gadget->ClearFocus();
  }
  text_buttons.clear();
  gadgets.clear();

  /*
  **	Redraw the map.
  */
  game::TheKeyboard().Clear();
  Call_Back();
  TheScreen().hidden_page().view().Clear();
  Call_Back();
  TheMap().Flag_To_Redraw(true);
  TheMap().Render();
}

/***********************************************************************************************
 * Draw_Caption -- Draws a caption on a dialog box. *
 *                                                                                             *
 *    This routine draws the caption text and any fancy filigree that the dialog
 *may require.  *
 *                                                                                             *
 * INPUT:   text  -- The text of the caption. This is the text number. *
 *                                                                                             *
 *          x,y   -- The dialog box X and Y pixel coordinate of the upper left
 *corner.         *
 *                                                                                             *
 *          w     -- The width of the dialog box (in pixels). *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/23/1995 JLB : Created. *
 *=============================================================================================*/
void Draw_Caption(PixelView& view, int text, int x, int y, int w) {
  OptionControlType option = OPTION_NONE;
  const int factor = TheScreen().visible_view().width() == 320 ? 1 : 2;

  /*
  **	Determine the filigree to use depending on the text of the caption.
  */
  switch (text) {
    case TXT_GAME_CONTROLS:
    case TXT_OPTIONS:
      option = OPTION_CONTROLS;
      break;

    case TXT_LOAD_MISSION:
    case TXT_SAVE_MISSION:
    case TXT_DELETE_MISSION:
      option = OPTION_DELETE;
      break;

    case TXT_NONE:
    case TXT_MODEM_SERIAL:
    case TXT_SELECT_MPLAYER_GAME:
    case TXT_SELECT_SERIAL_GAME:
      option = OPTION_DIALOG;
      break;

    case TXT_HOST_SERIAL_GAME:
    case TXT_JOIN_SERIAL_GAME:
      option = OPTION_SERIAL;
      break;

    case TXT_SETTINGS:
    case TXT_PHONE_LIST:
    case TXT_PHONE_LISTING:
      option = OPTION_PHONE;
      break;

    case TXT_JOIN_NETWORK_GAME:
      option = OPTION_JOIN_NETWORK;
      break;

    case TXT_NETGAME_SETUP:
      option = OPTION_NETWORK;
      break;

    case TXT_VISUAL_CONTROLS:
      option = OPTION_VISUAL;
      break;

    case TXT_SOUND_CONTROLS:
      option = OPTION_SOUND;
      break;

    default:
      option = OPTION_DIALOG;
      break;
  }

  /*
  **	Draw the filigree at the corners of the dialog.
  */
  if (option != OPTION_NONE) {
    CC_Draw_Shape(view, MixArchive::RetrieveData("OPTIONS.SHP"),
                  static_cast<int>(option), x + 12, y + 11, WINDOW_MAIN,
                  engine::gfx::ShapeFlags::kCentered);
    CC_Draw_Shape(view, MixArchive::RetrieveData("OPTIONS.SHP"),
                  static_cast<int>(option) + 1, x + w - 14, y + 11, WINDOW_MAIN,
                  engine::gfx::ShapeFlags::kCentered);
  }

  /*
  **	Draw the caption.
  */
  if (text != TXT_NONE) {
    TextPrinter(view,
                {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                 TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW})
        .Print(text, {(w / 2) + x, (5 * factor) + y});

    const FontStyle font =
        TextFontStyle(FontType::k6PointGradient,
                      TPF_CENTER | TPF_USE_GRAD_PAL | TPF_NOSHADOW);
    const int length = StringPixelWidth(font, Text_String(text));
    view.DrawLine(x + (w / 2) - (length / 2),
                  y + FontLineHeight(font) + (5 * factor),
                  x + (w / 2) + (length / 2),
                  y + FontLineHeight(font) + (5 * factor), kCcGreen);
  }
}

}  // namespace td
