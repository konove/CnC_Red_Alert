// File: DebugSource, what a game tells the debug overlay about itself.

#ifndef CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_SOURCE_H_
#define CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_SOURCE_H_

#include <string>
#include <vector>

namespace engine::window {

// One line of the overlay: what it is and what it is now.
struct DebugField {
  std::string name;
  std::string value;
};

// A titled group of lines, which the overlay can fold away. The title is also
// what it recognizes the group by from one frame to the next, so it must not
// change with the state it shows, nor repeat within a report.
struct DebugSection {
  std::string title;
  std::vector<DebugField> fields;
};

// The state a game shows in the debug overlay. The game makes one and hands
// it to Display::set_debug_source(); the overlay does the drawing, so that
// games need no ImGui and a test can read the report as text.
//
// Example:
//   class HouseDebug final : public engine::window::DebugSource {
//    public:
//     std::vector<engine::window::DebugSection> Report() override {
//       return {{.title = "House",
//                .fields = {{"Credits", absl::StrCat(Player().Credits)}}}};
//     }
//   };
//   display.set_debug_source(std::make_unique<HouseDebug>());
class DebugSource {
 public:
  DebugSource() = default;
  virtual ~DebugSource();

  DebugSource(const DebugSource&) = delete;
  DebugSource& operator=(const DebugSource&) = delete;
  DebugSource(DebugSource&&) = delete;
  DebugSource& operator=(DebugSource&&) = delete;

  // Returns what to show, from the top. Called for every frame presented,
  // wherever the game presents one: in menus, while a scenario loads and
  // during movies too. It must not change the game, draw or pump events.
  virtual std::vector<DebugSection> Report() = 0;
};

}  // namespace engine::window

#endif  // CNC_RED_ALERT_ENGINE_WINDOW_DEBUG_SOURCE_H_
