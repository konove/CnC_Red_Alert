// Tests how DisplayClass turns positions on the screen into places on the map,
// against the map of a real Game.

#include "ra/map/display.h"

#include "base/rect.h"
#include "game/core/cell_size.h"
#include "gtest/gtest.h"
#include "ra/core/cell.h"
#include "ra/core/coordinate.h"
#include "ra/core/packed.h"
#include "ra/map/world.h"
#include "ra/startup/game_test_util.h"

namespace ra {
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
  static constexpr Cell kViewCell = Cell::FromXY(30, 40);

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
            Cell::FromXY(49, 49));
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
            Cell::FromXY(49, 49));
}

TEST_F(DisplayTest, PixelToCoordIsZeroOutsideTheView) {
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX - 1, kViewY), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX, kViewY - 1), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX + kViewWidth, kViewY), Coordinate{});
  EXPECT_EQ(TheMap().Pixel_To_Coord(kViewX, kViewY + kViewHeight),
            Coordinate{});
}

}  // namespace
}  // namespace ra
