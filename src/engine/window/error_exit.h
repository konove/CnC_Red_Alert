// File: Ending the game over a problem the player has to solve, such as
// missing data files, with a message they get to see.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_ERROR_EXIT_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_ERROR_EXIT_H_

#include <string>

namespace engine::window {

// Shows `message` in a system message box titled `title`, logs it and exits
// with status 1, without the stack trace of a failed CHECK: this is for a
// problem with the player's setup, not for a bug. The box is what a Windows
// player sees, as a game started from the desktop has no console there.
//
// Without a screen (SDL's video is off, or its driver is one of those that
// draw nowhere) there is no box, which would wait for a click nobody makes.
[[noreturn]] void ExitWithError(const std::string& title,
                                const std::string& message);

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_ERROR_EXIT_H_
