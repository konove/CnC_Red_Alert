// Tests for FontId: the round trip of a registered font enum and the
// comparison with an enumerator.

#include "game/ui/font_id.h"

#include <type_traits>

#include "gtest/gtest.h"

namespace game {

namespace {

enum class TestFont { kA, kB };
enum class Other { kA };

}  // namespace

template <>
inline constexpr bool kIsFontEnum<TestFont> = true;

namespace {

static_assert(!std::is_convertible_v<Other, FontId>);
// TextButton and ListBox overload on an int text id and a FontId.
static_assert(!std::is_convertible_v<int, FontId>);
static_assert(std::is_convertible_v<TestFont, FontId>);

TEST(FontIdTest, ReturnsTheEnumeratorItWasBuiltFrom) {
  EXPECT_EQ(FontId(TestFont::kB).As<TestFont>(), TestFont::kB);
  EXPECT_EQ(FontId(TestFont::kA).As<TestFont>(), TestFont::kA);
}

TEST(FontIdTest, ComparesWithAnEnumerator) {
  EXPECT_TRUE(FontId(TestFont::kA) == TestFont::kA);
  EXPECT_FALSE(FontId(TestFont::kA) == TestFont::kB);
}

TEST(FontIdTest, ComparesWithAnotherFontId) {
  EXPECT_EQ(FontId(TestFont::kB), FontId(TestFont::kB));
  EXPECT_NE(FontId(TestFont::kA), FontId(TestFont::kB));
}

}  // namespace

}  // namespace game
