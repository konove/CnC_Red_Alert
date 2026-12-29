// Implements WindowDisplay: opening the window, the paletted surface the game
// draws on and the textures that present it, and the pacing that keeps a loop
// that presents while waiting for input from spinning a core.

#include "engine/window/window_display.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <thread>
#include <utility>

#include "absl/log/log.h"
#include "base/array.h"
#include "base/numeric.h"
#include "engine/gfx/ico_image.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/pixel_surface.h"
#include "engine/window/debug_overlay.h"
#include "engine/window/debug_source.h"
#include "engine/window/display.h"
#include "engine/window/display_client.h"
#include "engine/window/sdl_util.h"

namespace engine::window {

namespace {

// How long drawing may sit in the surface before the redraw timer presents it
// anyway. A thirtieth of a second, the rate the original game ran its frames
// at.
constexpr Uint32 kRedrawDelayMs = 1000 / 30;

// Runs on an SDL timer thread, so all it may do is raise the flag; the frame
// is ended on the main thread by the next event pump. Returning 0 does not
// re-arm the timer - one pending redraw at a time is enough, and the present
// that answers it cancels the timer. `display` is the WindowDisplay that armed
// the timer, which cancels it before it goes.
Uint32 OnRedrawTimer(void* display, SDL_TimerID /*timer*/,
                     Uint32 /*interval*/) {
  static_cast<WindowDisplay*>(display)->MarkRedrawDue();
  return 0;
}

// Where the renderer draws the game's picture, in its output pixels, and how
// many of them a game pixel spans.
struct Picture {
  SDL_FRect area;
  float scale;
};

// Returns nullopt without a renderer or a picture on it.
std::optional<Picture> FindPicture(SDL_Renderer* renderer) {
  int width = 0;
  SDL_FRect area{};
  if (renderer == nullptr ||
      !SDL_GetRenderLogicalPresentation(renderer, &width, nullptr, nullptr) ||
      width <= 0 || !SDL_GetRenderLogicalPresentationRect(renderer, &area) ||
      area.w <= 0) {
    return std::nullopt;
  }
  return Picture{.area = area, .scale = area.w / static_cast<float>(width)};
}

}  // namespace

WindowDisplay::WindowDisplay() = default;

WindowDisplay::WindowDisplay(DisplayClient& client) : Display(client) {}

WindowDisplay::WindowDisplay(SDL_Window* window, SDL_Renderer* renderer)
    : window_(window), renderer_(renderer) {}

WindowDisplay::WindowDisplay(SDL_Window* window, SDL_Renderer* renderer,
                             DisplayClient& client)
    : Display(client), window_(window), renderer_(renderer) {}

WindowDisplay::~WindowDisplay() {
  // Before the renderer goes: the textures belong to it. Not through the
  // virtual functions: whatever derived from this is already gone.
  WindowDisplay::CancelRedraw();
  FreeVideoMode();
}

bool WindowDisplay::Init(const char* title, int width, int height) {
  // On macOS a key held down repeats, instead of opening the accents menu.
  SDL_SetHint(SDL_HINT_MAC_PRESS_AND_HOLD, "0");
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    return false;
  }
  // On its own: in one call with the video, a failure here would take the
  // video down as well.
  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    LOG(WARNING) << "No sound: " << SDL_GetError();
  }

  // Created hidden and shown once the renderer exists: SDL's OpenGL renderer
  // destroys and recreates a window whose GL attributes don't match its own,
  // so a window shown here would flash up and be replaced by a second one.
  constexpr SDL_WindowFlags kWindowFlags =
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
  SdlPtr<SDL_Window> window(SDL_CreateWindow(
      title, width * window_scale(), height * window_scale(), kWindowFlags));
  if (!window) {
    return false;
  }
  SDL_SetWindowPosition(window.get(), SDL_WINDOWPOS_CENTERED,
                        SDL_WINDOWPOS_CENTERED);

  SdlPtr<SDL_Renderer> renderer(SDL_CreateRenderer(window.get(), nullptr));
  if (!renderer) {
    return false;
  }
  if (WantsVsync()) {
    SDL_SetRenderVSync(renderer.get(), 1);
  }

  owned_window_ = std::move(window);
  owned_renderer_ = std::move(renderer);
  window_ = owned_window_.get();
  renderer_ = owned_renderer_.get();

  // Keep the logical size at the game's resolution and let SDL scale to the
  // window.
  SDL_SetRenderLogicalPresentation(renderer_, width, height,
                                   SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
  SDL_ShowWindow(window_);
  // The key buffer takes the characters typed from SDL's text events, which
  // SDL sends only once asked.
  SDL_StartTextInput(window_);

  // Sometimes the window is not created until it has content, so we get stuck
  // waiting for a focus it can never get because it does not exist.
  SDL_RenderClear(renderer_);
  SDL_RenderPresent(renderer_);
  return true;
}

