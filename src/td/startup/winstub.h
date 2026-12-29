// File: The hooks the platform layer provides to the rest of the game.

#ifndef CNC_RED_ALERT_TD_STARTUP_WINSTUB_H_
#define CNC_RED_ALERT_TD_STARTUP_WINSTUB_H_

#include "engine/window/window_events.h"

namespace game {
class Input;
}  // namespace game

namespace td {

// Writes a line to the platform's debug output.
void CCDebugString(const char* string);

// Pumps the event queue while the window has no focus, so the game does not
// run on while it is in the background.
void Check_For_Focus_Loss();

// Waits until the window has the input focus, resuming the sound then. Sleeps
// between looks at the window's events, so a game left in the background does
// not keep a processor core busy.
void WaitForFocus();

// The game's side of the window's events: focus changes pause and resume
// the game, and closing the window shuts it down. Game owns the one
// instance and hands it to its Display.
class GameWindowEvents final : public engine::window::WindowEvents {
 public:
  // Feeds the window's keys, clicks and mouse motion to `input`, which must
  // outlive this.
  explicit GameWindowEvents(game::Input& input);

 private:
  void FocusChanged(bool in_focus) override;
  void Quit() override;
};

// Opens the game's window.
void Create_Main_Window(void* instance, int command_show, int width,
                        int height);

// Jolts the visible page up and down `shakes` times, for explosions.
void ShakeScreen(int shakes);

// Called when the window loses and regains the input focus.
void Focus_Loss();
void Focus_Restore();

}  // namespace td

#endif  // CNC_RED_ALERT_TD_STARTUP_WINSTUB_H_
