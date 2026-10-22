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

/* $Header: /CounterStrike/EXPAND.CPP 7     3/17/97 1:05a Steve_tall $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : EXPAND.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 11/03/95 *
 *                                                                                             *
 *                  Last Update : Mar 01, 1997 [V.Grippi] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * EListClass::DrawItem -- Draws entry for expansion scenario. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/screens/expand.h"

#include <array>
#include <cstddef>
#include <cstdio>
#include <span>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/file/game_file.h"
#include "engine/file/ini_file.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/stream/byte_stream.h"
#include "engine/stream/span_source.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "game/ui/widget_skin.h"
#include "ra/ai/scenario.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/map/world.h"
#include "ra/startup/conquer.h"
#include "ra/startup/init.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wolstrng.h"

namespace ra {

// #define CS_DEBUG

namespace {

// Stores the [Basic] Name of the scenario file `file` in `name`, "x" when it
// has none. Only the head of the file is read, which is where the section is.
void ReadScenarioName(ByteStream& file, std::span<char> name) {
  // The head of the file, plus a line end and the terminator.
  constexpr int kHeadSize = 2000;
  std::array<char, kHeadSize + 3> head{};
  file.Read(std::span<char>(head), kHeadSize);
  base::At(head, kHeadSize) = '\r';
  base::At(head, kHeadSize + 1) = '\n';
  base::At(head, kHeadSize + 2) = '\0';

  // The text ends at its first NUL, as the old scan of it did.
  const std::string_view text(head.data());
  SpanSource source(std::as_bytes(std::span(text)));
  engine::file::IniFile scenario;
  scenario.Load(source);
  base::SafeCopy(name, scenario.GetString("Basic", "Name", "x"));
}

}  // namespace

/***********************************************************************************************
 * Expansion_CS_Present -- Is the Counterstrike expansion available? *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   true if counterstrike installed *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 3/5/97 1:59PM ST : Fixed to check for EXPAND.MIX *
 *=============================================================================================*/
bool Expansion_CS_Present() {
  //	ajw 9/29/98
  return Is_Counterstrike_Installed();
  //	DiskFile file("EXPAND.MIX");
  //	return(file.IsAvailable());
}

/***********************************************************************************************
 * Expansion_AM_Present -- Is the Aftermath expansion available? *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing *
 *                                                                                             *
 * OUTPUT:   true if AfterMath is installed *
 *                                                                                             *
 * WARNINGS: None *
 *                                                                                             *
 * HISTORY: * 7/9/97 1:59PM BG : Fixed to check for EXPAND2.MIX *
 *=============================================================================================*/
bool Expansion_AM_Present() {
  //	ajw 9/29/98
  return Is_Aftermath_Installed();
  //	DiskFile file("EXPAND2.MIX");
  //	return(file.IsAvailable());
}

static const char* ExpandNames[] = {"SCG20EA", "SCG21EA", "SCG22EA", "SCG23EA",
                                    "SCG24EA", "SCG26EA", "SCG27EA", "SCG28EA",
                                    "SCU31EA", "SCU32EA", "SCU33EA", "SCU34EA",
                                    "SCU35EA", "SCU36EA", "SCU37EA", "SCU38EA",
                                    "SCG43EA",  // Harbor Reclamation
                                    "SCG41EA",  // In the nick of time
                                    "SCG40EA",  // Caught in the act
                                    "SCG42EA",  // Production Disruption
                                    "SCG47EA",  // Negotiations
                                    "SCG45EA",  // Monster Tank Madness
                                    "SCG44EA",  // Time Flies
                                    "SCG48EA",  // Absolut MADness
                                    "SCG46EA",  // Pawn

                                    "SCU43EA",  // Testing Grounds
                                    "SCU40EA",  // Shock Therapy
                                    "SCU42EA",  // Let's Make a Steal
                                    "SCU41EA",  // Test Drive
                                    "SCU45EA",  // Don't Drink The Water
                                    "SCU44EA",  // Situation Critical
                                    "SCU46EA",  // Brothers in Arms
                                    "SCU47EA",  // Deus Ex Machina
                                    "SCU48EA",  // Grunyev Revolution
                                    nullptr};

[[maybe_unused]] static const char* TestNames2[] = {
    "SCG01EA", "SCG02EA", "SCG03EA", "SCG04EA", "SCG05EA", "SCG06EA",
    "SCG07EA", "SCG08EA", "SCU01EA", "SCU02EA", "SCU03EA", "SCU04EA",
    "SCU05EA", "SCU06EA", "SCU07EA", "SCU08EA", "SCU09EA", nullptr};

