#include "engine/window/headless_display.h"

#include <SDL_pixels.h>
#include <SDL_stdinc.h>
#include <SDL_surface.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>

#include "base/array.h"
#include "base/numeric.h"
#include "engine/gfx/ico_image.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/pixel_surface.h"
#include "engine/window/display.h"
#include "engine/window/display_client.h"
#include "engine/window/sdl_util.h"

namespace engine::window {

HeadlessDisplay::HeadlessDisplay() = default;

HeadlessDisplay::HeadlessDisplay(DisplayClient& client) : Display(client) {}

HeadlessDisplay::~HeadlessDisplay() = default;

bool HeadlessDisplay::Init(const char* /*title*/, int /*width*/,
                           int /*height*/) {
  return true;
}

void HeadlessDisplay::SetIcon(engine::gfx::IcoImage /*icon*/) {}

bool HeadlessDisplay::SetVideoMode(const int width, const int height) {
  ResetVideoMode();
  // Creating a surface needs no SDL subsystem.
  palette_surface_.reset(SDL_CreateRGBSurface(0, width, height, 8, 0, 0, 0, 0));
  return palette_surface_ != nullptr;
}

void HeadlessDisplay::ResetVideoMode() { palette_surface_.reset(); }

std::optional<PixelSurface::Pixels> HeadlessDisplay::Lock() {
  if (!palette_surface_) {
    return std::nullopt;
  }
  return Pixels{.bytes = SurfaceBytes(*palette_surface_),
                .pitch = palette_surface_->pitch};
}

void HeadlessDisplay::Unlock() {}

void HeadlessDisplay::SetPalette(const engine::gfx::Palette& palette) {
  if (palette_surface_ == nullptr) {
    return;
  }
  SDL_Palette& sdl_palette = *palette_surface_->format->palette;
  const auto colors = PaletteColors(sdl_palette);
  for (int i = 0;
       i < std::min(sdl_palette.ncolors, engine::gfx::Palette::kColorCount);
       i++) {
    SDL_Color& color = base::At(colors, base::ToSize(i));
    color.r = static_cast<Uint8>(palette.at(i).red());
    color.g = static_cast<Uint8>(palette.at(i).green());
    color.b = static_cast<Uint8>(palette.at(i).blue());
  }
}

const void* HeadlessDisplay::palette() const {
  if (palette_surface_ == nullptr) {
    return nullptr;
  }
  return palette_surface_->format->palette;
}

void HeadlessDisplay::EndFrame() {
  if (palette_surface_ == nullptr) {
    return;
  }
  NotifyFrameEnd();
  PumpEvents();
}

void HeadlessDisplay::PresentScaledFrame(const std::span<const uint8_t> frame,
                                         const int width, const int height) {
  if (width <= 0 || height <= 0 ||
      base::ToSize(width) > frame.size() / base::ToSize(height)) {
    return;
  }
  EndFrame();
}

void HeadlessDisplay::PresentBackdrop(const std::span<const uint8_t> frame,
                                      const int width, const int height) {
  PresentScaledFrame(frame, width, height);
}

DisplayPicture HeadlessDisplay::Capture() const {
  const SDL_Surface* surface = palette_surface_.get();
  if (surface == nullptr) {
    return {};
  }
  DisplayPicture picture{
      .width = surface->w, .height = surface->h, .pixels = {}};
  picture.pixels.reserve(base::ToSize(surface->w) * base::ToSize(surface->h));
  for (int y = 0; y < surface->h; y++) {
    const auto row = SurfaceRow(*surface, y);
    picture.pixels.insert(picture.pixels.end(), row.begin(), row.end());
  }
  return picture;
}

void HeadlessDisplay::PumpEvents() {
  NotifyPump();
  client().Pump();
}

}  // namespace engine::window
