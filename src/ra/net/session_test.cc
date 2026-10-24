// Tests the order the serial settings dialog lists the modem init strings in.

#include "ra/net/session.h"

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "base/strings/safe_string.h"
#include "gtest/gtest.h"

namespace ra {
namespace {

void AddInitString(SessionClass& session, const std::string_view text) {
  auto entry = std::make_unique<InitString>();
  base::SafeCopy(*entry, text);
  session.InitStrings.Add(std::move(entry));
}

// The list box shows the strings sorted, and the indexes the settings hold
// still name the strings they named.
TEST(SessionTest, TheInitStringDisplayOrderSortsWithoutMovingTheStrings) {
  SessionClass session;
  AddInitString(session, "ATZ");
  AddInitString(session, "AT&F");
  AddInitString(session, "ATZ");
  AddInitString(session, "AT&K3");

  EXPECT_EQ(session.InitStringDisplayOrder(), (std::vector<int>{1, 3, 0, 2}));
  EXPECT_STREQ(session.InitStrings.at(0)->data(), "ATZ");
  EXPECT_STREQ(session.InitStrings.at(1)->data(), "AT&F");
  EXPECT_STREQ(session.InitStrings.at(3)->data(), "AT&K3");
}

TEST(SessionTest, NoInitStringsHaveNoDisplayOrder) {
  const SessionClass session;
  EXPECT_TRUE(session.InitStringDisplayOrder().empty());
}

}  // namespace
}  // namespace ra
