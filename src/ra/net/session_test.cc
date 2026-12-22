// Tests the multiplayer settings REDALERT.INI keeps, the order the serial
// settings dialog lists the modem init strings in, how deleting one keeps the
// indexes into the list, and how the unit count and its gauge follow the Bases
// option.

#include "ra/net/session.h"

#include <filesystem>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/cleanup/cleanup.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/file/game_files_test_util.h"
#include "engine/file/ini_file.h"
#include "game/ui/gauge.h"
#include "gtest/gtest.h"
#include "ra/core/defines.h"
#include "ra/net/mplayer.h"
#include "ra/startup/game_test_util.h"
#include "ra/ui/ui_skin.h"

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

void ExpectDefaultInitString(const SessionClass& session) {
  EXPECT_EQ(session.SerialDefaults.InitStringIndex, 0);
  ASSERT_EQ(session.InitStrings.Count(), 1);
  EXPECT_STREQ(session.InitStrings.at(0)->data(), "ATZ");
}

// The disk reader looks in the working directory. Start with a valid selection
// that would be out of range once the fallback replaces the old list.
void CheckSettingsLoadFailure(engine::file::TestGameFiles& files) {
  const auto original = std::filesystem::current_path();
  const absl::Cleanup restore = [&] {
    std::filesystem::current_path(original);
  };
  std::filesystem::current_path(files.Directory());

  SessionClass session;
  AddInitString(session, "AT&F");
  AddInitString(session, "ATX4");
  session.SerialDefaults.InitStringIndex = 1;
  AddPhone(session, 1);
  session.SerialDefaults.Baud = 19200;
  base::SafeCopy(session.Handle, "BOB");

  session.Read_MultiPlayer_Settings();

  EXPECT_EQ(session.PhoneBook.Count(), 0);
  EXPECT_EQ(session.SerialDefaults.Baud, 19200);
  EXPECT_STREQ(session.Handle, "BOB");
  ExpectDefaultInitString(session);
}

TEST(SessionTest, MissingSettingsFileSelectsDefaultInitString) {
  engine::file::TestGameFiles files;
  CheckSettingsLoadFailure(files);
}

TEST(SessionTest, UnreadableSettingsPathSelectsDefaultInitString) {
  engine::file::TestGameFiles files;
  // A directory fails to open as a disk file regardless of user permissions.
  ASSERT_TRUE(std::filesystem::create_directory(files.Path(kConfigFileName)));
  CheckSettingsLoadFailure(files);
}

TEST(SessionTest, UnparseableSettingsFileSelectsDefaultInitString) {
  engine::file::TestGameFiles files;
  files.Write(kConfigFileName, "Handle=NoSectionHeader\n");
  CheckSettingsLoadFailure(files);
}

TEST(SessionTest, MissingInitStringsSectionSelectsDefaultInitString) {
  engine::file::IniFile ini;
  ini.PutInt("SerialDefaults", "InitStringIndex", -1);
  ini.PutString("MultiPlayer", "Handle", "BOB");
  SessionClass session;
  AddInitString(session, "AT&F");

  session.Read_MultiPlayer_Settings(ini);

  EXPECT_STREQ(session.Handle, "BOB");
  ExpectDefaultInitString(session);
}

TEST(SessionTest, InvalidInitStringIndexesSelectTheFirstString) {
  engine::file::IniFile ini;
  ini.PutString("InitStrings", "000", "ATZ");
  ini.PutInt("SerialDefaults", "InitStringIndex", 1);
  ini.PutString("PhoneBook", "000", "HOME|555|3f8|4|9600|T|-2|3|");
  ini.PutString("PhoneBook", "001", "WORK|556|3f8|4|9600|0|0|1|T|7|3|");

  SessionClass session;
  session.Read_MultiPlayer_Settings(ini);

  EXPECT_EQ(session.SerialDefaults.InitStringIndex, 0);
  ASSERT_EQ(session.PhoneBook.Count(), 2);
  EXPECT_EQ(session.PhoneBook.at(0)->Settings.InitStringIndex, 0);
  EXPECT_EQ(session.PhoneBook.at(1)->Settings.InitStringIndex, 0);
}

