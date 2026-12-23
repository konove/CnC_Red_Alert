// Tests the coordinate geometry of td/core/coord.h.

#include "td/core/coord.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include "game/sim/direction.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "td/core/cell.h"
#include "td/core/coordinate.h"
#include "td/core/defines.h"
#include "td/core/inline.h"
#include "td/core/randomstate.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

using ::testing::Contains;
using ::testing::ElementsAre;
using ::testing::Not;
using ::testing::SizeIs;
using ::testing::UnorderedElementsAre;
using ::testing::UnorderedElementsAreArray;

constexpr Cell kCell = Cell::FromXY(10, 20);

// The offsets of `list` before its terminator.
std::vector<int16_t> OffsetsIn(const std::span<const int16_t> list) {
  return {list.begin(), std::ranges::find(list, REFRESH_EOL)};
}

TEST(CoordTest, XYPCoordRoundsToTheNearestLepton) {
  // A pixel is 256/24 = 10.67 leptons.
  EXPECT_EQ(XYP_Coord(24, 48), Coordinate::FromLeptons(256, 512));
  EXPECT_EQ(XYP_Coord(1, 2), Coordinate::FromLeptons(11, 21));
  // A negative offset can come out one lepton short: -20 pixels are -213.3.
  EXPECT_EQ(XYP_Coord(10, -20), Coordinate::FromLeptons(107, -212));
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
  SeedGameRandom(kSeed);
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
  SeedGameRandom(kSeed);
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
    return OffsetsIn(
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
  const std::vector<int16_t> offsets =
      OffsetsIn(CellOffsetsUnder(kCell.Center(), 48));

  EXPECT_THAT(offsets,
              UnorderedElementsAre(0, -1, 1, -MAP_CELL_W - 1, -MAP_CELL_W,
                                   -MAP_CELL_W + 1, MAP_CELL_W - 1, MAP_CELL_W,
                                   MAP_CELL_W + 1));
  // Callers skip the first element to leave out the object's own cell.
  EXPECT_EQ(offsets.front(), 0);
}

TEST(CoordTest, ALargerImageInACornerOfItsCellOverlapsThatSideOnly) {
  const Coordinate corner = kCell.Center() - Coordinate::FromLeptons(128, 128);

  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(corner, 26)),
              UnorderedElementsAre(0, -1, -MAP_CELL_W, -MAP_CELL_W - 1));
}

TEST(CoordTest, ALaterCallLeavesAnEarlierListAlone) {
  // Redrawing the objects in one list's cells asks for further lists.
  const std::span<const int16_t> east =
      CellOffsetsUnder(kCell.Center() + Coordinate::FromLeptons(76, 0), 10);
  const std::span<const int16_t> all = CellOffsetsUnder(kCell.Center(), 48);

  CellOffsetsUnder(kCell.Center() + Coordinate::FromLeptons(0, -76), 10);
  CellOffsetsUnder(kCell.Center() - Coordinate::FromLeptons(128, 128), 26);

  EXPECT_THAT(OffsetsIn(east), ElementsAre(0, 1));
  EXPECT_THAT(OffsetsIn(all), SizeIs(9));
}

TEST(CoordTest, ALargerImageReachesTheCellsItIsDrawnIn) {
  // An image of 26 pixels reaches 13 to each side of its center, which is drawn
  // at the nearest whole pixel: 16 leptons left of the cell's center is 1.5
  // pixels, drawn as 1, and 5 leptons right of it is 0.47, drawn as 0.
  const auto offsets_at = [](const int dx) {
    return OffsetsIn(
        CellOffsetsUnder(kCell.Center() + Coordinate::FromLeptons(dx, 0), 26));
  };

  EXPECT_THAT(offsets_at(-17), Not(Contains(1)));
  EXPECT_THAT(offsets_at(-16), Contains(1));
  EXPECT_THAT(offsets_at(5), Contains(-1));
  EXPECT_THAT(offsets_at(6), Not(Contains(-1)));
}

TEST(CoordTest, AnImageLargerThanTwoCellsOverlapsFiveByFive) {
  std::vector<int16_t> block;
  for (int y = -2; y <= 2; ++y) {
    for (int x = -2; x <= 2; ++x) {
      block.push_back(static_cast<int16_t>((y * MAP_CELL_W) + x));
    }
  }

  EXPECT_THAT(OffsetsIn(CellOffsetsUnder(kCell.Center(), 49)),
              UnorderedElementsAreArray(block));
}

}  // namespace
}  // namespace td
