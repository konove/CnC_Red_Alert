// Tests for springing, attaching, destroying and saving the triggers in play,
// in a real Game with no game data.

#include "ra/ai/trigger.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "base/pooled.h"
#include "engine/stream/archive.h"
#include "engine/stream/span_source.h"
#include "engine/stream/vector_sink.h"
#include "gtest/gtest.h"
#include "ra/ai/scenario.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/core/cell.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/core/target.h"
#include "ra/map/world.h"
#include "ra/objects/cell.h"
#include "ra/objects/house.h"
#include "ra/objects/unit.h"
#include "ra/startup/game_state.h"
#include "ra/startup/game_test_util.h"

namespace ra {

namespace {

// The global the trigger types' second event waits for, and the globals their
// first and second actions set, so that a test can tell which ran.
constexpr int kEventGlobal = 5;
constexpr int kAction1Global = 1;
constexpr int kAction2Global = 2;

// A Game with the Soviet house and a trigger type whose first event is the
// object being attacked and whose second is kEventGlobal being set.
class TriggerTest : public GameFixture {
 protected:
  TriggerTest() {
    TheObjectHeaps().trigger_type().Reset(2);
    TheObjectHeaps().trigger().Reset(3);
    house_ = base::NewPooled<HouseClass>(HOUSE_USSR);
    // The heaps have to be sized before anything is allocated from them.
    // NOLINTNEXTLINE(cppcoreguidelines-prefer-member-initializer)
    type_ = base::NewPooled<TriggerType>();
    type_->Set_Name("alrm");
    type_->house = HOUSE_USSR;
    type_->event1.set_type(TriggerEventType::kAttacked);
    type_->event2.set_type(TriggerEventType::kGlobalSet);
    type_->event2.set_value(kEventGlobal);
    type_->action1 = MakeTriggerAction(
        {.type = TriggerActionType::kSetGlobal, .value = kAction1Global});
    type_->action2 = MakeTriggerAction(
        {.type = TriggerActionType::kSetGlobal, .value = kAction2Global});
  }

  static bool Global(const int global) { return TheScenario().global(global); }

  static int TriggerCount() { return TheObjectHeaps().trigger().Count(); }

  HouseClass* house_ = nullptr;
  TriggerType* type_ = nullptr;
};

TEST_F(TriggerTest, WithOnlyTheFirstEventTheSecondIsNotEnough) {
  TheScenario().SetGlobal(kEventGlobal, true);
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kSpied));
  EXPECT_FALSE(Global(kAction1Global));
  EXPECT_EQ(TriggerCount(), 1);
}

// A volatile trigger is gone once it has acted, and Spring() says so.
TEST_F(TriggerTest, TheFirstEventSpringsAVolatileTriggerOnce) {
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kAttacked));

  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_FALSE(Global(kAction2Global));
  EXPECT_EQ(TriggerCount(), 0);
}

TEST_F(TriggerTest, BothEventsAreNeededWhenTheControlIsAnd) {
  type_->event_control = MultiStyle::kAnd;
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAttacked));
  TheScenario().SetGlobal(kEventGlobal, true);
  EXPECT_FALSE(trigger->Spring(TriggerEventType::kSpied));
  EXPECT_FALSE(Global(kAction1Global));

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kAttacked));
  EXPECT_TRUE(Global(kAction1Global));
}

TEST_F(TriggerTest, EitherEventIsEnoughWhenTheControlIsOr) {
  type_->event_control = MultiStyle::kOr;
  auto* const first = base::NewPooled<TriggerInstance>(type_);
  auto* const second = base::NewPooled<TriggerInstance>(type_);

  EXPECT_FALSE(first->Spring(TriggerEventType::kSpied));
  EXPECT_TRUE(first->Spring(TriggerEventType::kAttacked));
  EXPECT_TRUE(Global(kAction1Global));

  TheScenario().SetGlobal(kAction1Global, false);
  TheScenario().SetGlobal(kEventGlobal, true);
  EXPECT_TRUE(second->Spring(TriggerEventType::kSpied));
  EXPECT_TRUE(Global(kAction1Global));
}

// With linked events, each event that happens performs its own action.
TEST_F(TriggerTest, ALinkedEventPerformsOnlyItsOwnAction) {
  type_->event_control = MultiStyle::kLinked;
  auto* const first = base::NewPooled<TriggerInstance>(type_);
  auto* const second = base::NewPooled<TriggerInstance>(type_);

  EXPECT_TRUE(first->Spring(TriggerEventType::kAttacked));
  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_FALSE(Global(kAction2Global));

  TheScenario().SetGlobal(kAction1Global, false);
  TheScenario().SetGlobal(kEventGlobal, true);
  EXPECT_TRUE(second->Spring(TriggerEventType::kSpied));
  EXPECT_FALSE(Global(kAction1Global));
  EXPECT_TRUE(Global(kAction2Global));
}