// Translated Counterstrike mission names, in scenario order.
static const char* const kGermanMissionNames[] = {
    "Zusammenstoss", "Unter Tage", "Kontrollierte Verbrennung",
    "Griechenland 1 - Stavros", "Griechenland 2 - Evakuierung",
    "Sibirien 1 - Frische Spuren", "Sibirien 2 - In der Falle",
    "Sibirien 3 - Wildnis", "Das Feld der Ehre", "Belagerung", "Mausefalle",
    "Teslas Erbe", "Soldat Volkov", "Die Spitze der Welt", "Paradoxe Gleichung",
    "Nukleare Eskalation",
    "Ein sicherer Hafen",             //	"SCG43EA",		// Harbor Reclamation
    "Zeitkritische Routine",          //	"SCG41EA",		// In the nick
                                      // of time
    "Auf frischer Tat ertappt",       //	"SCG40EA",		// Caught in the
                                      // act
    "Drastischer Baustopp",           //	"SCG42EA",		// Production Disruption
    "Harte Verhandlungen",            //	"SCG47EA",		// Negotiations
    "Ferngelenktes Kriegsspielzeug",  //	"SCG45EA",		//
                                      // Monster Tank Madness
    "Licht aus",                      //	"SCG44EA",		// Time Flies
    "Molekulare Kriegsführung",       //	"SCG48EA",		// Absolut
                                      // MADness
    "Bauernopfer",                    //	"SCG46EA",		// Pawn

    "Testgelände",                  //	"SCU43EA",		// Testing Grounds
    "Schocktherapie",               //	"SCU40EA",		// Shock Therapy
    "Der Letzte seiner Art",        //	"SCU42EA",		// Let's Make a
                                    // Steal
    "Probefahrt",                   //	"SCU41EA",		// Test Drive
    "Schlaftrunk",                  //	"SCU45EA",		// Don't Drink The Water
    "Der jüngste Tag",              //	"SCU44EA",		// Situation Critical
    "Waffenbrüder",                 //	"SCU46EA",		// Brothers in Arms
    "Deus Ex Machina",              //	"SCU47EA",		// Deus Ex Machina
    "Die Replikanten von Grunyev",  //	"SCU48EA",		// Grunyev
                                    // Revolution
    nullptr};

static const char* const kFrenchMissionNames[] = {
    "Gaz Sarin 1: Ravitaillement Fatal",
    "Gaz Sarin 2: En Sous-sol",
    "Gaz Sarin 3: Attaque Chirurgicale",
    "Grèce Occupée 1: Guerre Privée",
    "Grèce Occupée 2: Evacuation",
    "Conflit Sibérien 1: Traces Fraîches",
    "Conflit Sibérien 2: Pris au Piège",
    "Conflit Sibérien 3: Terres de Glace",
    "Mise à l'Epreuve",
    "Assiégés",
    "La Souricière",
    "L'Héritage de Tesla",
    "Tandem de Choc",
    "Jusqu'au Sommet du Monde",
    "Effets Secondaires",
    "Intensification nucléaire",
    "Le vieux port",           //	"SCG43EA",		// Harbor Reclamation
    "Juste à temps",           //	"SCG41EA",		// In the nick of time
    "La main dans le sac",     //	"SCG40EA",		// Caught in the act
    "Production interrompue",  //	"SCG42EA",		// Production
                               // Disruption
    "Négociations",            //	"SCG47EA",		// Negotiations
    "Tanks en folie!",         //	"SCG45EA",		// Monster Tank Madness
    "Le temps passe",          //	"SCG44EA",		// Time Flies
    "Démence absolue",         //	"SCG48EA",		// Absolut MADness
    "Le pion",                 //	"SCG46EA",		// Pawn

    "Terrains d'essais",         //	"SCU43EA",		// Testing Grounds
    "Thérapie de choc",          //	"SCU40EA",		// Shock Therapy
    "Au voleur!",                //	"SCU42EA",		// Let's Make a Steal
    "Essai de conduite",         //	"SCU41EA",		// Test Drive
    "Ne buvez pas la tasse",     //	"SCU45EA",		// Don't Drink
                                 // The Water
    "Situation critique",        //	"SCU44EA",		// Situation Critical
    "Frères d'armes",            //	"SCU46EA",		// Brothers in Arms
    "Deus Ex Machina",           //	"SCU47EA",		// Deus Ex Machina
    "La Révolution de Grunyev",  //	"SCU48EA",		// Grunyev
                                 // Revolution

    nullptr,
};

