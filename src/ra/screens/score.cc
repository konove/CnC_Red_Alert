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

// Score screens shown at the end of a mission: the single-player rating and
// hall of fame screen (ScoreClass::Presentation) and the multiplayer tally
// (Multi_Score_Presentation).
//
// The screens are drawn at 640x400. Coordinates handed to the ScoreAnimClass
// family and to Count_Up_Print() are 320x200 and get doubled there; direct page
// calls (Print, Blit, DrawLine, ...) take real pixels.
//
// Originally SCORE.CPP by Joe L. Bostic, started April 19, 1994; the score
// screen routines are by BWG, April-June 1995.

#include "ra/screens/score.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/ascii.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/buffer.h"
#include "base/count_up.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/rect.h"
#include "base/strings/format.h"
#include "engine/audio/audio_mixer.h"
#include "engine/file/file_access.h"
#include "engine/file/game_file.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/palette_color.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/gfx/wsa_animation.h"
#include "engine/platform/timer.h"
#include "engine/window/display.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "ra/ai/scenario.h"
#include "ra/assets/assets.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/shape_draw.h"
#include "ra/assets/theme.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/logic.h"
#include "ra/map/world.h"
#include "ra/net/network.h"
#include "ra/net/nullmgr.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
#include "ra/objects/object.h"
#include "ra/objects/type.h"
#include "ra/screens/goptions.h"
#include "ra/screens/hall_of_fame.h"
#include "ra/startup/conquer.h"

namespace ra {

using engine::gfx::ShapeFlags;

// Layout, in 320x200 coordinates.

// Length in pixels of a full Do_GDI_Graph() bar. Frame N of a bar shape file is
// a bar N long; frame SIZEGBAR + 1 is the white flash.
#define SIZEGBAR 118
// Top-left corner of the first hall of fame row.
#define HALLFAME_X 11
#define HALLFAME_Y 120

// Draws the blinking underline cursor beneath letter `pos` of the hall of fame
// name being typed on 320x200 row `ypos`, erasing the old one if `pos` moved.
static void Animate_Cursor(int pos, int ypos);

// Waits `ticks` system timer ticks (60 a second) while keeping the score screen
// alive: every pass services sound, network and video and updates every object
// in score_objects[]. Even a zero wait runs one pass. Once Ctrl-Q has been
// seen, every wait is cut to zero until the screen finishes.
static void TickScoreScreen(int ticks);

// Gives every object in score_objects[] one Update(). Objects may delete
// themselves and free their slot while this runs.
static void Animate_Score_Objs();

// Waits for a key, a click or Ctrl-Q. Input during the first 20 ticks is
// discarded so a stray click left over from the mission cannot dismiss the
// screen. With `cycle` set (and palette scrolling enabled in the options) it
// also colour-cycles score_palette entries 233..237 while waiting. In modem
// games it keeps answering the other machine's timing packets so the link
// does not time out.
static void Cycle_Wait_Click(bool cycle = true);

// The font the score screens print in, as Presentation() and
// Multi_Score_Presentation() install it: the score font with no extra letter
// spacing, its glyph values mapped through `palette`, which is ignored unless
// it has all 16 entries. The screens never set a line spacing; every print on
// them is a single line, so 0 draws the same as whatever was left behind.
static FontStyle ScoreFontStyle(std::span<const uint8_t> palette) {
  FontStyle style{.font = FontView(TheAssets().font(FontType::kScore))};
  if (std::ssize(palette) >= std::ssize(style.palette)) {
    std::ranges::copy(palette.first(style.palette.size()),
                      style.palette.begin());
  }
  return style;
}

// The count-up tick sound; loaded by Presentation().
static std::span<const std::byte> Beepy6;
// Ctrl-Q cheat key to skip past the score screen: once TickScoreScreen() has
// seen it, every later wait is zero and Cycle_Wait_Click() returns at once.
static bool ControlQ;
// True while some ScorePrintClass is still typing. Animate_Score_Objs() clears
// it and the unfinished printers set it again, so it is valid after any
// TickScoreScreen().
static bool StillUpdating;

// Score screen backgrounds, indexed by side: 0 Allied, 1 Soviet.
static const char* ScreenNames[2] = {"ALIBACKH.PCX", "SOVBACKH.PCX"};

// The live score screen animations; nullptr marks a free slot. Eight is enough
// only because the presentation code paces its Alloc_Object() calls with
// delays that let earlier text finish.
static constexpr int kMaxScoreObjects = 8;
static std::unique_ptr<ScoreAnimClass> score_objects[kMaxScoreObjects];

// Destroys `obj` by emptying the slot that owns it. An animation calls this on
// itself as its last act.
static void Release_Slot(const ScoreAnimClass* obj) {
  for (auto& slot : score_objects) {
    if (slot.get() == obj) {
      slot.reset();
      return;
    }
  }
}

// The palette of the score screen backgrounds, brightened on load.
static PaletteClass score_palette;

ScoreAnimClass::ScoreAnimClass(int x, int y, std::span<const std::byte> data)
    : XPos(x * 2), YPos(y * 2), DataPtr(data) {
  AnimTimer.Set(0);
}

ScoreAnimClass::ScoreAnimClass(int x, int y, std::string_view text)
    : XPos(x * 2), YPos(y * 2), TextData(text) {
  AnimTimer.Set(0);
}

ScoreAnimClass::~ScoreAnimClass() = default;

ScoreTimeClass::ScoreTimeClass(int xpos, int ypos,
                               std::span<const std::byte> data, int maxval,
                               int xtimer)
    : ScoreAnimClass(xpos, ypos, data), MaxStage(maxval), TimerReset(xtimer) {}

void ScoreTimeClass::Update() {
  if (AnimTimer.IsFinished()) {
    AnimTimer.Set(TimerReset);
    if (++Stage >= MaxStage) {
      Stage = 0;
    }
    CC_Draw_Shape(TheScreen().visible_view(), DataPtr, Stage, XPos, YPos,
                  WINDOW_MAIN, ShapeFlags::kNone, {}, {});
  }
}

ScoreCredsClass::ScoreCredsClass(int xpos, int ypos,
                                 std::span<const std::byte> data, int maxval,
                                 int xtimer)
    : ScoreAnimClass(xpos, ypos, data),
      MaxStage(maxval),
      TimerReset(xtimer),
      Clock1(MixArchive::RetrieveData("CLOCK1.AUD")) {}

void ScoreCredsClass::Update() {
  if (AnimTimer.IsFinished()) {
    AnimTimer.Set(TimerReset);
    if (++Stage >= MaxStage) {
      Stage = 0;
    }
    // One tick of sound per frame of the spinning credits symbol.
    engine::audio::TheAudio().Play(Clock1, 255,
                                   TheOptions().Normalize_Volume(130));
    CC_Draw_Shape(TheScreen().visible_view(), DataPtr, Stage, XPos, YPos,
                  WINDOW_MAIN, ShapeFlags::kNone, {}, {});
  }
}

ScorePrintClass::ScorePrintClass(int string, int xpos, int ypos,
                                 std::span<const uint8_t> palette)
    : ScoreAnimClass(xpos, ypos, TextString(string)),
      Stage(0),
      PrimaryPalette(palette) {}

ScorePrintClass::ScorePrintClass(std::string_view string, int xpos, int ypos,
                                 std::span<const uint8_t> palette)
    : ScoreAnimClass(xpos, ypos, string), Stage(0), PrimaryPalette(palette) {}

void ScorePrintClass::Update() {
  // A one-letter string for Print().
  static char localstr[2] = {0, 0};
  // Font palette with every entry white (colour 15), for the leading letter.
  static const uint8_t _whitepal[] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
                                      0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
                                      0x0F, 0x0F, 0x0F, 0x0F};

