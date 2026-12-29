#include "engine/window/window_events.h"

#include <SDL3/SDL_events.h>

#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"

namespace engine::window {

WindowEvents::WindowEvents(KeyBuffer& keyboard, HardwareCursor& mouse)
    : keyboard_(&keyboard), mouse_(&mouse) {}

void WindowEvents::HandleEvent(const SDL_Event& event) {
  if (keyboard_->HandleEvent(event)) {
    return;
  }

  switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
      mouse_->RecordPosition(static_cast<int>(event.motion.x),
                             static_cast<int>(event.motion.y));
      break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
      FocusChanged(true);
      break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      FocusChanged(false);
      break;
    // The cursor is drawn at the picture's scale, which follows the window's
    // size and the pixel density of the screen it is on.
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
      mouse_->UpdateScale();
      break;
    case SDL_EVENT_QUIT:
      Quit();
      break;
    default:
      break;
  }
}

}  // namespace engine::window