// The name table for this build's language, indexed by scenario number minus
// kMissionNameOffset. English builds take the name from the INI instead.
[[maybe_unused]] static const std::span<const char* const>
    kTranslatedMissionNames =
        config::kIsGerman ? std::span<const char* const>(kGermanMissionNames)
                          : std::span<const char* const>(kFrenchMissionNames);
inline constexpr int kMissionNameOffset = 20;

#define kOptionWidth 560
#define kOptionHeight 332
#define kOptionX ((640 - kOptionWidth) / 2)
#define kOptionY ((400 - kOptionHeight) / 2)

struct EObjectClass {
  HousesType House;
  int Scenario;
  char Name[128];
  char FullName[128];
};

// List box of expansion scenarios. Each line is an EObjectClass (scenario
// number, side and description) kept alongside the line's text.
class EListClass : public game::ListBox {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  EListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
             const base::Rect& region, FontType font, TextPrintType flags,
             std::span<const std::byte> up, std::span<const std::byte> down)
      : game::ListBox(skin, id, region, font, flags, up, down) {}
  // Appends a copy of `obj`, returning its index.
  int Add_Object(const EObjectClass& obj) {
    Objects.push_back(obj);
    return game::ListBox::AddItem(obj.Name);
  }
  [[nodiscard]] const EObjectClass& Get_Object(int index) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return Objects.at(base::ToSize(index));
  }
  // The selected scenario. Only valid while the list is not empty.
  [[nodiscard]] const EObjectClass& Current_Object() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return Objects.at(base::ToSize(selected_index()));
  }
  void RemoveItem(int index) override {
    if (index >= 0 && index < Count()) {
      Objects.erase(Objects.begin() + index);
      game::ListBox::RemoveItem(index);
    }
  }

 protected:
  void DrawItem(PixelView& view, int index, int x, int y, int width,
                bool selected) override;

 private:
  // One per item, parallel to List.
  std::vector<EObjectClass> Objects;
};

/***********************************************************************************************
 * EListClass::DrawItem -- Draws entry for expansion scenario. *
 *                                                                                             *
 *    This overrides the normal list class draw action so that the scenario name
 *will be       * displayed along with the house name. *
 *                                                                                             *
 * INPUT:   index    -- The index of the entry that should be drawn. *
 *                                                                                             *
 *          x,y      -- Coordinate of upper left region to draw the entry into.
 **
 *                                                                                             *
 *          width    -- Width of region (pixels) to draw the entry. *
 *                                                                                             *
 *          selected -- Is this entry considered selected? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/17/1995 JLB : Created. *
 *=============================================================================================*/
void EListClass::DrawItem(PixelView& view, int index, int x, int y, int width,
                          bool selected) {
  char buffer[128];
  RemapControlType* scheme = Get_Color_Scheme();

  int text = TXT_NONE;
  if (Get_Object(index).House == HOUSE_GOOD) {
    text = TXT_ALLIES;
  } else {
    text = TXT_SOVIET;
  }
  absl::SNPrintF(buffer, sizeof(buffer), "%s: %s", TextString(text),
                 Get_Object(index).Name);

  TextPrintType flags = print_flags();

  if (selected) {
    flags = flags | TPF_BRIGHT_COLOR;
    view.FillRect(base::Rect{x, y, width, line_height()},
                  engine::gfx::PaletteIndex{1});
  } else {
    if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
      flags = flags | TPF_MEDIUM_COLOR;
    }
  }

  TextPrinter(view, {scheme, game::kTransparentBlack, font().As<FontType>(),
                     flags & ~TPF_CENTER})
      .PrintClipped(buffer, {x + 100, y}, width, tabs());
}