  // Letter Stage - 1 is the last one that still needs its clean reprint. Once
  // that is past the end the text is complete: free the slot and self-destruct.
  if (Stage && base::ToSize(Stage - 1) >= Text().size()) {
    Release_Slot(this);
    return;
  }

  StillUpdating = true;
  if (AnimTimer.IsFinished()) {
    AnimTimer.Set(1);

    // The score font is 12 pixels per letter at this resolution.
    const int pos = XPos + (Stage * 12);
    // Reprint the previous letter properly. It goes to the hidden page first
    // and is blitted across, 14x16 from two rows up, so the blit also wipes the
    // white smear drawn around it on the last tick.
    if (Stage) {
      localstr[0] = Text().at(base::ToSize(Stage - 1));
      TheScreen().hidden_view().Print(ScoreFontStyle(PrimaryPalette), localstr,
                                      pos - 12, YPos, game::kTransparentBlack,
                                      game::kTransparentBlack);
      TheScreen().hidden_view().BlitTo(TheScreen().visible_view(),
                                       base::Rect{pos - 12, YPos - 2, 14, 16},
                                       pos - 12, YPos - 2);
    }
    // Smear the next letter in white, straight onto the visible page: one row
    // up, one row down and one pixel right of where it will finally sit.
    if (base::ToSize(Stage) < Text().size()) {
      localstr[0] = Text().at(base::ToSize(Stage));
      const FontStyle white = ScoreFontStyle(_whitepal);
      TheScreen().visible_view().Print(white, localstr, pos, YPos - 1,
                                       game::kTransparentBlack,
                                       game::kTransparentBlack);
      TheScreen().visible_view().Print(white, localstr, pos, YPos + 1,
                                       game::kTransparentBlack,
                                       game::kTransparentBlack);
      TheScreen().visible_view().Print(white, localstr, pos + 1, YPos,
                                       game::kTransparentBlack,
                                       game::kTransparentBlack);
    }
    Stage++;
  }
}

ScoreScaleClass::ScoreScaleClass(std::string_view string, int xpos, int ypos,
                                 std::span<const uint8_t> palette)
    : ScoreAnimClass(xpos, ypos, string), Palette(palette) {}

void ScoreScaleClass::Update() {
  // Left edge and size (320x200) of the zooming letter at each Stage, 5 being
  // the largest and first. Entry 0 is unused: Stage 0 prints the final letter.
  static const int _destx[] = {0, 80, 107, 134, 180, 228};
  static const int _destw[] = {6, 20, 30, 40, 60, 80};

  // The DOS code restored the background under the previous, larger letter here
  // before drawing the next zoom step. The Windows build compiled that out, and
  // since Stage now starts at 0 (see score.h) the zoom branch below never runs.
  if (AnimTimer.IsFinished()) {
    AnimTimer.Set(1);
    if (Stage) {
      TheScreen().hidden_view().FillRect(base::Rect{0, 0, 15, 15},
                                         game::kTransparentBlack);
      TheScreen().hidden_view().Print(ScoreFontStyle(Palette), Text(), 0, 0,
                                      game::kTransparentBlack,
                                      game::kTransparentBlack);
      TheScreen().hidden_view().Scale(TheScreen().visible_view(), 0, 0,
                                      base::At(_destx, Stage) * 2, YPos, 10, 12,
                                      base::At(_destw, Stage) * 2,
                                      base::At(_destw, Stage) * 2, true);
      Stage--;
    } else {
      // Zoom finished: print the letter at its final size, free the slot (which
      // Input_Name() is waiting on) and self-destruct.
      TheScreen().hidden_view().Print(ScoreFontStyle(Palette), Text(), XPos,
                                      YPos, game::kTransparentBlack,
                                      game::kTransparentBlack);
      TheScreen().hidden_view().BlitTo(TheScreen().visible_view(),
                                       base::Rect{XPos, YPos, 12, 12}, XPos,
                                       YPos);
      Release_Slot(this);
      return;
    }
  }
}

// A full table is waited out rather than reported: the text animations all
// finish within a tick per letter, so running the animations frees a slot.
// Presentation() does fill the table, by queueing the hall of fame's empty
// rows back to back.
int Alloc_Object(std::unique_ptr<ScoreAnimClass> obj) {
  for (;;) {
    for (int i = 0; i < kMaxScoreObjects; i++) {
      if (!base::At(score_objects, i)) {
        base::At(score_objects, i) = std::move(obj);
        return i;
      }
    }
    TickScoreScreen(1);
  }
}

// 16-entry font palettes for ScoreFontStyle(): each maps the gradient score
// font onto one colour ramp of the score screen palette. Blue is the Allied
// colour, red the Soviet one, green the headings and ratings, and yellow the
// "click to continue" prompt.
static const unsigned char bluepal[] = {0xC0, 0xC1, 0xC1, 0xC3, 0xC2, 0xC5,
                                        0xC3, 0xC7, 0xC4, 0xC9, 0xCA, 0xCB,
                                        0xCC, 0xCD, 0xC0, 0xCF};
