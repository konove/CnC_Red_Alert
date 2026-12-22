// Tests for the scenario life cycle in a real Game on a headless screen,
// with no game data.

#include "ra/ai/scenario.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "base/pooled.h"
#include "base/strings/safe_string.h"
#include "engine/file/game_file.h"
#include "engine/file/ini_file.h"
#include "engine/window/keyboard.h"
#include "game/core/game_clock.h"
#include "game/sim/enums.h"
#include "gtest/gtest.h"
#include "ra/ai/trigger.h"
#include "ra/ai/trigger_action.h"
#include "ra/ai/trigger_event.h"
#include "ra/ai/trigger_type.h"
#include "ra/assets/theme.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/core/object_heaps.h"
#include "ra/data/ini_types.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/map/world.h"
#include "ra/net/session.h"
#include "ra/objects/house.h"
#include "ra/objects/unit.h"
#include "ra/startup/game_state.h"
#include "ra/startup/ui_test_util.h"

namespace ra {
namespace {

using engine::window::KN_ESC;
using engine::window::KN_RETURN;

using ScenarioTest = UiFixture;

// Advances the game clock by `frames`.
void AdvanceFrames(const int64_t frames) {
  game::TheGameClock().set_frame(game::CurrentFrame() + frames);
}

TEST_F(ScenarioTest, AnUnreadableScenarioLeavesScenarioInitAsItWas) {
  EXPECT_FALSE(ReadScenarioIni("MISSING.INI"));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

TEST_F(ScenarioTest, AFailedReadLeavesScenarioInitAsItWas) {
  char name[] = "MISSING.INI";

  EXPECT_FALSE(LoadScenario(name));

  EXPECT_EQ(TheWorld().scenario_init(), 0);
}

TEST_F(ScenarioTest, AFileNameSetsTheScenarioNumber) {
  TheScenario().SetScenarioName("SCG05EA.INI");

  EXPECT_EQ(TheScenario().file_name(), "SCG05EA.INI");
  EXPECT_EQ(TheScenario().number(), 5);
}

TEST_F(ScenarioTest, AFileNameFrom100UpCarriesItsNumberInBase36) {
  // 'D' is 3 and 'A' 10: 3 * 36 + 10.
  TheScenario().SetScenarioName("SCGDAEA.INI");
  EXPECT_EQ(TheScenario().number(), 118);

  TheScenario().SetScenarioName("SCGdaEA.INI");
  EXPECT_EQ(TheScenario().number(), 118);
}

TEST_F(ScenarioTest, AFileNameTooShortForANumberReadsWhatThereIs) {
  TheScenario().SetScenarioName("SCG7");
  EXPECT_EQ(TheScenario().number(), 7);

  TheScenario().SetScenarioName("");
  EXPECT_EQ(TheScenario().number(), 0);
}

TEST_F(ScenarioTest, TheNameIsBuiltFromSideNumberDirectionAndVariant) {
  TheScenario().SetScenarioName(5, SCEN_PLAYER_USSR, game::SCEN_DIR_EAST,
                                SCEN_VAR_B);
  EXPECT_EQ(TheScenario().file_name(), "SCU05EB.INI");
  EXPECT_EQ(TheScenario().number(), 5);

  TheScenario().SetScenarioName(12, SCEN_PLAYER_GREECE, game::SCEN_DIR_WEST,
                                SCEN_VAR_D);
  EXPECT_EQ(TheScenario().file_name(), "SCG12WD.INI");

  TheScenario().SetScenarioName(1, SCEN_PLAYER_SPAIN, game::SCEN_DIR_EAST,
                                SCEN_VAR_A);
  EXPECT_EQ(TheScenario().file_name(), "SCS01EA.INI");

  TheScenario().SetScenarioName(1, SCEN_PLAYER_JP, game::SCEN_DIR_EAST,
                                SCEN_VAR_C);
  EXPECT_EQ(TheScenario().file_name(), "SCJ01EC.INI");
}

TEST_F(ScenarioTest, EveryMultiplayerKindUsesTheMultiplayerPrefix) {
  for (const ScenarioPlayerType player :
       {SCEN_PLAYER_NONE, SCEN_PLAYER_2PLAYER, SCEN_PLAYER_MPLAYER}) {
    TheScenario().SetScenarioName(3, player, game::SCEN_DIR_EAST, SCEN_VAR_A);
    EXPECT_EQ(TheScenario().file_name(), "SCM03EA.INI");
  }
}

TEST_F(ScenarioTest, TheLosingVariantIsLetteredL) {
  TheScenario().SetScenarioName(5, SCEN_PLAYER_USSR, game::SCEN_DIR_EAST,
                                SCEN_VAR_LOSE);

  EXPECT_EQ(TheScenario().file_name(), "SCU05EL.INI");
}

TEST_F(ScenarioTest, ANumberFrom100UpIsWrittenInBase36AndReadBack) {
  TheScenario().SetScenarioName(118, SCEN_PLAYER_GREECE, game::SCEN_DIR_EAST,
                                SCEN_VAR_A);
  EXPECT_EQ(TheScenario().file_name(), "SCGDAEA.INI");

  TheScenario().SetScenarioName(TheScenario().file_name());
  EXPECT_EQ(TheScenario().number(), 118);

  // A low digit below 10 is written as a digit.
  TheScenario().SetScenarioName(109, SCEN_PLAYER_GREECE, game::SCEN_DIR_EAST,
                                SCEN_VAR_A);
  EXPECT_EQ(TheScenario().file_name(), "SCGD1EA.INI");
}

TEST_F(ScenarioTest, NoDirectionPicksEastOrWest) {
  TheScenario().SetScenarioName(5, SCEN_PLAYER_USSR, game::SCEN_DIR_NONE,
                                SCEN_VAR_A);

  const std::string name(TheScenario().file_name());
  EXPECT_TRUE(name == "SCU05EA.INI" || name == "SCU05WA.INI") << name;
}

TEST_F(ScenarioTest, NoVariantPicksOneOfTheMapsThatExist) {
  WriteGameFile("SCU05EA.INI", "");
  WriteGameFile("SCU05EB.INI", "");
  // C is missing, so D is never counted.
  WriteGameFile("SCU05ED.INI", "");

  for (int i = 0; i < 20; i++) {
    TheScenario().SetScenarioName(5, SCEN_PLAYER_USSR, game::SCEN_DIR_EAST);
    const std::string name(TheScenario().file_name());
    EXPECT_TRUE(name == "SCU05EA.INI" || name == "SCU05EB.INI") << name;
  }
}

TEST_F(ScenarioTest, VariantLookupUsesTheBase36FileName) {
  WriteGameFile("SCGCSEA.INI", "");

  TheScenario().SetScenarioName(100, SCEN_PLAYER_GREECE, game::SCEN_DIR_EAST);

  EXPECT_EQ(TheScenario().file_name(), "SCGCSEA.INI");
}

TEST_F(ScenarioTest, NoVariantAndNoMapGivesTheErrorLetterX) {
  TheScenario().SetScenarioName(5, SCEN_PLAYER_USSR, game::SCEN_DIR_EAST);

  EXPECT_EQ(TheScenario().file_name(), "SCU05EX.INI");
}

TEST_F(ScenarioTest, AdvancingKeepsTheVariantUnlessOneIsGiven) {
  TheScenario().SetScenarioName("SCG05EB.INI");

  TheScenario().AdvanceToNextScenario();
  EXPECT_EQ(TheScenario().file_name(), "SCG06EB.INI");
  EXPECT_EQ(TheScenario().number(), 6);

  TheScenario().AdvanceToNextScenario(SCEN_VAR_C);
  EXPECT_EQ(TheScenario().file_name(), "SCG07EC.INI");
  EXPECT_EQ(TheScenario().number(), 7);
}

TEST_F(ScenarioTest, AdvancingPast99KeepsTheNumberAndNameInSync) {
  TheScenario().SetScenarioName("SCG99EA.INI");

  TheScenario().AdvanceToNextScenario(SCEN_VAR_B);

  EXPECT_EQ(TheScenario().file_name(), "SCGCSEB.INI");
  EXPECT_EQ(TheScenario().number(), 100);
}

TEST_F(ScenarioTest, ChangingTheVariantKeepsTheNumber) {
  TheScenario().SetScenarioName("SCG10EA.INI");

  TheScenario().SetScenarioVariant(SCEN_VAR_B);

  EXPECT_EQ(TheScenario().file_name(), "SCG10EB.INI");
  EXPECT_EQ(TheScenario().number(), 10);
}

TEST_F(ScenarioTest, AScenarioNameSplitsIntoItsParts) {
  const auto [scenario, player, dir, var] = ParseScenarioName("SCU05WB.INI");

  EXPECT_EQ(scenario, 5);
  EXPECT_EQ(player, SCEN_PLAYER_USSR);
  EXPECT_EQ(dir, game::SCEN_DIR_WEST);
  EXPECT_EQ(var, SCEN_VAR_B);
}

TEST_F(ScenarioTest, ASpanishOrUnknownSideIsReadAsSuch) {
  EXPECT_EQ(ParseScenarioName("SCS01EA.INI").player, SCEN_PLAYER_SPAIN);
  EXPECT_EQ(ParseScenarioName("SCG01EA.INI").player, SCEN_PLAYER_GREECE);
  // Anything else reads as the Allies.
  EXPECT_EQ(ParseScenarioName("SCM01EA.INI").player, SCEN_PLAYER_GREECE);
  EXPECT_EQ(ParseScenarioName("SCG01EA.INI").dir, game::SCEN_DIR_EAST);
}

TEST_F(ScenarioTest, AParsedNameFrom100UpReadsBase36) {
  EXPECT_EQ(ParseScenarioName("SCGDAEA.INI").scenario, 118);
}

TEST_F(ScenarioTest, ANameTooShortToParseGivesTheDefaults) {
  const auto [scenario, player, dir, var] = ParseScenarioName("SCG01E");

  EXPECT_EQ(scenario, 0);
  EXPECT_EQ(player, SCEN_PLAYER_NONE);
  EXPECT_EQ(dir, game::SCEN_DIR_NONE);
  EXPECT_EQ(var, SCEN_VAR_NONE);
}

TEST_F(ScenarioTest, AGlobalOutOfRangeIsNeitherSetNorRead) {
  EXPECT_FALSE(TheScenario().SetGlobal(-1, true));
  EXPECT_FALSE(TheScenario().SetGlobal(30, true));

  EXPECT_FALSE(TheScenario().global_changed());
}

TEST_F(ScenarioTest, SettingAGlobalReturnsItsPreviousValue) {
  EXPECT_FALSE(TheScenario().SetGlobal(4, true));
  EXPECT_TRUE(TheScenario().global(4));
  EXPECT_TRUE(TheScenario().global_changed());

  TheScenario().set_global_changed(false);
  EXPECT_TRUE(TheScenario().SetGlobal(4, true));
  // Setting it to what it was is no change.
  EXPECT_FALSE(TheScenario().global_changed());

  EXPECT_TRUE(TheScenario().SetGlobal(4, false));
  EXPECT_FALSE(TheScenario().global(4));
}

TEST_F(ScenarioTest, TheGrayFadeTurnsBackToColorAndStops) {
  TheScenario().StartGrayFade();
  TheScenario().UpdateGrayFade();
  EXPECT_FALSE(TheScenario().fading_to_color());

  AdvanceFrames(kGrayFadeTime);
  TheScenario().UpdateGrayFade();
  EXPECT_TRUE(TheScenario().fading_to_color());

  AdvanceFrames(kGrayFadeTime);
  TheScenario().UpdateGrayFade();
  EXPECT_FALSE(TheScenario().fading_to_color());
}

TEST_F(ScenarioTest, TheColorFadeCanStartOnItsOwn) {
  TheScenario().StartColorFade();
  EXPECT_TRUE(TheScenario().fading_to_color());

  TheScenario().UpdateGrayFade();
  EXPECT_TRUE(TheScenario().fading_to_color());

  AdvanceFrames(kGrayFadeTime);
  TheScenario().UpdateGrayFade();
  EXPECT_FALSE(TheScenario().fading_to_color());
}

TEST_F(ScenarioTest, ClearingTheScenarioResetsWhatTheLastOneSet) {
  TheScenario().set_intro_movie(VQ_ALLYEND);
  TheScenario().set_skips_score(true);
  TheScenario().set_carryover_cap(500);
  TheScenario().set_base_percent(50);
  TheScenario().set_action_theme(Theme::kMap);
  TheScenario().set_waypoint(3, Cell::FromXY(10, 10));
  TheScenario().SetGlobal(2, true);
  TheScenario().set_local_proposes_draw(true);
  TheScenario().mutable_mission_timer().Set(100);
  TheScenario().mutable_mission_timer().Start();

  ClearScenario();

  EXPECT_EQ(TheScenario().intro_movie(), VQ_NONE);
  EXPECT_FALSE(TheScenario().skips_score());
  EXPECT_EQ(TheScenario().carryover_cap(), 0);
  EXPECT_EQ(TheScenario().base_percent(), 0);
  EXPECT_EQ(TheScenario().action_theme(), Theme::kNone);
  EXPECT_EQ(TheScenario().waypoint(3), Cell::None());
  EXPECT_FALSE(TheScenario().global(2));
  EXPECT_FALSE(TheScenario().local_proposes_draw());
  EXPECT_EQ(TheScenario().mission_timer().Remaining(), 0);
  EXPECT_FALSE(TheScenario().mission_timer().IsRunning());
}

TEST_F(ScenarioTest, ResettingTheBookmarksPointsEveryOneAtTheCell) {
  TheScenario().set_bookmark(2, Cell::FromXY(1, 1));

  TheScenario().ResetBookmarks(Cell::FromXY(30, 40));

  for (int view = 0; view < Scenario::kBookmarkCount; view++) {
    EXPECT_EQ(TheScenario().bookmark(view), Cell::FromXY(30, 40)) << view;
  }
}

TEST_F(ScenarioTest, TheSettersAndGettersHoldWhatIsSet) {
  TheScenario().set_difficulty(DifficultyLevel::kHard);
  TheScenario().set_computer_difficulty(DifficultyLevel::kEasy);
  TheScenario().set_number(9);
  TheScenario().set_theater(THEATER_SNOW);
  TheScenario().set_carryover_credits(1200);
  TheScenario().set_bridge_changed(true);
  TheScenario().set_other_proposes_draw(true);
  TheScenario().mutable_auto_sonar_timer().Set(77);

  EXPECT_EQ(TheScenario().difficulty(), DifficultyLevel::kHard);
  EXPECT_EQ(TheScenario().computer_difficulty(), DifficultyLevel::kEasy);
  EXPECT_EQ(TheScenario().number(), 9);
  EXPECT_EQ(TheScenario().theater(), THEATER_SNOW);
  EXPECT_EQ(TheScenario().carryover_credits(), 1200);
  EXPECT_TRUE(TheScenario().bridge_changed());
  EXPECT_TRUE(TheScenario().other_proposes_draw());
  EXPECT_EQ(TheScenario().auto_sonar_timer().Remaining(), 77);
}

TEST_F(ScenarioTest, ClearingTheScenarioRestartsItsClocks) {
  TheScenario().set_carryover_timer(50);
  AdvanceFrames(10);

  ClearScenario();

  EXPECT_EQ(TheScenario().elapsed_time().Elapsed(), 0);
  EXPECT_EQ(TheScenario().shroud_timer().Remaining(), 0);
  // The carried-over timer survives: the next scenario may inherit it.
  EXPECT_EQ(TheScenario().carryover_timer(), 50);
}

TEST_F(ScenarioTest, RebuildingAfterALoadCountsTheBridgesAgain) {
  TheScenario().set_bridge_count(5);

  RebuildAfterLoad(/*is_multiplayer=*/false);
  EXPECT_EQ(TheScenario().bridge_count(), 0);

  TheScenario().set_bridge_count(5);
  RebuildAfterLoad(/*is_multiplayer=*/true);
  EXPECT_EQ(TheScenario().bridge_count(), 0);
}

}  // namespace
}  // namespace ra
namespace ra {
namespace {
// A Game with the object types, the Soviet house as the player, and a
// scenario file name that skips the CD check: a downloaded scenario's. There
// is no drive to find a CD in, so the check would ask for one forever.
class ScenarioWorldTest : public UiFixture {
 protected:
  ScenarioWorldTest() {
    InitAircraftTypes();
    InitInfantryTypes();
    InitBuildingTypes();
    InitTemplateTypes();
    InitVesselTypes();
    TheObjectHeaps().house().Reset(2);
    TheObjectHeaps().trigger_type().Reset(4);
    TheObjectHeaps().trigger().Reset(4);
    TheObjectHeaps().infantry().Reset(4);
    TheObjectHeaps().building().Reset(2);
    TheObjectHeaps().vessel().Reset(2);
    ussr_ = base::NewPooled<HouseClass>(HOUSE_USSR);
    ThePlayer() = ussr_;
    TheScenario().set_file_name("download.tmp");
    SetText(TXT_YES, "YES");
    SetText(TXT_NO, "NO");
  }

