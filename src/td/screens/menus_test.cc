// Tests for keyboard navigation in the scenario editor's menus.

#include "td/screens/menus.h"

#include "engine/window/keyboard.h"
#include "engine/window/scripted_player.h"
#include "gtest/gtest.h"
#include "td/startup/ui_test_util.h"

namespace td {
namespace {

using EditorMenuTest = UiFixture;

TEST_F(EditorMenuTest, AiMenuStartsAtTheTopAndKeepsTheParentChoice) {
  constexpr const char* kMain[] = {"New", "Load",    "Save", "Size",
                                   "Add", "Options", "AI",   "Play"};
  constexpr const char* kAi[] = {"Pre-Build a Base", "Import Triggers",
                                 "Edit Triggers", "Import Teams", "Edit Teams"};
  MenuConfig main;
  MenuConfig ai;
  player()
      .At(1)
      .MoveTo(400, 150)
      .Key(engine::window::KN_END)
      .Key(engine::window::KN_UP)
      .Key(engine::window::KN_RETURN)
      .At(30)
      .Key(engine::window::KN_DOWN)
      .Key(engine::window::KN_DOWN)
      .Key(engine::window::KN_DOWN)
      .Key(engine::window::KN_DOWN)
      .Key(engine::window::KN_RETURN)
      .At(60)
      .Key(engine::window::KN_RETURN);

  EXPECT_EQ(Do_Menu(main, kMain, true), 6);
  EXPECT_EQ(Do_Menu(ai, kAi, true), 4);
  EXPECT_EQ(Do_Menu(main, kMain, true), 6);
  EXPECT_TRUE(player().finished());
}

TEST_F(EditorMenuTest, StationaryPointerDoesNotUndoAnArrowPress) {
  constexpr const char* kItems[] = {"First item", "Second item", "Third item"};
  MenuConfig menu;
  // With the fixture's 10-pixel font, the second row spans y = 169..178.
  player()
      .At(1)
      .MoveTo(160, 173)
      .At(3)
      .Key(engine::window::KN_DOWN)
      .At(6)
      .Key(engine::window::KN_RETURN);

  EXPECT_EQ(Do_Menu(menu, kItems, true), 2);
}

}  // namespace
}  // namespace td
