#ifndef CNC_RED_ALERT_TD_SCREENS_MENUS_H_
#define CNC_RED_ALERT_TD_SCREENS_MENUS_H_

#include <cstdint>
#include <span>

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/standard_colors.h"

namespace td {

struct MenuConfig {
  int x = 1;
  int y = 3;
  int item_width = 12;
  int item_count = 3;
  int selected = 0;
  base::Point last_pointer{-1, -1};  // No position sampled yet.
  engine::gfx::PaletteIndex normal_color = game::kWhite;
  engine::gfx::PaletteIndex highlight_color = game::kPink;
};

void Setup_Menu(PixelView& view, const MenuConfig& menu,
                std::span<const char* const> labels, uint32_t visible_items,
                int bit_offset, int line_spacing);
int Check_Menu(PixelView& view, MenuConfig& menu,
               std::span<const char* const> text, uint32_t field, int index);
// Shows the labels up to the first nullptr, using the blue box if requested.
// Returns the chosen index or -1 on dismissal. Reuse menu to keep the
// highlight when returning from a dialog, and give each submenu its own.
int Do_Menu(MenuConfig& menu_config, std::span<const char* const> strings,
            bool blue);
int Main_Menu(int timeout);

}  // namespace td

#endif  // CNC_RED_ALERT_TD_SCREENS_MENUS_H_