void WindowDisplay::SetIcon(engine::gfx::IcoImage icon) {
  if (window_ == nullptr ||
      icon.rgba.size() != base::ToSize(icon.width * icon.height * 4)) {
    return;
  }
  // The surface borrows the pixels; SDL_SetWindowIcon copies them.
  const SdlPtr<SDL_Surface> surface(
      SDL_CreateSurfaceFrom(icon.width, icon.height, SDL_PIXELFORMAT_RGBA32,
                            icon.rgba.data(), icon.width * 4));
  if (!surface) {
    return;
  }
  SDL_SetWindowIcon(window_, surface.get());
}

bool WindowDisplay::SetVideoMode(const int width, const int height) {
  ResetVideoMode();
  SdlPtr<SDL_Texture> texture(
      SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888,
                        SDL_TEXTUREACCESS_STREAMING, width, height));
  SdlPtr<SDL_Surface> surface = MakePalettedSurface(width, height);
  if (!texture || !surface) {
    return false;
  }
  // Opaque everywhere unless a backdrop is up, so blending only matters then.
  SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_BLEND);
  // SDL would smooth the pixels when it scales them up.
  SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_NEAREST);
  window_texture_ = std::move(texture);
  palette_surface_ = std::move(surface);
  return true;
}

void WindowDisplay::ResetVideoMode() {
  CancelRedraw();
  FreeVideoMode();
}

void WindowDisplay::FreeVideoMode() {
  FreeScaledFrame();
  window_texture_.reset();
  palette_surface_.reset();
}

std::optional<PixelSurface::Pixels> WindowDisplay::Lock() {
  if (!palette_surface_ || !SDL_LockSurface(palette_surface_.get())) {
    return std::nullopt;
  }
  // The bytes stay valid until the surface is unlocked.
  return Pixels{.bytes = SurfaceBytes(*palette_surface_),
                .pitch = palette_surface_->pitch};
}

void WindowDisplay::Unlock() {
  if (palette_surface_ == nullptr) {
    return;
  }
  SDL_UnlockSurface(palette_surface_.get());
  // The game drew on the surface, so it is what the window shows from now on,
  // over a backdrop or instead of a movie frame.
  if (!backdrop_) {
    FreeScaledFrame();
  }
  Present(false);
}

void WindowDisplay::EndFrame() {
  if (palette_surface_ != nullptr) {
    Present(true);
  }
}

void WindowDisplay::set_debug_source(std::unique_ptr<DebugSource> source) {
  Display::set_debug_source(std::move(source));
  if (debug_source() == nullptr && debug_overlay_ != nullptr) {
    debug_overlay_->Hide();
  }
  if (palette_surface_ != nullptr) {
    ScheduleRedraw();
  }
}

void WindowDisplay::FrameEnded() {
  NotifyFrameEnd();
  // The game presents from its loops that wait for input, so pumping events
  // here keeps them answering.
  PumpEvents();
}

void WindowDisplay::Present(const bool end_frame) {
  SDL_Renderer* renderer = renderer_;
  // A movie frame stays up until the game draws again (the mission map
  // select keeps the movie's last frame on screen indefinitely), and only an
  // end of frame presents it.
  if (scaled_frame_texture_ != nullptr && !backdrop_) {
    CancelRedraw();

    if (!end_frame) {
      return;
    }

    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, scaled_frame_texture_.get(), nullptr, nullptr);
    PresentFrame();
    FrameEnded();
    return;
  }

  // Nothing asked for the frame to end, so leave the drawing in the surface
  // and let the redraw timer present it.
  if (!end_frame) {
    ScheduleRedraw();
    return;
  }

  CancelRedraw();

  UploadSurface(backdrop_);
  SDL_RenderClear(renderer);
  if (backdrop_) {
    SDL_RenderTexture(renderer, scaled_frame_texture_.get(), nullptr, nullptr);
  }
  SDL_RenderTexture(renderer, window_texture_.get(), nullptr, nullptr);
  PresentFrame();
  FrameEnded();
}

