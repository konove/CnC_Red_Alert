// Tests the prebuilt base against a real Game with no game data: finding the
// building that fills a node, picking the next hole to build, and reading,
// writing and saving the list.

#include "ra/ai/prebuilt_base.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "base/pooled.h"
#include "engine/file/ini_file.h"
#include "engine/stream/archive.h"
#include "engine/stream/span_source.h"
#include "engine/stream/vector_sink.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "ra/core/cell.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/map/map.h"
#include "ra/map/world.h"
#include "ra/objects/building.h"
#include "ra/objects/cell.h"
#include "ra/objects/house.h"
#include "ra/objects/unit.h"
#include "ra/startup/game_state.h"
#include "ra/startup/game_test_util.h"

namespace ra {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

// Three cells far enough apart for a building on each.
constexpr Cell kCell = Cell::FromXY(40, 50);
constexpr Cell kSecondCell = Cell::FromXY(50, 50);
constexpr Cell kThirdCell = Cell::FromXY(60, 50);

// What a saved game holds of `base`.
std::vector<std::byte> Save(PrebuiltBase& base) {
  std::vector<std::byte> bytes;
  VectorSink sink(bytes);
  // NOLINTNEXTLINE(misc-const-correctness): the call operator is non-const.
  ArchiveWriter writer(sink);
  writer(base);
  EXPECT_TRUE(writer.ok());
  return bytes;
}

// A saved base that claims to hold `count` nodes and holds none.
std::vector<std::byte> SaveNodeCount(int32_t count) {
  std::vector<std::byte> bytes;
  VectorSink sink(bytes);
  // NOLINTNEXTLINE(misc-const-correctness): the call operator is non-const.
  ArchiveWriter writer(sink);
  HousesType house = HOUSE_USSR;
  writer(house, count);
  EXPECT_TRUE(writer.ok());
  return bytes;
}

// Loads `base` from `bytes` and returns the reader's error, empty on success.
std::string Load(const std::vector<std::byte>& bytes, PrebuiltBase& base) {
  SpanSource source{std::span<const std::byte>(bytes)};
  // NOLINTNEXTLINE(misc-const-correctness): the call operator is non-const.
  ArchiveReader reader(source);
  reader(base);
  return std::string(reader.error());
}

class PrebuiltBaseTest : public GameFixture {
 protected:
  PrebuiltBaseTest() {
    InitBuildingTypes();
    TheObjectHeaps().building().Reset(4);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_GREECE);
    // Buildings are placed as they are while a scenario is read.
    TheWorld().scenario_init() = 1;
    TheGameState().active() = true;
  }

  // Puts a building of `type` on the map with its top-left corner on `cell`.
  static BuildingClass& Place(const StructType type, const Cell cell) {
    auto* building = base::NewPooled<BuildingClass>(type, HOUSE_GREECE);
    EXPECT_NE(building, nullptr);
    EXPECT_TRUE(building->Unlimbo(cell.Center()));
    return *building;
  }

  PrebuiltBase base_;
};

TEST_F(PrebuiltBaseTest, ABuildingOfTheNodesTypeOnItsCellFillsIt) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);

  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_BARRACKS, kCell}), &barracks);
}

TEST_F(PrebuiltBaseTest, ANodeOnAnEmptyCellIsAHole) {
  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_BARRACKS, kCell}), nullptr);
}

TEST_F(PrebuiltBaseTest, ABuildingOfAnotherTypeDoesNotFillTheNode) {
  Place(STRUCT_BARRACKS, kCell);

  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_POWER, kCell}), nullptr);
}

TEST_F(PrebuiltBaseTest, ABuildingThatOnlyCoversTheNodesCellDoesNotFillIt) {
  Place(STRUCT_BARRACKS, kCell);
  // The barracks is two cells by two.
  const Cell corner = Cell::FromXY(kCell.x() + 1, kCell.y() + 1);
  ASSERT_NE(TheMap().at(corner).Cell_Building(), nullptr);

  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_BARRACKS, corner}), nullptr);
}

