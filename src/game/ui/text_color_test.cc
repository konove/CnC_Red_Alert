// Tests for TextColor: the two alternatives, the conversion from a mutable
// scheme pointer and the checks of SchemeOf and PaletteIndexOf.

#include "game/ui/text_color.h"

#include "engine/gfx/palette_index.h"
#include "gtest/gtest.h"

namespace game {

using engine::gfx::PaletteIndex;

TEST(TextColorTest, PaletteIndexOfReturnsThePaletteIndex) {
  EXPECT_EQ(PaletteIndexOf(TextColor{PaletteIndex{12}}), PaletteIndex{12});
}

TEST(TextColorTest, SchemeOfReturnsTheScheme) {
  const RemapControlType scheme{};
  EXPECT_EQ(&SchemeOf(TextColor{&scheme}), &scheme);
}

TEST(TextColorTest, MutableSchemePointerConverts) {
  RemapControlType scheme{};
  const TextColor color = &scheme;
  EXPECT_EQ(&SchemeOf(color), &scheme);
}

TEST(TextColorDeathTest, PaletteIndexOfASchemeDies) {
  const RemapControlType scheme{};
  // GoogleTest's death-test macro formats subprocess diagnostics with libc.
  // NOLINTBEGIN(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH((void)PaletteIndexOf(TextColor{&scheme}), "Check failed");
  // NOLINTEND(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
}

TEST(TextColorDeathTest, SchemeOfAnIndexDies) {
  // GoogleTest's death-test macro formats subprocess diagnostics with libc.
  // NOLINTBEGIN(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
  EXPECT_DEATH((void)SchemeOf(TextColor{PaletteIndex{3}}), "Check failed");
  // NOLINTEND(clang-diagnostic-switch-default,clang-diagnostic-unsafe-buffer-usage-in-libc-call)
}

}  // namespace game
