// Tests for the debug keys, pressed in a real Game with no game data.

#include "td/debug/debug.h"

#include <filesystem>

#include "base/pooled.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/core/cell_size.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"
#include "td/assets/screen.h"
#include "td/core/cell.h"
#include "td/core/config.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/debug/debug_state.h"
#include "td/map/display.h"
#include "td/map/map.h"
#include "td/map/world.h"
#include "td/objects/aircraft.h"
#include "td/objects/cell.h"
#include "td/objects/house.h"
#include "td/objects/type.h"
#include "td/objects/unit.h"
#include "td/startup/game_state.h"
#include "td/startup/ui_test_util.h"
#include "td/ui/screenshot.h"

namespace td {
namespace {

using engine::window::Alt;
using enum engine::window::KeyNumber;

// The map view: its corner on the screen, below the tab bar, and the cell
// drawn there.
constexpr int kViewX = 0;
constexpr int kViewY = 16;
constexpr Cell kViewCell = Cell::FromXY(20, 30);
// A cell in the middle of the view.
constexpr Cell kCell = Cell::FromXY(28, 37);

// The whole map less its one-cell border, in cells.
constexpr base::Rect kWholeMap{1, 1, MAP_CELL_W - 2, MAP_CELL_H - 2};

// Where the center of `cell` is on the screen.
int ScreenX(const Cell cell) {
  return kViewX + ((cell.x() - kViewCell.x()) * game::kCellWidthPixels) +
         (game::kCellWidthPixels / 2);
}
int ScreenY(const Cell cell) {
  return kViewY + ((cell.y() - kViewCell.y()) * game::kCellHeightPixels) +
         (game::kCellHeightPixels / 2);
}

// The part of the map the player can use, in cells.
base::Rect PlayableArea() {
  return {TheMap().MapCellX, TheMap().MapCellY, TheMap().MapCellWidth,
          TheMap().MapCellHeight};
}

// A single-player game with a map the player has explored, whose developer
// keys are on.
class DebugKeyTest : public UiFixture {
 protected:
  DebugKeyTest() {
    TheObjectHeaps().house().Reset(1);
    TheObjectHeaps().unit().Reset(1);
    TheObjectHeaps().aircraft().Reset(4);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GOOD);
    ThePlayer()->IsHuman = true;
    TheGameState().active() = true;
    TheDebugState().set_developer_mode(true);
    TheMap().DisplayClass::Set_View_Dimensions(kViewX, kViewY);
    // Set_Tactical_Position() only asks for the next frame to move the view.
    TheMap().TacticalCoord = kViewCell.Center().Whole();
    for (int index = 0; index < MAP_CELL_TOTAL; index++) {
      TheMap().at(Cell::FromIndex(index)).IsVisible = true;
    }
    PointAt(kCell);
  }

  static void PointAt(const Cell cell) {
    game::TheMouse().RecordPosition(ScreenX(cell), ScreenY(cell));
  }
};

TEST_F(DebugKeyTest, OPutsAnOrcaOnTheMap) {
  Debug_Key(KN_O);

  ASSERT_EQ(TheObjectHeaps().aircraft().Count(), 1);
  const AircraftClass& orca = *TheObjectHeaps().aircraft().ActiveAt(0);
  EXPECT_EQ(orca.Class->Type, AIRCRAFT_ORCA);
  EXPECT_FALSE(orca.IsInLimbo);
  EXPECT_EQ(Cell::Containing(orca.Coord), kCell);
}

TEST_F(DebugKeyTest, AHelicopterThatDoesNotFitIsDeletedAgain) {
  TheMap().at(kCell).IsVisible = false;

  Debug_Key(KN_O);
  Debug_Key(KN_B);
  Debug_Key(KN_T);

  EXPECT_EQ(TheObjectHeaps().aircraft().Count(), 0);
}

TEST_F(DebugKeyTest, AltZWidensThePlayableAreaAndPutsItBack) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);

  Debug_Key(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), kWholeMap);

  Debug_Key(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), base::Rect(10, 20, 30, 40));
}