TEST_F(PrebuiltBaseTest, ABuildingWhoseTopLeftCellItOnlyOverlapsFillsTheNode) {
  // A Tesla coil stands on the lower of its two cells.
  const BuildingClass& coil = Place(STRUCT_TESLA, kCell);
  ASSERT_EQ(TheMap().at(kCell).Cell_Building(), nullptr);

  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_TESLA, kCell}), &coil);
}

TEST_F(PrebuiltBaseTest, OtherObjectsOverTheCellDoNotFillTheNode) {
  // The image of a SAM site reaches into the row above it.
  Place(STRUCT_SAM, Cell::FromXY(kCell.x(), kCell.y() + 1));
  auto* unit = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_GREECE);
  ASSERT_NE(unit, nullptr);
  CellClass& map_cell = TheMap().at(kCell);
  map_cell.Overlap_Down(unit);
  ASSERT_THAT(map_cell.Overlappers, ::testing::Contains(unit));
  ASSERT_EQ(map_cell.Cell_Building(), nullptr);

  EXPECT_EQ(PrebuiltBase::FindBuilding({STRUCT_SAM, kCell}), nullptr);

  map_cell.Overlap_Up(unit);
}

TEST_F(PrebuiltBaseTest, HasANodeForABuildingOfItsTypeAndCell) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  EXPECT_FALSE(base_.HasNodeFor(barracks));

  base_.AddNode(STRUCT_BARRACKS, kSecondCell);
  base_.AddNode(STRUCT_POWER, kCell);
  EXPECT_FALSE(base_.HasNodeFor(barracks));

  base_.AddNode(STRUCT_BARRACKS, kCell);
  EXPECT_TRUE(base_.HasNodeFor(barracks));
}

TEST_F(PrebuiltBaseTest, MovesOnlyTheFirstNodeForABuilding) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_POWER, kCell);
  base_.AddNode(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_BARRACKS, kCell);

  base_.MoveNodeFor(barracks, kSecondCell);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kCell},
                                         BaseNode{STRUCT_BARRACKS, kSecondCell},
                                         BaseNode{STRUCT_BARRACKS, kCell}));
}

TEST_F(PrebuiltBaseTest, MovesNothingForABuildingWithoutANode) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_POWER, kCell);

  base_.MoveNodeFor(barracks, kSecondCell);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kCell}));
}

TEST_F(PrebuiltBaseTest, RemovesOnlyTheFirstNodeForABuilding) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_POWER, kSecondCell);
  base_.AddNode(STRUCT_BARRACKS, kCell);

  base_.RemoveNodeFor(barracks);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kSecondCell},
                                         BaseNode{STRUCT_BARRACKS, kCell}));
}

TEST_F(PrebuiltBaseTest, RemovesNothingForABuildingWithoutANode) {
  const BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_POWER, kSecondCell);

  base_.RemoveNodeFor(barracks);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kSecondCell}));
}

TEST_F(PrebuiltBaseTest, TheFirstUnbuiltNodeIsTheFirstHoleInListOrder) {
  Place(STRUCT_POWER, kCell);
  base_.AddNode(STRUCT_POWER, kCell);
  base_.AddNode(STRUCT_BARRACKS, kSecondCell);
  base_.AddNode(STRUCT_POWER, kThirdCell);

  const BaseNode* const hole = base_.FirstUnbuiltNode();

  ASSERT_NE(hole, nullptr);
  EXPECT_EQ(*hole, (BaseNode{STRUCT_BARRACKS, kSecondCell}));
}

TEST_F(PrebuiltBaseTest, TheFirstUnbuiltNodeCanBeAskedForByType) {
  Place(STRUCT_POWER, kCell);
  base_.AddNode(STRUCT_POWER, kCell);
  base_.AddNode(STRUCT_BARRACKS, kSecondCell);
  base_.AddNode(STRUCT_POWER, kThirdCell);

  const BaseNode* const hole = base_.FirstUnbuiltNode(STRUCT_POWER);

  ASSERT_NE(hole, nullptr);
  EXPECT_EQ(*hole, (BaseNode{STRUCT_POWER, kThirdCell}));
  EXPECT_EQ(base_.FirstUnbuiltNode(STRUCT_TESLA), nullptr);
}

