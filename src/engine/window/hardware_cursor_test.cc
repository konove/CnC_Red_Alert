// Tests for HardwareCursor's shapes, hide count, ShownScope and recorded
// position, and for the shape decoding and scaling SetShape() is built on.

#include "engine/window/hardware_cursor.h"

#include <SDL_mouse.h>
#include <SDL_surface.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <vector>

#include "engine/codec/lcw.h"
#include "engine/gfx/shape.h"
#include "engine/window/sdl_util.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace engine::window {
namespace {

// A cursor as large as the games ask for.
constexpr int kCursorSize = 48;

// A 2x2 shape of color 1: the ShapeHeader (format 0, height 2, width 2,
// original height 2, 16 bytes in all, 4 once decompressed), then the pixels as
// one LCW literal run of 4 and the LCW end marker.
constexpr auto kShape = std::to_array<std::byte>(
    {std::byte{0}, std::byte{0}, std::byte{2}, std::byte{2}, std::byte{0},
     std::byte{2}, std::byte{16}, std::byte{0}, std::byte{4}, std::byte{0},
     std::byte{0x84}, std::byte{1}, std::byte{1}, std::byte{1}, std::byte{1},
     std::byte{0x80}});

TEST(HardwareCursorTest, SetShapeMakesTheShapeTheSdlCursor) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  const SDL_Cursor* const before = SDL_GetCursor();

  mouse.SetShape(1, 1, kShape);

  EXPECT_NE(SDL_GetCursor(), nullptr);
  EXPECT_NE(SDL_GetCursor(), before);
}

TEST(HardwareCursorTest, SetShapeKeepsTheCursorForAHotSpotOutsideTheShape) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  const auto other_shape = kShape;
  mouse.SetShape(0, 0, kShape);
  const SDL_Cursor* const first = SDL_GetCursor();
  ASSERT_NE(first, nullptr);

  mouse.SetShape(2, 0, other_shape);
  EXPECT_EQ(SDL_GetCursor(), first);
  mouse.SetShape(0, 2, other_shape);
  EXPECT_EQ(SDL_GetCursor(), first);
  mouse.SetShape(-1, 0, other_shape);
  EXPECT_EQ(SDL_GetCursor(), first);
  mouse.SetShape(0, -1, other_shape);
  EXPECT_EQ(SDL_GetCursor(), first);
}

TEST(HardwareCursorTest, SetShapeTriesARejectedShapeAgain) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  const auto other_shape = kShape;
  mouse.SetShape(0, 0, kShape);
  const SDL_Cursor* const first = SDL_GetCursor();

  mouse.SetShape(2, 2, other_shape);
  mouse.SetShape(1, 1, other_shape);

  EXPECT_NE(SDL_GetCursor(), nullptr);
  EXPECT_NE(SDL_GetCursor(), first);
}

TEST(HardwareCursorTest, ShowUndoesOneHideAndStopsAtZero) {
  HardwareCursor mouse(kCursorSize, kCursorSize);

  mouse.Hide();
  mouse.Hide();
  mouse.Show();
  EXPECT_EQ(mouse.hide_count(), 1);

  mouse.Show();
  mouse.Show();
  EXPECT_EQ(mouse.hide_count(), 0);
}

TEST(HardwareCursorTest, ForceShowClearsEveryHide) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  mouse.Hide();
  mouse.Hide();
  mouse.Hide();

  mouse.ForceShow();
  EXPECT_EQ(mouse.hide_count(), 0);

  mouse.ForceShow();
  EXPECT_EQ(mouse.hide_count(), 0);
}

TEST(HardwareCursorTest, ShownScopeShowsAndRestoresTheHideCount) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  mouse.Hide();
  mouse.Hide();

  {
    const HardwareCursor::ShownScope shown(mouse);
    EXPECT_EQ(mouse.hide_count(), 0);
  }

  EXPECT_EQ(mouse.hide_count(), 2);
}

TEST(HardwareCursorTest, ShownScopeUndoesUnmatchedCallsInside) {
  HardwareCursor mouse(kCursorSize, kCursorSize);
  mouse.Hide();

  {
    const HardwareCursor::ShownScope shown(mouse);
    mouse.Hide();
    mouse.Hide();
  }
  EXPECT_EQ(mouse.hide_count(), 1);

  {
    const HardwareCursor::ShownScope shown(mouse);
    mouse.ForceShow();
  }
  EXPECT_EQ(mouse.hide_count(), 1);
}

TEST(HardwareCursorTest, UpdateScaleWithoutAShapeDoesNothing) {
  HardwareCursor mouse(kCursorSize, kCursorSize);

  mouse.UpdateScale();

  EXPECT_EQ(mouse.hide_count(), 0);
}

TEST(HardwareCursorTest, RecordPositionSetsXAndY) {
  HardwareCursor mouse(kCursorSize, kCursorSize);

  mouse.RecordPosition(10, 20);

  EXPECT_EQ(mouse.x(), 10);
  EXPECT_EQ(mouse.y(), 20);
}

// A 256-color shape header for a width x height shape whose zero-run-length
// encoded pixels take `rle_bytes` once the LCW is undone.
gfx::ShapeHeader Header(const int width, const int height,
                        const int rle_bytes) {
  return {.format = 0,
          .height = static_cast<uint8_t>(height),
          .width = static_cast<uint16_t>(width),
          .original_height = static_cast<uint8_t>(height),
          .frame_bytes = 0,
          .decompressed_bytes = static_cast<uint16_t>(rle_bytes)};
}

