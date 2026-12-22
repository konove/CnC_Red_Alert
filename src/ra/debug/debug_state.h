// File: DebugState, the developer switches Red Alert changes while it runs.

#ifndef CNC_RED_ALERT_RA_DEBUG_DEBUG_STATE_H_
#define CNC_RED_ALERT_RA_DEBUG_DEBUG_STATE_H_

#include "base/installed.h"

namespace ra {

// The developer and cheat switches, all of which start off. The command line
// turns some of them on before the game starts (see StartupOptions and
// Parse_Command_Line()), and the debug keys in debug_keys.cc, the map editor
// and the mission code toggle them while it runs. Game owns the one DebugState;
// everything else reaches it through TheDebugState().
//
// A shipping build leaves the debug keys and most of the command line's
// switches out through config::kCheatKeysEnabled, so there only the secret
// phrases, -XQ and the game itself turn anything on.
//
// Example:
//   if (TheDebugState().developer_mode()) {
//     HandleDebugKey(input);
//   }
class DebugState {
 public:
  DebugState() = default;
  ~DebugState() = default;

  DebugState(const DebugState&) = delete;
  DebugState& operator=(const DebugState&) = delete;
  DebugState(DebugState&&) = delete;
  DebugState& operator=(DebugState&&) = delete;

  // Whether the debug keys, the developer shortcuts and the extra reporting
  // are live. A cheat phrase, -PLAYTEST or -EDITOR on the command line turns it
  // on.
  [[nodiscard]] bool developer_mode() const { return developer_mode_; }
  void set_developer_mode(const bool on) { developer_mode_ = on; }

  // Whether the smaller set of playtester shortcuts is live. Everything that
  // turns developer_mode() on turns this on too; one secret phrase turns on
  // only this.
  [[nodiscard]] bool playtest() const { return playtest_; }
  void set_playtest(const bool on) { playtest_ = on; }

  // Whether the scenario editor is running in place of the normal game.
  [[nodiscard]] bool map_editor_active() const { return map_editor_active_; }
  void set_map_editor_active(const bool on) { map_editor_active_ = on; }

  // Whether the whole map is drawn regardless of the shroud. Besides the debug
  // keys, the game turns it on for a multiplayer player who is defeated, and it
  // is saved with a multiplayer game and with a recording.
  [[nodiscard]] bool unshroud() const { return unshroud_; }
  void set_unshroud(const bool on) { unshroud_ = on; }

  // Whether sound and music are suppressed (-XQ). The audio device is still
  // open; nothing asks it to play.
  [[nodiscard]] bool quiet() const { return quiet_; }
  void set_quiet(const bool on) { quiet_ = on; }

  // Whether every queued game event is logged, for tracking down a
  // multiplayer desync.
  [[nodiscard]] bool print_events() const { return print_events_; }
  void set_print_events(const bool on) { print_events_ = on; }

  // Whether the map is validated once a frame (-CHECKMAP), which reports the
  // frame a corrupted cell list first appears in.
  [[nodiscard]] bool check_map() const { return check_map_; }
  void set_check_map(const bool on) { check_map_ = on; }

  // Whether every object heap is validated once a frame (-CHECKHEAPS), which
  // reports the frame an object first stops matching the slot it sits in.
  // Walks every live object, so it is off unless asked for.
  [[nodiscard]] bool check_heaps() const { return check_heaps_; }
  void set_check_heaps(const bool on) { check_heaps_ = on; }

  // Whether the player can build everything: tech level 98 and no
  // prerequisites.
  [[nodiscard]] bool build_anything() const { return build_anything_; }
  void set_build_anything(const bool on) { build_anything_ = on; }

  // Whether each cell is drawn as its coordinates, movement zones and overlay
  // instead of its terrain.
  [[nodiscard]] bool show_cell_info() const { return show_cell_info_; }
  void set_show_cell_info(const bool on) { show_cell_info_ = on; }

  // Whether the map editor tints each cell by how passable it is to infantry.
  [[nodiscard]] bool show_passability() const { return show_passability_; }
  void set_show_passability(const bool on) { show_passability_ = on; }

  // Whether a motion capture is running: RunFrame() keeps every frame it draws
  // until it has Rule.MovieTime minutes of them, then writes them to files and
  // clears this. Screenshots are off meanwhile.
  [[nodiscard]] bool motion_capture() const { return motion_capture_; }
  void set_motion_capture(const bool on) { motion_capture_ = on; }

 private:
  bool developer_mode_ = false;
  bool playtest_ = false;
  bool map_editor_active_ = false;
  bool unshroud_ = false;
  bool quiet_ = false;
  bool print_events_ = false;
  bool check_map_ = false;
  bool check_heaps_ = false;
  bool build_anything_ = false;
  bool show_cell_info_ = false;
  bool show_passability_ = false;
  bool motion_capture_ = false;
};

// Returns the DebugState that Game installed. CHECK-fails outside a Game's
// lifetime unless a test installed its own.
inline DebugState& TheDebugState() { return base::Installed<DebugState>::Get(); }

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_DEBUG_DEBUG_STATE_H_