  // Runs DeriveScenarioState() as the scenario editor does, which leaves the
  // sidebar alone: it needs the display, which needs game data.
  static void DeriveInTheEditor() {
    TheDebugState().set_map_editor_active(true);
    DeriveScenarioState();
    TheDebugState().set_map_editor_active(false);
  }

  // A trigger type of the Soviet house that springs on any event.
  static TriggerType& MakeTriggerType() {
    auto* type = base::NewPooled<TriggerType>();
    EXPECT_NE(type, nullptr);
    type->house = HOUSE_USSR;
    type->event1.set_type(TriggerEventType::kAny);
    type->action1 = MakeTriggerAction({.type = TriggerActionType::kNone});
    type->action2 = MakeTriggerAction({.type = TriggerActionType::kNone});
    return *type;
  }

  HouseClass* ussr_ = nullptr;
};
// The border the fixture's map leaves around its playable area.
constexpr Cell kBorderCell = Cell::FromXY(0, 50);
constexpr Cell kInsideCell = Cell::FromXY(40, 50);

TEST_F(ScenarioWorldTest, DerivingRevealsTheRingAroundTheMap) {
  DeriveInTheEditor();

  EXPECT_TRUE(TheMap().at(kBorderCell).IsVisible);
  EXPECT_TRUE(TheMap().at(kBorderCell).IsMapped);
  EXPECT_FALSE(TheMap().at(kInsideCell).IsMapped);
}

TEST_F(ScenarioWorldTest, DerivingFilesEachTriggerWhereItsEventsAttach) {
  MakeTriggerType();

  DeriveInTheEditor();

  EXPECT_EQ(TheWorld().map_triggers().size(), 1U);
  EXPECT_EQ(TheWorld().logic_triggers().size(), 1U);
  EXPECT_EQ(TheWorld().house_triggers().at(HOUSE_USSR).size(), 1U);
  EXPECT_EQ(TheObjectHeaps().trigger().Count(), 1);
}

TEST_F(ScenarioWorldTest, MissingHousesLeaveOtherTriggerAttachmentsIntact) {
  for (const HousesType house : {HOUSE_NONE, HOUSE_ENGLAND}) {
    TriggerType& type = MakeTriggerType();
    type.house = house;
    type.action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  }

  DeriveInTheEditor();

  EXPECT_EQ(TheWorld().map_triggers().size(), 2U);
  EXPECT_EQ(TheWorld().logic_triggers(), TheWorld().map_triggers());
  EXPECT_TRUE(TheWorld().house_triggers().at(HOUSE_ENGLAND).empty());
  EXPECT_TRUE(TheWorld().house_triggers().at(HOUSE_USSR).empty());
  EXPECT_EQ(ussr_->Blockage, 0);
}

TEST_F(ScenarioWorldTest, AFullHeapSkipsOnlyTriggersThatNeedANewInstance) {
  TheObjectHeaps().trigger().Reset(1);
  TriggerType& skipped = MakeTriggerType();
  skipped.action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  auto* const existing = FindOrMakeTrigger(&MakeTriggerType());
  ASSERT_NE(existing, nullptr);

  DeriveInTheEditor();

  ASSERT_EQ(TheWorld().map_triggers().size(), 1U);
  EXPECT_EQ(TheWorld().map_triggers().front(), existing);
  EXPECT_EQ(TheWorld().logic_triggers(), TheWorld().map_triggers());
  EXPECT_EQ(TheWorld().house_triggers().at(HOUSE_USSR),
            TheWorld().map_triggers());
  EXPECT_EQ(ussr_->Blockage, 0);
}

TEST_F(ScenarioWorldTest, AnAllowWinActionHoldsTheHousesWinBack) {
  TriggerType& first = MakeTriggerType();
  first.action1 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  // The second action counts when the trigger runs both.
  TriggerType& second = MakeTriggerType();
  second.action_control = MultiStyle::kAnd;
  second.action2 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});
  // A trigger that runs only its first action does not.
  TriggerType& only = MakeTriggerType();
  only.action_control = MultiStyle::kOnly;
  only.action2 = MakeTriggerAction({.type = TriggerActionType::kAllowWin});

