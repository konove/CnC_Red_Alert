// Tiberian Dawn's list boxes: the check list keeps its glyph in the item's
// owned text, and the message list owns and merges its lines.

#include <string>
#include <string_view>

#include "base/installed.h"
#include "base/rect.h"
#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"
#include "td/assets/assets.h"
#include "td/core/defines.h"
#include "td/ui/cheklist.h"
#include "td/ui/msglist.h"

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
  CheckListClass list(0, base::Rect{0, 0, 100, 60}, FontType::k6Point, TPF_NONE,
                      {}, {});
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

TEST(TdMessageListTest, OversizedEditPrefixIsClampedToOwnedStorage) {
  MessageListClass messages;
  messages.Init(0, 0, 4, 80, 8);
  std::string prefix(300, 'x');
  ASSERT_NE(messages.Add_Edit(game::kTransparentBlack, FontType::k6Point,
                              TPF_NONE, prefix.data(), 100),
            nullptr);
  ASSERT_NE(messages.Get_Edit_Buf(), nullptr);
  EXPECT_STREQ(messages.Get_Edit_Buf(), "");
}

TEST(TdMessageListTest, TailMergesIntoMatchingPlayersOwnedBuffer) {
  MessageListClass messages;
  messages.Init(0, 0, 4, 80, 8);
  char head[] = "Alice:abcdefghijklmnopqrstuvw";
  char tail[] = "Alice:tail";
  auto* label =
      messages.Add_Message(head, game::kTransparentBlack, FontType::k6Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER, 123);
  ASSERT_NE(label, nullptr);
  EXPECT_EQ(
      messages.Add_Message(tail, game::kTransparentBlack, FontType::k6Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER + 1, 123),
      label);
  EXPECT_EQ(std::string_view(label->Text), "Alice:abcdefghijklmnopqrstuvwtail");
  EXPECT_EQ(messages.Num_Messages(), 1);
}

TEST(TdMessageListTest, MatchingCrcDoesNotMergeDifferentPlayers) {
  MessageListClass messages;
  messages.Init(0, 0, 4, 80, 8);
  char head[] = "Alice:head";
  char tail[] = "Bob:tail";
  auto* label =
      messages.Add_Message(head, game::kTransparentBlack, FontType::k6Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER, 123);
  ASSERT_NE(label, nullptr);
  EXPECT_NE(
      messages.Add_Message(tail, game::kTransparentBlack, FontType::k6Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER + 1, 123),
      label);
  EXPECT_EQ(messages.Num_Messages(), 2);
}

TEST(TdMessageListTest, SameTextInAnotherFontIsNotADuplicate) {
  MessageListClass messages;
  messages.Init(0, 0, 4, 80, 8);
  char text[] = "Alice:hello";
  auto* label = messages.Add_Message(text, game::kTransparentBlack,
                                     FontType::k6Point, TPF_NONE, -1, 0, 0);
  ASSERT_NE(label, nullptr);
  EXPECT_EQ(messages.Add_Message(text, game::kTransparentBlack,
                                 FontType::k6Point, TPF_NONE, -1, 0, 0),
            label);
  EXPECT_NE(messages.Add_Message(text, game::kTransparentBlack,
                                 FontType::k8Point, TPF_NONE, -1, 0, 0),
            label);
  EXPECT_EQ(messages.Num_Messages(), 2);
}

TEST(TdMessageListTest, TailDoesNotMergeIntoMessageInAnotherFont) {
  MessageListClass messages;
  messages.Init(0, 0, 4, 80, 8);
  char head[] = "Alice:head";
  char tail[] = "Alice:tail";
  auto* label =
      messages.Add_Message(head, game::kTransparentBlack, FontType::k6Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER, 123);
  ASSERT_NE(label, nullptr);
  EXPECT_NE(
      messages.Add_Message(tail, game::kTransparentBlack, FontType::k8Point,
                           TPF_NONE, -1, MESSAGE_HEAD_MAGIC_NUMBER + 1, 123),
      label);
  EXPECT_EQ(std::string_view(label->Text), "Alice:head");
  EXPECT_EQ(messages.Num_Messages(), 2);
}

}  // namespace

}  // namespace td
