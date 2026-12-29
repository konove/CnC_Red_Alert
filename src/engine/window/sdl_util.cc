#include "engine/window/sdl_util.h"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <span>

#include "base/numeric.h"

namespace engine::window {

void SdlDeleter::operator()(SDL_Cursor* cursor) const noexcept {
  SDL_DestroyCursor(cursor);
}

void SdlDeleter::operator()(SDL_Renderer* renderer) const noexcept {
  SDL_DestroyRenderer(renderer);
}

void SdlDeleter::operator()(SDL_Surface* surface) const noexcept {
  SDL_DestroySurface(surface);
}

void SdlDeleter::operator()(SDL_Texture* texture) const noexcept {
  SDL_DestroyTexture(texture);
}

void SdlDeleter::operator()(SDL_Window* window) const noexcept {
  SDL_DestroyWindow(window);
}

SdlPtr<SDL_Surface> MakePalettedSurface(const int width, const int height) {
  SdlPtr<SDL_Surface> surface(
      SDL_CreateSurface(width, height, SDL_PIXELFORMAT_INDEX8));
  // SDL gives a new 8-bit surface no palette.
  if (surface && SDL_CreateSurfacePalette(surface.get()) == nullptr) {
    surface.reset();
  }
  return surface;
}

// SDL keeps exactly ncolors entries behind a palette's colors. The non-const
// overloads take a non-const object, though they write nothing to it, so that
// only a caller allowed to change the colors or pixels gets them writable.
// NOLINTNEXTLINE(misc-const-correctness)
std::span<SDL_Color> PaletteColors(SDL_Palette& palette) {
  // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
  return {palette.colors, base::ToSize(palette.ncolors)};
}

std::span<const SDL_Color> PaletteColors(const SDL_Palette& palette) {
  // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
  return {palette.colors, base::ToSize(palette.ncolors)};
}

// NOLINTNEXTLINE(misc-const-correctness)
std::span<uint8_t> SurfaceBytes(SDL_Surface& surface) {
  // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
  return {static_cast<uint8_t*>(surface.pixels),
          base::ToSize(surface.pitch) * base::ToSize(surface.h)};
}

std::span<const uint8_t> SurfaceBytes(const SDL_Surface& surface) {
  // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
  return {static_cast<const uint8_t*>(surface.pixels),
          base::ToSize(surface.pitch) * base::ToSize(surface.h)};
}

std::span<uint8_t> SurfaceRow(SDL_Surface& surface, const int y) {
  return SurfaceBytes(surface).subspan(
      base::ToSize(y) * base::ToSize(surface.pitch), base::ToSize(surface.w));
}

std::span<const uint8_t> SurfaceRow(const SDL_Surface& surface, const int y) {
  return SurfaceBytes(surface).subspan(
      base::ToSize(y) * base::ToSize(surface.pitch), base::ToSize(surface.w));
}

}  // namespace engine::window
