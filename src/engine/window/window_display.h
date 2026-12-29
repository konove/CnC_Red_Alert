// File: WindowDisplay, the Display that is the program's window, and
// ScriptedWindowDisplay, the same window when a script plays the game.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_WINDOW_DISPLAY_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_WINDOW_DISPLAY_H_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "engine/gfx/ico_image.h"
#include "engine/gfx/palette.h"
#include "engine/gfx/pixel_surface.h"
#include "engine/window/debug_overlay.h"
#include "engine/window/debug_source.h"
#include "engine/window/display.h"
#include "engine/window/display_client.h"
#include "engine/window/sdl_util.h"

namespace engine::window {

// Owns the one window the program opens, the SDL renderer that presents it,
// and the 8-bit paletted surface the game draws the window's contents on.
//
// It also runs the SDL event loop: PumpEvents() presents the frame the redraw
// timer asks for and hands every event to the game's DisplayClient.
//
// Constructing one opens nothing: Init() creates the window once the
// configured video mode is known, and SetVideoMode() the surface. A test
// builds one and either leaves it closed or adopts a window and renderer it
// made itself.
//
// It keeps time in two places, which ScriptedWindowDisplay replaces: a timer
// presents drawing that nothing ended the frame for, and PresentFrame() holds
// the frame rate to 70 a second.
class WindowDisplay : public Display {
 public:
  // A WindowDisplay whose event loop drops the game's events. For tests.
  WindowDisplay();
  // A WindowDisplay whose event loop hands the game's events to `client`.
  explicit WindowDisplay(DisplayClient& client);
  // Adopts an SDL_Window and SDL_Renderer the caller made and keeps owning,
  // and drops the game's events. For tests that need a renderer without a
  // game window.
  WindowDisplay(SDL_Window* window ABSL_ATTRIBUTE_LIFETIME_BOUND,
                SDL_Renderer* renderer ABSL_ATTRIBUTE_LIFETIME_BOUND);
  // The same, but hands the game's events to `client`.
  WindowDisplay(SDL_Window* window ABSL_ATTRIBUTE_LIFETIME_BOUND,
                SDL_Renderer* renderer ABSL_ATTRIBUTE_LIFETIME_BOUND,
                DisplayClient& client);
  ~WindowDisplay() override;

  WindowDisplay(const WindowDisplay&) = delete;
  WindowDisplay& operator=(const WindowDisplay&) = delete;
  WindowDisplay(WindowDisplay&&) = delete;
  WindowDisplay& operator=(WindowDisplay&&) = delete;

  // Opens the window and its renderer, starts text input, and starts SDL's
  // sound, without which the game plays on silently. Returns false if SDL
  // could not create the window or the renderer.
  bool Init(const char* title, int width, int height) override;
  // Taken by value because SDL wants the pixels writable, though it only
  // copies them.
  void SetIcon(engine::gfx::IcoImage icon) override;

  // Also creates the texture the surface is presented through. Needs the
  // renderer, from Init() or the adopting constructor.
  bool SetVideoMode(int width, int height) override;
  void ResetVideoMode() override;

  // Locks the paletted surface for a page to draw on. Fails before
  // SetVideoMode() or if SDL cannot lock it.
  std::optional<Pixels> Lock() override;
  // Unlocks the surface, drops a movie frame so that what was drawn shows
  // instead (a backdrop stays under it), and schedules a redraw to present
  // it.
  void Unlock() override;

  [[nodiscard]] void* renderer() const override { return renderer_; }

  void SetPalette(const engine::gfx::Palette& palette) override;
  [[nodiscard]] const void* palette() const override;

  void EndFrame() override;

  // Also schedules a redraw, so that the overlay comes and goes even if the
  // game draws nothing.
  void set_debug_source(std::unique_ptr<DebugSource> source) override;

  void PresentScaledFrame(std::span<const uint8_t> frame, int width,
                          int height) override;
  void PresentBackdrop(std::span<const uint8_t> frame, int width,
                       int height) override;
  void ClearBackdrop() override;

  [[nodiscard]] DisplayPicture Capture() const override;

  // Marks the scheduled redraw due, so that the next PumpEvents() ends the
  // frame and drawing which scheduled a redraw is presented even if nothing
  // else draws. Called from an SDL timer thread.
  void MarkRedrawDue() { redraw_due_ = true; }

  // Whether the redraw timer is armed.
  [[nodiscard]] bool redraw_pending() const override;

  // Runs the client's Pump(), then, if a redraw is due, ends the frame,
  // which pumps again, and returns; otherwise drains SDL's event queue into
  // the client's HandleEvent(), less the clicks on the debug overlay. Works
  // before Init(), with no window to post events.
  void PumpEvents() override;

  void Restore() override;
  [[nodiscard]] bool HasInputFocus() const override;

  // SDL draws the picture at a whole number of screen pixels per game pixel,
  // the largest that fits the window; on a high-DPI display a window unit
  // spans several screen pixels, so the result can be fractional.
  [[nodiscard]] float PictureScale() const override;

 protected:
  void ConfineMouse(bool confine) override;

  // Arranges for drawing left in the surface to be presented if nothing ends
  // the frame first: arms a one-shot timer that posts the redraw event a
  // thirtieth of a second from now, unless one is already pending. The game
  // draws in bursts between waits for input; without this the last burst
  // before a wait would not reach the window until the wait ended.
  virtual void ScheduleRedraw();
  // Takes back a scheduled redraw. Called by whatever presents the window
  // first, and when the video mode goes.
  virtual void CancelRedraw();
  // Whether a scheduled redraw is due now: once the timer has fired.
  [[nodiscard]] virtual bool redraw_due() const;
  // Called by every pump while the debug overlay shows. Schedules a redraw, so
  // that the overlay follows the game and the mouse while the game draws
  // nothing.
  virtual void RefreshDebugOverlay();
  // Called before every present. Holds the frame rate to 70 a second: with
  // working vsync the present itself waits for the display refresh and this
  // never sleeps. Without it (a driver may refuse vsync, and SDL's offscreen
  // one does not wait) it sleeps out the rest of the interval, so the many
  // loops that present while waiting for input do not spin a core.
  virtual void WaitForPresentSlot();

