// Tests for the debug keys, pressed in a real Game with no game data.

#include "td/debug/debug_keys.h"

#include <filesystem>

#include "base/pooled.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/display.h"
#include "engine/window/keyboard.h"
#include "game/core/cell_size.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"
#include "td/ai/team.h"
#include "td/ai/team_type.h"
#include "td/assets/screen.h"
#include "td/core/cell.h"
#include "td/core/config.h"
#include "td/core/const.h"
#include "td/core/coordinate.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/debug/debug_report.h"
#include "td/debug/debug_state.h"
#include "td/map/display.h"
#include "td/map/gscreen.h"
#include "td/map/map.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/objects/aircraft.h"
#include "td/objects/anim.h"
#include "td/objects/cell.h"
#include "td/objects/house.h"
#include "td/objects/type.h"
#include "td/objects/unit.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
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

  // A jeep of the player's in `cell`, the only object selected.
  static UnitClass* SelectJeepAt(const Cell cell) {
    auto* jeep = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GOOD);
    EXPECT_NE(jeep, nullptr);
    // As a scenario places its vehicles: without asking the cell.
    TheWorld().scenario_init()++;
    EXPECT_TRUE(jeep->Unlimbo(cell.Center(), game::Direction::kNorth));
    TheWorld().scenario_init()--;
    TheWorld().current_object().push_back(jeep);
    return jeep;
  }
};

TEST_F(DebugKeyTest, OPutsAnOrcaOnTheMap) {
  HandleDebugKey(KN_O);

  ASSERT_EQ(TheObjectHeaps().aircraft().Count(), 1);
  const AircraftClass& orca = *TheObjectHeaps().aircraft().ActiveAt(0);
  EXPECT_EQ(orca.Class->Type, AIRCRAFT_ORCA);
  EXPECT_FALSE(orca.IsInLimbo);
  EXPECT_EQ(Cell::Containing(orca.Coord), kCell);
}

TEST_F(DebugKeyTest, AHelicopterThatDoesNotFitIsDeletedAgain) {
  TheMap().at(kCell).IsVisible = false;

  HandleDebugKey(KN_O);
  HandleDebugKey(KN_B);
  HandleDebugKey(KN_T);

  EXPECT_EQ(TheObjectHeaps().aircraft().Count(), 0);
}

TEST_F(DebugKeyTest, BPutsAnApacheOnTheMap) {
  HandleDebugKey(KN_B);

  ASSERT_EQ(TheObjectHeaps().aircraft().Count(), 1);
  EXPECT_EQ(TheObjectHeaps().aircraft().ActiveAt(0)->Class->Type,
            AIRCRAFT_HELICOPTER);
}

TEST_F(DebugKeyTest, TPutsATransportOnTheMap) {
  HandleDebugKey(KN_T);

  ASSERT_EQ(TheObjectHeaps().aircraft().Count(), 1);
  EXPECT_EQ(TheObjectHeaps().aircraft().ActiveAt(0)->Class->Type,
            AIRCRAFT_TRANSPORT);
}

TEST_F(DebugKeyTest, AHelicopterPastTheLimitIsNotMade) {
  TheObjectHeaps().aircraft().Reset(1);
  HandleDebugKey(KN_O);
  PointAt(Cell::FromXY(30, 37));

  HandleDebugKey(KN_B);

  EXPECT_EQ(TheObjectHeaps().aircraft().Count(), 1);
}

TEST_F(DebugKeyTest, GraveExplodesAtTheMouse) {
  TheObjectHeaps().anim().Reset(4);
  const UnitClass* jeep = SelectJeepAt(kCell);
  const int strength = jeep->Strength;

  HandleDebugKey(KN_GRAVE);

  ASSERT_GE(TheObjectHeaps().anim().Count(), 1);
  EXPECT_EQ(Cell::Containing(TheObjectHeaps().anim().ActiveAt(0)->Coord),
            kCell);
  // It is gone, or at least hurt.
  EXPECT_TRUE(TheObjectHeaps().unit().Count() == 0 ||
              jeep->Strength < strength);
}