TEST_F(TriggerTest, AForcedLinkedTriggerPerformsOnlyTheFirstAction) {
  type_->event_control = MultiStyle::kLinked;
  TheScenario().SetGlobal(kEventGlobal, true);
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kAny, nullptr, Cell{}, true));

  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_FALSE(Global(kAction2Global));
}

TEST_F(TriggerTest, AForcedTriggerActsWhateverItsEventsSay) {
  type_->action_control = MultiStyle::kAnd;
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kSpied, nullptr, Cell{}, true));

  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_TRUE(Global(kAction2Global));
}

// INI files store the control as a number, which may be none of the values.
TEST_F(TriggerTest, AnUnknownEventControlNeverSpringsTheTrigger) {
  // The INI reader's own cast, which no range check precedes.
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  type_->event_control = static_cast<MultiStyle>(9);
  TheScenario().SetGlobal(kEventGlobal, true);
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAttacked));
  EXPECT_FALSE(Global(kAction1Global));
}

// A persistent trigger stays, and its time event counts down again.
TEST_F(TriggerTest, APersistentTriggerStaysAndRearmsItsEvents) {
  constexpr int kTicks = 10 * (kTicksPerMinute / 10);
  type_->persistence = TriggerType::Persistence::kPersistent;
  type_->event1.set_type(TriggerEventType::kTime);
  type_->event1.set_value(10);
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  EXPECT_FALSE(trigger->Spring(TriggerEventType::kTime));
  trigger->mutable_event1_state().timer.Set(0);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kTime));

  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_EQ(TriggerCount(), 1);
  EXPECT_EQ(trigger->event1_state().timer.Remaining(), kTicks);
}

// A trigger whose action could not be carried out has not done its job.
TEST_F(TriggerTest, ATriggerWhoseActionFailedStays) {
  // A reinforcement with no team fails.
  type_->action1 =
      MakeTriggerAction({.type = TriggerActionType::kReinforcements});
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAttacked));
  EXPECT_EQ(TriggerCount(), 1);
}

TEST_F(TriggerTest, ATriggerThatDestroysItselfIsReportedGone) {
  type_->persistence = TriggerType::Persistence::kPersistent;
  type_->action1 = MakeTriggerAction(
      {.type = TriggerActionType::kDestroyTrigger, .trigger_type = type_});
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kAttacked));
  EXPECT_EQ(TriggerCount(), 0);
}

// A semi-persistent trigger in two cells lets go of the first cell that sets
// it off and acts only when the second does.
TEST_F(TriggerTest, ASemiPersistentTriggerWaitsForEveryCell) {
  type_->persistence = TriggerType::Persistence::kSemiPersistent;
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  constexpr Cell first = Cell::FromXY(10, 10);
  constexpr Cell second = Cell::FromXY(12, 10);
  for (const Cell cell : {first, second}) {
    TheMap().at(cell).Trigger = trigger;
    trigger->AddAttachment();
  }

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAttacked, nullptr, first));
  EXPECT_EQ(TheMap().at(first).Trigger, nullptr);
  EXPECT_EQ(TheMap().at(second).Trigger, trigger);
  EXPECT_EQ(trigger->attach_count(), 1);
  EXPECT_FALSE(Global(kAction1Global));

  EXPECT_TRUE(trigger->Spring(TriggerEventType::kAttacked, nullptr, second));
  EXPECT_EQ(TheMap().at(second).Trigger, nullptr);
  EXPECT_TRUE(Global(kAction1Global));
  EXPECT_EQ(TriggerCount(), 0);
}

// The object that sets a semi-persistent trigger off is let go of even while
// the trigger waits for its other attachments.
TEST_F(TriggerTest, ASemiPersistentTriggerLetsGoOfTheObject) {
  type_->persistence = TriggerType::Persistence::kSemiPersistent;
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  auto* const unit = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_USSR);
  ASSERT_NE(unit, nullptr);
  ASSERT_TRUE(unit->Attach_Trigger(trigger));
  trigger->AddAttachment();

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAttacked, unit));

  EXPECT_EQ(unit->Trigger, nullptr);
  EXPECT_EQ(trigger->attach_count(), 1);
}

// A forced spring has no cell of its own, so the trigger lets go of the cell
// it was placed in.
TEST_F(TriggerTest, AForcedTriggerActsAtItsOwnCell) {
  type_->persistence = TriggerType::Persistence::kSemiPersistent;
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  constexpr Cell cell = Cell::FromXY(10, 10);
  TheMap().at(cell).Trigger = trigger;
  trigger->AddAttachment();
  trigger->AddAttachment();
  trigger->set_cell(cell);

  EXPECT_FALSE(trigger->Spring(TriggerEventType::kAny, nullptr, Cell{}, true));

  EXPECT_EQ(TheMap().at(cell).Trigger, nullptr);
  EXPECT_EQ(trigger->cell(), cell);
}