static const unsigned char greenpal[] = {0x70, 0x71, 0x7C, 0x73, 0x7D, 0x75,
                                         0x7E, 0x77, 0x7F, 0x79, 0x7A, 0x7B,
                                         0x7C, 0x7D, 0x7C, 0x7F};
static const unsigned char redpal[] = {0xD0, 0xD1, 0xD7, 0xD3, 0xD9, 0xD5,
                                       0xDA, 0xD7, 0xDB, 0xD9, 0xDA, 0xDB,
                                       0xDC, 0xDD, 0xD6, 0xDF};
static const unsigned char yellowpal[] = {0x0,  0x0, 0xEC, 0x0, 0xEB, 0x0,
                                          0xEA, 0x0, 0xE9, 0x0, 0x0,  0x0,
                                          0x0,  0x0, 0xED, 0x0};
void ScoreClass::Presentation() {
  // Text positions, 320x200. Each table has a second entry for a layout that is
  // never selected; see `indx` below.
  static const int _casuax[2] = {144, 150};
  static const int _casuay[2] = {78, 78};
  static const int _gditxy[2] = {90, 90};

  static const int _gditxx[2] = {config::kIsEnglish ? 135 : 130, 150};
  static const int _nodtxx[2] = {config::kIsEnglish ? 135 : 130, 150};
  static const int _nodtxy[2] = {102, 102};
  static const int _bldggy[2] = {138, 138};
  static const int _bldgny[2] = {150, 150};

  const int house = IsSovietHouse(ThePlayer()->Class->House) ? 1 : 0;  // 0 or 1

  ControlQ = false;
  TheMap().Override_Mouse_Shape(MOUSE_NORMAL);
  TheThemePlayer().Queue(Theme::kScore);

  TheScreen().visible_page().view().Clear();
  TheScreen().hidden_page().view().Clear();
  ThePalettes().black_palette().Set();

  const auto country4 = MixArchive::RetrieveData("COUNTRY4.AUD");
  const auto sfx4 = MixArchive::RetrieveData("SFX4.AUD");
  Beepy6 = MixArchive::RetrieveData("BEEPY6.AUD");

  // The minute in progress counts, so the shortest mission shows as 1 minute.
  const int minutes = static_cast<int>(ElapsedTime / kTimerMinute) + 1;

  // Bar shapes for Do_GDI_Graph(): the player's side in one colour ("yellow",
  // a name from the Tiberian Dawn GDI screen) and the enemy in red.
  const auto yellowptr = MixArchive::RetrieveData("BAR3BHR.SHP");
  const auto redptr = MixArchive::RetrieveData("BAR3RHR.SHP");

  ServiceRealTime();

  // Load this side's background onto the hidden page, brighten its palette,
  // and fade it in from black.
  game::TheMouse().Hide();
  engine::gfx::DrawPcxFile(base::At(ScreenNames, house),
                           TheScreen().hidden_view(), score_palette);
  engine::gfx::BrightenPalette(score_palette, 30, 30, 30);
  TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
  score_palette.Set(kFadePaletteFast, ServiceRealTime);
  engine::audio::TheAudio().Play(country4, 255,
                                 TheOptions().Normalize_Volume(150));

  // Background's up, so now start the animations that loop for the whole
  // screen: the clock and the two hall of fame ornaments. They take slots 0..2
  // of score_objects[] and are only deleted by the teardown at the end.
  const auto timeshape = MixArchive::RetrieveData("TIMEHR.SHP");
  const auto hiscore1shape = MixArchive::RetrieveData("HISC1-HR.SHP");
  const auto hiscore2shape = MixArchive::RetrieveData("HISC2-HR.SHP");
  score_objects[0] = std::make_unique<ScoreTimeClass>(238, 2, timeshape, 30, 4);
  score_objects[1] =
      std::make_unique<ScoreTimeClass>(4, 89, hiscore1shape, 10, 4);
  score_objects[2] =
      std::make_unique<ScoreTimeClass>(4, 180, hiscore2shape, 10, 4);

  // Type out the headings. Each TickScoreScreen() below is sized to let the
  // text queued before it finish, which is what keeps score_objects[] from
  // overflowing.
  Alloc_Object(std::make_unique<ScorePrintClass>(
      TXT_SCORE_TIME, config::kIsFrench ? 198 : 204, 9, greenpal));
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_SCORE_LEAD, 164, 26, greenpal));
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_SCORE_EFFI, 164, 38, greenpal));
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_SCORE_TOTA, 164, 50, greenpal));
  engine::audio::TheAudio().Play(sfx4, 255, TheOptions().Normalize_Volume(150));
  TickScoreScreen(13);

  game::TheKeyboard().Clear();

  // Determine leadership rating: the share of the player's side that survived.
  // First count what is left on the map...
  int leadership = 0;
  for (int index = 0; index < TheWorld().logic().Count(); index++) {
    const ObjectClass* object = TheWorld().logic().at(index);
    const HousesType owner = object->Owner();
    if (house && (IsSovietHouse(owner) || owner == HOUSE_BAD)) {
      leadership++;
    } else {
      if (!house && object->Owner() == HOUSE_GREECE) {
        leadership++;
      }
    }
  }

  // ...then total each side's losses, and the points earned by the player and
  // allies.
  int uspoints = 0;
  for (HousesType hous = HOUSE_SPAIN; hous <= HOUSE_BAD; hous++) {
    const HouseClass* hows = HouseClass::As_Pointer(hous);
    if (IsSovietHouse(hous) || hous == HOUSE_BAD) {
      NKilled += hows->UnitsLost;
      NBKilled += hows->BuildingsLost;
    } else {
      GKilled += hows->UnitsLost;
      GBKilled += hows->BuildingsLost;
    }
    if (ThePlayer()->Is_Ally(hous)) {
      uspoints += hows->PointTotal;
    }
  }

  // Bias the base score upward according to the difficulty level. (BG once
  // tried a flat 1000-point bonus for winning, and flooring the points at zero,
  // here; both were disabled, so a negative base score is possible.)
  switch (ThePlayer()->Difficulty) {
    case DifficultyLevel::kEasy:
      uspoints += 500;
      break;

    case DifficultyLevel::kNormal:
      uspoints += 1500;
      break;

    case DifficultyLevel::kHard:
      uspoints += 3500;
      break;
    default:
      break;
  }

  // Survivors as a percentage of survivors plus losses. Counting at least one
  // survivor keeps the divisor from being zero. The ratio cannot pass 100, so
  // the cap of 150 never applies.
  if (!leadership) {
    leadership++;
  }
  leadership = 100 * Fixed(leadership, house ? NKilled + NBKilled + leadership
                                             : GKilled + GBKilled + leadership);
  leadership = std::min(150, leadership);

  // Determine economy rating: money left (plus credits from captured buildings)
  // as a percentage of everything the player had to spend, i.e. starting
  // credits plus harvest. The +1 on each side avoids dividing by zero. Capped
  // at 150%.
  int economy =
      100 *
      Fixed(static_cast<int>(ThePlayer()->Available_Money()) + 1 +
                ThePlayer()->StolenBuildingsCredits,
            ThePlayer()->HarvestedCredits +
                static_cast<int>(ThePlayer()->Control.InitialCredits) + 1);
  economy = std::min(economy, 150);

  // Clamped to what fits the five-character "%5d" field.
  int total = (uspoints * leadership / 100) + (uspoints * economy / 100);
  total = std::clamp(total, -9999, 99999);

  game::TheKeyboard().Clear();
  // Count both ratings up together over 100 ticks each, economy starting 30
  // ticks after leadership. The loop ends as soon as both show their final
  // values, which is only early when a rating is zero.
  for (int i = 0; i <= 130; i++) {
    const int lead = base::CountUpValue(leadership, i, 100);
    Count_Up_Print("%3d%%", lead, leadership, 244, 26, greenpal);
    const int econo = base::CountUpValue(economy, i - 30, 100);
    if (i >= 30) {
      Count_Up_Print("%3d%%", econo, economy, 244, 38, greenpal);
    }
    Print_Minutes(minutes, greenpal);
    TickScoreScreen(1);
    engine::audio::TheAudio().Play(Beepy6, 255,
                                   TheOptions().Normalize_Volume(100));
    if (i >= 30 && lead == leadership && econo == economy) {
      break;
    }
  }
  Count_Up_Print("%3d%%", leadership, leadership, 244, 26, greenpal);
  Count_Up_Print("%3d%%", economy, economy, 244, 38, greenpal);

  // ScorePrintClass views `buffer` rather than copying it, so the delays that
  // follow must outlast the typing of "x nnnnn" (one letter per tick) before
  // the buffer is reused for the total.
  char buffer[16];
  absl::SNPrintF(buffer, sizeof(buffer), "x %5d", uspoints);
  Alloc_Object(std::make_unique<ScorePrintClass>(buffer, 274, 26, greenpal));
  Alloc_Object(std::make_unique<ScorePrintClass>(buffer, 274, 38, greenpal));
  TickScoreScreen(8);
  // Rule off the sum: flash the line white for a tick, then settle on green.
  TheScreen().visible_view().DrawLine(548, 96, 626, 96, game::kWhite);
  TickScoreScreen(1);
  TheScreen().visible_view().DrawLine(548, 96, 626, 96, game::kGreen);

  absl::SNPrintF(buffer, sizeof(buffer), "%5d", total);
  Alloc_Object(std::make_unique<ScorePrintClass>(buffer, 286, 50, greenpal));

  TickScoreScreen(60);

  // The Soviet background has its credits box up here, under the ratings; the
  // Allied one has it at the bottom, so that side shows credits after the
  // graphs.
  if (house) {
    Show_Credits(house, greenpal);
  }

  // The `BG` remnants here and in Do_GDI_Graph(): these pauses used to be
  // skipped once a key was waiting. With that disabled, Ctrl-Q (see
  // TickScoreScreen) is the only way to hurry the screen along.
  /*BG	if (!TheKeyboard().Peek()) */ TickScoreScreen(60);

  // Show stats on # of units killed. The player's own side is always the upper
  // of the two rows.
  engine::audio::TheAudio().Play(sfx4, 255, TheOptions().Normalize_Volume(150));
  // The original selected the second layout for Soviet players on DOS only;
  // at this resolution both sides share entry 0.
  const int indx = 0;
  Alloc_Object(std::make_unique<ScorePrintClass>(TXT_SCORE_CASU, _casuax[indx],
                                                 _casuay[indx], greenpal));
  TickScoreScreen(9);
  if (house) {
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_SOVIET, _nodtxx[indx],
                                                   _gditxy[indx], redpal));
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_ALLIES, _gditxx[indx],
                                                   _nodtxy[indx], bluepal));
  } else {
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_ALLIES, _gditxx[indx],
                                                   _gditxy[indx], bluepal));
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_SOVIET, _nodtxx[indx],
                                                   _nodtxy[indx], redpal));
  }
  TickScoreScreen(6);

  Do_GDI_Graph(yellowptr, redptr, GKilled + CKilled, NKilled, 89);

  // Print out stats on buildings destroyed, laid out like the casualties above.
  engine::audio::TheAudio().Play(sfx4, 255, TheOptions().Normalize_Volume(150));
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_SCORE_BUIL, 144, 126, greenpal));
  TickScoreScreen(9);
  if (house) {
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_SOVIET, _gditxx[indx],
                                                   _bldggy[indx], redpal));
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_ALLIES, _gditxx[indx],
                                                   _bldgny[indx], bluepal));
  } else {
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_ALLIES, _gditxx[indx],
                                                   _bldggy[indx], bluepal));
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_SOVIET, _gditxx[indx],
                                                   _bldgny[indx], redpal));
  }
  TickScoreScreen(7);
  Do_GDI_Graph(yellowptr, redptr, GBKilled + CBKilled, NBKilled, 137);

  // Wait for text printing to complete
  while (StillUpdating) {
    TickScoreScreen(1);
  }

  game::TheKeyboard().Clear();

  if (!house) {
    Show_Credits(house, greenpal);
  }
  // Hall of fame display and processing.
  engine::audio::TheAudio().Play(sfx4, 255, TheOptions().Normalize_Volume(150));
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_SCORE_TOP, 28, 110, greenpal));
  TickScoreScreen(9);

  // Load the table. A missing or short file reads as an empty table.
  std::array<std::byte, kFameFileSize> rawfame{};
  if (const auto file = OpenGameFile(kFameFileName)) {
    file->Read(std::span<std::byte>(rawfame));
  }
  FameTable hallfame = DecodeFameTable(rawfame);

  // If the player's score is good enough to bump someone off the list, make
  // room for it. index is where their info goes, or -1 if they didn't make it.
  const int index =
      InsertFameScore(hallfame, total, TheScenario().number(), house);

  // Now display the hall of fame. The printers view their strings, so each row
  // gets its own 32-byte slice of `maststr` that stays valid while it types:
  // the score at offset 0 and the mission number at offset 16.
  char maststr[kFameRows * 32];
  std::span<const uint8_t> pal;
  for (int i = 0; i < kFameRows; i++) {
    const FameEntry& row = hallfame.at(base::ToSize(i));
    pal = row.side ? redpal : bluepal;
    Alloc_Object(std::make_unique<ScorePrintClass>(row.name.data(), HALLFAME_X,
                                                   HALLFAME_Y + (i * 8), pal));
    if (row.score) {
      const auto str = std::span(maststr).subspan(base::ToSize(i) * 32, 32);
      absl::SNPrintF(str.data(), str.size(), "%d", row.score);
      Alloc_Object(std::make_unique<ScorePrintClass>(
          str.data(), HALLFAME_X + (6 * 14), HALLFAME_Y + (i * 8), pal));
      // Scenario numbers from 20 up are expansion missions, not campaign
      // levels; they show as "**".
      if (row.level < 20) {
        absl::SNPrintF(str.subspan(16).data(), str.size() - 16, "%d",
                       row.level);
      } else {
        absl::SNPrintF(str.subspan(16).data(), str.size() - 16, "**");
      }
      Alloc_Object(std::make_unique<ScorePrintClass>(
          str.subspan(16).data(), HALLFAME_X + (6 * 11), HALLFAME_Y + (i * 8),
          pal));
      TickScoreScreen(13);
    }
  }
  // Wait for text printing to complete
  while (StillUpdating) {
    TickScoreScreen(1);
  }
  // If the player's on the hall of fame, have him enter his name now and save
  // the table. Otherwise just wait for a click.
  game::TheKeyboard().Clear();

  if (index >= 0) {
    FameEntry& row = hallfame.at(base::ToSize(index));
    pal = row.side ? redpal : bluepal;
    Input_Name(row.name, HALLFAME_X, HALLFAME_Y + (index * 8), pal);

    EncodeFameTable(hallfame, rawfame);
    if (const auto file = OpenGameFile(kFameFileName, FileAccess::kWrite)) {
      file->Write(std::span<const std::byte>(rawfame));
    }
  } else {
    Alloc_Object(std::make_unique<ScorePrintClass>(TXT_CLICK_CONTINUE, 149, 190,
                                                   yellowpal));
    ControlQ = false;
    Cycle_Wait_Click();
  }

  game::TheKeyboard().Clear();

  // Get rid of all the animating objects: the three looping shapes and any
  // text that Ctrl-Q cut short.
  for (int i = 0; i < kMaxScoreObjects; i++) {
    base::At(score_objects, i).reset();
  }
  ThePalettes().black_palette().Set(kFadePaletteFast, nullptr);
  TheScreen().visible_page().view().Clear();
  game::TheMouse().Show();

  TheThemePlayer().Queue(Theme::kNone);

  ThePalettes().black_palette().Set(kFadePaletteFast, nullptr);
  TheScreen().visible_page().view().Clear();
  ThePalettes().game_palette().Set();

  ControlQ = false;
}