  DeriveInTheEditor();

  EXPECT_EQ(ussr_->Blockage, 2);
}

TEST_F(ScenarioWorldTest, FillingTheSilosMovesTheMoneyIntoThem) {
  TheScenario().set_fills_silos(true);
  ussr_->Capacity = 1000;
  ussr_->Tiberium = 200;
  ussr_->Credits = 5000;

  DeriveInTheEditor();

  EXPECT_EQ(ussr_->Tiberium, 1000);
  EXPECT_EQ(ussr_->Credits, 4200);
}

TEST_F(ScenarioWorldTest, TheSilosStayAsTheyAreUnlessAsked) {
  ussr_->Capacity = 1000;
  ussr_->Credits = 5000;

  DeriveInTheEditor();

  EXPECT_EQ(ussr_->Tiberium, 0);
  EXPECT_EQ(ussr_->Credits, 5000);
}

TEST_F(ScenarioWorldTest, AnInheritingScenarioRecreatesTheCarriedObjects) {
  auto* unit = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_USSR);
  ASSERT_NE(unit, nullptr);
  unit->Coord = kInsideCell.Center();
  unit->Strength = 37;
  TheWorld().carryover().emplace_back(*unit);
  base::DeletePooled(unit);
  TheScenario().set_inherits_objects(true);
  // As LoadScenario() runs it, in a running game.
  TheGameState().active() = true;
  TheWorld().scenario_init() = 1;