TEST_F(PrebuiltBaseTest, LosingABuildingOpensItsNodeAgain) {
  BuildingClass& barracks = Place(STRUCT_BARRACKS, kCell);
  base_.AddNode(STRUCT_BARRACKS, kCell);
  ASSERT_EQ(base_.FirstUnbuiltNode(), nullptr);

  base::DeletePooled(&barracks);

  const BaseNode* const hole = base_.FirstUnbuiltNode();
  ASSERT_NE(hole, nullptr);
  EXPECT_EQ(*hole, (BaseNode{STRUCT_BARRACKS, kCell}));
}

TEST_F(PrebuiltBaseTest, ClearingLeavesNoNodesAndNoOwner) {
  base_.set_house(HOUSE_USSR);
  base_.AddNode(STRUCT_POWER, kCell);

  base_.Clear();

  EXPECT_THAT(base_.nodes(), IsEmpty());
  EXPECT_EQ(base_.house(), HOUSE_NONE);
}

TEST_F(PrebuiltBaseTest, ReadsTheOwnerAndTheNodesInNumberOrder) {
  engine::file::IniFile ini;
  ini.PutString("Base", "Player", "USSR");
  ini.PutString("Base", "Count", "2");
  // The number decides the order, not the place in the section.
  ini.PutString("Base", "001", "BARR,6450");
  ini.PutString("Base", "000", "POWR,6440");

  base_.ReadIni(ini);

  EXPECT_EQ(base_.house(), HOUSE_USSR);
  EXPECT_THAT(base_.nodes(),
              ElementsAre(BaseNode{STRUCT_POWER, Cell::FromIndex(6440)},
                          BaseNode{STRUCT_BARRACKS, Cell::FromIndex(6450)}));
}

TEST_F(PrebuiltBaseTest, ASectionWithoutAnOwnerIsThePlayersHouses) {
  const engine::file::IniFile ini;

  base_.ReadIni(ini);

  EXPECT_EQ(base_.house(), HOUSE_GREECE);
  EXPECT_THAT(base_.nodes(), IsEmpty());
}

TEST_F(PrebuiltBaseTest, ReadingStopsAtTheCount) {
  engine::file::IniFile ini;
  ini.PutString("Base", "Count", "1");
  ini.PutString("Base", "000", "POWR,6440");
  ini.PutString("Base", "001", "BARR,6450");

  base_.ReadIni(ini);

  EXPECT_THAT(base_.nodes(),
              ElementsAre(BaseNode{STRUCT_POWER, Cell::FromIndex(6440)}));
}

TEST_F(PrebuiltBaseTest, ReadingSkipsEntriesNoBuildingCanFill) {
  engine::file::IniFile ini;
  ini.PutString("Base", "Count", "9");
  // 000 is missing.
  ini.PutString("Base", "001", "NOSUCH,6440");
  ini.PutString("Base", "002", "POWR");
  ini.PutString("Base", "003", "POWR,here");
  ini.PutString("Base", "004", "POWR,-1");
  // One past the last cell of the map, and a number no cell can hold.
  ini.PutString("Base", "005", "POWR,16384");
  ini.PutString("Base", "006", "POWR,70000");
  // The first and the last cell are on it.
  ini.PutString("Base", "007", "POWR,0");
  ini.PutString("Base", "008", "BARR,16383");

  base_.ReadIni(ini);

  EXPECT_THAT(base_.nodes(),
              ElementsAre(BaseNode{STRUCT_POWER, Cell::FromIndex(0)},
                          BaseNode{STRUCT_BARRACKS, Cell::FromIndex(16383)}));
}

TEST_F(PrebuiltBaseTest, ReadingAddsToTheNodesAlreadyThere) {
  engine::file::IniFile ini;
  ini.PutString("Base", "Count", "1");
  ini.PutString("Base", "000", "BARR,6450");
  base_.AddNode(STRUCT_POWER, kCell);

  base_.ReadIni(ini);

  EXPECT_THAT(base_.nodes(),
              ElementsAre(BaseNode{STRUCT_POWER, kCell},
                          BaseNode{STRUCT_BARRACKS, Cell::FromIndex(6450)}));
}