void Cycle_Wait_Click(bool cycle) {
  int counter = 0;
  // Ticks left during which input is thrown away.
  int minclicks = 20;
  int64_t timingtime = engine::platform::SystemTicks();
  SerialPacketType sendpacket{};
  sendpacket.Command = SERIAL_SCORE_SCREEN;
  SerialPacketType receivepacket{};
  receivepacket.Command = SERIAL_LAST_COMMAND;
  int packetlen = 0;

  game::TheKeyboard().Clear();
  while (minclicks || (!game::TheKeyboard().Peek() && !ControlQ)) {
    if (TheSession().Type == GAME_NULL_MODEM ||
        TheSession().Type == GAME_MODEM) {
      // Send a timing packet if enough time has gone by, so the other machine
      // keeps measuring the link while both sit on this screen.
      if (engine::platform::SystemTicks() - timingtime >
          PACKET_TIMING_TIMEOUT) {
        base::FillBytes(base::ObjectBytes(sendpacket), 0,
                        sizeof(SerialPacketType));
        sendpacket.Command = SERIAL_SCORE_SCREEN;
        sendpacket.UpdateData<SerialPacketType::ScenarioInfoData>(
            [&](SerialPacketType::ScenarioInfoData& d) {
              d.ResponseTime = TheNetwork().null_modem().Response_Time();
            });
        sendpacket.ID = static_cast<unsigned char>(TheSession().ModemType);

        TheNetwork().null_modem().Send_Message(base::ObjectBytes(sendpacket),
                                               sizeof(sendpacket), 0);
        timingtime = engine::platform::SystemTicks();
      }

      if (TheNetwork().null_modem().Get_Message(
              base::ObjectBytes(receivepacket), &packetlen) > 0) {
        // Throw the packet away: the peer's timing packets only need to be
        // drained from the queue.
      }

      TheNetwork().null_modem().Service();
    }

    TickScoreScreen(1);
    if (minclicks) {
      minclicks--;
      game::TheKeyboard().Clear();
    }

    // Every 8th tick, rotate palette entries 233..237 one place down.
    if (cycle) {
      counter = (counter + 1) % 8;
      if (counter == 0 && TheOptions().IsPaletteScroll) {
        const engine::gfx::PaletteColor rgb = score_palette.at(233);
        for (int i = 233; i < 237; i++) {
          score_palette.at(i) = score_palette.at(i + 1);
        }
        score_palette.at(237) = rgb;
        score_palette.Set();
      }
    }
  }
  game::TheKeyboard().Clear();
}

