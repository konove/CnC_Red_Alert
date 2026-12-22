#include "td/ui/screenshot.h"

#include <cstdint>
#include <filesystem>

#include "absl/log/log.h"
#include "absl/strings/str_format.h"
#include "engine/gfx/pcx_file.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "td/assets/palette.h"
#include "td/assets/screen.h"
#include "td/core/config.h"
#include "td/debug/debug_state.h"

namespace td {

void Screenshot_Key(const engine::window::KeyNumber key) {
  if constexpr (config::kCheatKeysEnabled) {
    if (key == engine::window::KN_K &&
        (config::kScenarioEditorEnabled || TheDebugState().developer_mode())) {
      PixelBuffer temp_page(
          TheScreen().visible_view().width(),
          TheScreen().visible_view().height(), {},
          static_cast<int32_t>(TheScreen().visible_view().width()) *
              TheScreen().visible_view().height());
      char filename[30];

      TheScreen().visible_view().BlitTo(temp_page.view());
      for (int lp = 0; lp < 99; lp++) {
        absl::SNPrintF(filename, sizeof(filename), "scrsht%02d.pcx", lp);
        if (!std::filesystem::exists(filename)) {
          break;
        }
      }

      if (!engine::gfx::WritePcxFile(filename, temp_page.view(),
                                     CurrentPalette)) {
        DLOG(WARNING) << "Cannot write screenshot " << filename;
      }
    }
  }
}

}  // namespace td
