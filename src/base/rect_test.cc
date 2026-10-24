// Tests for Rect.

#include "base/rect.h"

#include "base/point.h"
#include "gtest/gtest.h"

namespace {

TEST(RectTest, DefaultIsTheEmptyRectangle) {
  constexpr base::Rect rect;

  EXPECT_EQ(rect, (base::Rect{0, 0, 0, 0}));
  EXPECT_FALSE(rect.IsValid());
}

TEST(RectTest, IsValidNeedsAPositiveWidthAndHeight) {
  EXPECT_TRUE((base::Rect{-5, -5, 1, 1}).IsValid());
  EXPECT_FALSE((base::Rect{0, 0, 0, 4}).IsValid());
  EXPECT_FALSE((base::Rect{0, 0, 4, 0}).IsValid());
  EXPECT_FALSE((base::Rect{0, 0, -1, 4}).IsValid());
  EXPECT_FALSE((base::Rect{0, 0, 4, -1}).IsValid());
}

TEST(RectTest, RightAndBottomAreOnePastTheLastPixel) {
  constexpr base::Rect rect{2, 3, 10, 20};

  EXPECT_EQ(rect.right(), 12);
  EXPECT_EQ(rect.bottom(), 23);
}

TEST(RectTest, ContainsTheTopLeftCornerButNotRightOrBottom) {
  constexpr base::Rect rect{2, 3, 10, 20};

  EXPECT_TRUE(rect.Contains(2, 3));
  EXPECT_TRUE(rect.Contains(11, 22));
  EXPECT_FALSE(rect.Contains(1, 3));
  EXPECT_FALSE(rect.Contains(2, 2));
  EXPECT_FALSE(rect.Contains(12, 3));
  EXPECT_FALSE(rect.Contains(2, 23));
}

TEST(RectTest, ContainsAPointAsItsCoordinates) {
  constexpr base::Rect rect{2, 3, 10, 20};

  EXPECT_TRUE(rect.Contains(base::Point{2, 3}));
  EXPECT_TRUE(rect.Contains(base::Point{11, 22}));
  EXPECT_FALSE(rect.Contains(base::Point{1, 3}));
  EXPECT_FALSE(rect.Contains(base::Point{2, 23}));
}

TEST(RectTest, AnEmptyRectContainsNothing) {
  EXPECT_FALSE((base::Rect{}).Contains(0, 0));
  EXPECT_FALSE((base::Rect{5, 5, -3, 4}).Contains(4, 6));
  EXPECT_FALSE((base::Rect{5, 5, -3, 4}).Contains(5, 6));
}

TEST(RectTest, FromCornersIncludesBothCorners) {
  EXPECT_EQ(base::Rect::FromCorners(2, 3, 5, 7), (base::Rect{2, 3, 4, 5}));
  EXPECT_EQ(base::Rect::FromCorners(4, 4, 4, 4), (base::Rect{4, 4, 1, 1}));
}

TEST(RectTest, FromCornersTakesTheCornersInEitherOrder) {
  constexpr base::Rect expected{2, 3, 4, 5};

  EXPECT_EQ(base::Rect::FromCorners(5, 7, 2, 3), expected);
  EXPECT_EQ(base::Rect::FromCorners(5, 3, 2, 7), expected);
  EXPECT_EQ(base::Rect::FromCorners(2, 7, 5, 3), expected);
}

TEST(RectTest, CenteredInLeavesEqualMarginsAroundIt) {
  EXPECT_EQ(base::Rect::CenteredIn(260, 130, 640, 400),
            (base::Rect{190, 135, 260, 130}));
}

TEST(RectTest, CenteredInGivesAnOddPixelToTheRightAndBottom) {
  EXPECT_EQ(base::Rect::CenteredIn(3, 4, 10, 9), (base::Rect{3, 2, 3, 4}));
}

TEST(RectTest, CenteredInLetsALargerRectangleOverhang) {
  EXPECT_EQ(base::Rect::CenteredIn(20, 10, 10, 6),
            (base::Rect{-5, -2, 20, 10}));
}

}  // namespace
