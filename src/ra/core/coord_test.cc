// Tests the coordinate and cell geometry of ra/core/coord.h.

#include "ra/core/coord.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "base/point.h"
#include "base/rect.h"
#include "game/sim/direction.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ra/core/cell.h"
#include "ra/core/coordinate.h"
#include "ra/core/defines.h"
#include "ra/core/target.h"
#include "ra/map/world.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::SizeIs;
using ::testing::UnorderedElementsAre;
using ::testing::UnorderedElementsAreArray;

constexpr Cell kCell = Cell::FromXY(10, 20);

TEST(CoordTest, CoordFromPixelsRoundsToTheNearestLepton) {
  // A cell is 24 pixels and 256 leptons wide, so a pixel is 10.67 leptons.
  EXPECT_EQ(CoordFromPixels(24, 48), Coordinate::FromLeptons(256, 512));
  EXPECT_EQ(CoordFromPixels(1, 2), Coordinate::FromLeptons(11, 21));
}

TEST(CoordTest, DirectionHasTheFullResolution) {
  const Coordinate from = kCell.Center();

  EXPECT_EQ(DirectionBetween(from, Cell::FromXY(10, 15).Center()),
            game::Direction::kNorth);
  EXPECT_EQ(DirectionBetween(from, Cell::FromXY(15, 20).Center()),
            game::Direction::kEast);
  // A little north of east is neither compass point.
  const game::Direction dir =
      DirectionBetween(from, Cell::FromXY(18, 19).Center());
  EXPECT_GT(dir, game::Direction::kNorthEast);
  EXPECT_LT(dir, game::Direction::kEast);
}

TEST(CoordTest, Direction8SnapsToACompassPoint) {
  const Coordinate from = kCell.Center();

  EXPECT_EQ(Direction8(from, Cell::FromXY(18, 19).Center()),
            game::Direction::kEast);
  EXPECT_EQ(Direction8(from, Cell::FromXY(10, 25).Center()),
            game::Direction::kSouth);
}

TEST(CoordTest, CellDirectionSnapsToACompassPoint) {
  EXPECT_EQ(DirectionBetween(kCell, Cell::FromXY(2, 19)),
            game::Direction::kWest);
}

TEST(CoordTest, AdjacentCellStepsOneCell) {
  EXPECT_EQ(AdjacentCell(kCell, game::Facing::kNorth), Cell::FromXY(10, 19));
  EXPECT_EQ(AdjacentCell(kCell, game::Facing::kSouthEast),
            Cell::FromXY(11, 21));
  EXPECT_EQ(AdjacentCell(kCell, game::Direction::kWest), Cell::FromXY(9, 20));
}

TEST(CoordTest, AdjacentCellWrapsFacingNoneToNorthWest) {
  EXPECT_EQ(AdjacentCell(kCell, game::Facing::kNone), Cell::FromXY(9, 19));
  EXPECT_EQ(AdjacentCell(kCell.Center(), game::Facing::kNone),
            Cell::FromXY(9, 19).Center());
}

TEST(CoordTest, AdjacentCoordinateIsTheNeighbouringCellCenter) {
  // Wherever in the cell the coordinate lies, the result is a cell center.
  const Coordinate corner = kCell.Center() - Coordinate::FromLeptons(100, 100);

  EXPECT_EQ(AdjacentCell(corner, game::Facing::kSouth),
            Cell::FromXY(10, 21).Center());
  EXPECT_EQ(AdjacentCell(corner, game::Direction::kEast),
            Cell::FromXY(11, 20).Center());
}

TEST(CoordTest, AdjacentOffsetTablesAgree) {
  for (const game::Facing facing :
       {game::Facing::kNorth, game::Facing::kNorthEast, game::Facing::kEast,
        game::Facing::kSouthEast, game::Facing::kSouth,
        game::Facing::kSouthWest, game::Facing::kWest,
        game::Facing::kNorthWest}) {
    EXPECT_EQ(Cell::Containing(AdjacentCell(kCell.Center(), facing)),
              AdjacentCell(kCell, facing));
  }
}

