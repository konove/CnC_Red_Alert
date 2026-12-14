// Tests for messages displayed during a game.

#include "ra/ui/msglist.h"

#include "gtest/gtest.h"
#include "ra/core/defines.h"

namespace ra {
namespace {

TEST(MessageListTest, NullTextWithOrWithoutASenderAddsNothing) {
  MessageListClass messages;
  EXPECT_EQ(messages.Add_Message(nullptr, 1, nullptr, PCOLOR_GREEN,
                                 FontType::k6Point, TPF_NONE, -1),
            nullptr);
  EXPECT_EQ(messages.Add_Message("sender", 2, nullptr, PCOLOR_GREEN,
                                 FontType::k6Point, TPF_NONE, -1),
            nullptr);
  EXPECT_EQ(messages.Num_Messages(), 0);
}

}  // namespace
}  // namespace ra
