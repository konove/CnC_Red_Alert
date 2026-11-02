/*
**	Command & Conquer Red Alert(tm)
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

// The mouse cursor, drawn by the OS as an SDL hardware cursor.
//
// Converts the game's cursor shapes (LCW-compressed, zero-run-length encoded,
// 8-bit paletted) into SDL color cursors, scaled up by a whole factor on
// high-resolution displays. SDL bakes the colors in when it creates a cursor,
// so every palette change creates the cursor again.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_HARDWARE_CURSOR_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_HARDWARE_CURSOR_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "engine/gfx/shape.h"
#include "engine/window/sdl_util.h"

namespace engine::window {

// The hardware cursor that replaces the original's software cursor.
//
// The game hands it cursor shapes and hides and shows it in nested pairs, as it
// did the software cursor; the OS does the drawing. Each game's Input owns the
// one instance for the Game's lifetime, and the game feeds it what the engine
// does not route here: mouse motion and palette changes. Creating one touches
// neither SDL nor the display, so a test can create its own.
//
// Example:
//   mouse.Hide();
//   ... draw ...
//   mouse.Show();
class HardwareCursor {
 public:
  // Shows the cursor for the scope's lifetime, however many Hide() calls are
  // outstanding, and puts the hide count back as it was when the scope ends.
  // For a prompt that interrupts code which has the cursor hidden, such as a
  // request to insert a CD in the middle of loading.
  //
  // Example:
  //   {
  //     const HardwareCursor::ShownScope shown(TheMouse());
  //     MessageDialog().Show(TXT_CD_ERROR1, TXT_OK);
  //   }
  class [[nodiscard]] ShownScope {
   public:
    explicit ShownScope(HardwareCursor& cursor ABSL_ATTRIBUTE_LIFETIME_BOUND);
    ~ShownScope();

    ShownScope(const ShownScope&) = delete;
    ShownScope& operator=(const ShownScope&) = delete;
    ShownScope(ShownScope&&) = delete;
    ShownScope& operator=(ShownScope&&) = delete;

   private:
    HardwareCursor& cursor_;
    int saved_hide_count_;
  };

  HardwareCursor(int max_width, int max_height);
  HardwareCursor(const HardwareCursor&) = delete;
  HardwareCursor& operator=(const HardwareCursor&) = delete;
  HardwareCursor(HardwareCursor&&) = delete;
  HardwareCursor& operator=(HardwareCursor&&) = delete;
  ~HardwareCursor();

  // Decodes a game cursor shape and makes it the SDL cursor, scaled like the
  // game's picture (see UpdateScale()). `shape` is a ShapeHeader header
  // followed by its LCW-compressed pixels; the hot spot is in the shape's own,
  // unscaled pixels. Only 256-color shapes (format 0) no larger than the size
  // given to the constructor are accepted, and the hot spot has to lie inside
  // the shape. Anything else, a shape whose data is corrupt and one SDL can
  // make no cursor of leave the previous cursor in place. Handing over the
  // buffer of the shape now showing does nothing: the cursor is recognized by
  // its address, not its contents.
  void SetShape(int hot_x, int hot_y, std::span<const std::byte> shape);

  // Reference-counted visibility control. Hide increments the hide count,
  // Show decrements it, and the cursor is visible only while the count is zero,
  // so nested pairs work. Show at a count of zero does nothing. Showing the
  // cursor applies a palette change that arrived while it was hidden.
  void Hide();
  void Show();

  // Shows the cursor however many Hide() calls are outstanding, dropping the
  // count to 0 for good. For a screen that takes the cursor over from here
  // on, such as a menu; a prompt that should hand the cursor back hidden
  // uses a ShownScope instead.
  void ForceShow();

  // Returns the current hide count (0 = visible).
  [[nodiscard]] int hide_count() const { return hide_count_; }

  // The pointer's last position that RecordPosition() recorded, in the game's
  // screen pixels.
  [[nodiscard]] int x() const { return x_; }
  [[nodiscard]] int y() const { return y_; }

  // Recolors the cursor with the display's current palette. SDL copies the
  // colors into a cursor when it creates one, so this creates the cursor again.
  // While the cursor is hidden the work waits for Show(); fades change
  // the palette every frame with the cursor hidden. Does nothing before the
  // first cursor or without a display palette. The games call it after every
  // Display::SetPalette().
  void UpdatePalette();

  // Scales the cursor again if the game's picture is now drawn at another
  // scale, so that the cursor keeps its size next to the game's art. The games'
  // event handlers call it whenever the window's size changes. Does nothing
  // before the first cursor.
  void UpdateScale();

  // Records the pointer's position for x() and y(). The games' event handlers
  // report every mouse motion here.
  void RecordPosition(const int x, const int y) {
    x_ = x;
    y_ = y;
  }

 private:
  // Draws the width x height `pixels` into a new sdl_surface_ at `scale` and
  // makes it the SDL cursor; the hot spot is in unscaled pixels. Returns false,
  // with the cursor and its surface unchanged, if SDL could not create them.
  bool MakeCursor(std::span<const uint8_t> pixels, int width, int height,
                  int hot_x, int hot_y, int scale);
  // Makes sdl_surface_ the SDL cursor again, with the hot spot scaled like it.
  // Keeps the cursor it had if SDL cannot create one.
  void RebuildCursor();
  // Makes a cursor of `surface`, with the hot spot in the surface's pixels,
  // SDL's cursor and sdl_cursor_. Returns false, with both unchanged, if SDL
  // could not create it.
  bool InstallCursor(SDL_Surface& surface, int hot_x, int hot_y);

  // The cursor SDL is showing, or null before the first SetShape().
  SdlPtr<SDL_Cursor> sdl_cursor_;
  // The scaled 8-bit image sdl_cursor_ was made from, kept so that
  // UpdatePalette() can recolor it and make the cursor again.
  SdlPtr<SDL_Surface> sdl_surface_;
  // The factor sdl_surface_ is scaled by, 0 before the first SetShape().
  int scale_ = 0;

  // The current shape's decoded pixels, shape_width_ x shape_height_ and
  // unscaled, kept so that UpdateScale() can draw them at another scale.
  std::vector<uint8_t> shape_pixels_;
  int shape_width_ = 0;
  int shape_height_ = 0;
  // The hot spot SetShape() was given, in shape_pixels_.
  int hot_x_ = 0;
  int hot_y_ = 0;

  // The largest shape SetShape() accepts, in pixels.
  int max_width_;
  int max_height_;

  // The buffer of the shape now showing, compared by address so that setting
  // the same shape every frame costs nothing. nullptr before the first one.
  const std::byte* current_shape_ = nullptr;

  // Reference count for Hide/Show. Cursor visible when hide_count_ == 0.
  int hide_count_ = 0;

  // The pointer position, as RecordPosition() last recorded it.
  int x_ = 0;
  int y_ = 0;

  // Set when the palette changes while the cursor is hidden; the next Show()
  // that makes it visible calls UpdatePalette().
  bool palette_stale_ = false;
};

// Which mouse buttons are held down right now, as opposed to the clicks that
// are queued. The game asks the real mouse, through SDL; a ScriptedPlayer
// puts its own buttons in its place, since SDL knows nothing of a script's
// mouse.
class MouseButtons {
 public:
  virtual ~MouseButtons();

  MouseButtons(const MouseButtons&) = delete;
  MouseButtons& operator=(const MouseButtons&) = delete;
  MouseButtons(MouseButtons&&) = delete;
  MouseButtons& operator=(MouseButtons&&) = delete;

  [[nodiscard]] virtual bool IsLeftDown() const = 0;
  [[nodiscard]] virtual bool IsRightDown() const = 0;

 protected:
  MouseButtons() = default;
};

// Returns the mouse buttons in use: the real mouse's, unless others have been
// made current.
MouseButtons& CurrentMouseButtons();

// Makes `buttons` the mouse buttons in use and returns the ones they replace,
// which the caller puts back the same way. `buttons` must stay alive while
// current. Main thread only.
MouseButtons& ExchangeCurrentMouseButtons(MouseButtons& buttons);

// Returns whether the left or right mouse button is held down right now, on
// the mouse buttons in use.
bool IsLeftButtonDown();
bool IsRightButtonDown();

// The steps of HardwareCursor::SetShape(), declared here for its tests.
namespace internal {

// Decodes the pixels of a 256-color shape: `data` is what follows the header,
// LCW-compressed, and under the LCW the pixels are zero-run-length encoded. A
// nonzero byte is a pixel, and a zero byte is followed by a count of
// transparent (color 0) pixels to skip. Returns the width * original_height
// pixels, or nullopt for data that runs out early or holds a zero or overlong
// count. Bytes left over after the last pixel are ignored.
std::optional<std::vector<uint8_t>> DecodeShapePixels(
    const gfx::ShapeHeader& header, std::span<const std::byte> data);

// Draws the `width`-pixel-wide image `src` into the 8-bit `surface`, scaled up
// by the whole factor surface.w / width in both directions, nearest-neighbor
// so that the pixel art stays crisp. `src` must hold surface.h / that factor
// rows.
void ScaleUpNearest(std::span<const uint8_t> src, int width,
                    SDL_Surface& surface);

}  // namespace internal

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_HARDWARE_CURSOR_H_
