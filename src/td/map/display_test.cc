// Tests how DisplayClass turns positions on the screen into places on the map,
// against the map of a real Game.

#include "td/map/display.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "base/pooled.h"
#include "base/rect.h"
#include "game/core/cell_size.h"
#include "gtest/gtest.h"
#include "td/core/cell.h"
#include "td/core/coordinate.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/core/object_heaps.h"
#include "td/map/world.h"
#include "td/net/event.h"
#include "td/net/network.h"
#include "td/objects/house.h"
#include "td/objects/unit.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

// A view of 20 by 10 cells, away from the screen's corner on both axes so that
// there are positions left of it and above it.
class DisplayTest : public GameFixture {
 protected:
  static constexpr int kViewX = 32;
  static constexpr int kViewY = 16;
  static constexpr int kViewWidth = 20 * game::kCellWidthPixels;
  static constexpr int kViewHeight = 10 * game::kCellHeightPixels;
  // The cell in the view's upper left corner.
  static constexpr Cell kViewCell = Cell::FromXY(30, 20);

  void SetUp() override {
    GameFixture::SetUp();
    TheMap().TacPixelX = kViewX;
    TheMap().TacPixelY = kViewY;
    TheMap().TacLeptonWidth = Cell_To_Lepton(20);
    TheMap().TacLeptonHeight = Cell_To_Lepton(10);
    TheMap().TacticalCoord = kViewCell.Center().Whole();
  }

  // Not the radar's version, which also takes a position on the radar map.
  static Cell CellAt(const int x, const int y) {
    return TheMap().DisplayClass::Click_Cell_Calc(x, y);
  }
};

TEST_F(DisplayTest, TacticalRectIsTheViewOnTheScreen) {
  EXPECT_EQ(TheMap().tactical_rect(),
            base::Rect(kViewX, kViewY, kViewWidth, kViewHeight));
}

// Unlike the position Pixel_To_Coord() takes.
TEST_F(DisplayTest, CoordToPixelAnswersRelativeToTheView) {
  int x = -1;
  int y = -1;
  ASSERT_TRUE(TheMap().Coord_To_Pixel(TheMap().TacticalCoord, x, y));
  EXPECT_EQ(x, 0);
  EXPECT_EQ(y, 0);
}

TEST_F(DisplayTest, ClickCellCalcFindsTheCellsInTheViewsCorners) {
  EXPECT_EQ(CellAt(kViewX, kViewY), kViewCell);
  EXPECT_EQ(CellAt(kViewX + kViewWidth - 1, kViewY + kViewHeight - 1),
            Cell::FromXY(49, 29));
}

TEST_F(DisplayTest, ClickCellCalcFindsNoCellOutsideTheView) {
  EXPECT_EQ(CellAt(kViewX - 1, kViewY), Cell::None());
  EXPECT_EQ(CellAt(kViewX, kViewY - 1), Cell::None());
  EXPECT_EQ(CellAt(kViewX + kViewWidth, kViewY), Cell::None());
  EXPECT_EQ(CellAt(kViewX, kViewY + kViewHeight), Cell::None());
}

TEST_F(DisplayTest, PixelToCoordFindsThePlaceUnderAPixel) {
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX, kViewY), TheMap().TacticalCoord);
  EXPECT_EQ(Cell::Containing(TheMap().Pixel_To_Coord(kViewX + kViewWidth - 1,
                                                     kViewY + kViewHeight - 1)),
            Cell::FromXY(49, 29));
}

TEST_F(DisplayTest, PixelToCoordIsZeroOutsideTheView) {
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX - 1, kViewY), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX, kViewY - 1), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX + kViewWidth, kViewY), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX, kViewY + kViewHeight),
            Coordinate{});
}

// Makes the protected handler of a mouse click callable.
class ClickableDisplay : public DisplayClass {
 public:
  using DisplayClass::Mouse_Left_Release;
};

// The placement cursor, over the same view.
class PlacementCursorTest : public DisplayTest {
 protected:
  static constexpr std::array<int16_t, 10> kThreeByThree = {
      0,
      1,
      2,
      MAP_CELL_W,
      MAP_CELL_W + 1,
      MAP_CELL_W + 2,
      2 * MAP_CELL_W,
      (2 * MAP_CELL_W) + 1,
      (2 * MAP_CELL_W) + 2,
      REFRESH_EOL};

