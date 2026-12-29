// File: The hooks the platform layer provides to the rest of the game.

#ifndef CNC_RED_ALERT_RA_STARTUP_WINSTUB_H_
#define CNC_RED_ALERT_RA_STARTUP_WINSTUB_H_

#include <string_view>

#include "engine/window/window_events.h"

namespace game {
class Input;
}  // namespace game

namespace ra {

// Pumps the event queue while the window has no focus, so the game does not
// run on while it is in the background.
void Check_For_Focus_Loss();

// Waits until the window has the input focus, resuming the sound then. Sleeps
// between looks at the window's events, so a game left in the background does
// not keep a processor core busy.
void WaitForFocus();

// Exits because the game data is missing or damaged, which is a problem with
// the player's setup and not a bug: a message box says so, without a stack
// trace. `problem` is a sentence naming what cannot be read.
[[noreturn]] void ExitForGameData(std::string_view problem);

// The game's side of the window's events: focus changes pause and resume
// the game, and closing the window shuts it down. It also polls the
// network sockets on each pass of the event loop. Game owns the one
// instance and hands it to its Display.
class GameWindowEvents final : public engine::window::WindowEvents {
 public:
  // Feeds the window's keys, clicks and mouse motion to `input`, which must
  // outlive this.
  explicit GameWindowEvents(game::Input& input);

  // Pumps the sockets. Replaces WSAAsyncSelect, which would send through the
  // Windows event loop.
  void Pump() override;

 private:
  void FocusChanged(bool in_focus) override;
  void Quit() override;
};

// Opens the game's window.
void Create_Main_Window(void* instance, int command_show, int width,
                        int height);

// Called when the window loses and regains the input focus.
void Focus_Loss();
void Focus_Restore();

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_STARTUP_WINSTUB_H_