  DeriveInTheEditor();

  EXPECT_EQ(TheObjectHeaps().unit().Count(), 1);
}

TEST_F(ScenarioWorldTest, AScenarioThatDoesNotInheritLeavesTheCarryover) {
  auto* unit = base::NewPooled<UnitClass>(UNIT_JEEP, HOUSE_USSR);
  ASSERT_NE(unit, nullptr);
  unit->Strength = 37;
  TheWorld().carryover().emplace_back(*unit);
  base::DeletePooled(unit);

  DeriveInTheEditor();

  EXPECT_EQ(TheObjectHeaps().unit().Count(), 0);
}

// Loads into `ini` what WriteScenarioIni() wrote to `file_name`. (IniFile
// cannot be moved, so it is not returned.)
void LoadWritten(const std::string_view file_name, engine::file::IniFile& ini) {
  const auto file = OpenGameFile(file_name);
  ASSERT_NE(file, nullptr);
  ini.Load(*file);
}

TEST_F(ScenarioWorldTest, WritingTheScenarioWritesItsBasicSection) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "only the scenario editor's builds write scenarios";
  }
  TheScenario().set_title("Written");
  TheScenario().set_intro_movie(VQ_ALLYEND);
  TheScenario().set_action_theme(Theme::kBigf);
  TheScenario().set_carryover_fraction(Fixed(1, 2));
  TheScenario().set_carryover_cap(5000);
  TheScenario().set_carries_over(true);
  TheScenario().set_inherits_objects(true);
  TheScenario().set_inherits_timer(true);
  TheScenario().set_evacuates_civilians(true);
  TheScenario().set_is_last_mission(true);
  TheScenario().set_no_spy_plane(true);
  TheScenario().set_skips_score(true);
  TheScenario().set_is_one_time_only(true);
  TheScenario().set_skips_map_selection(true);
  TheScenario().set_fills_silos(true);
  TheScenario().set_trucks_drop_crates(true);
  TheScenario().set_base_percent(40);
  TheScenario().set_briefing_text("Hold the bridge.");

  WriteScenarioIni(GameFilePath("OUT.INI").string());

  engine::file::IniFile ini;
  LoadWritten("OUT.INI", ini);
  EXPECT_EQ(ini.GetString("Basic", "Name", ""), "Written");
  EXPECT_EQ(GetVQType(ini, "Basic", "Intro", VQ_NONE), VQ_ALLYEND);
  EXPECT_EQ(GetHousesType(ini, "Basic", "Player", HOUSE_NONE), HOUSE_USSR);
  EXPECT_EQ(GetTheme(ini, "Basic", "Theme", Theme::kNone), Theme::kBigf);
  EXPECT_EQ(ini.GetFixed("Basic", "CarryOverMoney", Fixed(0)), Fixed(1, 2));
  // The cap is written in hundreds; see the TODO in ReadScenarioIni().
  EXPECT_EQ(ini.GetInt("Basic", "CarryOverCap", 0), 50);
  EXPECT_EQ(ini.GetInt("Basic", "NewINIFormat", 0), 3);
  EXPECT_EQ(ini.GetInt("Basic", "Percent", 0), 40);
  for (const char* entry :
       {"ToCarryOver", "ToInherit", "TimerInherit", "CivEvac", "EndOfGame",
        "NoSpyPlane", "SkipScore", "OneTimeOnly", "SkipMapSelect", "Official",
        "FillSilos", "TruckCrate"}) {
    EXPECT_TRUE(ini.GetBool("Basic", entry, false)) << entry;
  }
  EXPECT_EQ(ini.GetTextBlock("Briefing"), "Hold the bridge.");
}