void WindowDisplay::UploadSurface(const bool see_through) {
  SDL_Surface* surface = palette_surface_.get();
  SDL_Texture* window_texture = window_texture_.get();
  SDL_Surface* texture_surface = nullptr;
  if (!SDL_LockTextureToSurface(window_texture, nullptr, &texture_surface)) {
    return;
  }
  // A keyed blit skips color 0, leaving the transparent fill under it. The
  // other pixels take their alpha from the palette, which SDL makes opaque.
  SDL_SetSurfaceColorKey(surface, see_through, 0);
  if (see_through) {
    SDL_FillSurfaceRect(texture_surface, nullptr, 0);
  }
  SDL_BlitSurface(surface, nullptr, texture_surface, nullptr);
  SDL_UnlockTexture(window_texture);
}

void WindowDisplay::SetPalette(const engine::gfx::Palette& palette) {
  if (palette_surface_ == nullptr) {
    return;
  }
  SDL_Palette* sdl_palette = SDL_GetSurfacePalette(palette_surface_.get());
  const auto colors = PaletteColors(*sdl_palette);

  bool changed = false;

  for (int i = 0;
       i < std::min(sdl_palette->ncolors, engine::gfx::Palette::kColorCount);
       i++) {
    const int new_r = palette.at(i).red();
    const int new_g = palette.at(i).green();
    const int new_b = palette.at(i).blue();
    changed = changed ||
              std::cmp_not_equal(base::At(colors, base::ToSize(i)).r, new_r) ||
              std::cmp_not_equal(base::At(colors, base::ToSize(i)).g, new_g) ||
              std::cmp_not_equal(base::At(colors, base::ToSize(i)).b, new_b);
    base::At(colors, base::ToSize(i)).r = static_cast<Uint8>(new_r);
    base::At(colors, base::ToSize(i)).g = static_cast<Uint8>(new_g);
    base::At(colors, base::ToSize(i)).b = static_cast<Uint8>(new_b);
  }

  if (!changed) {
    return;
  }

  // The colors were written in place; setting them again is what makes SDL
  // notice the change.
  SDL_SetPaletteColors(sdl_palette, sdl_palette->colors, 0,
                       sdl_palette->ncolors);

  // A scaled frame holds baked colors; the next end of frame presents it.
  if (scaled_frame_texture_ != nullptr) {
    UploadScaledFrame();
  }

  Present(false);
}

const void* WindowDisplay::palette() const {
  if (palette_surface_ == nullptr) {
    return nullptr;
  }
  return SDL_GetSurfacePalette(palette_surface_.get());
}

void WindowDisplay::PresentScaledFrame(const std::span<const uint8_t> frame,
                                       const int width, const int height) {
  ShowScaledFrame(frame, width, height, /*backdrop=*/false);
}

void WindowDisplay::PresentBackdrop(const std::span<const uint8_t> frame,
                                    const int width, const int height) {
  ShowScaledFrame(frame, width, height, /*backdrop=*/true);
}

void WindowDisplay::ClearBackdrop() {
  if (backdrop_) {
    FreeScaledFrame();
  }
}

void WindowDisplay::ShowScaledFrame(const std::span<const uint8_t> frame,
                                    const int width, const int height,
                                    const bool backdrop) {
  if (width <= 0 || height <= 0) {
    return;
  }
  const auto frame_width = base::ToSize(width);
  const auto frame_height = base::ToSize(height);
  if (frame_width > frame.size() / frame_height ||
      palette_surface_ == nullptr) {
    return;
  }
  CancelRedraw();

  // The texture is made on the first frame and again whenever the size
  // changes.
  if (scaled_frame_texture_ == nullptr || scaled_frame_width_ != width ||
      scaled_frame_height_ != height) {
    scaled_frame_texture_.reset(
        SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32,
                          SDL_TEXTUREACCESS_STREAMING, width, height));
    SDL_SetTextureScaleMode(scaled_frame_texture_.get(), SDL_SCALEMODE_LINEAR);
    scaled_frame_width_ = width;
    scaled_frame_height_ = height;
  }

  scaled_frame_.assign(
      frame.begin(),
      frame.begin() + static_cast<std::ptrdiff_t>(frame_width * frame_height));
  backdrop_ = backdrop;
  if (!UploadScaledFrame()) {
    return;
  }

  Present(true);
}