TEST_F(PrebuiltBaseTest, WritesTheOwnerTheCountAndNumberedEntries) {
  engine::file::IniFile ini;
  ini.PutString("Base", "007", "POWR,1");
  base_.set_house(HOUSE_USSR);
  base_.AddNode(STRUCT_POWER, Cell::FromIndex(6440));
  base_.AddNode(STRUCT_BARRACKS, Cell::FromIndex(6450));

  base_.WriteIni(ini);

  // The entries of an older base are gone.
  EXPECT_EQ(ini.EntryCount("Base"), 4);
  EXPECT_EQ(ini.GetString("Base", "Player"), "USSR");
  EXPECT_EQ(ini.GetInt("Base", "Count", -1), 2);
  EXPECT_EQ(ini.GetString("Base", "000"), "POWR,6440");
  EXPECT_EQ(ini.GetString("Base", "001"), "BARR,6450");
}

TEST_F(PrebuiltBaseTest, ABaseWithoutAnOwnerLeavesTheSectionEmpty) {
  engine::file::IniFile ini;
  ini.PutString("Base", "Player", "USSR");
  base_.AddNode(STRUCT_POWER, kCell);

  base_.WriteIni(ini);

  EXPECT_EQ(ini.EntryCount("Base"), 0);
}

TEST_F(PrebuiltBaseTest, ReadsBackWhatItWrote) {
  engine::file::IniFile ini;
  base_.set_house(HOUSE_USSR);
  base_.AddNode(STRUCT_TESLA, kThirdCell);
  base_.AddNode(STRUCT_POWER, kCell);
  base_.WriteIni(ini);

  PrebuiltBase read;
  read.ReadIni(ini);

  EXPECT_EQ(read.house(), HOUSE_USSR);
  EXPECT_EQ(read.nodes(), base_.nodes());
}

TEST_F(PrebuiltBaseTest, LoadingASavedBaseReplacesTheOneThere) {
  base_.set_house(HOUSE_USSR);
  base_.AddNode(STRUCT_TESLA, kThirdCell);
  base_.AddNode(STRUCT_POWER, kCell);

  PrebuiltBase loaded;
  loaded.set_house(HOUSE_GREECE);
  loaded.AddNode(STRUCT_BARRACKS, kSecondCell);

  EXPECT_EQ(Load(Save(base_), loaded), "");
  EXPECT_EQ(loaded.house(), HOUSE_USSR);
  EXPECT_EQ(loaded.nodes(), base_.nodes());
}

TEST_F(PrebuiltBaseTest, LoadingRejectsACountNoBaseCanHave) {
  PrebuiltBase loaded;

  EXPECT_EQ(Load(SaveNodeCount(-1), loaded), "invalid base node count");
  EXPECT_EQ(Load(SaveNodeCount(MAP_CELL_TOTAL + 1), loaded),
            "invalid base node count");
  EXPECT_THAT(loaded.nodes(), IsEmpty());
}

TEST_F(PrebuiltBaseTest, LoadingRejectsASaveThatEndsEarly) {
  PrebuiltBase loaded;

  // Before the count, and before the first node.
  EXPECT_NE(Load({}, loaded), "");
  EXPECT_NE(Load(SaveNodeCount(1), loaded), "");
  EXPECT_THAT(loaded.nodes(), IsEmpty());
}

TEST_F(PrebuiltBaseTest, LoadingRejectsANodeNoBuildingCanFill) {
  PrebuiltBase loaded;

  PrebuiltBase no_type;
  no_type.AddNode(STRUCT_NONE, kCell);
  EXPECT_EQ(Load(Save(no_type), loaded), "invalid base node");

  PrebuiltBase off_map;
  off_map.AddNode(STRUCT_POWER, Cell::FromIndex(MAP_CELL_TOTAL));
  EXPECT_EQ(Load(Save(off_map), loaded), "invalid base node");
  EXPECT_THAT(loaded.nodes(), IsEmpty());
}

}  // namespace
}  // namespace ra
