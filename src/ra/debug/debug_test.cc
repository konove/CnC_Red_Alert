// Tests for the debug keys, pressed in a real Game with no game data.

#include "ra/debug/debug.h"

#include <cstddef>
#include <vector>

#include "base/fixed.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/stream/archive.h"
#include "engine/stream/vector_sink.h"
#include "engine/window/keyboard.h"
#include "game/core/cell_size.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"
#include "ra/assets/screen.h"
#include "ra/core/cell.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/data/rules.h"
#include "ra/debug/debug_state.h"
#include "ra/map/display.h"
#include "ra/map/map.h"
#include "ra/map/vortex.h"
#include "ra/map/world.h"
#include "ra/objects/aircraft.h"
#include "ra/objects/cell.h"
#include "ra/objects/house.h"
#include "ra/objects/type.h"
#include "ra/objects/unit.h"
#include "ra/screens/hotkeys.h"
#include "ra/startup/game_state.h"
#include "ra/startup/ui_test_util.h"

namespace ra {
namespace {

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

// What a saved game holds of `vortex`.
std::vector<std::byte> Save(ChronalVortexClass& vortex) {
  std::vector<std::byte> bytes;
  VectorSink sink(bytes);
  // NOLINTNEXTLINE(misc-const-correctness): the call operator is non-const.
  ArchiveWriter writer(sink);
  writer(vortex);
  EXPECT_TRUE(writer.ok());
  return bytes;
}

// A single-player game with a map the player has explored, whose developer
// keys are on.
class DebugKeyTest : public UiFixture {
 protected:
  DebugKeyTest() {
    InitAircraftTypes();
    TheObjectHeaps().aircraft().Reset(4);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);
    ThePlayer()->IsHuman = true;
    TheGameState().active() = true;
    TheDebugState().set_developer_mode(true);
    TheMap().DisplayClass::Set_View_Dimensions(kViewX, kViewY);
    // Set_Tactical_Position() only asks for the next frame to move the view.
    TheMap().TacticalCoord = kViewCell.Center().Whole();
    for (int index = 0; index < MAP_CELL_TOTAL; index++) {
      TheMap().at(Cell::FromIndex(index)).IsMapped = true;
    }
    // Without the game's rules no ground lets anything cross it.
    GroundType& clear = TheRules().ground().at(LAND_CLEAR);
    clear.Cost.at(SPEED_TRACK) = Fixed(1);
    clear.Cost.at(SPEED_WHEEL) = Fixed(1);
    PointAt(kCell);
  }

  static void PointAt(const Cell cell) {
    game::TheMouse().RecordPosition(ScreenX(cell), ScreenY(cell));
  }
};

TEST_F(DebugKeyTest, BackspaceOpensTheVortexAtTheMouse) {
  // A vortex that moves in no direction, so that nothing in it is random.
  TheWorld().chronal_vortex().Set_Speed(0);
  ChronalVortexClass expected;
  expected.Set_Speed(0);
  expected.Appear(kCell.Center());

  HandleDebugKey(KN_BACKSPACE);

  EXPECT_TRUE(TheWorld().chronal_vortex().Is_Active());
  EXPECT_EQ(Save(TheWorld().chronal_vortex()), Save(expected));
}

TEST_F(DebugKeyTest, BackspaceOpensNoVortexOffTheMap) {
  game::TheMouse().RecordPosition(ScreenX(kCell), 10'000);

  HandleDebugKey(KN_BACKSPACE);

  EXPECT_FALSE(TheWorld().chronal_vortex().Is_Active());
}

TEST_F(DebugKeyTest, OPutsAHindOnTheMap) {
  HandleDebugKey(KN_O);

  ASSERT_EQ(TheObjectHeaps().aircraft().Count(), 1);
  const AircraftClass& hind = *TheObjectHeaps().aircraft().ActiveAt(0);
  EXPECT_EQ(hind.Class->Type, AIRCRAFT_HIND);
  EXPECT_FALSE(hind.IsInLimbo);
  EXPECT_EQ(Cell::Containing(hind.Coord), kCell);
}

TEST_F(DebugKeyTest, AHelicopterThatDoesNotFitIsDeletedAgain) {
  TheMap().at(kCell).IsMapped = false;

  HandleDebugKey(KN_O);
  HandleDebugKey(KN_B);

  EXPECT_EQ(TheObjectHeaps().aircraft().Count(), 0);
  EXPECT_EQ(ThePlayer()->CurAircraft, 0);
}

TEST_F(DebugKeyTest, AltZWidensThePlayableAreaAndPutsItBack) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), kWholeMap);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), base::Rect(10, 20, 30, 40));
}

TEST_F(DebugKeyTest, AltZForgetsTheAreaOfTheMissionBefore) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);
  HandleDebugKey(Alt(KN_Z));
  // The next mission starts.
  TheMap().MapClass::Set_Map_Dimensions(50, 60, 20, 25);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), kWholeMap);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), base::Rect(50, 60, 20, 25));
}

TEST_F(DebugKeyTest, CtrlF4TogglesTheShroudOnce) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "This build has no debug keys";
  }
  engine::window::KeyNumber key = Ctrl(KN_F4);
  Keyboard_Process(key);
  EXPECT_TRUE(TheDebugState().unshroud());

  key = Ctrl(KN_F4);
  Keyboard_Process(key);
  EXPECT_FALSE(TheDebugState().unshroud());
}

// A selected jeep that sees two cells far and has no weapon.
class RangeCircleTest : public DebugKeyTest {
 protected:
  static constexpr int kSightCells = 2;

  RangeCircleTest() {
    UnitTypeClass& type = UnitTypeClass::As_Reference(UNIT_JEEP);
    type.SightRange = kSightCells;
    type.PrimaryWeapon = nullptr;
  }

  static void SelectJeepAt(const Cell cell) {
    auto* jeep = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GREECE);
    ASSERT_NE(jeep, nullptr);
    ASSERT_TRUE(jeep->Unlimbo(cell.Center(), game::Direction::kNorth));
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

  HandleDebugKey(KN_F7);

  PixelView& view = TheScreen().visible_view();
  const int radius = kSightCells * game::kCellHeightPixels;
  EXPECT_EQ(view.GetPixel(ScreenX(kCell), ScreenY(kCell) - radius),
            game::kWhite);
  EXPECT_EQ(CountPixels(game::kWhite, 0, ScreenY(kCell) - radius - 1), 0);
}

TEST_F(RangeCircleTest, F7DrawsNothingOutsideTheMapView) {
  SelectJeepAt(kViewCell);

  HandleDebugKey(KN_F7);

  EXPECT_GT(CountPixels(game::kWhite, kViewY, 400), 0);
  EXPECT_EQ(CountPixels(game::kWhite, 0, kViewY), 0);
}

}  // namespace
}  // namespace ra