TEST_F(ScenarioWorldTest, WritingTheScenarioKeepsTheOtherSections) {
  if constexpr (!config::kCheatKeysEnabled) {
    GTEST_SKIP() << "only the scenario editor's builds write scenarios";
  }
  WriteGameFile("OUT.INI", "[Basic]\nStale=1\n[Notes]\nKept=yes\n");

  WriteScenarioIni(GameFilePath("OUT.INI").string());

  engine::file::IniFile ini;
  LoadWritten("OUT.INI", ini);
  EXPECT_TRUE(ini.GetBool("Notes", "Kept", false));
  EXPECT_EQ(ini.GetInt("Basic", "Stale", 0), 0);
  // Without a briefing there is no [Briefing] section.
  EXPECT_FALSE(ini.HasSection("Briefing"));
}

TEST_F(ScenarioWorldTest, AMultiplayerDrawEndsTheGame) {
  TheSession().Type = GAME_SKIRMISH;
  base::SafeCopy(TheSession().GameName, "match");
  // A recording being played back is not scored.
  TheSession().Play = true;
  TheGameState().active() = true;

  EndInDraw();

  EXPECT_FALSE(TheGameState().active());
  EXPECT_EQ(std::string_view(TheSession().GameName), "");
  EXPECT_EQ(TheSession().GamesPlayed, 0);
}