TEST(CoordTest, DistanceIsTheLongerAxisPlusHalfTheShorter) {
  EXPECT_EQ(Distance(base::Point{10, 5}, base::Point{4, 5}), 6);
  EXPECT_EQ(Distance(base::Point{0, 0}, base::Point{-4, 10}), 12);
  EXPECT_EQ(Distance(base::Point{0, 0}, base::Point{10, -4}), 12);
  EXPECT_EQ(Distance(kCell.Center(), Cell::FromXY(12, 21).Center()), 640);
}

TEST(CoordTest, DistanceToNoTargetIsMeasuredFromTheWorldsCorner) {
  // A target holds the 16-lepton unit at the cell's center, (0x180, 0x80), and
  // stands for the center of that unit.
  EXPECT_EQ(Distance(Target::FromCell(Cell::FromXY(1, 0)), Target{}),
            0x188 + (0x88 / 2));
}

TEST(CoordTest, MoveCoordinateGoesTheDistanceInTheDirection) {
  const Coordinate start = kCell.Center();

  EXPECT_EQ(MoveCoordinate(start, game::Direction::kEast, 300),
            start + Coordinate::FromLeptons(300, 0));
  EXPECT_EQ(MoveCoordinate(start, game::Direction::kNorth, 300),
            start - Coordinate::FromLeptons(0, 300));
  // A diagonal is no longer than an axis: 90 is 128 * sin(45 degrees).
  EXPECT_EQ(MoveCoordinate(start, game::Direction::kSouthEast, 128),
            start + Coordinate::FromLeptons(90, 90));
}

TEST(CoordTest, MoveCoordinateTakesANegativeDistanceBackwards) {
  const Coordinate start = kCell.Center();

  EXPECT_EQ(MoveCoordinate(start, game::Direction::kEast, -300),
            start - Coordinate::FromLeptons(300, 0));
}

using ScatterCoordinateTest = GameFixture;

constexpr uint32_t kSeed = 0x1234;
constexpr int kDraws = 200;

TEST_F(ScatterCoordinateTest, LandsTheDistanceAwayInAnyDirection) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);
  const Coordinate start = kCell.Center();

  bool went_west = false;
  bool went_east = false;
  for (int draw = 0; draw < kDraws; ++draw) {
    const Coordinate result = ScatterCoordinate(start, 0x200);
    // Distance() is up to 12% long, and each axis rounds down by up to one.
    EXPECT_GE(Distance(start, result), 0x200 - 2);
    EXPECT_LE(Distance(start, result), (0x200 * 112 / 100) + 2);
    went_west |= result.x() < start.x();
    went_east |= result.x() > start.x();
  }
  EXPECT_TRUE(went_west);
  EXPECT_TRUE(went_east);
}

TEST_F(ScatterCoordinateTest, StaysPutRatherThanLeavingTheMap) {
  TheScenario().mutable_sync_rng().set_seed(kSeed);
  const Coordinate corner = Coordinate::FromLeptons(0x10, 0x10);

  bool stayed = false;
  bool moved = false;
  for (int draw = 0; draw < kDraws; ++draw) {
    const Coordinate result = ScatterCoordinate(corner, 0x40);
    EXPECT_EQ(result.packed() & kHighCoordMask, 0);
    stayed |= result == corner;
    moved |= result != corner;
  }
  EXPECT_TRUE(stayed);
  EXPECT_TRUE(moved);
}

TEST(CoordTest, ASmallImageAtTheCellCenterOverlapsOnlyItsCell) {
  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(kCell.Center(), 10)), ElementsAre(0));
}

TEST(CoordTest, ASmallImageOverlapsTheCellsItSpillsInto) {
  // An image of 10 pixels has 7 pixels, 75 leptons, to spare on each side.
  const auto offsets_at = [](const int dx, const int dy) {
    return CopyOffsetList(
        CellOffsetsUnder(kCell.Center() + Coordinate::FromLeptons(dx, dy), 10));
  };

  EXPECT_THAT(offsets_at(75, -75), ElementsAre(0));
  EXPECT_THAT(offsets_at(76, 0), UnorderedElementsAre(0, 1));
  EXPECT_THAT(offsets_at(-76, 0), UnorderedElementsAre(0, -1));
  EXPECT_THAT(offsets_at(0, 76), UnorderedElementsAre(0, MAP_CELL_W));
  EXPECT_THAT(offsets_at(0, -76), UnorderedElementsAre(0, -MAP_CELL_W));
  EXPECT_THAT(offsets_at(76, 76),
              UnorderedElementsAre(0, 1, MAP_CELL_W, MAP_CELL_W + 1));
  EXPECT_THAT(offsets_at(-76, 76),
              UnorderedElementsAre(0, -1, MAP_CELL_W, MAP_CELL_W - 1));
  EXPECT_THAT(offsets_at(76, -76),
              UnorderedElementsAre(0, 1, -MAP_CELL_W, -MAP_CELL_W + 1));
  EXPECT_THAT(offsets_at(-76, -76),
              UnorderedElementsAre(0, -1, -MAP_CELL_W, -MAP_CELL_W - 1));
}

