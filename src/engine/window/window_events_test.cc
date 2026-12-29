// Tests for WindowEvents: where each kind of SDL event goes.

#include "engine/window/window_events.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <vector>

#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "gtest/gtest.h"

namespace engine::window {
namespace {

// Records the calls WindowEvents leaves to the game.
class RecordingWindowEvents final : public WindowEvents {
 public:
  RecordingWindowEvents(KeyBuffer& keyboard, HardwareCursor& mouse)
      : WindowEvents(keyboard, mouse) {}

  std::vector<bool> focus_changes;
  int quits = 0;

 private:
  void FocusChanged(const bool in_focus) override {
    focus_changes.push_back(in_focus);
  }
  void Quit() override { ++quits; }
};

SDL_Event MakeWindowEvent(const SDL_EventType type) {
  SDL_Event event{};
  event.type = type;
  return event;
}

class WindowEventsTest : public ::testing::Test {
 protected:
  KeyBuffer keyboard_;
  HardwareCursor mouse_{48, 48};
  RecordingWindowEvents events_{keyboard_, mouse_};
};

TEST_F(WindowEventsTest, QueuesKeysInTheKeyBuffer) {
  SDL_Event event{};
  event.type = SDL_EVENT_KEY_DOWN;
  event.key.scancode = SDL_SCANCODE_A;
  event.key.down = true;
  events_.HandleEvent(event);

  EXPECT_TRUE(keyboard_.Peek());
}

TEST_F(WindowEventsTest, QueuesClicksInTheKeyBuffer) {
  SDL_Event event{};
  event.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.down = true;
  events_.HandleEvent(event);

  EXPECT_TRUE(keyboard_.Peek());
}

TEST_F(WindowEventsTest, RecordsMouseMotionOnTheCursor) {
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_MOTION;
  event.motion.x = 10;
  event.motion.y = 20;
  events_.HandleEvent(event);

  EXPECT_EQ(mouse_.x(), 10);
  EXPECT_EQ(mouse_.y(), 20);
}

TEST_F(WindowEventsTest, ReportsFocusChanges) {
  events_.HandleEvent(MakeWindowEvent(SDL_EVENT_WINDOW_FOCUS_LOST));
  events_.HandleEvent(MakeWindowEvent(SDL_EVENT_WINDOW_FOCUS_GAINED));

  EXPECT_EQ(events_.focus_changes, (std::vector<bool>{false, true}));
}

TEST_F(WindowEventsTest, ReportsTheWindowClosing) {
  SDL_Event event{};
  event.type = SDL_EVENT_QUIT;
  events_.HandleEvent(event);

  EXPECT_EQ(events_.quits, 1);
}

TEST_F(WindowEventsTest, IgnoresOtherWindowEvents) {
  events_.HandleEvent(MakeWindowEvent(SDL_EVENT_WINDOW_MOVED));

  EXPECT_TRUE(events_.focus_changes.empty());
  EXPECT_EQ(events_.quits, 0);
}

}  // namespace
}  // namespace engine::window
