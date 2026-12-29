#include "engine/window/error_exit.h"

#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_video.h>

#include <string>
#include <string_view>

#include "absl/log/log.h"

namespace engine::window {

namespace {

bool HasScreen() {
  const char* const driver = SDL_GetCurrentVideoDriver();
  return driver != nullptr && std::string_view(driver) != "dummy" &&
         std::string_view(driver) != "offscreen";
}

}  // namespace

void ExitWithError(const std::string& title, const std::string& message) {
  if (HasScreen()) {
    // No parent window: the game's may still be hidden or black.
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(),
                             message.c_str(), nullptr);
  }
  LOG(QFATAL) << message;
}

}  // namespace engine::window
