/*
**	Command & Conquer(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// File: The developers' debug keys.

#include "td/debug/debug_keys.h"

#include <memory>

#include "absl/log/check.h"
#include "base/pooled.h"
#include "base/rect.h"
#include "engine/audio/audio_mixer.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/display.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/core/cell_size.h"
#include "game/core/object_heap.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/ai/team.h"  // IWYU pragma: keep (DeletePooled needs TeamClass complete)
#include "td/assets/screen.h"
#include "td/core/const.h"
#include "td/core/coord.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/debug/debug_report.h"
#include "td/debug/debug_state.h"
#include "td/editor/mapedit.h"
#include "td/map/gscreen.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/objects/aircraft.h"
#include "td/objects/anim.h"
#include "td/objects/combat.h"
#include "td/objects/house.h"
#include "td/objects/object.h"
#include "td/objects/techno.h"
#include "td/objects/type.h"
#include "td/screens/ending.h"
#include "td/screens/special_options.h"
#include "td/startup/game_state.h"

namespace td {

using enum engine::window::KeyNumber;

namespace {

// Returns the first object the player has selected, or nullptr if there is
// none.
ObjectClass* SelectedObject() {
  const auto& selected = TheWorld().current_object();
  return selected.empty() ? nullptr : selected.front();
}

// Returns where the mouse points on the map, or a zero coordinate if it is not
// over the map view.
Coordinate MouseCoordinate() {
  return TheMap().Pixel_To_Coord(game::TheMouse().x(), game::TheMouse().y());
}

// Stops the game, but not the music, until the player presses a key or a mouse
// button, which does nothing else.
void PauseUntilPress() {
  engine::window::KeyBuffer& keyboard = game::TheKeyboard();
  keyboard.Clear();
  while (true) {
    keyboard.Peek();  // Pumps the display's events.
    const engine::window::InputEvent event = keyboard.TryRead();
    // The key that started the pause is still down, so a release is no reason
    // to end it.
    if (event && !event.release && !IsRelease(event.key)) {
      break;
    }
    engine::audio::TheAudio().PumpStreams();
  }
  keyboard.Clear();
}

// Opens the special options, over the running game when it has other players.
void OpenSpecialOptions() {
  if (TheSession().type() == GAME_NORMAL) {
    RunSpecialOptionsDialog();
  } else {
    TheGameState().special_dialog() = SDLG_SPECIAL;
  }
}

// Puts a helicopter of the player's on the ground at the mouse, unless the cell
// there is shrouded, blocked or off the map.
void PlaceHelicopter(const AircraftType type) {
  auto* helicopter =
      base::NewPooled<AircraftClass>(type, ThePlayer()->Class->House);
  if (helicopter == nullptr) {
    return;
  }
  helicopter->Altitude = 0;
  if (!helicopter->Unlimbo(MouseCoordinate(), game::Direction::kNorth)) {
    // Left in limbo it would hold its slot for the rest of the mission.
    base::DeletePooled(helicopter);
  }
}

// Sets off an explosion at the mouse, strong enough to destroy most things.
void ExplodeAtMouse() {
  constexpr int kDamage = 250;
  const Coordinate coord = MouseCoordinate();
  base::NewPooled<AnimClass>(ANIM_ART_EXP1, coord);
  Explosion_Damage(coord, kDamage, nullptr, WARHEAD_HE);
}

// Toggles whether the player can build everything, and gives the player all
// parts of the nuclear strike. The sidebar offers what can be built after the
// house's next AI(), and keeps it when the switch goes off again.
void ToggleBuildAnything() {
  TheDebugState().set_build_anything(!TheDebugState().build_anything());
  ThePlayer()->IsRecalcNeeded = true;
  constexpr int kNukePieces = 3;
  for (int piece = 1; piece <= kNukePieces; piece++) {
    ThePlayer()->Add_Nuke_Piece(piece);
  }
}

// Toggles showing the whole map regardless of the shroud.
void ToggleShroud() {
  TheDebugState().set_unshroud(!TheDebugState().unshroud());
  TheMap().Flag_To_Redraw(true);
}

// Draws a circle of `radius` leptons around `center` into `map_view`, which
// shows the map from the view's top left corner on.
void DrawRangeCircle(PixelView& map_view, const Coordinate center,
                     const int radius, const engine::gfx::PaletteIndex color) {
  // 26 chords, each 10 steps of the 256-step circle. The last one overshoots
  // north, which closes the circle.
  constexpr int kChordAngle = 10;
  const auto point_at = [&](const int angle) {
    return MoveCoordinate(center, game::Direction(angle), radius);
  };
  for (int angle = 0; angle < 256; angle += kChordAngle) {
    int x1 = 0;
    int y1 = 0;
    int x2 = 0;
    int y2 = 0;
    // A chord with an end too far off the view to have a pixel is left out.
    if (TheMap().Coord_To_Pixel(point_at(angle), x1, y1) &&
        TheMap().Coord_To_Pixel(point_at(angle + kChordAngle), x2, y2)) {
      map_view.DrawLine(x1, y1, x2, y2, color);
    }
  }
}

// Draws the sight range of `techno` as a white circle and its primary weapon's
// range as a red one. They go straight to the visible page, so they last until
// the map under them is redrawn.
void DrawRanges(const TechnoClass& techno) {
  const auto& type = dynamic_cast<const TechnoTypeClass&>(techno.Class_Of());
  // Coord_To_Pixel() answers relative to the map view, so draw into that alone.
  // It also keeps the circles off the tab bar.
  PixelView& screen = TheScreen().visible_view();
  const base::Rect area = TheMap().tactical_rect();
  PixelView map_view(screen.buffer(), screen.x_pos() + area.x(),
                     screen.y_pos() + area.y(), area.width(), area.height());
  // SightRange is in cells, a weapon's Range in leptons.
  DrawRangeCircle(map_view, techno.Center_Coord(),
                  type.SightRange * game::kCellWidthLeptons, game::kWhite);
  if (type.Primary != WEAPON_NONE) {
    DrawRangeCircle(map_view, techno.Fire_Coord(0),
                    Weapons.at(type.Primary).Range, game::kRed);
  }
}

// Shows what the game is doing in a window over its picture, or closes that
// window.
void ToggleOverlay() {
  engine::window::Display& display = engine::window::TheDisplay();
  if (display.debug_source() != nullptr) {
    display.set_debug_source(nullptr);
  } else {
    display.set_debug_source(std::make_unique<DebugReport>());
  }
}

}  // namespace

void HandleDebugKey(const engine::window::KeyNumber key) {
  DCHECK(TheDebugState().developer_mode());
  switch (static_cast<int>(key)) {
    // Shows or hides the debug overlay.
    case Ctrl(KN_D):
      ToggleOverlay();
      break;

    // Records the next 450 screens and writes them to SCRN####.PCX files.
    case Ctrl(KN_K):
      ScreenRecording = true;
      break;

    case KN_P:
      PauseUntilPress();
      break;

    case KN_O:
      PlaceHelicopter(AIRCRAFT_ORCA);
      break;

    case KN_B:
      PlaceHelicopter(AIRCRAFT_HELICOPTER);
      break;

    case KN_T:
      PlaceHelicopter(AIRCRAFT_TRANSPORT);
      break;

    case Alt(KN_B):
      TheDebugState().set_instant_build(!TheDebugState().instant_build());
      break;

    case KN_GRAVE:
      ExplodeAtMouse();
      break;

    // Plays the end of the GDI campaign.
    case KN_Z:
      GDI_Ending();
      break;

    case KN_C:
      ToggleBuildAnything();
      break;

    case Shift(KN_M):
    case Alt(KN_M):
    case Ctrl(KN_M):
      ThePlayer()->Credits += 10'000;
      break;

    case KN_SLASH:
      OpenSpecialOptions();
      break;

    case Alt(KN_Z):
      TheMap().ToggleWidenedArea();
      break;

    case Alt(KN_W):
      ThePlayer()->Flag_To_Win();
      break;

    case Alt(KN_L):
      ThePlayer()->Flag_To_Lose();
      break;

    // F alone toggles free scrolling, in Keyboard_Process().
    case Ctrl(KN_F):
      TheDebugState().set_trace_path_search(
          !TheDebugState().trace_path_search());
      break;

    // Removes the selected object from the game; its destructor takes it off
    // the map and out of the selection.
    case KN_DELETE:
      if (ObjectClass* object = SelectedObject()) {
        base::DeletePooled(object);
      }
      break;

    // Damages the selected object a little.
    case Shift(KN_DELETE):
      if (ObjectClass* object = SelectedObject()) {
        int damage = 50;
        object->Take_Damage(damage, 0, WARHEAD_SA);
      }
      break;

    // Disbands the first team in the heap.
    case KN_D:
      if (TheObjectHeaps().team().Count() > 0) {
        base::DeletePooled(TheObjectHeaps().team().ActiveAt(0));
      }
      break;

    // Toggles drawing each cell's numbers instead of its terrain.
    case KN_F3:
      TheDebugState().set_show_cell_info(!TheDebugState().show_cell_info());
      TheMap().Flag_To_Redraw(true);
      break;

    case KN_F4:
      if (TheSession().type() == GAME_NORMAL) {
        ToggleShroud();
      }
      break;

    // Also in a multiplayer game.
    case Ctrl(KN_F4):
      ToggleShroud();
      break;

    case KN_F7:
      if (const auto* techno =
              dynamic_cast<const TechnoClass*>(SelectedObject())) {
        DrawRanges(*techno);
      }
      break;

    default:
      break;
  }
}

}  // namespace td