bool WindowDisplay::UploadScaledFrame() {
  const auto frame_width = base::ToSize(scaled_frame_width_);
  const std::span<const uint8_t> frame = scaled_frame_;

  // The surface's palette is already in 8-bit guns.
  const SDL_Palette& sdl_palette =
      *SDL_GetSurfacePalette(palette_surface_.get());

  void* pixels = nullptr;
  int pitch = 0;
  if (!SDL_LockTexture(scaled_frame_texture_.get(), nullptr, &pixels, &pitch)) {
    return false;
  }
  // SDL_LockTexture exposes pitch bytes for each texture row.
  const auto dest =
      // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
      std::span(static_cast<uint32_t*>(pixels),
                base::ToSize(pitch / 4) * base::ToSize(scaled_frame_height_));
  const auto colors = PaletteColors(sdl_palette);
  for (int y = 0; y < scaled_frame_height_; y++) {
    for (int x = 0; x < scaled_frame_width_; x++) {
      const uint8_t idx =
          base::At(frame, (base::ToSize(y) * frame_width) + base::ToSize(x));
      const uint8_t r = base::At(colors, idx).r;
      const uint8_t g = base::At(colors, idx).g;
      const uint8_t b = base::At(colors, idx).b;
      base::At(dest,
               (base::ToSize(y) * base::ToSize(pitch / 4)) + base::ToSize(x)) =
          0xFFU << 24U | uint32_t{b} << 16U | uint32_t{g} << 8U | r;
    }
  }
  SDL_UnlockTexture(scaled_frame_texture_.get());
  return true;
}

void WindowDisplay::FreeScaledFrame() {
  if (scaled_frame_texture_ != nullptr) {
    scaled_frame_texture_.reset();
    scaled_frame_width_ = 0;
    scaled_frame_height_ = 0;
    scaled_frame_.clear();
  }
  backdrop_ = false;
}

DisplayPicture WindowDisplay::Capture() const {
  const SDL_Surface* surface = palette_surface_.get();
  if (surface == nullptr) {
    return {};
  }
  DisplayPicture picture{
      .width = surface->w, .height = surface->h, .pixels = {}};
  picture.pixels.reserve(base::ToSize(surface->w) * base::ToSize(surface->h));

  const std::span<const uint8_t> frame = scaled_frame_;
  for (int y = 0; y < surface->h; y++) {
    const auto row = SurfaceRow(*surface, y);
    for (int x = 0; x < surface->w; x++) {
      uint8_t pixel = base::At(row, x);
      // A movie frame shows instead of the surface; a backdrop shows where
      // the surface is color 0.
      if (!frame.empty() && (!backdrop_ || pixel == 0)) {
        const int frame_x = x * scaled_frame_width_ / surface->w;
        const int frame_y = y * scaled_frame_height_ / surface->h;
        pixel = base::At(
            frame, (base::ToSize(frame_y) * base::ToSize(scaled_frame_width_)) +
                       base::ToSize(frame_x));
      }
      picture.pixels.push_back(pixel);
    }
  }
  return picture;
}

// SDL draws the picture from a whole output pixel, rounding an odd border down,
// but converts positions with the half pixel still in the border. Adding that
// part back gives the game pixel that is drawn under the mouse.
void WindowDisplay::ConvertToGamePixels(SDL_Event& event) const {
  const auto picture = FindPicture(renderer_);
  if (!picture) {
    return;
  }
  SDL_ConvertEventToRenderCoordinates(renderer_, &event);
  const float shift_x =
      (picture->area.x - std::floor(picture->area.x)) / picture->scale;
  const float shift_y =
      (picture->area.y - std::floor(picture->area.y)) / picture->scale;
  if (event.type == SDL_EVENT_MOUSE_MOTION) {
    event.motion.x += shift_x;
    event.motion.y += shift_y;
  } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
             event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
    event.button.x += shift_x;
    event.button.y += shift_y;
  }
}

void WindowDisplay::PresentFrame() {
  if (DebugSource* source = debug_source();
      source != nullptr && window_ != nullptr) {
    if (debug_overlay_ == nullptr) {
      debug_overlay_ = std::make_unique<DebugOverlay>(*window_, *renderer_);
    }
    debug_overlay_->Draw(*source);
  }
  WaitForPresentSlot();
  SDL_RenderPresent(renderer_);
}

