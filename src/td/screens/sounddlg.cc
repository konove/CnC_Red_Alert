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

/* $Header:   F:\projects\c&c\vcs\code\sounddlg.cpv   2.17   16 Oct 1995
 * 16:51:32   JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : SOUNDDLG.CPP *
 *                                                                                             *
 *                   Programmer : Maria del Mar McCready-Legg, Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : Jan 8, 1995 *
 *                                                                                             *
 *                  Last Update : Jan 18, 1995   [MML] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * SoundControlsClass::Process -- Handles all the options graphic
 *interface.                 *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/screens/sounddlg.h"

#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/strings/str_format.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/shape_button.h"
#include "game/ui/slider.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "game/ui/widget_skin.h"
#include "td/assets/screen.h"
#include "td/assets/theme.h"
#include "td/core/defines.h"
#include "td/net/session.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"
#include "td/ui/ui_skin.h"

namespace td {

// The score list: each line is a track, with its theme kept alongside the
// text.
class MusicListClass : public game::ListBox {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  MusicListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                 int id, const base::Rect& region)
      : game::ListBox(skin, id, region, FontType::k6PointGradient, TPF_NOSHADOW,
                      Hires_Retrieve("BTN-UP.SHP"),
                      Hires_Retrieve("BTN-DN.SHP")) {}
  ~MusicListClass() override = default;
  MusicListClass(const MusicListClass&) = delete;
  MusicListClass& operator=(const MusicListClass&) = delete;
  MusicListClass(MusicListClass&&) = delete;
  MusicListClass& operator=(MusicListClass&&) = delete;

  // Appends a line for `theme`, returning its index.
  int Add_Track(ThemeType theme, const char* text) {
    Themes.push_back(theme);
    return game::ListBox::AddItem(text);
  }
  // The selected line's theme, or THEME_NONE when the list is empty.
  [[nodiscard]] ThemeType Current_Theme() const {
    return Count() > 0 ? Themes.at(base::ToSize(selected_index())) : THEME_NONE;
  }
  void RemoveItem(int index) override {
    if (index >= 0 && index < Count()) {
      Themes.erase(Themes.begin() + index);
      game::ListBox::RemoveItem(index);
    }
  }

 protected:
  void DrawItem(PixelView& view, int index, int x, int y, int width,
                bool selected) override;

 private:
  // One per item, parallel to List.
  std::vector<ThemeType> Themes;
};

int SoundControlsClass::Init() {
  const int factor = TheScreen().visible_view().width() == 320 ? 1 : 2;
  option_box_ = base::Rect::CenteredIn(292 * factor, 146 * factor,
                                       TheScreen().visible_view().width(),
                                       TheScreen().visible_view().height());

  Listbox_X = 1 * factor;
  Listbox_Y = 54 * factor;
  Listbox_W = 290 * factor;
  Listbox_H = 73 * factor;

  Button_Width = 85 * factor;
  Button_X = option_box_.width() - (Button_Width + (7 * factor));
  Button_Y = 130 * factor;

  Stop_X = 5 * factor;
  Stop_Y = 129 * factor;

  Play_X = 23 * factor;
  Play_Y = 129 * factor;

  OnOff_Width = 25 * factor;
#ifdef GERMAN
  Shuffle_X = 79 * factor;
#else
  Shuffle_X = 91 * factor;
#endif

  Shuffle_Y = 130 * factor;

  Repeat_X = 166 * factor;
  Repeat_Y = 130 * factor;

  MSlider_X = 147 * factor;
  MSlider_Y = 28 * factor;
  MSlider_W = 108 * factor;
  MSlider_Height = 5 * factor;

  FXSlider_X = 147 * factor;
  FXSlider_Y = 40 * factor;
  FXSlider_W = 108 * factor;
  FXSlider_Height = 5 * factor;
  return factor;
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
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY:    12/31/1994 MML : Created. *
 *=============================================================================================*/
void SoundControlsClass::Process() {
  //	ThemeType theme;

  const int factor = TheScreen().visible_view().width() == 320 ? 1 : 2;

  Init();
  /*
  **	List box that holds the score text strings.
  */
  MusicListClass listbox(
      kUiSkin, 0,
      base::Rect{option_box_.x() + Listbox_X, option_box_.y() + Listbox_Y,
                 Listbox_W, Listbox_H});

  /*
  **	Return to options menu button.
  */
  game::TextButton returnto(kUiSkin, kButtonOptions, TXT_OPTIONS_MENU,
                            FontType::k6PointGradient, TPF_NOSHADOW,
#ifdef FRENCH
                            base::Point{option_box_.x() + Button_X - 8 * 2,
                                        option_box_.y() + Button_Y},
                            Button_Width + 11 * 2);
#else
                            base::Point{option_box_.x() + Button_X,
                                        option_box_.y() + Button_Y},
                            Button_Width);
