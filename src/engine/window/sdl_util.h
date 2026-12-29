// File: Small helpers for the SDL objects the window library holds: ownership
// through std::unique_ptr, the 8-bit surfaces the pictures are made of, and
// spans over the memory SDL keeps behind a palette or a surface.
//
// The header names the SDL types without including SDL, so that a class can
// hold its SDL objects by type and its header still pulls in no SDL header.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_SDL_UTIL_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_SDL_UTIL_H_

#include <cstdint>
#include <memory>
#include <span>

struct SDL_Color;
struct SDL_Cursor;
struct SDL_Palette;
struct SDL_Renderer;
struct SDL_Surface;
struct SDL_Texture;
struct SDL_Window;

namespace engine::window {

// Frees an SDL object with the SDL function for its type, so that a
// std::unique_ptr can own any of them. A null pointer is never passed: the
// unique_ptr skips the deleter then.
struct SdlDeleter {
  void operator()(SDL_Cursor* cursor) const noexcept;
  void operator()(SDL_Renderer* renderer) const noexcept;
  void operator()(SDL_Surface* surface) const noexcept;
  void operator()(SDL_Texture* texture) const noexcept;
  void operator()(SDL_Window* window) const noexcept;
};

// An SDL object and the ownership of it.
//
// Example:
//   SdlPtr<SDL_Texture> texture(SDL_CreateTextureFromSurface(renderer, s));
template <typename T>
using SdlPtr = std::unique_ptr<T, SdlDeleter>;

// Returns a new 8-bit surface of color 0, with a palette of 256 white colors,
// or null if SDL cannot make it. Needs no SDL subsystem.
SdlPtr<SDL_Surface> MakePalettedSurface(int width, int height);

// Returns the palette's colors, all ncolors of them.
std::span<SDL_Color> PaletteColors(SDL_Palette& palette);
std::span<const SDL_Color> PaletteColors(const SDL_Palette& palette);

// Returns the surface's pixel memory: pitch bytes for each of its h rows,
// padding past a row's pixels included. The surface must be one SDL allocated,
// or locked if it needs locking, for as long as the span is used.
std::span<uint8_t> SurfaceBytes(SDL_Surface& surface);
std::span<const uint8_t> SurfaceBytes(const SDL_Surface& surface);

// Returns the w bytes of row `y` of an 8-bit surface, without the padding.
// `y` must be in [0, h); the same requirements as SurfaceBytes() hold.
std::span<uint8_t> SurfaceRow(SDL_Surface& surface, int y);
std::span<const uint8_t> SurfaceRow(const SDL_Surface& surface, int y);

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_SDL_UTIL_H_