void WindowDisplay::WaitForPresentSlot() {
  // Shorter than a 60 Hz refresh, so on a vsync display, where the present
  // itself blocks for the refresh, the floor is never reached and cannot make
  // a frame miss its vblank. The renderer's vsync setting cannot tell the two
  // cases apart: it only says what was asked for.
  constexpr std::chrono::microseconds kMinInterval(1'000'000 / 70);
  const auto now = std::chrono::steady_clock::now();
  if (now < next_present_) {
    std::this_thread::sleep_until(next_present_);
    next_present_ += kMinInterval;
  } else {
    // Late, or the first present: restart the cadence from now rather than
    // presenting a burst of frames to catch up.
    next_present_ = now + kMinInterval;
  }
}

// Ending the frame pumps events itself, so a due redraw hands the queue to
// that pump rather than to a loop nested inside this one's.
void WindowDisplay::PumpEvents() {
  NotifyPump();
  client().Pump();
  if (palette_surface_ != nullptr && debug_source() != nullptr) {
    RefreshDebugOverlay();
  }
  if (palette_surface_ != nullptr && redraw_due()) {
    EndFrame();
    return;
  }

  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    // The overlay goes first because it is drawn in window units, which SDL's
    // mouse positions are in; the game wants its own pixels.
    if (debug_overlay_ != nullptr && debug_overlay_->HandleEvent(event)) {
      continue;
    }
    ConvertToGamePixels(event);
    client().HandleEvent(event);
  }
}

void WindowDisplay::RefreshDebugOverlay() { ScheduleRedraw(); }

void WindowDisplay::ScheduleRedraw() {
  if (redraw_timer_ == 0) {
    redraw_timer_ = SDL_AddTimer(kRedrawDelayMs, OnRedrawTimer, this);
  }
}

void WindowDisplay::CancelRedraw() {
  if (redraw_timer_ != 0) {
    SDL_RemoveTimer(redraw_timer_);
    redraw_timer_ = 0;
  }
  // SDL_RemoveTimer() does not wait for a callback already running, which
  // may still set the flag; redraw_due() ignores it with no timer armed.
  redraw_due_ = false;
}

bool WindowDisplay::redraw_pending() const { return redraw_timer_ != 0; }

bool WindowDisplay::redraw_due() const {
  return redraw_timer_ != 0 && redraw_due_;
}

void WindowDisplay::Restore() {
  SDL_RestoreWindow(window_);
  SDL_RaiseWindow(window_);
}

bool WindowDisplay::HasInputFocus() const {
  return (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

// SDL gives the picture's place in the renderer's output pixels, which is what
// the window's size is in too unless the display is high-DPI; the ratio of the
// two widths converts it. A Display adopted without a window has no window
// units, so its output pixels stand in for them.
float WindowDisplay::PictureScale() const {
  const auto picture = FindPicture(renderer_);
  if (!picture) {
    return 1.0F;
  }
  const float scale = picture->scale;
  int output_width = 0;
  if (window_ == nullptr ||
      !SDL_GetRenderOutputSize(renderer_, &output_width, nullptr) ||
      output_width <= 0) {
    return scale;
  }
  int window_width = 0;
  SDL_GetWindowSize(window_, &window_width, nullptr);
  return scale * static_cast<float>(window_width) /
         static_cast<float>(output_width);
}

void WindowDisplay::ConfineMouse(const bool confine) {
  SDL_SetWindowMouseGrab(window_, confine);
}

ScriptedWindowDisplay::ScriptedWindowDisplay(DisplayClient& client)
    : WindowDisplay(client) {}

ScriptedWindowDisplay::ScriptedWindowDisplay(SDL_Window* window,
                                             SDL_Renderer* renderer)
    : WindowDisplay(window, renderer) {}

void ScriptedWindowDisplay::ScheduleRedraw() { redraw_on_pump_ = true; }

void ScriptedWindowDisplay::CancelRedraw() { redraw_on_pump_ = false; }

bool ScriptedWindowDisplay::redraw_pending() const { return redraw_on_pump_; }

bool ScriptedWindowDisplay::redraw_due() const { return redraw_on_pump_; }

void ScriptedWindowDisplay::WaitForPresentSlot() {}

}  // namespace engine::window