void ScoreClass::Do_GDI_Graph(std::span<const std::byte> yellowptr,
                              std::span<const std::byte> redptr, int gkilled,
                              int nkilled, int ypos) {
  // Left edge of both bars, 320x200.
  const int xpos = 174;
  const int house = IsSovietHouse(ThePlayer()->Class->House) ? 1 : 0;  // 0 or 1
  // A Soviet player's own losses go on top, so swap the counts and the bar
  // colours. From here on "gdi"/"g" means the top bar and "nod"/"n" the bottom.
  if (house) {
    const int temp = gkilled;
    gkilled = nkilled;
    nkilled = temp;
    const auto tempptr = yellowptr;
    yellowptr = redptr;
    redptr = tempptr;
  }
  int gdikilled = gkilled;
  int nodkilled = nkilled;

  int maxval = std::max(gdikilled, nodkilled);
  if (!maxval) {
    maxval = 1;
  }

  // Convert the counts to bar lengths. Normally the larger count fills the
  // graph and the other is in proportion; below 20 a fixed 5 pixels per kill is
  // used instead so that a handful of losses doesn't draw a full-width bar.
  gdikilled = gdikilled * SIZEGBAR / maxval;
  nodkilled = nodkilled * SIZEGBAR / maxval;
  if (maxval < 20) {
    gdikilled = gkilled * 5;
    nodkilled = nkilled * 5;
  }

  // Draw the white-flash shape on the hidpage. It is blitted over the last
  // step of each bar, cut to that bar's length plus 3 pixels of end cap, and
  // then replaced by the final coloured frame.
  PixelView& hidden = TheScreen().hidden_view();
  PixelView& view = TheScreen().visible_view();
  hidden.FillRect(base::Rect{0, 0, 249, 19}, game::kTransparentBlack);
  CC_Draw_Shape(hidden, redptr, 119, 0, 0, WINDOW_MAIN, ShapeFlags::kNone, {},
                {});
  const std::span<const uint8_t> top_palette = house ? redpal : bluepal;

  for (int i = 1; i <= gdikilled; i++) {
    if (i != gdikilled) {
      CC_Draw_Shape(view, yellowptr, i, xpos * 2, ypos * 2, WINDOW_MAIN,
                    ShapeFlags::kNone, {}, {});
    } else {
      hidden.BlitTo(view, base::Rect{0, 0, (3 + gdikilled) * 2, 16}, xpos * 2,
                    ypos * 2);
    }

    Count_Up_Print("%d", base::CountUpValue(gkilled, i, gdikilled), gkilled,
                   297, ypos + 2, top_palette);
    engine::audio::TheAudio().Play(Beepy6, 255,
                                   TheOptions().Normalize_Volume(150));
    TickScoreScreen(2);
  }
  CC_Draw_Shape(view, yellowptr, gdikilled, xpos * 2, ypos * 2, WINDOW_MAIN,
                ShapeFlags::kNone, {}, {});
  Count_Up_Print("%d", gkilled, gkilled, 297, ypos + 2, top_palette);
  /*BG	if (!TheKeyboard().Peek()) */ TickScoreScreen(40);

  const std::span<const uint8_t> bottom_palette = house ? bluepal : redpal;
  for (int i = 1; i <= nodkilled; i++) {
    if (i != nodkilled) {
      CC_Draw_Shape(view, redptr, i, xpos * 2, (ypos + 12) * 2, WINDOW_MAIN,
                    ShapeFlags::kNone, {}, {});
    } else {
      hidden.BlitTo(view, base::Rect{0, 0, (3 + nodkilled) * 2, 16}, xpos * 2,
                    (ypos + 12) * 2);
    }

    Count_Up_Print("%d", base::CountUpValue(nkilled, i, nodkilled), nkilled,
                   297, ypos + 14, bottom_palette);
    engine::audio::TheAudio().Play(Beepy6, 255,
                                   TheOptions().Normalize_Volume(150));
    TickScoreScreen(2);
  }

  // Make sure accurate count is printed at end: with no losses the loop above
  // never runs.
  CC_Draw_Shape(view, redptr, nodkilled, xpos * 2, (ypos + 12) * 2, WINDOW_MAIN,
                ShapeFlags::kNone, {}, {});
  Count_Up_Print("%d", nkilled, nkilled, 297, ypos + 14, bottom_palette);
  /*BG	if (!TheKeyboard().Peek()) */ TickScoreScreen(40);
}

