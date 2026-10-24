#include "ra/screens/briefing.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

#include "absl/strings/str_cat.h"
#include "base/enum_array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/game_file.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/sim/direction.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/const.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/map/world.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/type.h"
#include "ra/screens/goptions.h"
#include "ra/startup/conquer.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"

namespace ra {

using enum engine::window::KeyNumber;

bool HasBriefingMovie() {
  return TheScenario().briefing_movie() != VQ_NONE &&
         GameFileExists(
             absl::StrCat(VQName.at(TheScenario().briefing_movie()), ".VQA"));
}

BriefingAction RestateMission() {
  if (std::string_view(TheScenario().file_name()).empty() ||
      std::string_view(TheScenario().briefing_text()).empty()) {
    return BriefingAction::kResume;
  }

  const bool has_video = HasBriefingMovie();

  // Choose buttons based on video availability.
  const int resume_text_id = has_video ? TXT_RESUME_MISSION : TXT_OK;
  const int video_text_id = has_video ? TXT_VIDEO : TXT_NONE;

  // Display mission briefing.
  const int clicked = ShowBriefingMessageBox(TheScenario().briefing_text(),
                                             resume_text_id, video_text_id);
  if (clicked == video_text_id && has_video) {
    return BriefingAction::kPlayVideo;
  }

  return BriefingAction::kResume;
}

// The briefing box's button ids. A click comes back from the gadget list as
// the id with kBriefingButtonFlag set.
static constexpr int kLeftButton = 1;
static constexpr int kRightButton = 2;
static constexpr int kMoreButton = 3;
static constexpr uint32_t kBriefingButtonFlag =
    0x8000;  // Set in a pressed button's key.

// Maximum characters to display per page of briefing text.
static constexpr size_t kMaxCharsPerPage = 512;

BriefingPage SplitBriefingPage(const std::string_view text) {
  std::string_view page = text.substr(0, kMaxCharsPerPage - 1);
  if (page.size() == text.size()) {
    return {.page = page, .rest = {}};
  }
  if (const size_t last_space = page.rfind(' ');
      last_space != std::string_view::npos) {
    page = page.substr(0, last_space);
  }
  // Skip the space the page was cut at; a page cut with no space in it has
  // none to skip.
  const size_t rest = page.size() + (text.at(page.size()) == ' ' ? 1 : 0);
  return {.page = page, .rest = text.substr(rest)};
}

// "MORE" sits between the left and the right button. The box types the page out
// a character at a time, with a click and a short pause at each line break,
// then waits for a button.
int ShowBriefingMessageBox(std::string_view text, int left_text_id,
                           int right_text_id, bool fade_to_black) {
  if (fade_to_black) {
    ThePalettes().black_palette().Set(kFadePaletteMedium, ServiceRealTime);
  }

  // 1 for the left button, 0 for the right one, 2 for "MORE".
  int choice = 0;

  // Track which text ID each button position represents after shifting.
  int left_result_id = left_text_id;
  const int right_result_id = right_text_id;
  int selection = 0;
  // The buttons in their left-to-right order, which the arrow keys walk, and
  // the id of each.
  std::array<game::TextButton*, 3> buttons{};
  bool buttons_need_drawing = true;
  // 0, which no button has, where there is no button.
  std::array<int, 3> button_ids{};
  // Which button says "MORE": 3 ("MORE" itself), or 1 once the text has moved
  // to the right button; one more than its `choice`.
  int more_button_number = 3;

  // A button with an empty text is not shown.
  std::string_view left_text = TextString(left_text_id);
  std::string_view right_text = TextString(right_text_id);
  std::string_view more_text = [] {
    if (config::kIsFrench) {
      return "SUITE";
    }
    if (config::kIsGerman) {
      return "MEHR";
    }
    return "MORE";
  }();

  const auto line_break_sound = MixArchive::RetrieveData("BRIEFING.AUD");

  Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_TYPE));

  // If the message fits on one page, hide the "MORE" button.
  if (text.size() < kMaxCharsPerPage) {
    more_text = {};
  }

  // With no text for the left button, the right button's text moves to it.
  if (left_text.empty()) {
    left_text = right_text;
    right_text = {};
    left_result_id = right_text_id;  // The left button now shows its text.
  }

  // With no text for the right button, the "MORE" text moves to it, and so
  // does the "more" role.
  if (right_text.empty() && !more_text.empty()) {
    right_text = more_text;
    more_text = {};
    more_button_number = 1;
  }

  PixelView& view = TheScreen().visible_view();
  // The buttons and the page of text are both laid out in this font.
  const FontStyle font =
      TextFontStyle(FontType::k6PointGradient, TPF_USE_GRAD_PAL);
  // Size the buttons and note each one's first letter, its hotkey. All the
  // buttons are as wide as the widest, and at least 80 pixels.
  char left_hotkey = '\0';
  char right_hotkey = '\0';
  char more_hotkey = '\0';
  int button_width = 0;
  int button_height = 0;
  int button_count = 0;
  if (!left_text.empty()) {
    left_hotkey = static_cast<char>(toupper(left_text.front()));

    button_height = FontLineHeight(font) + 2;
    button_width = std::max(StringPixelWidth(font, left_text) + 8, 80);
    if (!right_text.empty()) {
      button_count = 2;
      right_hotkey = static_cast<char>(toupper(right_text.front()));
      button_width =
          std::max(StringPixelWidth(font, right_text) + 8, button_width);

      if (!more_text.empty()) {
        button_count = 3;
        more_hotkey = static_cast<char>(toupper(more_text.front()));
        button_width =
            std::max(StringPixelWidth(font, more_text) + 8, button_width);
      }

    } else {
      button_count = 1;
    }
  }

  const BriefingPage split = SplitBriefingPage(text);
  const std::string_view page_text = split.page;

  // A copy for Format_Window_String() to break into lines.
  std::string page(page_text);
  int box_width = 0;
  int box_height = 0;
  Format_Window_String(font, page, 300, box_width, box_height);
  // Room for the margins, and for the row of buttons when there is one.
  box_height += button_count == 0 ? 30 : 60;

  const int box_x = (view.width() - box_width) / 2;
  const int box_y = (view.height() - box_height) / 2;

  // Build all three buttons; only the ones with a text join the list. A lone
  // left button is centred.
  game::TextButton left_button(
      kUiSkin, kLeftButton, left_text, kButtonFont, kButtonFlags,
      base::Point{
          box_x + (button_count == 1 ? (box_width - button_width) / 2 : 10),
          box_y + box_height - (button_height + 5)},
      button_width);

  game::TextButton right_button(
      kUiSkin, kRightButton, right_text, kButtonFont, kButtonFlags,
      base::Point{box_x + box_width - (button_width + 10),
                  box_y + box_height - (button_height + 5)},
      button_width);

  game::TextButton more_button(
      kUiSkin, kMoreButton, more_text, kButtonFont, kButtonFlags,
      base::Point{0, box_y + box_height - (button_height + 5)});
  more_button.SetPosition(base::Point{
      box_x + ((box_width - more_button.width()) / 2), more_button.y()});

  game::GadgetList gadgets;
  // The highlighted button, as an index into `buttons`.
  int highlighted = 0;

  // Add the buttons left to right; the first one starts highlighted.
  if (button_count) {
    gadgets.Add(left_button);
    buttons.at(0) = &left_button;
    button_ids.at(0) = kLeftButton;
    if (button_count > 2) {
      buttons.at(1) = &more_button;
      button_ids.at(1) = kMoreButton;
      gadgets.Add(right_button);
      gadgets.Add(more_button);
      buttons.at(2) = &right_button;
      button_ids.at(2) = kRightButton;
      buttons.at(base::ToSize(highlighted))->TurnOn();
    } else if (button_count == 2) {
      gadgets.Add(right_button);
      buttons.at(1) = &right_button;
      button_ids.at(1) = kRightButton;
      buttons.at(base::ToSize(highlighted))->TurnOn();
    }
  }

  // Draw the paper background, the Soviet or the Allied one, and fade to its
  // palette.
  game::TheMouse().Hide();

  PaletteClass paper_palette;
  const char* paper_file = "SOVPAPER.PCX";
  if (!IsSovietHouse(ThePlayer()->Class->House)) {
    paper_file = "ALIPAPER.PCX";
  }
  engine::gfx::DrawPcxFile(paper_file, TheScreen().hidden_view(),
                           paper_palette);
  TheScreen().hidden_view().BlitTo(TheScreen().visible_view());

  // Maps the font's sixteen colours onto the paper palette's ink.
  static constexpr std::array<uint8_t, 16> kPaperInkColors = {
      0, 1, 12, 13, 4, 5, 6, 7, 8, 9, 10, 255, 252, 253, 14, 248};
  paper_palette.Set(kFadePaletteMedium, ServiceRealTime);

  game::TheKeyboard().Clear();

  // The text types out in the font the button constructors above selected
  // last (each measures itself in kButtonFont), recoloured through
  // kPaperInkColors.
  // That is not the style the page was wrapped in: it sets letters a pixel
  // closer and lines two pixels closer.
  FontStyle typing_font = TextFontStyle(kButtonFont, kButtonFlags);
  std::ranges::copy(kPaperInkColors, typing_font.palette.begin());
  int cursor_x = box_x + 20;
  int cursor_y = box_y + 25;
  // Type the page out. '\r' is a break Format_Window_String() made and '@'
  // one the author wrote; character 20 is Westwood's space-tab code, which is
  // not drawn. A key press stops the pauses at the line breaks. A page can
  // be empty: one cut just before the message's last character, a space.
  for (const char& ch : page) {
    if (ch == '\r' || ch == '@') {
      cursor_x = box_x + 20;
      cursor_y += FontLineHeight(typing_font);

    } else {
      if (ch != 20) {
        TheScreen().visible_view().Print(
            typing_font, std::string_view(&ch, 1), cursor_x, cursor_y,
            game::kTransparentBlack, game::kTransparentBlack);
        cursor_x += CharPixelWidth(typing_font, ch);
      }
    }
    if (ch == '\r' || ch == '@') {
      engine::audio::TheAudio().Play(line_break_sound, 255,
                                     TheOptions().Normalize_Volume(135));
      engine::platform::Countdown<engine::platform::SystemTickSource>
          pause_timer;
      pause_timer.Set(5);
      do {
        ServiceRealTime();
      } while (!game::TheKeyboard().Peek() && pause_timer.HasTimeLeft());
    }
  }

  game::TheMouse().Show();
  game::TheKeyboard().Clear();

  if (!gadgets.empty()) {
    bool waiting = true;
    bool pressed = false;
    while (waiting) {
      if (buttons_need_drawing) {
        buttons_need_drawing = false;

        game::TheMouse().Hide();
        // Redraw the buttons.
        gadgets.DrawAll(view);
        game::TheMouse().Show();
      }

      // Invoke game callback.
      ServiceRealTime();

      // Fetch and process input.
      const engine::window::KeyNumber key = gadgets.Input(view).key;
      switch (static_cast<uint32_t>(key)) {
        case kBriefingButtonFlag | uint32_t{kLeftButton}:
          selection = button_ids.at(0);
          pressed = true;
          break;

        // With three buttons ESC is "MORE"; with fewer it does nothing.
        case KN_ESC:
          if (button_count > 2) {
            selection = button_ids.at(1);
            pressed = true;
          }
          break;

        case kBriefingButtonFlag | uint32_t{kRightButton}:
          selection = kRightButton;
          pressed = true;
          break;

        case kBriefingButtonFlag | uint32_t{kMoreButton}:
          selection = button_ids.at(1);
          pressed = true;
          break;

        case KN_LEFT:
          if (button_count > 1) {
            buttons.at(base::ToSize(highlighted))->TurnOff();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();

            highlighted--;
            if (highlighted < 0) {
              highlighted = button_count - 1;
            }

            buttons.at(base::ToSize(highlighted))->TurnOn();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (button_count > 1) {
            buttons.at(base::ToSize(highlighted))->TurnOff();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();

            highlighted++;
            if (highlighted > button_count - 1) {
              highlighted = 0;
            }

            buttons.at(base::ToSize(highlighted))->TurnOn();
            buttons.at(base::ToSize(highlighted))->FlagToRedraw();
          }
          break;

        // `buttons` runs left, "MORE", right when there are three, so the
        // highlighted button's id is not its position.
        case KN_RETURN:
          selection = button_ids.at(base::ToSize(highlighted));
          pressed = true;
          break;

        // A letter key presses the button whose text starts with it.
        default:
          if (!left_text.empty() &&
              left_hotkey ==
                  toupper(engine::window::KeyBuffer::ToAscii(KeyCode(key)))) {
            selection = kLeftButton;
            pressed = true;
          } else if (!right_text.empty() &&
                     right_hotkey == toupper(engine::window::KeyBuffer::ToAscii(
                                         KeyCode(key)))) {
            selection = kRightButton;
            pressed = true;
          } else if (!more_text.empty() &&
                     more_hotkey == toupper(engine::window::KeyBuffer::ToAscii(
                                        KeyCode(key)))) {
            selection = kMoreButton;
            pressed = true;
          }
          break;
      }

      if (pressed) {
        switch (selection) {
          case kLeftButton:
            choice = 1;
            waiting = false;
            break;

          case kRightButton:
            choice = 0;
            waiting = false;
            break;

          case kMoreButton:
            choice = 2;
            waiting = false;
            break;
          default:
            break;
        }

        pressed = false;
      }
    }
  } else {
    game::TheKeyboard().Clear();
  }

  // Handle MORE button - recurse to show next page (no fade on subsequent
  // pages).
  if (choice == more_button_number - 1 && text.size() > page_text.size()) {
    return ShowBriefingMessageBox(split.rest, left_text_id, right_text_id,
                                  /*fade_to_black=*/false);
  }

  // Restore the screen.
  game::TheMouse().Hide();
  // Now set the palette, depending on if we're going to show the video or
  // go back to the main menu.
  switch (choice) {
    case 0:
    case 1:
      ThePalettes().black_palette().Set(kFadePaletteMedium, ServiceRealTime);
      TheScreen().visible_view().Clear();
      break;
    default:
      break;
  }
  game::TheMouse().Show();

  Set_Color_Scheme(&ThePalettes().color_remaps().at(PCOLOR_DIALOG_BLUE));

  // Convert internal button index to the text ID that was clicked.
  return choice == 1 ? left_result_id : right_result_id;
}

}  // namespace ra
