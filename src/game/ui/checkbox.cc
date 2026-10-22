#include "game/ui/checkbox.h"

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

CheckBox::CheckBox(const WidgetSkin& skin, const int id,
                   const base::Point position)
    : Button(id,
             base::Rect{position.x(), position.y(), kSidePixels, kSidePixels}),
      skin_(&skin) {
  set_toggles(true);
}

void CheckBox::Draw(PixelView& view) {
  skin().DrawCheckBox(view, region(), is_on());
}

}  // namespace game
