// File: The password box on the Westwood Online login screen.

#ifndef CNC_RED_ALERT_RA_WOL_PASSEDIT_H_
#define CNC_RED_ALERT_RA_WOL_PASSEDIT_H_

#include <span>

#include "absl/base/attributes.h"
#include "base/rect.h"
#include "game/ui/edit_field.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"
#include "ra/wol/woledit.h"

namespace ra {

// An edit box that shows asterisks instead of what was typed.
//
// The login screen fills this in from the saved password in the registry, and
// what it puts there is the already-scrambled form, not something the player
// typed. Editing that in place would send nonsense to the server, so the box
// starts in a state where the first click empties it: set
// bClearOnNextSetFocus after loading a saved password, and read it afterwards
// to find out whether the buffer still holds the saved form (true) or a
// freshly typed password (false).
//
// Example:
//   PassEditClass pass(kUiSkin, id, buffer, sizeof(buffer), font, flags,
//                      region, style);
//   pass.bClearOnNextSetFocus = LoadSavedPassword(buffer);
class PassEditClass : public WOLEditClass {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  PassEditClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                int id, std::span<char> text, int max_len, FontType font,
                TextPrintType flags, const base::Rect& region, EditStyle style)
      : WOLEditClass(skin, id, text, max_len, font, flags, region, style) {}

  // True while the buffer holds a saved password rather than a typed one.
  // Cleared by the first SetFocus(), which also empties the buffer.
  bool bClearOnNextSetFocus = false;

  void SetFocus() override;

 protected:
  void DrawFieldText(PixelView& view, const char* text) override;
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_WOL_PASSEDIT_H_
