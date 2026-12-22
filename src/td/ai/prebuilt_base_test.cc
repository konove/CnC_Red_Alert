// Tests which node of the prebuilt base belongs to a building, in a real Game
// with no game data.

#include "td/ai/prebuilt_base.h"

#include "base/pooled.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include "td/core/cell.h"
#include "td/core/coordinate.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/map/world.h"
#include "td/objects/building.h"
#include "td/objects/house.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

using ::testing::ElementsAre;

constexpr Coordinate kPlace = Cell::FromXY(20, 30).Center();
constexpr Coordinate kOtherPlace = Cell::FromXY(40, 30).Center();

class PrebuiltBaseTest : public GameFixture {
 protected:
  PrebuiltBaseTest() {
    TheObjectHeaps().house().Reset(1);
    TheObjectHeaps().building().Reset(1);
    // A new building asks whether it is the player's.
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_BAD);
    airstrip_ = base::NewPooled<BuildingClass>(STRUCT_AIRSTRIP, HOUSE_BAD);
    EXPECT_NE(airstrip_, nullptr);
    airstrip_->Coord = kPlace;
  }

  PrebuiltBase base_;
  // Stands at kPlace.
  BuildingClass* airstrip_;
};

TEST_F(PrebuiltBaseTest, HasANodeForABuildingOfItsTypeAndCoordinate) {
  EXPECT_FALSE(base_.HasNodeFor(*airstrip_));

  base_.AddNode(STRUCT_AIRSTRIP, kOtherPlace);
  base_.AddNode(STRUCT_POWER, kPlace);
  EXPECT_FALSE(base_.HasNodeFor(*airstrip_));

  base_.AddNode(STRUCT_AIRSTRIP, kPlace);
  EXPECT_TRUE(base_.HasNodeFor(*airstrip_));
}

TEST_F(PrebuiltBaseTest, MovesOnlyTheFirstNodeForABuilding) {
  base_.AddNode(STRUCT_POWER, kPlace);
  base_.AddNode(STRUCT_AIRSTRIP, kPlace);
  base_.AddNode(STRUCT_AIRSTRIP, kPlace);

  base_.MoveNodeFor(*airstrip_, kOtherPlace);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kPlace},
                                         BaseNode{STRUCT_AIRSTRIP, kOtherPlace},
                                         BaseNode{STRUCT_AIRSTRIP, kPlace}));
}

TEST_F(PrebuiltBaseTest, MovesNothingForABuildingWithoutANode) {
  base_.AddNode(STRUCT_POWER, kPlace);

  base_.MoveNodeFor(*airstrip_, kOtherPlace);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kPlace}));
}

TEST_F(PrebuiltBaseTest, RemovesOnlyTheFirstNodeForABuilding) {
  base_.AddNode(STRUCT_AIRSTRIP, kPlace);
  base_.AddNode(STRUCT_POWER, kOtherPlace);
  base_.AddNode(STRUCT_AIRSTRIP, kPlace);

  base_.RemoveNodeFor(*airstrip_);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kOtherPlace},
                                         BaseNode{STRUCT_AIRSTRIP, kPlace}));
}

TEST_F(PrebuiltBaseTest, RemovesNothingForABuildingWithoutANode) {
  base_.AddNode(STRUCT_POWER, kPlace);

  base_.RemoveNodeFor(*airstrip_);

  EXPECT_THAT(base_.nodes(), ElementsAre(BaseNode{STRUCT_POWER, kPlace}));
}

}  // namespace
}  // namespace td
