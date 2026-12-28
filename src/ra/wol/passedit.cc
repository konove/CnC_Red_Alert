#include "ra/wol/passedit.h"

#include <cstring>
#include <span>
#include <string>
#include <string_view>

#include "base/array.h"
#include "engine/gfx/pixel_buffer.h"
#include "ra/wol/woledit.h"

namespace ra {

void PassEditClass::SetFocus() {
  if (bClearOnNextSetFocus) {
    // The buffer holds the saved, scrambled password. Throw it away rather
    // than let the player edit characters they never typed.
    bClearOnNextSetFocus = false;
    if (!buffer().empty()) {
      base::At(buffer(), 0) = '\0';
    }
  }
  WOLEditClass::SetFocus();
}

void PassEditClass::DrawFieldText(PixelView& view, const char* text) {
  const std::string mask(text != nullptr ? std::string_view(text).size() : 0,
                         '*');
  WOLEditClass::DrawFieldText(view, mask.c_str());
}

}  // namespace ra