bool Expansion_Dialog(bool bCounterstrike)  //	If not bCounterstrike, then this
                                            // was called for Aftermath.
{
  game::GadgetList buttons;

  game::TextButton ok(
      kUiSkin, 200, TXT_OK, kButtonFont, kButtonFlags,
      base::Point{kOptionX + 40, kOptionY + kOptionHeight - 50});
  game::TextButton cancel(
      kUiSkin, 201, TXT_CANCEL, kButtonFont, kButtonFlags,
      base::Point{kOptionX + kOptionWidth - 85, kOptionY + kOptionHeight - 50});

  EListClass list(kUiSkin, 202,
                  base::Rect{kOptionX + 35, kOptionY + 30, kOptionWidth - 70,
                             kOptionHeight - 85},
                  kButtonFont, kButtonFlags,
                  MixArchive::RetrieveData("BTN-UP.SHP"),
                  MixArchive::RetrieveData("BTN-DN.SHP"));
  buttons.Add(ok);
  buttons.AddAfter(cancel, ok);
  buttons.AddAfter(list, ok);

  /*
  **	Add in all the expansion scenarios.
  */
  char buffer[128];
  char buffer2[128];
  for (int index = 20; index < 36 + 18; index++) {
#ifndef CS_DEBUG
    base::SafeCopy(buffer, base::At(ExpandNames, index - 20));
    base::SafeCopy(buffer2, base::At(ExpandNames, index - 20));
#else
    base::SafeCopy(buffer, TestNames2[index]);
    base::SafeCopy(buffer2, TestNames2[index]);
#endif
    if (buffer[0] == 0) {
      break;
    }

    base::SafeAppend(buffer, ".INI");
    base::SafeAppend(buffer2, ".INI");
    TheScenario().Set_Scenario_Name(buffer);
    TheScenario().Scenario = index;
    bool bOk = false;
    if (index < 36) {
      bOk = bCounterstrike;
    } else {
      bOk = !bCounterstrike;
    }

    const auto file = bOk ? OpenGameFile(buffer) : nullptr;
    if (file) {
      EObjectClass obj{};
      switch (buffer[2]) {
        case 'G':
        case 'g':
          ReadScenarioName(*file, buffer);
          if constexpr (config::kIsEnglish) {
            base::SafeCopy(obj.Name, buffer);
          } else {
            base::SafeCopy(obj.Name,
                           base::At(kTranslatedMissionNames,
                                    base::ToSize(index - kMissionNameOffset)));
          }
          base::SafeCopy(obj.FullName, buffer2);
          obj.House = HOUSE_GOOD;
          obj.Scenario = index;
          list.Add_Object(obj);
          break;

        case 'U':
        case 'u':
          ReadScenarioName(*file, buffer);
          if constexpr (config::kIsEnglish) {
            base::SafeCopy(obj.Name, buffer);
          } else {
            base::SafeCopy(obj.Name,
                           base::At(kTranslatedMissionNames,
                                    base::ToSize(index - kMissionNameOffset)));
          }
          base::SafeCopy(obj.FullName, buffer2);
          obj.House = HOUSE_BAD;
          obj.Scenario = index;
          list.Add_Object(obj);
          break;

        default:
          break;
      }
    }
  }

  PixelView& view = TheScreen().visible_view();
  bool display = true;
  bool process = true;
  bool okval = true;

  while (process) {

    ServiceRealTime();

    if (display) {
      display = false;

      game::TheMouse().Hide();

      /*
      **	Load the background picture.
      */
      Load_Title_Page();
      ThePalettes().title_palette().Set();

      Dialog_Box(kOptionX, kOptionY, kOptionWidth, kOptionHeight);
      if (bCounterstrike) {
        Draw_Caption(view, TXT_WOL_CS_MISSIONS, kOptionX, kOptionY,
                     kOptionWidth);
      } else {
        Draw_Caption(view, TXT_WOL_AM_MISSIONS, kOptionX, kOptionY,
                     kOptionWidth);
      }
      buttons.DrawAll(view);
      game::TheMouse().Show();
    }

    const engine::window::KeyNumber input = buttons.Input(view).key;
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(200):
        TheWorld().whom() = list.Current_Object().House;
        TheScenario().Scenario = list.Current_Object().Scenario;
        base::SafeCopy(TheScenario().ScenarioName,
                       list.Current_Object().FullName);
        process = false;
        okval = true;
        break;

      case engine::window::KN_ESC:
      case engine::window::ButtonKey(201):
        process = false;
        okval = false;
        break;

      case engine::window::KN_RETURN:
        TheWorld().whom() = list.Current_Object().House;
        TheScenario().Scenario = list.Current_Object().Scenario;
        base::SafeCopy(TheScenario().ScenarioName,
                       list.Current_Object().FullName);
        process = false;
        okval = true;
        break;

      default:
        break;
    }
  }

  return okval;
}

}  // namespace ra
