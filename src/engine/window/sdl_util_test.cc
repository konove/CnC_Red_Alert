// Tests for the SDL helpers of the window library.

#include "engine/window/sdl_util.h"

#include <SDL_pixels.h>
#include <SDL_surface.h>

#include "gtest/gtest.h"

namespace engine::window {
namespace {

TEST(SdlUtilTest, MakesAnEightBitSurfaceWithAPalette) {
  const SdlPtr<SDL_Surface> surface = MakePalettedSurface(3, 2);

  ASSERT_NE(surface, nullptr);
  EXPECT_EQ(surface->w, 3);
  EXPECT_EQ(surface->h, 2);
  EXPECT_EQ(SurfaceRow(*surface, 1).size(), 3U);
  ASSERT_NE(surface->format->palette, nullptr);
  EXPECT_EQ(PaletteColors(*surface->format->palette).size(), 256U);
}

}  // namespace
}  // namespace engine::window