TEST_F(DebugKeyTest, CtrlDShowsAndHidesTheOverlay) {
  const engine::window::Display& display = engine::window::TheDisplay();
  ASSERT_EQ(display.debug_source(), nullptr);

  HandleDebugKey(engine::window::Ctrl(KN_D));
  EXPECT_NE(dynamic_cast<const DebugReport*>(display.debug_source()), nullptr);

  HandleDebugKey(engine::window::Ctrl(KN_D));
  EXPECT_EQ(display.debug_source(), nullptr);
}

TEST_F(DebugKeyTest, CtrlKStartsTheRecording) {
  HandleDebugKey(Ctrl(KN_K));

  EXPECT_TRUE(ScreenRecording);
  ScreenRecording = false;
}

TEST_F(DebugKeyTest, AltBTogglesInstantBuilding) {
  HandleDebugKey(Alt(KN_B));
  EXPECT_TRUE(TheDebugState().instant_build());

  HandleDebugKey(Alt(KN_B));
  EXPECT_FALSE(TheDebugState().instant_build());
}

TEST_F(DebugKeyTest, CLetsThePlayerBuildEverything) {
  ThePlayer()->IsRecalcNeeded = false;

  HandleDebugKey(KN_C);

  EXPECT_TRUE(TheDebugState().build_anything());
  EXPECT_TRUE(ThePlayer()->IsRecalcNeeded);
  EXPECT_TRUE(ThePlayer()->Has_Nuke_Device());

  HandleDebugKey(KN_C);
  EXPECT_FALSE(TheDebugState().build_anything());
}