TEST_F(ScenarioWorldTest, AMultiplayerWinOrLossEndsTheGame) {
  TheSession().Type = GAME_SKIRMISH;
  TheSession().Play = true;

  TheGameState().active() = true;
  EndInVictory();
  EXPECT_FALSE(TheGameState().active());

  TheGameState().active() = true;
  EndInDefeat();
  EXPECT_FALSE(TheGameState().active());
}

TEST_F(ScenarioWorldTest, DecliningTheReplayEndsTheCampaignGame) {
  TheGameState().active() = true;
  player().At(2).Key(KN_ESC);

  EndInDefeat();

  EXPECT_TRUE(player().finished());
  EXPECT_FALSE(TheGameState().active());
}

TEST_F(ScenarioWorldTest, AcceptingTheReplayReadsTheScenarioAgain) {
  TheGameState().active() = true;
  TheScenario().set_intro_movie(VQ_ALLYEND);
  player().At(2).Key(KN_RETURN);

  EndInDefeat();

  EXPECT_TRUE(player().finished());
  EXPECT_TRUE(TheGameState().active());
  // Reading it cleared what the last read set.
  EXPECT_EQ(TheScenario().intro_movie(), VQ_NONE);
}

TEST_F(ScenarioWorldTest, AOneTimeOnlyWinReturnsToTheMenu) {
  TheGameState().active() = true;
  TheWorld().ants_enabled() = true;
  TheScenario().set_skips_score(true);
  TheScenario().set_is_one_time_only(true);

  EndInVictory();

  EXPECT_FALSE(TheGameState().active());
  EXPECT_FALSE(TheWorld().ants_enabled());
  EXPECT_EQ(TheScenario().file_name(), "download.tmp");
}

