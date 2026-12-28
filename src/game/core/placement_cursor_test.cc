#include "game/core/placement_cursor.h"

#include <array>
#include <cstdint>

#include "base/point.h"
#include "base/rect.h"
#include "gtest/gtest.h"

namespace game {
namespace {

constexpr int kMapWidth = 64;

TEST(CellOffsetBoundsTest, NoOffsetsGiveAnEmptyRectangle) {
  EXPECT_EQ(CellOffsetBounds({}, kMapWidth), base::Rect());
}

TEST(CellOffsetBoundsTest, HoldsEveryOffset) {
  constexpr std::array<int16_t, 4> kOffsets = {1, kMapWidth, kMapWidth + 2,
                                               (2 * kMapWidth) + 1};
  EXPECT_EQ(CellOffsetBounds(kOffsets, kMapWidth), base::Rect(0, 0, 3, 3));
}

// Tiberian Dawn's weapons factory stands on the lower rows of its picture.
TEST(CellOffsetBoundsTest, StartsAtTheFirstRowAndColumnInUse) {
  constexpr std::array<int16_t, 2> kOffsets = {kMapWidth + 1, kMapWidth + 2};
  EXPECT_EQ(CellOffsetBounds(kOffsets, kMapWidth), base::Rect(1, 1, 2, 1));
}

TEST(CellOffsetBoundsTest, OffsetsReachLeftOfAndAboveTheCell) {
  constexpr std::array<int16_t, 3> kOffsets = {-kMapWidth + 1, -1, 0};
  EXPECT_EQ(CellOffsetBounds(kOffsets, kMapWidth), base::Rect(-1, -1, 3, 2));
}

TEST(CenteringOffsetTest, OneCellIsUnderTheMouse) {
  EXPECT_EQ(CenteringOffset(base::Rect(0, 0, 1, 1), kMapWidth), 0);
}

TEST(CenteringOffsetTest, OddSizesHaveTheMouseInTheMiddle) {
  EXPECT_EQ(CenteringOffset(base::Rect(0, 0, 3, 3), kMapWidth),
            -(kMapWidth + 1));
}

TEST(CenteringOffsetTest, EvenSizesHaveTheMouseRightOfAndBelowTheMiddle) {
  EXPECT_EQ(CenteringOffset(base::Rect(0, 0, 2, 4), kMapWidth),
            -((2 * kMapWidth) + 1));
}

TEST(CenteringOffsetTest, CentersTheCellsInUseAndNotTheObjectsCell) {
  EXPECT_EQ(CenteringOffset(base::Rect(0, 1, 3, 1), kMapWidth),
            -(kMapWidth + 1));
}

constexpr base::Rect kView(10, 20, 8, 6);

TEST(KeepInViewTest, LeavesACursorInsideTheViewAlone) {
  EXPECT_EQ(KeepInView(base::Point(11, 21), base::Rect(0, 0, 3, 3), kView),
            base::Point(11, 21));
  EXPECT_EQ(KeepInView(base::Point(16, 24), base::Rect(0, 0, 3, 3), kView),
            base::Point(16, 24));
}

TEST(KeepInViewTest, StopsAtTheEdges) {
  EXPECT_EQ(KeepInView(base::Point(10, 20), base::Rect(0, 0, 3, 3), kView),
            base::Point(11, 21));
  EXPECT_EQ(KeepInView(base::Point(17, 25), base::Rect(0, 0, 3, 3), kView),
            base::Point(16, 24));
}

TEST(KeepInViewTest, OneCellReachesEveryCellOfTheView) {
  EXPECT_EQ(KeepInView(base::Point(10, 20), base::Rect(0, 0, 1, 1), kView),
            base::Point(10, 20));
  EXPECT_EQ(KeepInView(base::Point(17, 25), base::Rect(0, 0, 1, 1), kView),
            base::Point(17, 25));
}

TEST(KeepInViewTest, WhereTheBoundsStartMakesNoDifference) {
  EXPECT_EQ(KeepInView(base::Point(10, 20), base::Rect(0, 1, 3, 3), kView),
            base::Point(11, 21));
}

TEST(KeepInViewTest, BoundsLargerThanTheViewStartAtItsCorner) {
  EXPECT_EQ(KeepInView(base::Point(17, 25), base::Rect(0, 0, 10, 10), kView),
            base::Point(15, 25));
}

}  // namespace
}  // namespace game