// Returns `rle` LCW-compressed, as the data after a shape's header.
std::vector<std::byte> Compress(const std::vector<uint8_t>& rle) {
  return LCW_Comp(std::as_bytes(std::span(rle)));
}

// Decodes a width x height shape whose zero-run-length encoded pixels are
// `rle`, with the header's decompressed size matching them.
std::optional<std::vector<uint8_t>> Decode(const int width, const int height,
                                           const std::vector<uint8_t>& rle) {
  return internal::DecodeShapePixels(
      Header(width, height, static_cast<int>(rle.size())), Compress(rle));
}

TEST(DecodeShapePixelsTest, CopiesPixelsAndLeavesRunsTransparent) {
  EXPECT_THAT(Decode(4, 2, {1, 2, 0, 3, 4, 0, 2}),
              testing::Optional(testing::ElementsAre(1, 2, 0, 0, 0, 4, 0, 0)));
}

TEST(DecodeShapePixelsTest, ARunMayCrossRows) {
  EXPECT_THAT(Decode(2, 2, {7, 0, 2, 9}),
              testing::Optional(testing::ElementsAre(7, 0, 0, 9)));
}

TEST(DecodeShapePixelsTest, ARunMayEndTheShape) {
  EXPECT_THAT(Decode(2, 2, {0, 4}),
              testing::Optional(testing::ElementsAre(0, 0, 0, 0)));
}

TEST(DecodeShapePixelsTest, IgnoresBytesAfterTheLastPixel) {
  EXPECT_THAT(Decode(2, 1, {5, 6, 7, 0}),
              testing::Optional(testing::ElementsAre(5, 6)));
}

TEST(DecodeShapePixelsTest, RejectsPixelsThatRunOutEarly) {
  EXPECT_EQ(Decode(2, 2, {1, 2, 3}), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsARunWithoutItsCount) {
  EXPECT_EQ(Decode(2, 2, {1, 2, 3, 0}), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsARunOfZero) {
  EXPECT_EQ(Decode(2, 2, {0, 0, 1, 2, 3, 4}), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsARunPastTheEnd) {
  EXPECT_EQ(Decode(2, 2, {1, 0, 4}), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsMissingData) {
  EXPECT_EQ(internal::DecodeShapePixels(Header(2, 2, 4), {}), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsTruncatedLcwData) {
  std::vector<std::byte> data = Compress({1, 2, 3, 4});
  data.resize(3);

  EXPECT_EQ(internal::DecodeShapePixels(Header(2, 2, 4), data), std::nullopt);
}

TEST(DecodeShapePixelsTest, RejectsADecompressedSizeTooSmallForThePixels) {
  EXPECT_EQ(
      internal::DecodeShapePixels(Header(2, 2, 2), Compress({1, 2, 3, 4})),
      std::nullopt);
}

// Returns the w x h pixels of an 8-bit surface, row by row.
std::vector<uint8_t> SurfacePixels(const SDL_Surface& surface) {
  std::vector<uint8_t> pixels;
  for (int y = 0; y < surface.h; ++y) {
    const auto row = SurfaceRow(surface, y);
    pixels.insert(pixels.end(), row.begin(), row.end());
  }
  return pixels;
}

// A width x height 8-bit surface; creating one needs no SDL subsystem.
SdlPtr<SDL_Surface> MakeSurface(const int width, const int height) {
  return SdlPtr<SDL_Surface>(
      SDL_CreateRGBSurface(0, width, height, 8, 0, 0, 0, 0));
}

TEST(ScaleUpNearestTest, CopiesAtScaleOne) {
  const auto surface = MakeSurface(2, 2);
  ASSERT_NE(surface, nullptr);

  internal::ScaleUpNearest(std::vector<uint8_t>{1, 2, 3, 4}, 2, *surface);

  EXPECT_THAT(SurfacePixels(*surface), testing::ElementsAre(1, 2, 3, 4));
}

TEST(ScaleUpNearestTest, RepeatsEachPixelAtScaleTwo) {
  const auto surface = MakeSurface(4, 4);
  ASSERT_NE(surface, nullptr);

  internal::ScaleUpNearest(std::vector<uint8_t>{1, 2, 3, 4}, 2, *surface);

  EXPECT_THAT(SurfacePixels(*surface), testing::ElementsAre(1, 1, 2, 2,  //
                                                            1, 1, 2, 2,  //
                                                            3, 3, 4, 4,  //
                                                            3, 3, 4, 4));
}

TEST(ScaleUpNearestTest, RepeatsEachPixelAtScaleThree) {
  const auto surface = MakeSurface(6, 3);
  ASSERT_NE(surface, nullptr);

  internal::ScaleUpNearest(std::vector<uint8_t>{5, 6}, 2, *surface);

  EXPECT_THAT(SurfacePixels(*surface),
              testing::ElementsAre(5, 5, 5, 6, 6, 6,  //
                                   5, 5, 5, 6, 6, 6,  //
                                   5, 5, 5, 6, 6, 6));
}

// SDL pads an 8-bit surface's rows to a multiple of 4 bytes.
TEST(ScaleUpNearestTest, LeavesTheRowPaddingAlone) {
  const auto surface = MakeSurface(3, 2);
  ASSERT_NE(surface, nullptr);
  ASSERT_EQ(surface->pitch, 4);

  internal::ScaleUpNearest(std::vector<uint8_t>{1, 2, 3, 4, 5, 6}, 3, *surface);

  EXPECT_THAT(SurfaceBytes(*surface),
              testing::ElementsAre(1, 2, 3, 0, 4, 5, 6, 0));
}

}  // namespace
}  // namespace engine::window
