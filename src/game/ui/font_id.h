// File: FontId, the font handle the shared widgets carry.

#ifndef CNC_RED_ALERT_GAME_UI_FONT_ID_H_
#define CNC_RED_ALERT_GAME_UI_FONT_ID_H_

#include <type_traits>

namespace game {

// Opt a game's font enum in by specializing this to true after its definition:
//
//   template <> inline constexpr bool game::kIsFontEnum<ra::FontType> = true;
//
// Only an enum that has opted in converts to a FontId.
template <class E>
inline constexpr bool kIsFontEnum = false;

template <class E>
concept FontEnum = std::is_enum_v<E> && kIsFontEnum<E>;

// A game's font as the widgets carry it: the value of the game's FontType,
// which only that game turns back into a font. The shared widgets store and
// pass it without knowing what it means.
//
// Example:
//   FontId font = ra::FontType::k6Point;
//   ra::FontType again = font.As<ra::FontType>();
class FontId {
 public:
  // Implicit, so a game's FontType argument converts where a FontId is taken.
  template <FontEnum E>
  constexpr FontId(E font)  // NOLINT(google-explicit-constructor,misc-explicit-constructor)
      : value_(static_cast<int>(font)) {}

  // Returns the enumerator this was built from. E must be the enum it was
  // built from; the handle does not remember which game's enum that was.
  template <FontEnum E>
  [[nodiscard]] constexpr E As() const {
    return static_cast<E>(value_);
  }

  friend constexpr bool operator==(FontId, FontId) = default;

 private:
  int value_;  // The enumerator's value.
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_FONT_ID_H_
