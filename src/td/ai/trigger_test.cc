// Tests for trigger actions and scenario entries with missing houses.

#include "td/ai/trigger.h"

#include "base/pooled.h"
#include "engine/file/ini_file.h"
#include "gtest/gtest.h"
#include "td/core/cell.h"
#include "td/core/defines.h"
#include "td/core/object_heaps.h"
#include "td/map/world.h"
#include "td/objects/house.h"
#include "td/startup/game_state.h"
#include "td/startup/game_test_util.h"

namespace td {
namespace {

// A multiplayer house can be present without either campaign side.
class TdTriggerTest : public GameFixture {
 protected:
  TdTriggerTest() {
    TheObjectHeaps().house().Reset(3);
    TheObjectHeaps().trigger().Reset(2);
    ThePlayer() = base::NewPooled<HouseClass>(HOUSE_MULTI1);
  }

  // Keep the trigger around to spring it from several sources.
  static TriggerClass& MakeTrigger() {
    auto* const trigger = base::NewPooled<TriggerClass>();
    trigger->Event = EVENT_ATTACKED;
    trigger->IsPersistant = TriggerClass::PERSISTANT;
    return *trigger;
  }
};

TEST_F(TdTriggerTest, MissingTargetsLeaveThePlayerAlone) {
  TriggerClass& trigger = MakeTrigger();
  for (const auto action : {TriggerClass::ACTION_NUKE, TriggerClass::ACTION_ION,
                            TriggerClass::ACTION_BEGIN_PRODUCTION}) {
    trigger.Action = action;
    EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, nullptr));
    EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, Cell::FromXY(2, 2)));
    EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, HOUSE_NONE));
  }
  trigger.House = HOUSE_BAD;
  trigger.Action = TriggerClass::ACTION_AUTOCREATE;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, HOUSE_BAD));
  trigger.Action = TriggerClass::ACTION_AIRSTRIKE;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, Cell::FromXY(2, 2)));

  EXPECT_FALSE(ThePlayer()->NukeStrike.Is_Present());
  EXPECT_FALSE(ThePlayer()->IonCannon.Is_Present());
  EXPECT_FALSE(ThePlayer()->AirStrike.Is_Present());
  EXPECT_FALSE(ThePlayer()->IsStarted);
  EXPECT_FALSE(ThePlayer()->IsAlerted);
}

TEST_F(TdTriggerTest, ActionsStillReachTheirIntendedHouses) {
  const auto* const good = base::NewPooled<HouseClass>(HOUSE_GOOD);
  const auto* const bad = base::NewPooled<HouseClass>(HOUSE_BAD);
  TriggerClass& trigger = MakeTrigger();
  trigger.House = HOUSE_BAD;

  trigger.Action = TriggerClass::ACTION_NUKE;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, nullptr));
  EXPECT_TRUE(bad->NukeStrike.Is_Ready());
  trigger.Action = TriggerClass::ACTION_ION;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, HOUSE_BAD));
  EXPECT_TRUE(good->IonCannon.Is_Ready());

  trigger.Action = TriggerClass::ACTION_BEGIN_PRODUCTION;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, Cell::FromXY(2, 2)));
  EXPECT_TRUE(good->IsStarted);
  EXPECT_FALSE(bad->IsStarted);
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, nullptr));
  EXPECT_TRUE(bad->IsStarted);
  trigger.Action = TriggerClass::ACTION_AUTOCREATE;
  EXPECT_TRUE(trigger.Spring(EVENT_ATTACKED, HOUSE_BAD));
  EXPECT_TRUE(bad->IsAlerted);
}

TEST_F(TdTriggerTest, OnlyAPresentHouseGetsAnAllowWinTrigger) {
  engine::file::IniFile ini;
  ini.PutString("Triggers", "miss", "Time,Allow Win,5,BadGuy,None,0");
  ini.PutString("Triggers", "here", "Time,Allow Win,5,Multi1,None,0");
  TriggerClass::Read_INI(ini);

  EXPECT_TRUE(TheWorld().house_triggers().at(HOUSE_BAD).empty());
  ASSERT_EQ(TheWorld().house_triggers().at(HOUSE_MULTI1).size(), 1U);
  EXPECT_EQ(ThePlayer()->Blockage, 1);
  TriggerClass* const missing = TriggerClass::As_Pointer("miss");
  ASSERT_NE(missing, nullptr);
  EXPECT_EQ(missing->AttachCount, 0);

  engine::file::IniFile written;
  TriggerClass::Write_INI(written, true);
  EXPECT_EQ(written.GetString("Triggers", "miss", ""),
            "Time,Allow Win,5,BadGuy,None,0");

  TheGameState().active() = true;
  missing->Remove();
  EXPECT_EQ(ThePlayer()->Blockage, 1);
  EXPECT_TRUE(ThePlayer()->BorrowedTime.IsFinished());
  TheWorld().house_triggers().at(HOUSE_MULTI1).front()->Remove();
  EXPECT_EQ(ThePlayer()->Blockage, 0);
  EXPECT_EQ(ThePlayer()->BorrowedTime.Remaining(), 4 * kTicksPerSecond);
}

TEST_F(TdTriggerTest, AFullHeapDropsFurtherEntriesWithoutBlockingAWin) {
  TheObjectHeaps().trigger().Reset(1);
  engine::file::IniFile ini;
  ini.PutString("Triggers", "one", "Time,Win,5,Multi1,None,0");
  ini.PutString("Triggers", "two", "Time,Allow Win,5,Multi1,None,0");
  TriggerClass::Read_INI(ini);

  EXPECT_NE(TriggerClass::As_Pointer("one"), nullptr);
  EXPECT_EQ(TriggerClass::As_Pointer("two"), nullptr);
  EXPECT_EQ(TheWorld().house_triggers().at(HOUSE_MULTI1).size(), 1U);
  EXPECT_EQ(ThePlayer()->Blockage, 0);
}

}  // namespace
}  // namespace td