  static constexpr std::array<int16_t, 4> kThreeInARow = {0, 1, 2, REFRESH_EOL};
  static constexpr std::array<int16_t, 2> kOneCell = {0, REFRESH_EOL};

  static void UseThreeByThreeCursor() {
    TheMap().Set_Cursor_Shape(kThreeByThree);
  }

  // The cells the cursor is drawn on, as the rectangle around them.
  static base::Rect MarkedCells() {
    int left = MAP_CELL_W;
    int top = MAP_CELL_H;
    int right = -1;
    int bottom = -1;
    for (int y = 0; y < MAP_CELL_H; ++y) {
      for (int x = 0; x < MAP_CELL_W; ++x) {
        if (TheMap().at(Cell::FromXY(x, y)).IsCursorHere) {
          left = std::min(left, x);
          top = std::min(top, y);
          right = std::max(right, x);
          bottom = std::max(bottom, y);
        }
      }
    }
    return right < 0 ? base::Rect()
                     : base::Rect::FromCorners(left, top, right, bottom);
  }
};

TEST_F(PlacementCursorTest, IsCenteredOnTheMouse) {
  UseThreeByThreeCursor();
  TheMap().Set_Cursor_Pos(Cell::FromXY(40, 25));
  EXPECT_EQ(MarkedCells(), base::Rect(39, 24, 3, 3));
}

TEST_F(PlacementCursorTest, StopsAtTheEdgesOfTheView) {
  UseThreeByThreeCursor();
  TheMap().Set_Cursor_Pos(kViewCell);
  EXPECT_EQ(MarkedCells(), base::Rect(30, 20, 3, 3));
  TheMap().Set_Cursor_Pos(Cell::FromXY(49, 29));
  EXPECT_EQ(MarkedCells(), base::Rect(47, 27, 3, 3));
}

// Scrolled by half a cell, the view shows parts of 21 columns and 11 rows.
TEST_F(PlacementCursorTest, ReachesTheCellsTheViewShowsInPart) {
  TheMap().TacticalCoord = kViewCell.Center();
  TheMap().Set_Cursor_Shape(kOneCell);
  TheMap().Set_Cursor_Pos(Cell::FromXY(50, 30));
  EXPECT_EQ(MarkedCells(), base::Rect(50, 30, 1, 1));
}

// A click in the corner of the view, where the cursor has stopped short of
// the mouse.
TEST_F(PlacementCursorTest, AClickPlacesTheObjectWhereTheCursorIs) {
  UseThreeByThreeCursor();
  TheMap().Set_Cursor_Pos(kViewCell);
  TheObjectHeaps().house().Reset(1);
  TheObjectHeaps().unit().Reset(1);
  ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GOOD);
  TheMap().PendingObjectPtr = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GOOD);
  ASSERT_NE(TheMap().PendingObjectPtr, nullptr);
  TheMap().ProximityCheck = true;

  (TheMap().*&ClickableDisplay::Mouse_Left_Release)(kViewCell, 0, 0, nullptr,
                                                    ACTION_NONE, false);

  ASSERT_EQ(TheNetwork().out_list().Count(), 1);
  EXPECT_EQ(TheNetwork().out_list().First().data<EventClass::PlaceData>().Cell,
            kViewCell);
}

// As left by the load of a game that was saved with the cursor's first cell
// on the mouse, before the cursor was centered.
TEST_F(PlacementCursorTest, RestoringTheCursorMovesTheSavedMarks) {
  TheMap().ZoneCell = Cell::FromXY(40, 25);
  TheMap().ZoneOffset = 0;
  for (int x = 40; x <= 42; ++x) {
    TheMap().at(Cell::FromXY(x, 25)).IsCursorHere = true;
  }

  TheMap().RestoreCursorShape(kThreeInARow);

  EXPECT_EQ(MarkedCells(), base::Rect(39, 25, 3, 1));
}

}  // namespace
}  // namespace td