  // Whether Init() asks for presents that wait for the display's refresh.
  [[nodiscard]] virtual bool WantsVsync() const { return true; }

  // How many times the game's resolution Init() makes the window.
  [[nodiscard]] virtual int window_scale() const { return 3; }

 private:
  // Tells the observer a frame has ended and pumps events. Every path that
  // ends a frame finishes here.
  void FrameEnded();

  // Presents what the window should show. With `end_frame` false it only
  // schedules a redraw, so that a burst of drawing is presented once.
  void Present(bool end_frame);

  // Draws the debug overlay, if there is a source for it, and presents the
  // renderer, after WaitForPresentSlot().
  void PresentFrame();

  // What ResetVideoMode() does, apart from cancelling a redraw, as a plain
  // function the destructor can call.
  void FreeVideoMode();
  // Drops the scaled frame, a movie frame or a backdrop, so the next present
  // shows the surface alone.
  void FreeScaledFrame();

  // Stores `frame` as the scaled frame, a backdrop if `backdrop`, and
  // presents it; PresentScaledFrame() and PresentBackdrop() differ only in
  // `backdrop`.
  void ShowScaledFrame(std::span<const uint8_t> frame, int width, int height,
                       bool backdrop);

  // Converts the paletted surface to window_texture_ in the current palette.
  // With `see_through` set, color 0 becomes transparent, for drawing the
  // surface over a backdrop; otherwise every pixel is opaque.
  void UploadSurface(bool see_through);

  // Converts scaled_frame_ to RGBA with the current palette and uploads it to
  // scaled_frame_texture_. Returns false if SDL refused the texture.
  bool UploadScaledFrame();
  // Turns the mouse position in `event` from window units into game pixels.
  void ConvertToGamePixels(SDL_Event& event) const;

  // The window and renderer that Init() created, null for ones a test lent
  // the adopting constructor. Declared in this order so that the renderer is
  // destroyed before its window.
  SdlPtr<SDL_Window> owned_window_;
  SdlPtr<SDL_Renderer> owned_renderer_;
  SDL_Window* window_ = nullptr;      // the program's one window
  SDL_Renderer* renderer_ = nullptr;  // what presents it
  // Draws the debug source; null until there first is one, and kept after, so
  // that its window comes back where it was. Its textures belong to the
  // renderer, so it is declared after it.
  std::unique_ptr<DebugOverlay> debug_overlay_;
  // The 8-bit pixels the game draws on; null before SetVideoMode().
  SdlPtr<SDL_Surface> palette_surface_;
  // The surface converted to ARGB for presenting, with alpha blending so that
  // it can be drawn over a backdrop; null exactly when palette_surface_ is.
  SdlPtr<SDL_Texture> window_texture_;
  // The scaled frame, stretched to the window when presented; null while the
  // surface is what the window shows.
  SdlPtr<SDL_Texture> scaled_frame_texture_;
  int scaled_frame_width_ = 0;
  int scaled_frame_height_ = 0;
  // The paletted pixels behind scaled_frame_texture_, scaled_frame_width_ x
  // scaled_frame_height_. The texture holds baked colors, so a palette change
  // has to convert these again. Empty while there is no texture.
  std::vector<uint8_t> scaled_frame_;
  // Whether the scaled frame is a backdrop, shown under the surface, rather
  // than a movie frame shown instead of it. False while there is none.
  bool backdrop_ = false;
  // SDL_TimerID of the pending redraw, 0 when none is armed. It stays set
  // after the timer fires, until the present that answers it.
  uint32_t redraw_timer_ = 0;
  // Set by the redraw timer's thread when it fires; cleared with the timer.
  std::atomic<bool> redraw_due_ = false;
  // The earliest time the next present may happen.
  std::chrono::steady_clock::time_point next_present_;
};

// The window of a game that a script is playing (the -SCRIPT switch). It
// shows the same picture, but keeps no time of its own, so that a run does
// the same thing every time and as fast as the machine allows: drawing left
// in the surface is presented by the next PumpEvents() instead of by a timer
// on another thread, and a present waits for nothing.
class ScriptedWindowDisplay final : public WindowDisplay {
 public:
  // As WindowDisplay's: for the game, and adopting a renderer for tests.
  explicit ScriptedWindowDisplay(DisplayClient& client);
  ScriptedWindowDisplay(SDL_Window* window, SDL_Renderer* renderer);

  [[nodiscard]] bool redraw_pending() const override;

 protected:
  void ScheduleRedraw() override;
  void CancelRedraw() override;
  // Whether drawing waits: the pump presents it at once.
  [[nodiscard]] bool redraw_due() const override;
  // Does nothing: a redraw is due at once here, so the pump that asked for it
  // would never end. The frames the script's game ends show the overlay.
  void RefreshDebugOverlay() override {}
  void WaitForPresentSlot() override;
  // SDL keeps the software renderer to the refresh rate too when asked to.
  [[nodiscard]] bool WantsVsync() const override { return false; }
  // Nobody looks at the window, and screenshots hold the unscaled picture.
  // SDL's software renderer took most of a run to scale it up.
  [[nodiscard]] int window_scale() const override { return 1; }

 private:
  // Whether the next PumpEvents() presents the surface.
  bool redraw_on_pump_ = false;
};

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_WINDOW_DISPLAY_H_
