// Tests for DebugState and TheDebugState().

#include "ra/debug/debug_state.h"

#include <array>

#include "base/installed.h"
#include "gtest/gtest.h"

namespace ra {

namespace {

TEST(DebugStateTest, EverySwitchStartsOff) {
  const DebugState debug_state;
  EXPECT_FALSE(debug_state.developer_mode());
  EXPECT_FALSE(debug_state.playtest());
  EXPECT_FALSE(debug_state.map_editor_active());
  EXPECT_FALSE(debug_state.unshroud());
  EXPECT_FALSE(debug_state.quiet());
  EXPECT_FALSE(debug_state.print_events());
  EXPECT_FALSE(debug_state.check_map());
  EXPECT_FALSE(debug_state.check_heaps());
  EXPECT_FALSE(debug_state.build_anything());
  EXPECT_FALSE(debug_state.show_cell_info());
  EXPECT_FALSE(debug_state.show_passability());
  EXPECT_FALSE(debug_state.motion_capture());
}

// One of DebugState's switches: how to set it and how to read it.
struct Switch {
  void (DebugState::*set)(bool);
  bool (DebugState::*get)() const;
};

constexpr std::array kSwitches = {
    Switch{&DebugState::set_developer_mode, &DebugState::developer_mode},
    Switch{&DebugState::set_playtest, &DebugState::playtest},
    Switch{&DebugState::set_map_editor_active, &DebugState::map_editor_active},
    Switch{&DebugState::set_unshroud, &DebugState::unshroud},
    Switch{&DebugState::set_quiet, &DebugState::quiet},
    Switch{&DebugState::set_print_events, &DebugState::print_events},
    Switch{&DebugState::set_check_map, &DebugState::check_map},
    Switch{&DebugState::set_check_heaps, &DebugState::check_heaps},
    Switch{&DebugState::set_build_anything, &DebugState::build_anything},
    Switch{&DebugState::set_show_cell_info, &DebugState::show_cell_info},
    Switch{&DebugState::set_show_passability, &DebugState::show_passability},
    Switch{&DebugState::set_motion_capture, &DebugState::motion_capture},
};

TEST(DebugStateTest, EachSwitchTurnsOnAndOffAlone) {
  for (const Switch& changed : kSwitches) {
    DebugState debug_state;
    (debug_state.*changed.set)(true);
    for (const Switch& other : kSwitches) {
      EXPECT_EQ((debug_state.*other.get)(), &other == &changed);
    }
    (debug_state.*changed.set)(false);
    EXPECT_FALSE((debug_state.*changed.get)());
  }
}

TEST(DebugStateTest, TheDebugStateReturnsTheInstalledDebugState) {
  DebugState debug_state;
  const base::Installed<DebugState>::Scope scope(debug_state);
  EXPECT_EQ(&TheDebugState(), &debug_state);
}

}  // namespace

}  // namespace ra
