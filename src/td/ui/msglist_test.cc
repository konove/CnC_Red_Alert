// Tests for Tiberian Dawn's message list: it owns its lines and merges a
// message's tail into its head.

#include "td/ui/msglist.h"

#include <string>
#include <string_view>

#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"
#include "td/core/defines.h"

namespace td {

namespace {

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
  EXPECT_EQ(std::string_view(label->text()),
            "Alice:abcdefghijklmnopqrstuvwtail");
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
  EXPECT_EQ(std::string_view(label->text()), "Alice:head");
  EXPECT_EQ(messages.Num_Messages(), 2);
}

}  // namespace

}  // namespace td