void ScoreClass::Show_Credits(int house, std::span<const uint8_t> pal) {
  // 320x200 positions indexed by `house`: the spinning credits shape (_creds),
  // the counting number (_credp) and the caption (_credt). German text is
  // longer, so it starts further left and sits differently.
  static const int _credsx[2] = {276, 276};
  static const int _credsy[2] = {173, 58};
  static const int _credpx[2] = {228, 236};
  static const int _credpy[2] = {config::kIsGerman ? 181 : 189 - 12, 74};
  static const int _credtx[2] = {config::kIsGerman ? 162 : 182,
                                 config::kIsGerman ? 162 : 182};
  static const int _credty[2] = {config::kIsGerman ? 173 : 179 - 12, 62};

  const auto credshape =
      MixArchive::RetrieveData(house ? "CREDSUHR.SHP" : "CREDSAHR.SHP");

  Alloc_Object(std::make_unique<ScorePrintClass>(
      TXT_SCORE_ENDCRED, base::At(_credtx, house), base::At(_credty, house),
      pal));
  TickScoreScreen(15);

  const int credobj = Alloc_Object(std::make_unique<ScoreCredsClass>(
      base::At(_credsx, house), base::At(_credsy, house), credshape, 32, 2));
  // Smallest step: bounds the count-up to about 100 steps however rich the
  // player is.
  const int minval = static_cast<int>(ThePlayer()->Available_Money() / 100);

  // Print out total credits left at end of scenario. The counter starts below
  // zero, which holds the display at 0 for a moment, and the step grows with
  // the distance still to go so that large sums don't take forever.
  int i = -50;

  do {
    int add = 5;
    if (ThePlayer()->Available_Money() - i > 100) {
      add += 15;
    }
    if (ThePlayer()->Available_Money() - i > 500) {
      add += 30;
    }
    if (ThePlayer()->Available_Money() - i > 1000) {
      add = static_cast<int>(add + (ThePlayer()->Available_Money() / 40));
    }
    add = std::max(add, minval);
    i += add;

    i = std::max(i, 0);

    Count_Up_Print("%d", i, static_cast<int>(ThePlayer()->Available_Money()),
                   base::At(_credpx, house), base::At(_credpy, house), pal);
    TickScoreScreen(2);
  } while (i < ThePlayer()->Available_Money());

  // The credits animation loops forever, so stop it by hand.
  base::At(score_objects, credobj).reset();
}