TEST_F(DebugKeyTest, MWithAModifierGivesThePlayerMoney) {
  HandleDebugKey(Shift(KN_M));
  HandleDebugKey(Alt(KN_M));
  HandleDebugKey(Ctrl(KN_M));

  EXPECT_EQ(ThePlayer()->Credits, 30'000);
}

TEST_F(DebugKeyTest, SlashRunsTheSpecialOptionsInASinglePlayerGame) {
  player().At(2).Key(KN_ESC);

  HandleDebugKey(KN_SLASH);

  EXPECT_TRUE(player().finished());
  EXPECT_EQ(TheGameState().special_dialog(), SDLG_NONE);
}

TEST_F(DebugKeyTest, SlashAsksForTheSpecialOptionsInAMultiplayerGame) {
  TheSession().type() = GAME_NULL_MODEM;

  HandleDebugKey(KN_SLASH);

  EXPECT_EQ(TheGameState().special_dialog(), SDLG_SPECIAL);
}

TEST_F(DebugKeyTest, AltWWinsTheMission) {
  HandleDebugKey(Alt(KN_W));

  EXPECT_TRUE(ThePlayer()->IsToWin);
  EXPECT_FALSE(ThePlayer()->IsToLose);
}

TEST_F(DebugKeyTest, AltLLosesTheMission) {
  HandleDebugKey(Alt(KN_L));

  EXPECT_TRUE(ThePlayer()->IsToLose);
  EXPECT_FALSE(ThePlayer()->IsToWin);
}

TEST_F(DebugKeyTest, CtrlFTogglesTheTraceOfThePathSearch) {
  HandleDebugKey(Ctrl(KN_F));
  EXPECT_TRUE(TheDebugState().trace_path_search());

  HandleDebugKey(Ctrl(KN_F));
  EXPECT_FALSE(TheDebugState().trace_path_search());
}

TEST_F(DebugKeyTest, DeleteRemovesTheSelectedUnit) {
  SelectJeepAt(kCell)->IsSelected = true;

  HandleDebugKey(KN_DELETE);

  EXPECT_EQ(TheObjectHeaps().unit().Count(), 0);
  EXPECT_TRUE(TheWorld().current_object().empty());
  EXPECT_EQ(TheMap().at(kCell).Cell_Occupier(), nullptr);
}

TEST_F(DebugKeyTest, ShiftDeleteDamagesTheSelectedUnit) {
  const UnitClass* jeep = SelectJeepAt(kCell);
  const int strength = jeep->Strength;

  HandleDebugKey(Shift(KN_DELETE));

  ASSERT_EQ(TheObjectHeaps().unit().Count(), 1);
  EXPECT_LT(jeep->Strength, strength);
}

TEST_F(DebugKeyTest, KeysForTheSelectedObjectNeedOne) {
  SelectJeepAt(kCell);
  TheWorld().current_object().clear();

  HandleDebugKey(KN_DELETE);
  HandleDebugKey(Shift(KN_DELETE));
  HandleDebugKey(KN_F7);

  EXPECT_EQ(TheObjectHeaps().unit().Count(), 1);
}

TEST_F(DebugKeyTest, DDisbandsATeam) {
  TheObjectHeaps().team_type().Reset(1);
  TheObjectHeaps().team().Reset(2);
  const auto* team_type = base::NewPooled<TeamType>();
  ASSERT_NE(team_type, nullptr);
  ASSERT_NE(base::NewPooled<TeamClass>(team_type, ThePlayer()), nullptr);

  HandleDebugKey(KN_D);
  EXPECT_EQ(TheObjectHeaps().team().Count(), 0);

  // With no team left it does nothing.
  HandleDebugKey(KN_D);
  EXPECT_EQ(TheObjectHeaps().team().Count(), 0);
}

TEST_F(DebugKeyTest, F3TogglesTheCellNumbers) {
  HandleDebugKey(KN_F3);
  EXPECT_TRUE(TheDebugState().show_cell_info());

  HandleDebugKey(KN_F3);
  EXPECT_FALSE(TheDebugState().show_cell_info());
}

TEST_F(DebugKeyTest, F4TogglesTheShroudInASinglePlayerGameOnly) {
  HandleDebugKey(KN_F4);
  EXPECT_TRUE(TheDebugState().unshroud());

  TheSession().type() = GAME_NULL_MODEM;
  HandleDebugKey(KN_F4);
  EXPECT_TRUE(TheDebugState().unshroud());
}

TEST_F(DebugKeyTest, CtrlF4TogglesTheShroudInAnyGame) {
  TheSession().type() = GAME_NULL_MODEM;

  HandleDebugKey(Ctrl(KN_F4));
  EXPECT_TRUE(TheDebugState().unshroud());

  HandleDebugKey(Ctrl(KN_F4));
  EXPECT_FALSE(TheDebugState().unshroud());
}

TEST_F(DebugKeyTest, AKeyThatIsNoDebugKeyDoesNothing) {
  SelectJeepAt(kCell);

  HandleDebugKey(KN_Y);

  EXPECT_EQ(TheObjectHeaps().unit().Count(), 1);
  EXPECT_FALSE(TheDebugState().unshroud());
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
  // The next mission starts, on a map that is all playable.
  TheMap().Init_Clear();
  TheMap().MapClass::Set_Map_Dimensions(1, 1, MAP_CELL_W - 2, MAP_CELL_H - 2);

  HandleDebugKey(Alt(KN_Z));

  EXPECT_EQ(PlayableArea(), kWholeMap);
}

// As when the scenario editor resizes the map.
TEST_F(DebugKeyTest, AltZWidensAnAreaSetWhileItWasWidened) {
  TheMap().MapClass::Set_Map_Dimensions(10, 20, 30, 40);
  HandleDebugKey(Alt(KN_Z));
  TheMap().MapClass::Set_Map_Dimensions(50, 60, 10, 4);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), kWholeMap);

  HandleDebugKey(Alt(KN_Z));
  EXPECT_EQ(PlayableArea(), base::Rect(50, 60, 10, 4));
}

TEST_F(DebugKeyTest, PPausesUntilAKeyIsPressed) {
  // The pause ends no frames of its own, and a script moves on frames.
  player().set_idle_pumps_per_frame(10);
  // P comes up again while the game is paused.
  player().At(2).KeyUp(KN_P).At(5).Key(KN_SPACE);

  HandleDebugKey(KN_P);

  EXPECT_TRUE(player().finished());
  EXPECT_TRUE(game::TheKeyboard().Peek().IsEmpty());
}

// Once: with a second handler of the same key the money would double.
TEST_F(DebugKeyTest, KeyboardProcessPassesOnTheDevelopersKeys) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "This build has no debug keys";
  }
  engine::window::KeyNumber key = Ctrl(KN_M);

  Keyboard_Process(key);

  EXPECT_EQ(ThePlayer()->Credits, 10'000);
}