TEST_F(TriggerTest, AttachmentsAreCountedBothWays) {
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  trigger->AddAttachment();
  trigger->AddAttachment();
  trigger->RemoveAttachment();
  EXPECT_EQ(trigger->attach_count(), 1);
  EXPECT_EQ(trigger->cell(), Cell{});
}

// In a running game an "allow win" trigger holds its house's win back until it
// goes away, and its going starts the pause before the win.
TEST_F(TriggerTest, DestroyingAnAllowWinTriggerReleasesItsHousesWin) {
  type_->action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  TheGameState().active() = true;
  house_->Blockage = 2;

  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));
  EXPECT_EQ(house_->Blockage, 1);
  EXPECT_EQ(house_->BorrowedTime.Remaining(), int64_t{kTicksPerSecond} * 4);

  // The count does not go below zero.
  house_->Blockage = 0;
  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));
  EXPECT_EQ(house_->Blockage, 0);
}

TEST_F(TriggerTest, DestroyingATriggerOutsideAGameLeavesTheHouseAlone) {
  type_->action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  house_->Blockage = 1;

  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));

  EXPECT_EQ(house_->Blockage, 1);
  EXPECT_TRUE(house_->BorrowedTime.IsFinished());
}

TEST_F(TriggerTest, OnlyAnAllowWinTriggerOfAHouseReleasesAWin) {
  TheGameState().active() = true;
  house_->Blockage = 1;
  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));
  type_->action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  type_->house = HOUSE_ENGLAND;
  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));
  type_->house = HOUSE_NONE;
  base::DeletePooled(base::NewPooled<TriggerInstance>(type_));

  EXPECT_EQ(house_->Blockage, 1);
  EXPECT_TRUE(house_->BorrowedTime.IsFinished());
}

// Clearing the scenario frees the triggers without running their destructors.
TEST_F(TriggerTest, FreeAllLeavesTheHousesWinAlone) {
  type_->action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  TheGameState().active() = true;
  house_->Blockage = 1;
  base::NewPooled<TriggerInstance>(type_);

  TriggerInstance::FreeAll();

  EXPECT_EQ(TriggerCount(), 0);
  EXPECT_EQ(house_->Blockage, 1);
}

TEST_F(TriggerTest, ATriggerIsATargetAndNamedForItsType) {
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);

  EXPECT_EQ(trigger->AsTarget().kind(), RTTI_TRIGGER);
  EXPECT_EQ(trigger->AsTarget().AsTrigger(), trigger);
  EXPECT_STREQ(trigger->Name(), "alrm");
  EXPECT_EQ(trigger->type(), type_);
}

TEST_F(TriggerTest, FindOrMakeTriggerMakesOneTriggerPerType) {
  EXPECT_EQ(FindOrMakeTrigger(nullptr), nullptr);
  auto* const other = base::NewPooled<TriggerType>();
  base::NewPooled<TriggerInstance>(other);

  TriggerInstance* const made = FindOrMakeTrigger(type_);

  ASSERT_NE(made, nullptr);
  EXPECT_EQ(made->type(), type_);
  EXPECT_EQ(FindOrMakeTrigger(type_), made);
  EXPECT_EQ(TriggerCount(), 2);
}

TEST_F(TriggerTest, FindOrMakeTriggerReturnsNullWhenTheHeapIsFull) {
  TheObjectHeaps().trigger().Reset(0);
  EXPECT_EQ(FindOrMakeTrigger(type_), nullptr);
}

// A saved game holds the trigger heap as each trigger's slot and contents;
// loading constructs each trigger in its old slot.
TEST_F(TriggerTest, ASavedHeapLoadsEveryTriggerIntoItsOldSlot) {
  auto* const gap = base::NewPooled<TriggerInstance>(type_);
  auto* const trigger = base::NewPooled<TriggerInstance>(type_);
  base::DeletePooled(gap);
  trigger->AddAttachment();
  trigger->set_cell(Cell::FromXY(10, 10));
  std::vector<std::byte> saved;
  {
    VectorSink sink(saved);
    ArchiveWriter writer(sink);
    ASSERT_TRUE(TheObjectHeaps().trigger().Save(writer));
  }
  TriggerInstance::FreeAll();

  SpanSource source{std::span<const std::byte>(saved)};
  ArchiveReader reader(source);
  ASSERT_TRUE(TheObjectHeaps().trigger().Load(reader)) << reader.error();

  ASSERT_EQ(TriggerCount(), 1);
  TriggerInstance* const loaded = TheObjectHeaps().trigger().ActiveAt(0);
  EXPECT_EQ(loaded, trigger);
  EXPECT_EQ(loaded->type(), type_);
  EXPECT_EQ(loaded->attach_count(), 1);
  EXPECT_EQ(loaded->cell(), Cell::FromXY(10, 10));
  EXPECT_EQ(loaded->AsTarget().AsTrigger(), trigger);
}

}  // namespace

}  // namespace ra