#endif

  /*
  **	Stop playing button.
  */
  char filename[30];
  if (factor == 1) {
    base::SafeCopy(filename, "BTN-ST.SHP");
  } else {
    base::SafeCopy(filename, "BTN-STH.SHP");
  }
  game::ShapeButton stopbtn(
      kUiSkin, kButtonStop, MixArchive::RetrieveData(filename),
      base::Point{option_box_.x() + Stop_X, option_box_.y() + Stop_Y});

  /*
  **	Start playing button.
  */
  if (factor == 1) {
    base::SafeCopy(filename, "BTN-PL.SHP");
  } else {
    base::SafeCopy(filename, "BTN-PLH.SHP");
  }

  game::ShapeButton playbtn(
      kUiSkin, kButtonPlay, MixArchive::RetrieveData(filename),
      base::Point{option_box_.x() + Play_X, option_box_.y() + Play_Y});

  /*
  **	Shuffle control.
  */
  game::TextButton shufflebtn(
      kUiSkin, kButtonShuffle, TXT_OFF, FontType::k6PointGradient, TPF_NOSHADOW,
      base::Point{option_box_.x() + Shuffle_X, option_box_.y() + Shuffle_Y},
      OnOff_Width);

  /*
  **	Repeat control.
  */
  game::TextButton repeatbtn(
      kUiSkin, kButtonRepeat, TXT_OFF, FontType::k6PointGradient, TPF_NOSHADOW,
      base::Point{option_box_.x() + Repeat_X, option_box_.y() + Repeat_Y},
      OnOff_Width);

  /*
  **	Music volume slider.
  */
  game::Slider music(
      kUiSkin, kSliderMusic,
      base::Rect{option_box_.x() + MSlider_X, option_box_.y() + MSlider_Y,
                 MSlider_W, MSlider_Height});

  /*
  **	Sound volume slider.
  */
  game::Slider sound(
      kUiSkin, kSliderSound,
      base::Rect{option_box_.x() + FXSlider_X, option_box_.y() + FXSlider_Y,
                 FXSlider_W, FXSlider_Height});

  /*
  **	Causes left mouse clicks inside the dialog area, but not on any
  **	particular button, to be ignored.
  */
  game::Gadget area(option_box_, game::Gadget::InputFlags::kLeftPress);

  /*
  **	Causes right clicks anywhere or left clicks outside of the dialog
  **	box area to be the same a clicking the return to game options button.
  */
  game::Control ctrl(kButtonOptions,
                     base::Rect{0, 0, TheScreen().visible_view().width(),
                                TheScreen().visible_view().height()},
                     game::Gadget::InputFlags::kRightPress |
                         game::Gadget::InputFlags::kLeftPress);

  /*
  **	The repeat and shuffle buttons are of the toggle type. They toggle
  **	between saying "on" and "off".
  */
  shufflebtn.set_toggles(true);
  if (TheOptions().IsScoreShuffle) {
    shufflebtn.TurnOn();
  } else {
    shufflebtn.TurnOff();
  }
  shufflebtn.SetText(shufflebtn.is_on() ? TXT_ON : TXT_OFF);

  repeatbtn.set_toggles(true);
  if (TheOptions().IsScoreRepeat) {
    repeatbtn.TurnOn();
  } else {
    repeatbtn.TurnOff();
  }
  repeatbtn.SetText(repeatbtn.is_on() ? TXT_ON : TXT_OFF);

  // Set the initial values of the sliders. A slider's value stops one thumb
  // size short of its maximum, so the maximum leaves room for the thumb past
  // full volume, which is 255.
  constexpr int kFullVolume = 255;
  constexpr int kVolumeThumbSize = 16;
  music.SetMaximum(kFullVolume + kVolumeThumbSize);
  music.SetThumbSize(kVolumeThumbSize);
  music.SetValue(TheOptions().ScoreVolume);
  sound.SetMaximum(kFullVolume + kVolumeThumbSize);
  sound.SetThumbSize(kVolumeThumbSize);
  sound.SetValue(TheOptions().Volume);

  /*
  **	Set up the window.  Window x-coords are in bytes not pixels.
  */
  PixelView& view = TheScreen().visible_view();

  /*
  **	Create Buttons.
  */
  game::GadgetList gadgets;
  gadgets.Add(returnto);
  gadgets.Add(listbox);
  gadgets.Add(stopbtn);
  gadgets.Add(playbtn);
  gadgets.Add(shufflebtn);
  gadgets.Add(repeatbtn);
  gadgets.Add(music);
  gadgets.Add(sound);
  gadgets.Add(area);
  gadgets.Add(ctrl);

  /*
  **	Add all the themes to the list box. The list box entries are constructed
  **	and then stored into allocated EMS memory blocks.
  */
  for (ThemeType index = THEME_AIRSTRIKE;
       static_cast<int>(index) < ThemeClass::Max_Themes(); index++) {
    if (ThemeClass::Is_Allowed(index)) {
      char buffer[100];
      const int length = ThemeClass::Track_Length(index);
      const char* fullname = ThemeClass::Full_Name(index);

      absl::SNPrintF(buffer, sizeof(buffer), "Track %d\t%d:%02d\t%s",
                     listbox.Count() + 1, length / 60, length % 60, fullname);
      listbox.Add_Track(index, buffer);

      if (TheTheme().What_Is_Playing() == index) {
        listbox.SelectItem(listbox.Count() - 1);
      }
    }
  }
  static const int _tabs[] = {55 * factor, 72 * factor, 90 * factor};
  listbox.set_tabs(_tabs);

  /*
  **	Main Processing Loop.
  */
  bool display = true;
  bool process = true;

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

      /*
      **	Draw the background.
      */
      Dialog_Box(view, option_box_.x(), option_box_.y(), option_box_.width(),
                 option_box_.height());

      Draw_Caption(view, TXT_SOUND_CONTROLS, option_box_.x(), option_box_.y(),
                   option_box_.width());

      /*
      ** Draw the Music, Speech & Sound titles.
      */
      const TextPrinter right_label(
          view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
                 TPF_USE_GRAD_PAL | TPF_NOSHADOW | TPF_RIGHT});
      right_label.Print(TXT_MUSIC_VOLUME, {option_box_.x() + MSlider_X - 5,
                                           option_box_.y() + MSlider_Y - 2});
      right_label.Print(TXT_SOUND_VOLUME, {option_box_.x() + FXSlider_X - 5,
                                           option_box_.y() + FXSlider_Y - 2});

      right_label.Print(TXT_SHUFFLE, {option_box_.x() + Shuffle_X - 5,
                                      option_box_.y() + Shuffle_Y + 1});
      right_label.Print(TXT_REPEAT, {option_box_.x() + Repeat_X - 5,
                                     option_box_.y() + Repeat_Y + 1});

      gadgets.DrawAll(view);
      game::TheMouse().Show();
      display = false;
    }

    /*
    **	Get user input.
    */
    const engine::window::KeyNumber input = gadgets.Input(view).key;

    /*
    **	Process Input.
    */
    switch (static_cast<int>(input)) {
      case engine::window::KN_ESC:
      case engine::window::ButtonKey(kButtonOptions):
        process = false;
        break;

      /*
      **	Control music volume.
      */
      case engine::window::ButtonKey(kSliderMusic):
        TheOptions().Set_Score_Volume(music.value());
        break;

      /*
      **	Control sound volume.
      */
      case engine::window::ButtonKey(kSliderSound):
        TheOptions().Set_Sound_Volume(sound.value(), true);
        break;

      case engine::window::ButtonKey(kButtonListbox):
        break;

      /*
      **	Stop all themes from playing.
      */
      case engine::window::ButtonKey(kButtonStop):
        TheTheme().Queue_Song(THEME_NONE);
        break;

      /*
      **	Start the currently selected theme to play.
      */
      case engine::window::KN_SPACE:
      case engine::window::ButtonKey(kButtonPlay):
        if (listbox.Count()) {
          TheTheme().Queue_Song(listbox.Current_Theme());
        }
        break;

      /*
      **	Toggle the shuffle button.
      */
      case engine::window::ButtonKey(kButtonShuffle):
        shufflebtn.SetText(shufflebtn.is_on() ? TXT_ON : TXT_OFF);
        TheOptions().Set_Shuffle(shufflebtn.is_on());
        break;

      /*
      **	Toggle the repeat button.
      */
      case engine::window::ButtonKey(kButtonRepeat):
        repeatbtn.SetText(repeatbtn.is_on() ? TXT_ON : TXT_OFF);
        TheOptions().Set_Repeat(repeatbtn.is_on());
        break;
      default:
        break;
    }
  }

  /*
  **	If the score volume was turned all the way down, then actually
  **	stop the scores from being played.
  */
  if (!TheOptions().ScoreVolume) {
    TheTheme().Stop();
  }

  /*
  ** Save them settings - you know it makes sense
  */
  TheOptions().Save_Settings();  // save new value

  /*
  **	Free the items from the list box.
  */
}

void MusicListClass::DrawItem(PixelView& view, int index, int x, int y,
                              int width, bool selected) {
  if (font() == FontType::k6PointGradient) {
    TextPrintType flags = print_flags();

    if (selected) {
      flags = flags | TPF_BRIGHT_COLOR;
      view.FillRect(base::Rect{x, y, width, line_height()}, kCcGreenShadow);
    } else {
      if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
        flags = flags | TPF_MEDIUM_COLOR;
      }
    }

    TextPrinter(
        view, {kCcGreen, game::kTransparentBlack, font().As<FontType>(), flags})
        .PrintClipped(Item(index), {x, y}, width, tabs());

  } else {
    TextPrinter(view,
                {selected ? game::kBlue : game::kWhite, game::kTransparentBlack,
                 font().As<FontType>(), print_flags()})
        .PrintClipped(Item(index), {x, y}, width, tabs());
  }
}

}  // namespace td
