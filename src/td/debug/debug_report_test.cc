// Tests for the debug report, taken from a real Game with no game data.

#include "td/debug/debug_report.h"

#include <string>
#include <string_view>
#include <vector>

#include "base/pooled.h"
#include "engine/window/debug_source.h"
#include "gtest/gtest.h"
#include "td/core/cell.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/core/target.h"
#include "td/map/world.h"
#include "td/net/session.h"
#include "td/objects/house.h"
#include "td/objects/unit.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

using engine::window::DebugField;
using engine::window::DebugSection;

constexpr Cell kCell = Cell::FromXY(28, 37);

// Returns the value of the field `name` in the section `title`, or a text that
// says it is missing.
std::string ValueOf(const std::vector<DebugSection>& report,
                    const std::string_view title, const std::string_view name) {
  for (const DebugSection& section : report) {
    if (section.title != title) {
      continue;
    }
    for (const DebugField& field : section.fields) {
      if (field.name == name) {
        return field.value;
      }
    }
  }
  return "no such field";
}

// A single-player game with one house, the player's, and room for units.
class DebugReportTest : public UiFixture {
 protected:
  DebugReportTest() {
    TheObjectHeaps().house().Reset(1);
    TheObjectHeaps().unit().Reset(2);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GOOD);
    ThePlayer()->IsHuman = true;
  }

  // A jeep of the player's at kCell, selected.
  static UnitClass* SelectJeep() {
    auto* jeep = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GOOD);
    EXPECT_NE(jeep, nullptr);
    // The report only reads the position, so the map need not know the jeep.
    jeep->Coord = kCell.Center();
    TheWorld().current_object().push_back(jeep);
    return jeep;
  }
};

TEST_F(DebugReportTest, HasItsSectionsInOrder) {
  DebugReport source;

  const std::vector<DebugSection> report = source.Report();

  ASSERT_EQ(report.size(), 4);
  EXPECT_EQ(report.at(0).title, "Object");
  EXPECT_EQ(report.at(1).title, "House");
  EXPECT_EQ(report.at(2).title, "Logic");
  EXPECT_EQ(report.at(3).title, "Network");
}

TEST_F(DebugReportTest, ShowsThePlayersHouseWhileNothingIsSelected) {
  ThePlayer()->Credits = 1234;
  ThePlayer()->Power = 100;
  ThePlayer()->Drain = 80;
  DebugReport source;

  const std::vector<DebugSection> report = source.Report();

  EXPECT_TRUE(report.at(0).fields.empty());
  EXPECT_EQ(ValueOf(report, "House", "Credits"), "1234");
  EXPECT_EQ(ValueOf(report, "House", "Power"), "100, drain 80");
  EXPECT_TRUE(ValueOf(report, "House", "Flags").starts_with("human"));
}

TEST_F(DebugReportTest, ShowsTheSelectedUnit) {
  UnitClass* jeep = SelectJeep();
  jeep->Strength = 7;
  jeep->Ammo = 3;
  jeep->NavCom = Target::FromCellIndex(Cell::FromXY(30, 40));
  DebugReport source;

  const std::vector<DebugSection> report = source.Report();

  EXPECT_TRUE(ValueOf(report, "Object", "Name").starts_with("JEEP #0"));
  EXPECT_TRUE(ValueOf(report, "Object", "Cell").starts_with("28,37"));
  EXPECT_TRUE(ValueOf(report, "Object", "Strength").starts_with("7 / "));
  EXPECT_EQ(ValueOf(report, "Object", "Ammo"), "3");
  EXPECT_EQ(ValueOf(report, "Object", "Target"), "-");
  EXPECT_EQ(ValueOf(report, "Object", "Destination"), "CELL 30,40");
  EXPECT_EQ(ValueOf(report, "Object", "Team"), "-");
  EXPECT_EQ(ValueOf(report, "Object", "Group"), "-");
  // A unit has no production.
  EXPECT_EQ(ValueOf(report, "Object", "Production"), "no such field");
}

TEST_F(DebugReportTest, NamesTheObjectAUnitAimsAt) {
  UnitClass* jeep = SelectJeep();
  jeep->TarCom = jeep->As_Target();
  DebugReport source;

  EXPECT_EQ(ValueOf(source.Report(), "Object", "Target"), "JEEP #0 at 28,37");
}

TEST_F(DebugReportTest, CountsWhatTheHeapsHold) {
  SelectJeep();
  DebugReport source;

  EXPECT_EQ(ValueOf(source.Report(), "Logic", "Units"), "1 / 2");
}

TEST_F(DebugReportTest, ShowsTheNetworkSettings) {
  TheSession().type() = GAME_IPX;
  TheSession().max_ahead() = 9;
  TheSession().frame_send_rate() = 3;
  DebugReport source;

  const std::vector<DebugSection> report = source.Report();

  EXPECT_EQ(ValueOf(report, "Network", "Game"), "IPX");
  EXPECT_EQ(ValueOf(report, "Network", "Max ahead"), "9");
  EXPECT_EQ(ValueOf(report, "Network", "Send rate"), "3");
  EXPECT_TRUE(ValueOf(report, "Network", "Events to send").starts_with("0 / "));
}

// Between two missions the player points at a house that is gone.
TEST_F(DebugReportTest, LeavesOutAHouseThatIsGone) {
  TheObjectHeaps().house().DestroyAll();
  DebugReport source;

  EXPECT_TRUE(source.Report().at(1).fields.empty());
}

}  // namespace
}  // namespace td
