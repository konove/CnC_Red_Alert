// File: DebugOverlay, the window of game state drawn over the picture.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_OVERLAY_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_OVERLAY_H_

#include <chrono>
#include <cstdint>
#include <memory>

#include "absl/base/attributes.h"
#include "base/rect.h"

struct ImGuiContext;
struct SDL_Renderer;
struct SDL_Window;
union SDL_Event;

namespace engine::window {

class DebugSource;

// Draws what a DebugSource reports in a Dear ImGui window on top of the frame
// WindowDisplay is about to present. The player can move, resize, fold and
// scroll it with the mouse; it never takes the keyboard, which stays the
// game's.
//
// The overlay is drawn in the window's own pixels rather than the game's, so
// the text is sharp and may lie on the borders beside the picture.
//
// Example:
//   DebugOverlay overlay(*window, *renderer);
//   while (SDL_PollEvent(&event)) {
//     if (!overlay.HandleEvent(event)) { ... }  // the game's
//   }
//   overlay.Draw(source);
//   SDL_RenderPresent(renderer);
class DebugOverlay {
 public:
  // `window` is the window `renderer` draws in. Both must outlive the overlay.
  DebugOverlay(SDL_Window& window ABSL_ATTRIBUTE_LIFETIME_BOUND,
               SDL_Renderer& renderer ABSL_ATTRIBUTE_LIFETIME_BOUND);
  ~DebugOverlay();

  DebugOverlay(const DebugOverlay&) = delete;
  DebugOverlay& operator=(const DebugOverlay&) = delete;
  DebugOverlay(DebugOverlay&&) = delete;
  DebugOverlay& operator=(DebugOverlay&&) = delete;

  // Shows the overlay the mouse. Returns whether the event was meant for it
  // and must not reach the game: a press or a turn of the wheel over its
  // window, or the release of a button that was pressed there. Motion is the
  // game's as well, which keeps its own record of where the mouse is. The
  // position in `event` is in window units, as SDL_PollEvent() returns it.
  bool HandleEvent(const SDL_Event& event);

  // Draws the report of `source` on the renderer, which the caller then
  // presents.
  void Draw(DebugSource& source);

  // Stops taking clicks until the next Draw(). For when the overlay is no
  // longer shown.
  void Hide() { bounds_ = {}; }

  // Where the overlay's window was last drawn, in window units; empty before
  // the first Draw() and while hidden.
  [[nodiscard]] base::Rect bounds() const { return bounds_; }

 private:
  // Frees an ImGui context together with its renderer backend.
  struct ContextDeleter {
    void operator()(ImGuiContext* context) const noexcept;
  };

  // Tells ImGui the size of the window and the time since the last frame.
  void UpdateFrameInput();
  // Tells ImGui that the mouse is at `x`, `y`, in window units.
  void MoveMouse(float x, float y);
  // Whether the mouse is over the overlay's window.
  [[nodiscard]] bool IsMouseOver() const {
    return bounds_.Contains(mouse_x_, mouse_y_);
  }

  SDL_Window* window_;      // never null
  SDL_Renderer* renderer_;  // never null
  // ImGui's state, kept apart from any other context by making it current
  // before every use.
  std::unique_ptr<ImGuiContext, ContextDeleter> context_;
  std::chrono::steady_clock::time_point last_frame_;
  base::Rect bounds_;
  // Where the mouse is, in window units.
  int mouse_x_ = 0;
  int mouse_y_ = 0;
  // The buttons pressed over the overlay and not released yet, one bit for
  // each SDL button number.
  uint32_t held_buttons_ = 0;
};

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_OVERLAY_H_
