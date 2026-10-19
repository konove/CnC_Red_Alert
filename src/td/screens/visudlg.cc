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

/* $Header:   F:\projects\c&c\vcs\code\visudlg.cpv   2.17   16 Oct 1995 16:51:40
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : VISUDLG.CPP *
 *                                                                                             *
 *                   Programmer : Maria del Mar McCready Legg * Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : Jan 8, 1995 *
 *                                                                                             *
 *                  Last Update : June 18, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * VisualControlsClass::Process -- Process the visual control
 *dialog box.                    *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/screens/visudlg.h"

#include <iterator>

#include "base/array.h"
#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/net/session.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"
#include "td/ui/slider.h"
#include "td/ui/textbtn.h"

namespace td {

using enum engine::window::KeyNumber;

/***********************************************************************************************
 * VisualControlsClass::Process -- Process the visual control dialog box. *
 *                                                                                             *
 *    This routine displays and processes the visual controls dialog box. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/18/1995 JLB : Created. *
 *=============================================================================================*/
void VisualControlsClass::Process() {
  static const int _titles[4] = {TXT_BRIGHTNESS, TXT_COLOR, TXT_CONTRAST,
                                 TXT_TINT};

  constexpr int kNumOfButtons = 6;

  // Make them resolution independent
  const int option_width = kOptionWidth * 2;    // Width of dialog box.
  const int option_height = kOptionHeight * 2;  // Height of dialog box.
  const int option_x = kOptionX * 2;
  const int option_y = kOptionY * 2;
  const int text_y = kTextY * 2;
  const int slider_x = kSliderX * 2;
  const int slider_y = kSliderY * 2;
  const int slider_width = kSliderWidth * 2;  // Width of each control slider.
  const int slider_height =
      kSliderHeight * 2;  // Height of each control slider.
  const int slider_y_spacing =
      kSliderYSpacing * 2;            // Vertical spacing between sliders.
  const int button_y = kButtonY * 2;  // Options button y pos

  /*
  **	Variables.
  */
  int selection = 0;
  TextButtonClass* buttons[kNumOfButtons];
  SliderClass* buttonsliders[kNumOfButtons];

  PixelView& view = TheScreen().visible_view();

  /*
  **	Create Buttons.  Button coords are in pixels, but are window-relative.
  */
  TextButtonClass optionsbtn(kButtonOptions, TXT_GAME_CONTROLS,
                             FontType::k6PointGradient, TPF_NOSHADOW,
                             base::Point{0, button_y});

  TextButtonClass resetbtn(kButtonReset, TXT_RESET_MENU,
                           FontType::k6PointGradient, TPF_NOSHADOW,
                           base::Point{0, button_y});

  /*
  **	Centers options button.
  */
  optionsbtn.SetPosition(base::Point{
      option_x + (option_width - optionsbtn.width() - 30), optionsbtn.y()});
  resetbtn.SetPosition(base::Point{option_x + 30, resetbtn.y()});

  game::GadgetList gadgets;
  gadgets.Add(optionsbtn);
  gadgets.Add(resetbtn);

  /*
  **	Brightness (value) control.
  */
  SliderClass brightness(kButtonBrightness,
                         base::Rect{slider_x, slider_y + (slider_y_spacing * 0),
                                    slider_width, slider_height},
                         game::SliderStyle::kGauge);
  brightness.Set_Thumb_Size(40);
  brightness.Set_Value(TheOptions().Get_Brightness());
  gadgets.Add(brightness);

  /*
  **	Color (saturation) control.
  */
  SliderClass color(kButtonColor,
                    base::Rect{slider_x, slider_y + (slider_y_spacing * 1),
                               slider_width, slider_height},
                    game::SliderStyle::kGauge);
  color.Set_Thumb_Size(40);
  color.Set_Value(TheOptions().Get_Color());
  gadgets.Add(color);

  /*
  **	Contrast control.
  */
  SliderClass contrast(kButtonContrast,
                       base::Rect{slider_x, slider_y + (slider_y_spacing * 2),
                                  slider_width, slider_height},
                       game::SliderStyle::kGauge);
  contrast.Set_Thumb_Size(40);
  contrast.Set_Value(TheOptions().Get_Contrast());
  gadgets.Add(contrast);

  /*
  **	Tint (hue) control.
  */
  SliderClass tint(kButtonTint,
                   base::Rect{slider_x, slider_y + (slider_y_spacing * 3),
                              slider_width, slider_height},
                   game::SliderStyle::kGauge);
  tint.Set_Thumb_Size(40);
  tint.Set_Value(TheOptions().Get_Tint());
  gadgets.Add(tint);

  /*
  **	This causes left mouse button clicking within the confines of the dialog
  *to *	be ignored if it wasn't recognized by any other button or slider.
  */
  game::Gadget dialog(
      base::Rect{option_x, option_y, option_width, option_height},
      game::Gadget::InputFlags::kLeftPress);
  gadgets.Add(dialog);

  /*
  **	This causes a right click anywhere or a left click outside the dialog
  *region *	to be equivalent to clicking on the return to options dialog.
  */
  game::Control background(kButtonOptions,
                           base::Rect{0, 0, TheScreen().visible_view().width(),
                                      TheScreen().visible_view().height()},
                           game::Gadget::InputFlags::kLeftPress |
                               game::Gadget::InputFlags::kRightPress);
  gadgets.Add(background);

  int curbutton = 0;
  base::At(buttons, 0) = nullptr;
  base::At(buttons, 1) = nullptr;
  base::At(buttons, 2) = nullptr;
  base::At(buttons, 3) = nullptr;
  base::At(buttons, 4) = &resetbtn;
  base::At(buttons, 5) = &optionsbtn;

  base::At(buttonsliders, 0) = &brightness;
  base::At(buttonsliders, 1) = &color;
  base::At(buttonsliders, 2) = &contrast;
  base::At(buttonsliders, 3) = &tint;
  base::At(buttonsliders, 4) = nullptr;
  base::At(buttonsliders, 5) = nullptr;

  /*
  **	Main Processing Loop.
  */
  bool display = true;
  bool process = true;
  bool partial = true;
  bool pressed = false;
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
      game::TheMouse().Hide();
      Dialog_Box(view, option_x, option_y, option_width, option_height);
      Draw_Caption(view, TXT_VISUAL_CONTROLS, option_x, option_y, option_width);
      game::TheMouse().Show();
      display = false;
      partial = true;
    }

    /*
    **	If just the buttons and captions need to be redrawn, then do so now.
    */
    if (partial) {
      game::TheMouse().Hide();

      /*
      **	Draw the titles.
      */
      for (int i = 0; i < std::ssize(_titles); i++) {
        TextPrinter(
            view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                   TPF_RIGHT | TPF_NOSHADOW |
                       (curbutton == i ? TPF_BRIGHT_COLOR : TPF_USE_GRAD_PAL)})
            .Print(base::At(_titles, i),
                   {slider_x - 16, text_y + (i * slider_y_spacing)});
      }
      gadgets.DrawAll(view);
      game::TheMouse().Show();
      partial = false;
    }

    /*
    **	Get and process player input.
    */
    const engine::window::KeyNumber input = gadgets.Input(view).key;
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonBrightness):
        TheOptions().Set_Brightness(brightness.Get_Value());
        break;

      case engine::window::ButtonKey(kButtonColor):
        TheOptions().Set_Color(color.Get_Value());
        break;

      case engine::window::ButtonKey(kButtonContrast):
        TheOptions().Set_Contrast(contrast.Get_Value());
        break;

      case engine::window::ButtonKey(kButtonTint):
        TheOptions().Set_Tint(tint.Get_Value());
        break;

      case engine::window::ButtonKey(kButtonReset):
        selection = kButtonReset;
        pressed = true;
        break;

      case KN_ESC:
      case engine::window::ButtonKey(kButtonOptions):
        selection = kButtonOptions;
        pressed = true;
        break;

      case KN_LEFT:
        if (curbutton <= kButtonTint - kButtonBase) {
          base::At(buttonsliders, curbutton)->Bump(true);
          switch (curbutton) {
            case kButtonBrightness - kButtonBase:
              TheOptions().Set_Brightness(brightness.Get_Value());
              break;

            case kButtonColor - kButtonBase:
              TheOptions().Set_Color(color.Get_Value());
              break;

            case kButtonContrast - kButtonBase:
              TheOptions().Set_Contrast(contrast.Get_Value());
              break;

            case kButtonTint - kButtonBase:
              TheOptions().Set_Tint(tint.Get_Value());
              break;
            default:
              break;
          }
        } else {
          base::At(buttons, curbutton)->Turn_Off();
          base::At(buttons, curbutton)->FlagToRedraw();

          curbutton--;
          if (curbutton < kButtonReset - kButtonBase) {
            curbutton = kButtonOptions - kButtonBase;
          }

          base::At(buttons, curbutton)->Turn_On();
          base::At(buttons, curbutton)->FlagToRedraw();
        }
        break;

      case KN_RIGHT:
        if (curbutton <= kButtonTint - kButtonBase) {
          base::At(buttonsliders, curbutton)->Bump(false);
          switch (curbutton) {
            case kButtonBrightness - kButtonBase:
              TheOptions().Set_Brightness(brightness.Get_Value());
              break;

            case kButtonColor - kButtonBase:
              TheOptions().Set_Color(color.Get_Value());
              break;

            case kButtonContrast - kButtonBase:
              TheOptions().Set_Contrast(contrast.Get_Value());
              break;

            case kButtonTint - kButtonBase:
              TheOptions().Set_Tint(tint.Get_Value());
              break;
            default:
              break;
          }
        } else {
          base::At(buttons, curbutton)->Turn_Off();
          base::At(buttons, curbutton)->FlagToRedraw();

          curbutton++;
          if (curbutton > kButtonOptions - kButtonBase) {
            curbutton = kButtonReset - kButtonBase;
          }

          base::At(buttons, curbutton)->Turn_On();
          base::At(buttons, curbutton)->FlagToRedraw();
        }
        break;

      case KN_UP:
        if (curbutton <= kButtonTint - kButtonBase) {
          partial = true;
        } else {
          base::At(buttons, curbutton)->Turn_Off();
          base::At(buttons, curbutton)->FlagToRedraw();
        }

        curbutton--;
        if (curbutton == kButtonReset - kButtonBase) {
          curbutton--;
        }

        if (curbutton < 0) {
          curbutton = kButtonReset - kButtonBase;
        }

        if (curbutton <= kButtonTint - kButtonBase) {
          partial = true;
        } else {
          base::At(buttons, curbutton)->Turn_On();
          base::At(buttons, curbutton)->FlagToRedraw();
        }
        break;

      case KN_DOWN:
        if (curbutton <= kButtonTint - kButtonBase) {
          partial = true;
        } else {
          base::At(buttons, curbutton)->Turn_Off();
          base::At(buttons, curbutton)->FlagToRedraw();
        }

        curbutton++;
        if (curbutton > kButtonReset - kButtonBase) {
          curbutton = 0;
        }

        if (curbutton <= kButtonTint - kButtonBase) {
          partial = true;
        } else {
          base::At(buttons, curbutton)->Turn_On();
          base::At(buttons, curbutton)->FlagToRedraw();
        }
        break;

      case KN_RETURN:
        selection = curbutton + kButtonBrightness;
        pressed = true;
        break;

      default:
        break;
    }

    if (pressed) {
      switch (selection) {
        case kButtonReset:
          brightness.Set_Value(128);
          contrast.Set_Value(128);
          color.Set_Value(128);
          tint.Set_Value(128);

          TheOptions().Set_Brightness(128);
          TheOptions().Set_Contrast(128);
          TheOptions().Set_Color(128);
          TheOptions().Set_Tint(128);
          break;

        case kButtonOptions:
          process = false;
          break;
        default:
          break;
      }

      pressed = false;
    }
  }
}

}  // namespace td