TEST(CoordTest, AnImageOfTwoCellsOverlapsAllNeighboursOfItsCell) {
  const std::span<const int16_t> offsets =
      OffsetsIn(CellOffsetsUnder(kCell.Center(), 48));

  EXPECT_THAT(offsets,
              UnorderedElementsAre(0, -1, 1, -MAP_CELL_W - 1, -MAP_CELL_W,
                                   -MAP_CELL_W + 1, MAP_CELL_W - 1, MAP_CELL_W,
                                   MAP_CELL_W + 1));
  // Callers skip the first element to leave out the object's own cell.
  EXPECT_EQ(offsets.front(), 0);
}

TEST(CoordTest, ALargerImageInACornerOfItsCellOverlapsThatSideOnly) {
  const Coordinate corner = kCell.Center().Whole();

  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(corner, 26)),
              UnorderedElementsAre(0, -1, -MAP_CELL_W, -MAP_CELL_W - 1));
}

TEST(CoordTest, AnImageLargerThanTwoCellsOverlapsFiveByFive) {
  std::vector<int16_t> block;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      block.push_back(static_cast<int16_t>((y * MAP_CELL_W) + x));
    }
  }

  const std::span<const int16_t> offsets =
      OffsetsIn(CellOffsetsUnder(kCell.Center(), 49));

  EXPECT_THAT(offsets, UnorderedElementsAreArray(block));
  // VesselClass::Overlap_List() skips the first element to leave out the
  // vessel's own cell.
  EXPECT_EQ(offsets.front(), 0);
}

TEST(CoordTest, ARectOverlapsTheCellsItTouchesButTheObjectsOwn) {
  // The rectangle infantry redraws: 32 by 36 pixels, mostly above its feet.
  constexpr base::Rect kRect{-16, -24, 32, 36};

  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(kCell.Center(), kRect)),
              UnorderedElementsAre(-MAP_CELL_W - 1, -MAP_CELL_W,
                                   -MAP_CELL_W + 1, -1, 1));
}

TEST(CoordTest, AnEmptyOrWrappedRectOverlapsNoCells) {
  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(kCell.Center(), base::Rect{})),
              IsEmpty());
  // Reaches past the world's west edge.
  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(Cell::FromXY(0, 20).Center(),
                                         base::Rect{-16, -24, 32, 36})),
              IsEmpty());
}

TEST(CoordTest, ARectOverMoreCellsThanTheListHoldsIsCutShort) {
  // 16 by 16 cells.
  constexpr base::Rect kRect{0, 0, 16 * 24, 16 * 24};

  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(kCell.Center().Whole(), kRect)),
              SizeIs(127));
}

TEST(CoordTest, OffsetListsAreReadUpToTheTerminator) {
  constexpr std::array<int16_t, 4> kList = {0, -MAP_CELL_W, kRefreshEol, 7};

  EXPECT_THAT(OffsetsIn(kList), ElementsAre(0, -MAP_CELL_W));
  EXPECT_THAT(CopyOffsetList(kList), ElementsAre(0, -MAP_CELL_W));
  EXPECT_THAT(CopyOffsetList(std::span(kList).subspan(2)), IsEmpty());
}

// Help text covers up to 60 cells, more than the fixed arrays that such lists
// were once copied into.
TEST(CoordTest, CopyOffsetListKeepsALongListWhole) {
  std::vector<int16_t> list(60, 1);
  list.back() = kRefreshEol;

  EXPECT_THAT(CopyOffsetList(list), SizeIs(59));
}

}  // namespace
}  // namespace ra