TEST_F(DebugKeyTest, ThePlaytestersAltWIsTakenBeforeTheDevelopers) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "This build has no debug keys";
  }
  TheDebugState().set_playtest(true);
  ThePlayer()->Blockage = 3;
  engine::window::KeyNumber key = Alt(KN_W);

  Keyboard_Process(key);

  EXPECT_TRUE(ThePlayer()->IsToWin);
  EXPECT_EQ(ThePlayer()->Blockage, 0);
  EXPECT_EQ(key, KN_NONE);
}

TEST_F(DebugKeyTest, AltWDoesNothingForAnOrdinaryPlayer) {
  TheDebugState().set_developer_mode(false);
  engine::window::KeyNumber key = Alt(KN_W);

  Keyboard_Process(key);

  EXPECT_FALSE(ThePlayer()->IsToWin);
}

TEST_F(DebugKeyTest, FreeScrollingAndThePathTraceHaveAKeyEach) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "This build has no debug keys";
  }
  engine::window::KeyNumber key = KN_F;
  Keyboard_Process(key);
  EXPECT_TRUE(TheOptions().IsFreeScroll);
  EXPECT_FALSE(TheDebugState().trace_path_search());

  key = Ctrl(KN_F);
  Keyboard_Process(key);
  EXPECT_TRUE(TheOptions().IsFreeScroll);
  EXPECT_TRUE(TheDebugState().trace_path_search());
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
  HandleDebugKey(KN_K);

  std::filesystem::current_path(old_directory);
  EXPECT_TRUE(std::filesystem::exists(directory / "scrsht00.pcx"));
  EXPECT_FALSE(std::filesystem::exists(directory / "scrsht01.pcx"));
}

class RangeCircleTest : public DebugKeyTest {
 protected:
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
  const int radius = UnitTypeClass::As_Reference(UNIT_JEEP).SightRange *
                     game::kCellHeightPixels;
  EXPECT_EQ(view.GetPixel(ScreenX(kCell), ScreenY(kCell) - radius),
            game::kWhite);
  EXPECT_EQ(CountPixels(game::kWhite, 0, ScreenY(kCell) - radius - 1), 0);
}

TEST_F(RangeCircleTest, F7DrawsTheWeaponRangeInRed) {
  const UnitClass* jeep = SelectJeepAt(kCell);

  HandleDebugKey(KN_F7);

  // The circle is around the muzzle, which is a little off the unit's center.
  const Coordinate muzzle = jeep->Fire_Coord(0);
  // Straight up, where the range in leptons is whole pixels.
  const int range = Weapons.at(jeep->Class->Primary).Range *
                    game::kCellHeightPixels / game::kCellWidthLeptons;
  int x = 0;
  int y = 0;
  ASSERT_TRUE(TheMap().Coord_To_Pixel(muzzle, x, y));
  EXPECT_EQ(TheScreen().visible_view().GetPixel(kViewX + x, kViewY + y - range),
            game::kRed);
}

TEST_F(RangeCircleTest, F7DrawsNoWeaponRangeForAnUnarmedUnit) {
  auto* harvester = base::NewPooled<UnitClass>(UNIT_HARVESTER, HOUSE_GOOD);
  ASSERT_NE(harvester, nullptr);
  TheWorld().scenario_init()++;
  ASSERT_TRUE(harvester->Unlimbo(kCell.Center(), game::Direction::kNorth));
  TheWorld().scenario_init()--;
  TheWorld().current_object().push_back(harvester);

  HandleDebugKey(KN_F7);

  EXPECT_GT(CountPixels(game::kWhite, kViewY, 400), 0);
  EXPECT_EQ(CountPixels(game::kRed, 0, 400), 0);
}

TEST_F(RangeCircleTest, F7DrawsNothingOutsideTheMapView) {
  SelectJeepAt(kViewCell);

  HandleDebugKey(KN_F7);

  EXPECT_GT(CountPixels(game::kWhite, kViewY, 400), 0);
  EXPECT_EQ(CountPixels(game::kWhite, 0, kViewY), 0);
}

}  // namespace
}  // namespace td
