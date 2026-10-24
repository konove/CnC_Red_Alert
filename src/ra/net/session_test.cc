// Tests the order the serial settings dialog lists the modem init strings in,
// and how deleting one keeps the indexes into the list.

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

PhoneEntryClass& AddPhone(SessionClass& session, const int init_string_index) {
  auto phone = std::make_unique<PhoneEntryClass>();
  phone->Settings.InitStringIndex = init_string_index;
  return *session.PhoneBook.Add(std::move(phone));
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

// The indexes past the deleted string move down with their strings, and the
// ones that named it move to the first string.
TEST(SessionTest, DeletingAnInitStringKeepsTheOtherIndexes) {
  SessionClass session;
  AddInitString(session, "ATZ");
  AddInitString(session, "AT&F");
  AddInitString(session, "AT&K3");
  AddInitString(session, "ATX4");
  session.SerialDefaults.InitStringIndex = 3;
  const PhoneEntryClass& before = AddPhone(session, 0);
  const PhoneEntryClass& deleted = AddPhone(session, 1);
  const PhoneEntryClass& after = AddPhone(session, 2);
  const PhoneEntryClass& none = AddPhone(session, -1);
  SerialSettingsType editing{};
  editing.InitStringIndex = 3;

  session.DeleteInitString(1, &editing);

  ASSERT_EQ(session.InitStrings.Count(), 3);
  EXPECT_STREQ(session.InitStrings.at(1)->data(), "AT&K3");
  EXPECT_EQ(session.SerialDefaults.InitStringIndex, 2);
  EXPECT_EQ(before.Settings.InitStringIndex, 0);
  EXPECT_EQ(deleted.Settings.InitStringIndex, 0);
  EXPECT_EQ(after.Settings.InitStringIndex, 1);
  EXPECT_EQ(none.Settings.InitStringIndex, -1);
  EXPECT_EQ(editing.InitStringIndex, 2);
}

// The dialog may be changing the stored settings themselves, which must move
// once, not twice.
TEST(SessionTest, DeletingAnInitStringMovesEachIndexOnce) {
  SessionClass session;
  AddInitString(session, "ATZ");
  AddInitString(session, "AT&F");
  AddInitString(session, "AT&K3");
  session.SerialDefaults.InitStringIndex = 2;
  PhoneEntryClass& phone = AddPhone(session, 2);

  session.DeleteInitString(0, &session.SerialDefaults);
  session.DeleteInitString(0, &phone.Settings);

  EXPECT_EQ(session.SerialDefaults.InitStringIndex, 0);
  EXPECT_EQ(phone.Settings.InitStringIndex, 0);
}

TEST(SessionTest, DeletingTheLastInitStringSendsNone) {
  SessionClass session;
  AddInitString(session, "ATZ");
  session.SerialDefaults.InitStringIndex = 0;

  session.DeleteInitString(0, nullptr);

  EXPECT_EQ(session.InitStrings.Count(), 0);
  EXPECT_EQ(session.SerialDefaults.InitStringIndex, -1);
}

}  // namespace
}  // namespace ra
