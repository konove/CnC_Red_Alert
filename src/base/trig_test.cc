// Tests for the direction-based movement helpers.

#include "base/trig.h"

#include <cstdint>

#include "base/point.h"
#include "gtest/gtest.h"

namespace {

// Game directions: 0 is north, 64 east, 128 south, 192 west.
constexpr uint8_t kNorth = 0;
constexpr uint8_t kEast = 64;
constexpr uint8_t kSouth = 128;
constexpr uint8_t kWest = 192;

TEST(MoveOffsetTest, FollowsTheCompassWithYGrowingDownward) {
  EXPECT_EQ(base::MoveOffset(kNorth, 100), (base::Point{0, -100}));
  EXPECT_EQ(base::MoveOffset(kEast, 100), (base::Point{100, 0}));
  EXPECT_EQ(base::MoveOffset(kSouth, 100), (base::Point{0, 100}));
  EXPECT_EQ(base::MoveOffset(kWest, 100), (base::Point{-100, 0}));
}

TEST(MoveOffsetTest, DoesNotWrapAtSixteenBits) {
  EXPECT_EQ(base::MoveOffset(kEast, 40000), (base::Point{40000, 0}));
  EXPECT_EQ(base::MoveOffset(kWest, 40000), (base::Point{-40000, 0}));
}

TEST(MovePointTest, AddsTheOffsetToThePoint) {
  const base::Point west = base::MovePoint({500, 300}, kWest, 100);

  EXPECT_EQ(west, (base::Point{400, 300}));
  EXPECT_EQ(base::MovePoint(west, kSouth, 50), (base::Point{400, 350}));
}

TEST(MovePointTest, WrapsAtSixteenBits) {
  EXPECT_EQ(base::MovePoint({100, 0}, kWest, 500), (base::Point{-400, 0}));
  EXPECT_EQ(base::MovePoint({0x7FFF, 0}, kEast, 1), (base::Point{-0x8000, 0}));
}

TEST(MovePointIsometricTest, HalvesTheVerticalOffset) {
  EXPECT_EQ(base::MovePointIsometric({10, 20}, kNorth, 22),
            (base::Point{10, 9}));
  EXPECT_EQ(base::MovePointIsometric({10, 20}, kWest, 22),
            (base::Point{-12, 20}));
}

}  // namespace