TEST_F(DebugKeyTest, AltZForgetsTheAreaOfTheMissionBefore) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);
  Debug_Key(Alt(KN_Z));
  // The next mission starts, on a map that is all playable.
  TheMap().Init_Clear();
  TheMap().MapClass::Set_Map_Dimensions(1, 1, MAP_CELL_W - 2, MAP_CELL_H - 2);

  Debug_Key(Alt(KN_Z));

  EXPECT_EQ(PlayableArea(), kWholeMap);
}

// As when the scenario editor resizes the map.
TEST_F(DebugKeyTest, AltZWidensAnAreaSetWhileItWasWidened) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);
  Debug_Key(Alt(KN_Z));
  TheMap().MapClass::Set_Map_Dimensions(50, 60, 10, 4);

  Debug_Key(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), kWholeMap);

  Debug_Key(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), base::Rect(50, 60, 10, 4));
}

TEST_F(DebugKeyTest, PPausesUntilAKeyIsPressed) {
  // The pause ends no frames of its own, and a script moves on frames.
  player().set_idle_pumps_per_frame(10);
  // P comes up again while the game is paused.
  player().At(2).KeyUp(KN_P).At(5).Key(KN_SPACE);

  Debug_Key(KN_P);

  EXPECT_TRUE(player().finished());
  EXPECT_TRUE(game::TheKeyboard().Peek().IsEmpty());
}

// Every key reaches Screenshot_Key() and then the debug keys, and both used to
// save the screen.
TEST_F(DebugKeyTest, KSavesOneScreenshot) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "This build takes no screenshots";
  }
  const std::filesystem::path old_directory = std::filesystem::current_path();
  const std::filesystem::path directory = GameFilePath("").parent_path();
  std::filesystem::current_path(directory);

  Screenshot_Key(KN_K);
  Debug_Key(KN_K);

  std::filesystem::current_path(old_directory);
  EXPECT_TRUE(std::filesystem::exists(directory / "scrsht00.pcx"));
  EXPECT_FALSE(std::filesystem::exists(directory / "scrsht01.pcx"));
}

// The game with a selected jeep.
class RangeCircleTest : public DebugKeyTest {
 protected:
  static void SelectJeepAt(const Cell cell) {
    auto* jeep = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GOOD);
    ASSERT_NE(jeep, nullptr);
    // As a scenario places its vehicles: without asking the cell.
    TheWorld().scenario_init()++;
    ASSERT_TRUE(jeep->Unlimbo(cell.Center(), game::Direction::kNorth));
    TheWorld().scenario_init()--;
    TheWorld().current_object().push_back(jeep);
  }

  // How many pixels of the screen's rows `top` up to `bottom` are `color`.
  static int CountPixels(const engine::gfx::PaletteIndex color, const int top,
                         const int bottom) {
    PixelView& view = TheScreen().visible_view();
    int count = 0;
    for (int y = top; y < bottom; y++) {
      for (int x = 0; x < view.width(); x++) {
        if (view.GetPixel(x, y) == color) {
          count++;
        }
      }
    }
    return count;
  }
};

TEST_F(RangeCircleTest, F7DrawsTheSightRangeAroundTheUnit) {
  SelectJeepAt(kCell);

  Debug_Key(KN_F7);

  PixelView& view = TheScreen().visible_view();
  const int radius = UnitTypeClass::As_Reference(UNIT_JEEP).SightRange *
                     game::kCellHeightPixels;
  EXPECT_EQ(view.GetPixel(ScreenX(kCell), ScreenY(kCell) - radius),
            game::kWhite);
  EXPECT_EQ(CountPixels(game::kWhite, 0, ScreenY(kCell) - radius - 1), 0);
}

TEST_F(RangeCircleTest, F7DrawsNothingOutsideTheMapView) {
  SelectJeepAt(kViewCell);

  Debug_Key(KN_F7);

  EXPECT_GT(CountPixels(game::kWhite, kViewY, 400), 0);
  EXPECT_EQ(CountPixels(game::kWhite, 0, kViewY), 0);
}

}  // namespace
}  // namespace td
