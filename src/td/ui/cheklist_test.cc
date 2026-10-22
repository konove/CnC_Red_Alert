// Tests for Tiberian Dawn's check list, which keeps an item's check glyph in
// the first character of the text the list owns.

#include "td/ui/cheklist.h"

#include <string>
#include <string_view>

#include "base/installed.h"
#include "base/rect.h"
#include "gtest/gtest.h"
#include "td/assets/assets.h"
#include "td/core/defines.h"
#include "td/ui/ui_skin.h"

namespace td {

namespace {

// Measuring a list item reads the font it is printed in, which Game installs
// in the real game. A default Assets has no fonts, so the items measure as
// nothing, which is all these tests need.
class InstalledAssetsTest : public testing::Test {
 protected:
  Assets assets_;
  base::Installed<Assets>::Scope assets_scope_{assets_};
};

class TdCheckListClassTest : public InstalledAssetsTest {};

TEST_F(TdCheckListClassTest, CheckItemWritesTheGlyphIntoTheOwnedText) {
  CheckListClass list(kUiSkin, 0, base::Rect{0, 0, 100, 60}, FontType::k6Point,
                      TPF_NONE, {}, {});
  const std::string source = " trigger";
  list.AddItem(source.c_str());

  list.Check_Item(0, 1);
  EXPECT_TRUE(list.Is_Checked(0));
  EXPECT_EQ(std::string_view(list.Item(0)).front(), CheckListClass::kCheckChar);
  EXPECT_EQ(std::string_view(list.Item(0)).substr(1), "trigger");
  EXPECT_EQ(source, " trigger");

  list.Check_Item(0, 0);
  EXPECT_FALSE(list.Is_Checked(0));
  EXPECT_EQ(std::string_view(list.Item(0)).front(),
            CheckListClass::kUncheckChar);

  list.Check_Item(3, 1);
  EXPECT_FALSE(list.Is_Checked(3));
}

}  // namespace

}  // namespace td