void ScoreClass::Print_Minutes(int minutes,
                               const std::span<const uint8_t> palette) {
  std::string text;
  if (minutes >= 60) {
    // The hours field is a single digit.
    if (minutes / 60 > 9) {
      minutes = (9 * 60) + 59;
    }
    text = base::FormatRuntime(TextString(TXT_SCORE_TIMEFORMAT1), minutes / 60,
                               minutes % 60);
  } else {
    text = base::FormatRuntime(TextString(TXT_SCORE_TIMEFORMAT2), minutes);
  }
  TheScreen().visible_view().Print(ScoreFontStyle(palette), text, 550, 18,
                                   game::kTransparentBlack,
                                   game::kTransparentBlack);
}

void ScoreClass::Count_Up_Print(const char* str, int percent, int maxval,
                                int xpos, int ypos,
                                const std::span<const uint8_t> palette) {
  const std::string text =
      base::FormatRuntime(str, percent <= maxval ? percent : maxval);
  TheScreen().visible_view().Print(ScoreFontStyle(palette), text, xpos * 2,
                                   ypos * 2, game::kTransparentBlack,
                                   game::kBlack);
}

void ScoreClass::Input_Name(std::span<char> str, int xpos, int ypos,
                            std::span<const uint8_t> pal) {
  char key = '\0';
  // Cursor position within `str`. It stops at the last letter,
  // kFameNameSize - 2, which further typing overwrites.
  int index = 0;

  const auto keystrok = MixArchive::RetrieveData("KEYSTROK.AUD");

  // Ready the hidpage so it can restore background under zoomed letters.
  TheScreen().visible_view().BlitTo(TheScreen().hidden_view());

  // Put a copy of the high score area on a spare area of the hidpage, so we can
  // use it to restore the letter's background instead of filling with black.
  // The copy sits 200 pixels (100 in 320x200 terms) above the original, which
  // is where the `ypos - 100` and Animate_Cursor()'s `ypos - 200` come from.
  TheScreen().hidden_view().BlitTo(TheScreen().hidden_view(),
                                   base::Rect{0, 200, 200, 200}, 0, 0);

  do {
    ServiceRealTime();
    Animate_Score_Objs();
    Animate_Cursor(index, ypos);
    if (game::TheKeyboard().Peek()) {
      key = engine::window::KeyBuffer::Character(game::TheKeyboard().Read());
      ServiceRealTime();

      // On the last letter, flush the type-ahead so that key repeat doesn't
      // keep overwriting it.
      if (index == kFameNameSize - 2) {
        while (game::TheKeyboard().Peek()) {
          game::TheKeyboard().Read();
        }
      }

      // If they hit 'backspace' when they're on the last letter, turn it into a
      // space instead. The cursor never moves past the last letter, so a plain
      // backspace there would delete the letter before it and leave the last
      // one standing.
      if ((key == '\b' && index == kFameNameSize - 2) &&
          (base::At(str, base::ToSize(index)) &&
           base::At(str, base::ToSize(index)) != 32)) {
        key = ' ';
      }

      if (key == '\b') {
        if (index) {
          base::At(str, base::ToSize(--index)) = 0;

          // Erase the letter on both pages from the saved background copy.

          const int xposindex6 = (xpos + (index * 6)) * 2;
          TheScreen().hidden_view().BlitTo(
              TheScreen().visible_view(),
              base::Rect{xposindex6, (ypos - 100) * 2, 12, 12}, xposindex6,
              ypos * 2);
          TheScreen().hidden_view().BlitTo(
              TheScreen().hidden_view(),
              base::Rect{xposindex6, (ypos - 100) * 2, 12, 12}, xposindex6,
              ypos * 2);
        }

      } else if (key != '\r') {
        // Names are upper case only.
        const char ascii = absl::ascii_toupper(static_cast<unsigned char>(key));
        if ((ascii >= '!' && ascii <= '~') || ascii == ' ') {
          TheScreen().hidden_view().BlitTo(
              TheScreen().visible_view(),
              base::Rect{(xpos + (index * 6)) * 2, (ypos - 100) * 2, 12, 12},
              (xpos + (index * 6)) * 2, ypos * 2);
          TheScreen().hidden_view().BlitTo(
              TheScreen().hidden_view(),
              base::Rect{(xpos + (index * 6)) * 2, (ypos - 100) * 2, 12, 12},
              (xpos + (index * 6)) * 2, ypos * 2);
          base::At(str, base::ToSize(index)) = ascii;
          base::At(str, base::ToSize(index + 1)) = 0;

          engine::audio::TheAudio().Play(keystrok, 255,
                                         TheOptions().Normalize_Volume(150));
          // Echo the letter and wait until its animation has finished and
          // freed its slot, so that letters appear strictly one at a time.
          const int objindex = Alloc_Object(std::make_unique<ScoreScaleClass>(
              str.subspan(base::ToSize(index)).data(), xpos + (index * 6), ypos,
              pal));
          while (base::At(score_objects, objindex)) {
            TickScoreScreen(1);
          }

          if (index < kFameNameSize - 2) {
            index++;
          }
        }
      }
    }
  } while (key != '\r');
}

void Animate_Cursor(int pos, int ypos) {
  static int _lastpos = 0;
  // 0 draws the cursor transparent (hidden), 1 draws it blue.
  static int _state;
  static engine::platform::Countdown<engine::platform::SystemTickSource> _timer;

  ypos += 6;  // move cursor to bottom of letter

  ypos *= 2;

  // If they moved the cursor, erase the old one from Input_Name()'s saved
  // background copy, 200 pixels up the hidden page, and restart the blink.
  if (pos != _lastpos) {
    TheScreen().hidden_view().BlitTo(
        TheScreen().visible_view(),
        base::Rect{(HALLFAME_X + (_lastpos * 6)) * 2, ypos - 200, 12, 2},
        (HALLFAME_X + (_lastpos * 6)) * 2, ypos);
    _lastpos = pos;
    _state = 0;
  }
  TheScreen().visible_view().DrawLine(
      (HALLFAME_X + (pos * 6)) * 2, ypos, (HALLFAME_X + (pos * 6) + 5) * 2,
      ypos, _state ? game::kLightBlue : game::kTransparentBlack);
  // Toggle the color of the cursor, blue or hidden, if it's time to do so:
  // every 5 ticks.
  if (_timer.IsFinished()) {
    _state = _state == 0 ? 1 : 0;
    _timer.Set(5);
  }
}

