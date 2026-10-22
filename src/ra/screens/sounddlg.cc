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

/* $Header: /CounterStrike/SOUNDDLG.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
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
 *                  Last Update : September 22, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * MusicListClass::DrawItem -- Draw the score line in a list box.
 ** SoundControlsClass::Process -- Handles all the options graphic interface. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/screens/sounddlg.h"

#include <cstdio>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/strings/str_format.h"
#include "base/fixed.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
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
#include "magic_enum/magic_enum.hpp"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/theme.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/net/session.h"
#include "ra/screens/goptions.h"
#include "ra/startup/conquer.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"

namespace ra {

// The score list: each line is a track, with its theme kept alongside the
// text.
class MusicListClass : public game::ListBox {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  MusicListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                 int id, const base::Rect& region)
      : game::ListBox(skin, id, region, FontType::k6PointGradient, TPF_NOSHADOW,
                      MixArchive::RetrieveData("BTN-UP.SHP"),
                      MixArchive::RetrieveData("BTN-DN.SHP")) {}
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

/***********************************************************************************************
 * SoundControlsClass::Process -- Handles all the options graphic interface. *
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
  /*
  ** Adjust dialog controls for resolution
  */
  const int option_width = kOptionWidth * 2;
  const int option_height = kOptionHeight * 2;

  const int option_x = kOptionX * 2;
  const int option_y = kOptionY * 2;

  const int listbox_x = kListboxX * 2;
  const int listbox_y = kListboxY * 2;
  const int listbox_w = kListboxW * 2;
  const int listbox_h = (kListboxH * 2) + 2;

  const int button_width = kButtonWidth * 2;
  const int button_x = kButtonX * 2;
  const int button_y = kButtonY * 2;

  const int stop_x = kStopX * 2;
  const int stop_y = kStopY * 2;

  const int play_x = kPlayX * 2;
  const int play_y = kPlayY * 2;

  const int onoff_width = kOnoffWidth * 2;
  const int shuffle_x = kShuffleX * 2;
  const int shuffle_y = kShuffleY * 2;
  const int repeat_x = kRepeatX * 2;
  const int repeat_y = kRepeatY * 2;

  const int mslider_x = kMsliderX * 2;
  const int mslider_y = kMsliderY * 2;
  const int mslider_w = kMsliderW * 2;
  const int mslider_height = kMsliderHeight * 2;

  const int fxslider_x = kFxsliderX * 2;
  const int fxslider_y = kFxsliderY * 2;
  const int fxslider_w = kFxsliderW * 2;
  const int fxslider_height = kFxsliderHeight * 2;

  RemapControlType* scheme = Get_Color_Scheme();
  //	ThemeType theme;

  /*
  **	List box that holds the score text strings.
  */
  MusicListClass listbox(kUiSkin, 0,
                         base::Rect{option_x + listbox_x, option_y + listbox_y,
                                    listbox_w, listbox_h});

  /*
  **	Return to options menu button.
  */
  game::TextButton returnto(
      kUiSkin, kButtonOptions, TXT_OK, kButtonFont, kButtonFlags,
      base::Point{option_x + button_x, option_y + button_y}, button_width);
  //	TextButton returnto(kButtonOptions, TXT_OPTIONS_MENU, kTpfButton,

  /*
  **	Stop playing button.
  */
  game::ShapeButton stopbtn(kUiSkin, kButtonStop,
                            MixArchive::RetrieveData("BTN-ST.SHP"),
                            base::Point{option_x + stop_x, option_y + stop_y});

  /*
  **	Start playing button.
  */
  game::ShapeButton playbtn(kUiSkin, kButtonPlay,
                            MixArchive::RetrieveData("BTN-PL.SHP"),
                            base::Point{option_x + play_x, option_y + play_y});

  /*
  **	Shuffle control.
  */
  game::TextButton shufflebtn(
      kUiSkin, kButtonShuffle, TXT_OFF, kButtonFont, kButtonFlags,
      base::Point{option_x + shuffle_x, option_y + shuffle_y}, onoff_width);
  //	TextButton shufflebtn(kButtonShuffle, TXT_OFF, kTpfButton,
  // option_x+shuffle_x, option_y+shuffle_y, kOnoffWidth);

  /*
  **	Repeat control.
  */
  game::TextButton repeatbtn(
      kUiSkin, kButtonRepeat, TXT_OFF, kButtonFont, kButtonFlags,
      base::Point{option_x + repeat_x, option_y + repeat_y}, onoff_width);

  /*
  **	Music volume slider.
  */
  game::Slider music(kUiSkin, kSliderMusic,
                     base::Rect{option_x + mslider_x, option_y + mslider_y,
                                mslider_w, mslider_height});

  /*
  **	Sound volume slider.
  */
  game::Slider sound(kUiSkin, kSliderSound,
                     base::Rect{option_x + fxslider_x, option_y + fxslider_y,
                                fxslider_w, fxslider_height});

  /*
  **	Causes left mouse clicks inside the dialog area, but not on any
  **	particular button, to be ignored.
  */
  game::Gadget area(base::Rect{option_x, option_y, option_width, option_height},
                    game::Gadget::InputFlags::kLeftPress);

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
  // full volume, a Fixed of 1 in 256ths.
  constexpr int kFullVolume = 256;
  constexpr int kVolumeThumbSize = 16;
  music.SetMaximum(kFullVolume + kVolumeThumbSize);
  music.SetThumbSize(kVolumeThumbSize);
  music.SetValue(TheOptions().ScoreVolume * kFullVolume);
  sound.SetMaximum(kFullVolume + kVolumeThumbSize);
  sound.SetThumbSize(kVolumeThumbSize);
  sound.SetValue(TheOptions().Volume * kFullVolume);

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
  for (const ThemeType index : magic_enum::enum_values<ThemeType>()) {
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
  static const int _tabs[] = {55 * 2, 144, 180};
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
    if (TheSession().Type == GAME_NORMAL ||
        TheSession().Type == GAME_SKIRMISH) {
      ServiceRealTime();
    } else {
      if (RunFrame()) {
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
      Dialog_Box(option_x, option_y, option_width, option_height);

      Draw_Caption(view, TXT_SOUND_CONTROLS, option_x, option_y, option_width);

      /*
      ** Draw the Music, Speech & Sound titles.
      */
      const TextPrinter right_label(view, {scheme, game::kTransparentBlack,
                                           kTextFont, kTextFlags | TPF_RIGHT});
      right_label.Print(TXT_MUSIC_VOLUME,
                        {option_x + mslider_x - 10, option_y + mslider_y - 4});
      right_label.Print(TXT_SOUND_VOLUME, {option_x + fxslider_x - 10,
                                           option_y + fxslider_y - 4});

      right_label.Print(TXT_SHUFFLE, {option_x + shuffle_x - 10 +
                                          (config::kIsEnglish ? 0 : 4),
                                      option_y + shuffle_y + 2});
      right_label.Print(TXT_REPEAT,
                        {option_x + repeat_x - 10, option_y + repeat_y + 2});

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
        TheOptions().Set_Score_Volume(Fixed(music.value(), kFullVolume), true);
        if (TheSession().Type != GAME_NORMAL) {
          TheOptions().MultiScoreVolume = TheOptions().ScoreVolume;
        }
        break;

      /*
      **	Control sound volume.
      */
      case engine::window::ButtonKey(kSliderSound):
        TheOptions().Set_Sound_Volume(Fixed(sound.value(), kFullVolume), true);
        break;

      case engine::window::ButtonKey(kButtonListbox):
        break;

      /*
      **	Stop all themes from playing.
      */
      case engine::window::ButtonKey(kButtonStop):
        TheTheme().Stop();
        TheTheme().Queue_Song(THEME_QUIET);
        //				Theme.Queue_Song(THEME_NONE);
        break;

      /*
      **	Start the currently selected theme to play.
      */
      case engine::window::KN_SPACE:
      case engine::window::ButtonKey(kButtonPlay):
        TheTheme().Queue_Song(listbox.Current_Theme());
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
  if (TheOptions().ScoreVolume == 0) {
    TheTheme().Stop();
  }

  /*
  **	Free the items from the list box.
  */
}

/***********************************************************************************************
 * MusicListClass::DrawItem -- Draw the score line in a list box. *
 *                                                                                             *
 *    This routine will display the score line in a list box. It overrides the
 *list box        * handler for line drawing. *
 *                                                                                             *
 * INPUT:   index    -- The index within the list box that is being drawn. *
 *                                                                                             *
 *          x,y      -- The pixel coordinates of the upper left position of the
 *line.          *
 *                                                                                             *
 *          width    -- The width of the line that drawing is allowed to use. *
 *                                                                                             *
 *          selected-- Is the current line selected? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/22/1995 JLB : Created. *
 *=============================================================================================*/
void MusicListClass::DrawItem(PixelView& view, int index, int x, int y,
                              int width, bool selected) {
  RemapControlType* scheme = Get_Color_Scheme();

  if (font() == FontType::k6PointGradient) {
    TextPrintType flags = print_flags();

    if (selected) {
      flags = flags | TPF_BRIGHT_COLOR;
      view.FillRect(base::Rect{x, y, width, line_height()},
                    Get_Color_Scheme()->Shadow);
    } else {
      if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
        flags = flags | TPF_MEDIUM_COLOR;
      }
    }

    TextPrinter(view,
                {scheme, game::kTransparentBlack, font().As<FontType>(), flags})
        .PrintClipped(Item(index), {x, y}, width, tabs());

  } else {
    TextPrinter(view,
                {selected ? &ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE)
                          : &ThePalettes().color_remaps().at(PCOLOR_GREY),
                 game::kTransparentBlack, font().As<FontType>(), print_flags()})
        .PrintClipped(Item(index), {x, y}, width, tabs());
  }
}

}  // namespace ra