TEST(SessionTest, ReadingInitStringIndexesPreservesSendNone) {
  engine::file::IniFile ini;
  ini.PutString("InitStrings", "000", "ATZ");
  ini.PutInt("SerialDefaults", "InitStringIndex", -1);
  ini.PutString("PhoneBook", "000", "HOME|555|3f8|4|9600|T|-1|3|");

  SessionClass session;
  session.Read_MultiPlayer_Settings(ini);

  EXPECT_EQ(session.SerialDefaults.InitStringIndex, -1);
  ASSERT_EQ(session.PhoneBook.Count(), 1);
  EXPECT_EQ(session.PhoneBook.at(0)->Settings.InitStringIndex, -1);
}

// Sets every serial default to a value that is neither 0 nor 1, nor its
// default.
void FillUnusualSerialDefaults(SerialSettingsType& serial) {
  serial.Port = 0x2f8;
  serial.IRQ = 3;
  serial.Baud = 19200;
  serial.DialMethod = DIAL_PULSE;
  serial.InitStringIndex = 2;
  serial.CallWaitStringIndex = 3;
  base::SafeCopy(serial.CallWaitString, "*70");
  serial.Compression = true;
  serial.ErrorCorrection = true;
  serial.HardwareFlowControl = false;
  base::SafeCopy(serial.ModemName, "HAYES");
}

TEST(SessionTest, EveryMultiPlayerSettingReadsBackAsItWasWritten) {
  SessionClass written;
  base::SafeCopy(written.Handle, "BOB");
  written.PrefColor = PCOLOR_RED;
  written.House = HOUSE_ENGLAND;
  written.CurPhoneIdx = 1;
  FillUnusualSerialDefaults(written.SerialDefaults);
  AddInitString(written, "ATZ");
  AddInitString(written, "AT&F");
  AddInitString(written, "AT&K3");
  PhoneEntryClass& home = AddPhone(written, 1);
  base::SafeCopy(home.Name, "HOME");
  base::SafeCopy(home.Number, "555-1234");
  FillUnusualSerialDefaults(home.Settings);
  home.Settings.InitStringIndex = 1;
  base::SafeCopy(home.Settings.CallWaitString, "*71");
  PhoneEntryClass& work = AddPhone(written, 0);
  base::SafeCopy(work.Name, "WORK");
  base::SafeCopy(work.Number, "555-9876");

  engine::file::IniFile ini;
  ini.PutString("Mine", "Foo", "Bar");
  ini.PutString("SerialDefaults", "Stale", "Dropped");
  written.Write_MultiPlayer_Settings(ini);
  SessionClass read;
  read.Read_MultiPlayer_Settings(ini);

  EXPECT_EQ(ini.GetString("Mine", "Foo", ""), "Bar");
  // The sections the settings own are rewritten whole.
  EXPECT_FALSE(ini.HasEntry("SerialDefaults", "Stale"));

  EXPECT_STREQ(read.Handle, "BOB");
  EXPECT_EQ(read.PrefColor, PCOLOR_RED);
  EXPECT_EQ(read.House, HOUSE_ENGLAND);
  EXPECT_EQ(read.CurPhoneIdx, 1);

  const SerialSettingsType& serial = read.SerialDefaults;
  EXPECT_EQ(serial.Port, 0x2f8);
  EXPECT_EQ(serial.IRQ, 3);
  EXPECT_EQ(serial.Baud, 19200);
  EXPECT_EQ(serial.DialMethod, DIAL_PULSE);
  EXPECT_EQ(serial.InitStringIndex, 2);
  EXPECT_EQ(serial.CallWaitStringIndex, 3);
  EXPECT_STREQ(serial.CallWaitString, "*70");
  EXPECT_TRUE(serial.Compression);
  EXPECT_TRUE(serial.ErrorCorrection);
  EXPECT_FALSE(serial.HardwareFlowControl);
  EXPECT_STREQ(serial.ModemName, "HAYES");

  ASSERT_EQ(read.InitStrings.Count(), 3);
  EXPECT_STREQ(read.InitStrings.at(0)->data(), "ATZ");
  EXPECT_STREQ(read.InitStrings.at(1)->data(), "AT&F");
  EXPECT_STREQ(read.InitStrings.at(2)->data(), "AT&K3");

  // The entries keep their order, so CurPhoneIdx still names the same one.
  ASSERT_EQ(read.PhoneBook.Count(), 2);
  const PhoneEntryClass& phone = *read.PhoneBook.at(0);
  EXPECT_STREQ(phone.Name, "HOME");
  EXPECT_STREQ(phone.Number, "555-1234");
  EXPECT_EQ(phone.Settings.Port, 0x2f8);
  EXPECT_EQ(phone.Settings.IRQ, 3);
  EXPECT_EQ(phone.Settings.Baud, 19200);
  EXPECT_TRUE(phone.Settings.Compression);
  EXPECT_TRUE(phone.Settings.ErrorCorrection);
  EXPECT_FALSE(phone.Settings.HardwareFlowControl);
  EXPECT_EQ(phone.Settings.DialMethod, DIAL_PULSE);
  EXPECT_EQ(phone.Settings.InitStringIndex, 1);
  EXPECT_EQ(phone.Settings.CallWaitStringIndex, 3);
  EXPECT_STREQ(phone.Settings.CallWaitString, "*71");
  EXPECT_STREQ(read.PhoneBook.at(1)->Name, "WORK");
  EXPECT_STREQ(read.PhoneBook.at(1)->Number, "555-9876");
}