void TickScoreScreen(const int ticks) {
  if (!ControlQ && engine::window::IsCtrlDown() &&
      engine::window::KeyBuffer::IsDown(engine::window::KN_Q)) {
    ControlQ = true;
    game::TheKeyboard().Clear();
  }

  // ServiceRealTime() presents the frame, so each pass lasts one display
  // refresh and the objects animate at the refresh rate.
  const engine::platform::Countdown<engine::platform::SystemTickSource> wait{
      ControlQ ? 0 : ticks};
  do {
    ServiceRealTime();
    Animate_Score_Objs();
  } while (wait.HasTimeLeft());
}

void Animate_Score_Objs() {
  StillUpdating = false;
  for (auto& ScoreObj : score_objects) {
    if (ScoreObj) {
      ScoreObj->Update();
    }
  }
}

// Formats `a` into a static buffer that the next call overwrites. Callers hand
// the result to a ScorePrintClass, which only views it, so they must delay
// long enough for it to finish typing before calling again.
static char* Int_Print(int a) {
  static char str[10];

  absl::SNPrintF(str, sizeof(str), "%d", a);
  return str;
}

void Multi_Score_Presentation() {
  unsigned char remap[16];
  // The background animation is 320x200; each frame is decoded here and then
  // doubled onto the visible page.
  PixelBuffer pseudoseenbuff(320, 200);

  TheMap().Override_Mouse_Shape(MOUSE_NORMAL);

  ThePalettes().black_palette().Set();
  TheScreen().visible_view().Clear();
  TheScreen().hidden_view().Clear();
  game::TheMouse().Hide();
  WsaAnimation anim("MLTIPLYR.WSA", &score_palette);
  // Display the background animation. The first frame goes up under a black
  // palette and is faded in; the remaining frames then play at two ticks each.
  pseudoseenbuff.view().Clear();
  anim.DrawFrame(pseudoseenbuff.view(), 1);
  engine::window::TheDisplay().PresentScaledFrame(
      pseudoseenbuff.bytes(), pseudoseenbuff.width(), pseudoseenbuff.height());
  score_palette.Set(kFadePaletteFast, ServiceRealTime);

  int frame = 1;
  while (frame < anim.frame_count()) {
    anim.DrawFrame(pseudoseenbuff.view(), frame++);
    engine::window::TheDisplay().PresentScaledFrame(pseudoseenbuff.bytes(),
                                                    pseudoseenbuff.width(),
                                                    pseudoseenbuff.height());
    TickScoreScreen(2);
  }
  anim.Close();

  ServiceRealTime();

  Alloc_Object(std::make_unique<ScorePrintClass>(
      TXT_SCORE_TOP, config::kIsFrench ? 113 : 130, 13, greenpal));
  TickScoreScreen(5);
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_COMMANDER, 27, 31, greenpal));
  TickScoreScreen(10);
  Alloc_Object(std::make_unique<ScorePrintClass>(
      TXT_BATTLES_WON,
      [] {
        if (config::kIsFrench) {
          return 113;
        }
        if (config::kIsGerman) {
          return 118;
        }
        return 126;
      }(),
      31, greenpal));
  TickScoreScreen(13);
  Alloc_Object(
      std::make_unique<ScorePrintClass>(TXT_KILLS_COLON, 249, 31, greenpal));
  TickScoreScreen(6);

  // Move all the scores over a notch if there's more games than can be shown
  // (which is known by Session.CurGame == MAX_MULTI_GAMES-1), dropping the
  // oldest game's kills.
  if (TheSession().CurGame == MAX_MULTI_GAMES - 1) {
    for (auto& i : TheSession().Score) {
      for (int k = 0; k < MAX_MULTI_GAMES - 1; k++) {
        base::At(i.Kills, k) = base::At(i.Kills, k + 1);
      }
    }
  }

  int y = 41;
  for (auto& i : TheSession().Score) {
    if (!std::string_view(i.Name).empty()) {
      // Build a font palette in the player's colour from the brightest five
      // steps of that colour's font ramp. Only the entries the score font
      // uses are set; the rest of `remap` stays uninitialized.
      const PlayerColorType color = i.Color;
      remap[8] = ThePalettes().color_remaps().at(color).FontRemap[11];
      remap[6] = ThePalettes().color_remaps().at(color).FontRemap[12];
      remap[4] = ThePalettes().color_remaps().at(color).FontRemap[13];
      remap[2] = ThePalettes().color_remaps().at(color).FontRemap[14];
      remap[14] = ThePalettes().color_remaps().at(color).FontRemap[15];

      Alloc_Object(std::make_unique<ScorePrintClass>(i.Name, 15, y, remap));
      TickScoreScreen(20);

      Alloc_Object(
          std::make_unique<ScorePrintClass>(Int_Print(i.Wins), 118, y, remap));
      TickScoreScreen(6);

      for (int k = 0; k <= std::min(TheSession().CurGame, MAX_MULTI_GAMES - 2);
           k++) {
        // A negative kill count marks a game the player was not in.
        if (base::At(i.Kills, k) >= 0) {
          Alloc_Object(std::make_unique<ScorePrintClass>(
              Int_Print(base::At(i.Kills, k)), 225 + (24 * k), y, remap));
          TickScoreScreen(6);
        }
      }
      y += 12;
    }
  }

  Alloc_Object(std::make_unique<ScorePrintClass>(
      TXT_CLICK_CONTINUE, config::kIsEnglish ? 109 : 95, 190, yellowpal));
  Cycle_Wait_Click(false);

  // Get rid of any text that Ctrl-Q cut short.
  for (int i = 0; i < kMaxScoreObjects; i++) {
    base::At(score_objects, i).reset();
  }

  TheThemePlayer().Queue(Theme::kNone);

  ThePalettes().black_palette().Set(kFadePaletteFast, nullptr);
  TheScreen().visible_view().Clear();
  ThePalettes().game_palette().Set();
  ControlQ = false;
  game::TheMouse().Show();
}

void ScoreClass::Init() {
  Score = 0;
  NKilled = 0;
  GKilled = 0;
  CKilled = 0;
  NBKilled = 0;
  GBKilled = 0;
  CBKilled = 0;
  NHarvested = 0;
  GHarvested = 0;
  CHarvested = 0;
  ElapsedTime = 0;
  RealTime.Reset();
}

}  // namespace ra