TEST_F(ScenarioWorldTest, RestartingReadsTheScenarioAgain) {
  TheScenario().set_intro_movie(VQ_ALLYEND);

  RestartMission();

  EXPECT_EQ(TheScenario().intro_movie(), VQ_NONE);
}

TEST_F(ScenarioWorldTest, TheLastMissionEndsTheCampaign) {
  TheGameState().active() = true;
  TheWorld().ants_enabled() = true;
  TheScenario().set_skips_score(true);
  TheScenario().set_is_last_mission(true);

  EndInVictory();

  EXPECT_FALSE(TheGameState().active());
  EXPECT_FALSE(TheWorld().ants_enabled());
  EXPECT_EQ(TheScenario().file_name(), "download.tmp");
}

// Where the multiplayer score screen waits for a click to go on, after it has
// typed itself out.
constexpr int kScoreScreenClickFrame = 400;

TEST_F(ScenarioWorldTest, AScoredDrawCountsTheGame) {
  TheSession().Type = GAME_SKIRMISH;
  TheGameState().active() = true;
  player().At(kScoreScreenClickFrame).Click(320, 200);

  EndInDraw();

  EXPECT_TRUE(player().finished());
  EXPECT_FALSE(TheGameState().active());
  EXPECT_EQ(TheSession().GamesPlayed, 1);
  EXPECT_EQ(TheSession().CurGame, 1);
}

TEST_F(ScenarioWorldTest, TheGameCountStopsAtTheLastScoreColumn) {
  TheSession().Type = GAME_SKIRMISH;
  TheSession().CurGame = MAX_MULTI_GAMES - 1;
  player().At(kScoreScreenClickFrame).Click(320, 200);

  EndInDraw();

  EXPECT_EQ(TheSession().CurGame, MAX_MULTI_GAMES - 1);
}

TEST_F(ScenarioWorldTest, AScenarioThatCannotBeReadDoesNotStart) {
  EXPECT_FALSE(StartScenario("download.tmp"));
}

}  // namespace
}  // namespace ra