// Switches a session with `count` starting units to the other Bases setting and
// returns the count it has then.
int UnitCountAfterSwitch(const int count, const bool bases) {
  SessionClass session;
  session.Options.Bases = bases ? 0 : 1;
  session.Options.UnitCount = count;
  session.SwitchBases(bases);
  EXPECT_EQ(session.Options.Bases, bases ? 1 : 0);
  return session.Options.UnitCount;
}

TEST(SessionTest, SwitchingBasesKeepsTheUnitCountInTheNewRange) {
  // 1..50 units without bases, 0..12 with them.
  EXPECT_EQ(UnitCountAfterSwitch(1, true), 0);
  EXPECT_EQ(UnitCountAfterSwitch(50, true), 12);
  EXPECT_EQ(UnitCountAfterSwitch(0, false), 1);
  EXPECT_EQ(UnitCountAfterSwitch(12, false), 50);
}

TEST(SessionTest, SwitchingBasesTwiceKeepsTheUnitCount) {
  for (int count = 0; count <= 12; ++count) {
    EXPECT_EQ(UnitCountAfterSwitch(UnitCountAfterSwitch(count, false), true),
              count);
  }
}

TEST(SessionTest, SwitchingBasesToTheirSettingChangesNothing) {
  SessionClass session;
  session.Options.Bases = 1;
  session.Options.UnitCount = 7;

  session.SwitchBases(true);

  EXPECT_EQ(session.Options.Bases, 1);
  EXPECT_EQ(session.Options.UnitCount, 7);
}

using UnitCountGaugeTest = GameFixture;

TEST_F(UnitCountGaugeTest, StartsAtTheSmallestCount) {
  game::Gauge gauge(kUiSkin, 1, base::Rect{0, 0, 100, 10});

  TheSession().Options.Bases = 0;
  TheSession().Options.UnitCount = 50;
  ShowUnitCount(gauge);
  EXPECT_EQ(gauge.value(), 49);

  TheSession().SwitchBases(true);
  ShowUnitCount(gauge);
  EXPECT_EQ(gauge.value(), 12);
}

}  // namespace
}  // namespace ra
