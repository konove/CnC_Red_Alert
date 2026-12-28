// Tests for the debug overlay: that a WindowDisplay draws it over the picture,
// and which mouse events it keeps from the game.

#include "engine/window/debug_overlay.h"

#include <SDL.h>
#include <SDL_events.h>
#include <SDL_hints.h>
#include <SDL_mouse.h>
#include <SDL_pixels.h>
#include <SDL_render.h>
#include <SDL_stdinc.h>
#include <SDL_timer.h>
#include <SDL_video.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "absl/base/attributes.h"
#include "base/numeric.h"
#include "base/rect.h"
#include "engine/gfx/palette.h"
#include "engine/window/debug_source.h"
#include "engine/window/display_client.h"
#include "engine/window/display_observer.h"
#include "engine/window/sdl_util.h"
#include "engine/window/window_display.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

namespace engine::window {
namespace {

// The game's resolution and the size of the target, which shows the picture
// twice as large.
constexpr int kGameWidth = 320;
constexpr int kGameHeight = 200;
constexpr int kScale = 2;

// Reports one section and counts how often it was asked.
class FakeSource final : public DebugSource {
 public:
  explicit FakeSource(int& reports ABSL_ATTRIBUTE_LIFETIME_BOUND)
      : reports_(&reports) {}

  std::vector<DebugSection> Report() override {
    ++*reports_;
    return {{.title = "House",
             .fields = {{.name = "Credits", .value = "5000"},
                        {.name = "Power", .value = "100 / 80"}}}};
  }

 private:
  int* reports_;
};

// Keeps the types of the events the display hands the game.
class RecordingClient final : public DisplayClient {
 public:
  void HandleEvent(const SDL_Event& event) override {
    types.push_back(event.type);
  }

  std::vector<Uint32> types;
};

class CountingObserver final : public DisplayObserver {
 public:
  void OnFrameEnd() override { ++frames; }

  int frames = 0;
};

// Returns the press or release of the left button at `x`, `y` in game pixels.
SDL_Event ButtonEvent(const Uint32 type, const int x, const int y) {
  SDL_Event event{};
  event.type = type;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.state =
      type == SDL_MOUSEBUTTONDOWN ? Uint8{SDL_PRESSED} : Uint8{SDL_RELEASED};
  event.button.x = x;
  event.button.y = y;
  return event;
}

SDL_Event MotionEvent(const int x, const int y) {
  SDL_Event event{};
  event.type = SDL_MOUSEMOTION;
  event.motion.x = x;
  event.motion.y = y;
  return event;
}

SDL_Event WheelEvent(const int turns) {
  SDL_Event event{};
  event.type = SDL_MOUSEWHEEL;
  event.wheel.y = turns;
  event.wheel.preciseY = static_cast<float>(turns);
  return event;
}

// A window of SDL's dummy video driver, twice the size of the game's picture.
class DebugOverlayTest : public ::testing::Test {
 protected:
  void SetUp() override {
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    ASSERT_EQ(SDL_InitSubSystem(SDL_INIT_VIDEO), 0);
    window_.reset(SDL_CreateWindow("", 0, 0, kGameWidth * kScale,
                                   kGameHeight * kScale, 0));
    ASSERT_NE(window_, nullptr);
    renderer_.reset(
        SDL_CreateRenderer(window_.get(), -1, SDL_RENDERER_SOFTWARE));
    ASSERT_NE(renderer_, nullptr);
    SDL_RenderSetLogicalSize(renderer_.get(), kGameWidth, kGameHeight);
    SDL_RenderSetIntegerScale(renderer_.get(), SDL_TRUE);
  }

  void TearDown() override {
    renderer_.reset();
    window_.reset();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_ResetHint(SDL_HINT_VIDEODRIVER);
  }

  [[nodiscard]] SDL_Window& window() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *window_;
  }
  [[nodiscard]] SDL_Renderer& renderer() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *renderer_;
  }

  // Whether anything but black was drawn.
  [[nodiscard]] bool HasPicture() const {
    constexpr int kBytesPerRow = kGameWidth * kScale * 4;
    std::vector<uint8_t> bytes(
        base::ToSize(kBytesPerRow * kGameHeight * kScale));
    EXPECT_EQ(
        SDL_RenderReadPixels(renderer_.get(), nullptr, SDL_PIXELFORMAT_RGBX8888,
                             bytes.data(), kBytesPerRow),
        0);
    return std::ranges::any_of(bytes,
                               [](const uint8_t byte) { return byte != 0; });
  }

 private:
  SdlPtr<SDL_Window> window_;
  SdlPtr<SDL_Renderer> renderer_;
};

TEST_F(DebugOverlayTest, DrawsTheReportAndKeepsTheLogicalSize) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  EXPECT_FALSE(overlay.bounds().IsValid());

  overlay.Draw(source);

  EXPECT_EQ(reports, 1);
  EXPECT_TRUE(HasPicture());
  EXPECT_TRUE(overlay.bounds().IsValid());
  int width = 0;
  int height = 0;
  SDL_RenderGetLogicalSize(&renderer(), &width, &height);
  EXPECT_EQ(width, kGameWidth);
  EXPECT_EQ(height, kGameHeight);
}

TEST_F(DebugOverlayTest, TakesAPressOverItsWindowAndItsRelease) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = (overlay.bounds().x() + 5) / kScale;
  const int y = (overlay.bounds().y() + 5) / kScale;

  EXPECT_TRUE(overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONDOWN, x, y)));
  // Let go outside the window.
  EXPECT_TRUE(overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONUP, 319, 199)));
}

TEST_F(DebugOverlayTest, LeavesThePressesBesideItToTheGame) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = (overlay.bounds().x() + 5) / kScale;
  const int y = (overlay.bounds().y() + 5) / kScale;

  EXPECT_FALSE(overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONDOWN, 319, 199)));
  // The game gets the release of a button it saw pressed, even over the
  // overlay.
  EXPECT_FALSE(overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONUP, x, y)));
}

TEST_F(DebugOverlayTest, TakesTheWheelOnlyOverItsWindow) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = (overlay.bounds().x() + 5) / kScale;
  const int y = (overlay.bounds().y() + 5) / kScale;

  EXPECT_FALSE(overlay.HandleEvent(MotionEvent(319, 199)));
  EXPECT_FALSE(overlay.HandleEvent(WheelEvent(1)));
  EXPECT_FALSE(overlay.HandleEvent(MotionEvent(x, y)));
  EXPECT_TRUE(overlay.HandleEvent(WheelEvent(1)));
}

// Dragging the title bar moves the window, which also shows that the mouse
// arrives in the units the window is drawn in.
TEST_F(DebugOverlayTest, MovesWithTheMouseThatDragsItsTitleBar) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const base::Rect before = overlay.bounds();
  // The title bar's middle: its left end has the arrow that folds the window.
  const int x = (before.x() + (before.width() / 2)) / kScale;
  const int y = (before.y() + 8) / kScale;

  overlay.HandleEvent(MotionEvent(x, y));
  overlay.Draw(source);
  overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONDOWN, x, y));
  overlay.Draw(source);
  overlay.HandleEvent(MotionEvent(x + 20, y + 10));
  overlay.Draw(source);

  EXPECT_EQ(overlay.bounds(),
            base::Rect(before.x() + (20 * kScale), before.y() + (10 * kScale),
                       before.width(), before.height()));
}

TEST_F(DebugOverlayTest, TakesNothingWhileHidden) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = (overlay.bounds().x() + 5) / kScale;
  const int y = (overlay.bounds().y() + 5) / kScale;

  overlay.Hide();

  EXPECT_FALSE(overlay.HandleEvent(ButtonEvent(SDL_MOUSEBUTTONDOWN, x, y)));
}

TEST_F(DebugOverlayTest, ADisplayDrawsItsSourceUntilItIsTakenAway) {
  int reports = 0;
  WindowDisplay display(&window(), &renderer());
  ASSERT_TRUE(display.SetVideoMode(kGameWidth, kGameHeight));

  // SDL's own palette is white.
  display.SetPalette(engine::gfx::Palette{});
  display.EndFrame();
  EXPECT_FALSE(HasPicture());

  display.set_debug_source(std::make_unique<FakeSource>(reports));
  EXPECT_TRUE(display.redraw_pending());
  display.EndFrame();
  EXPECT_EQ(reports, 1);
  EXPECT_TRUE(HasPicture());

  display.set_debug_source(nullptr);
  EXPECT_EQ(display.debug_source(), nullptr);
  EXPECT_TRUE(display.redraw_pending());
  display.EndFrame();
  EXPECT_EQ(reports, 1);
  EXPECT_FALSE(HasPicture());
}

// Presses and releases the left button at `x`, `y` in window pixels, the way
// the system reports it: SDL turns the position into game pixels.
void PushClick(SDL_Window& window, const int x, const int y) {
  for (const Uint32 type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
    SDL_Event event = ButtonEvent(type, x, y);
    event.button.windowID = SDL_GetWindowID(&window);
    SDL_PushEvent(&event);
  }
}

TEST_F(DebugOverlayTest, ADisplayKeepsTheClicksOnTheOverlayFromTheGame) {
  int reports = 0;
  RecordingClient client;
  WindowDisplay display(&window(), &renderer(), client);
  ASSERT_TRUE(display.SetVideoMode(kGameWidth, kGameHeight));
  display.set_debug_source(std::make_unique<FakeSource>(reports));
  display.EndFrame();
  // What creating the window left in the queue.
  display.PumpEvents();
  client.types.clear();

  PushClick(window(), 100, 20);
  display.PumpEvents();
  EXPECT_THAT(client.types, ::testing::IsEmpty());

  PushClick(window(), (kGameWidth * kScale) - 5, 20);
  display.PumpEvents();
  EXPECT_THAT(client.types,
              ::testing::ElementsAre(SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP));
}

// The game may wait for input without drawing, and the overlay still has to
// follow the mouse.
TEST_F(DebugOverlayTest, ADisplayKeepsPresentingWhileItHasASource) {
  int reports = 0;
  WindowDisplay display(&window(), &renderer());
  ASSERT_TRUE(display.SetVideoMode(kGameWidth, kGameHeight));
  display.set_debug_source(std::make_unique<FakeSource>(reports));

  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (reports < 3 && std::chrono::steady_clock::now() < deadline) {
    display.PumpEvents();
    SDL_Delay(1);
  }

  EXPECT_GE(reports, 3);
}

// A scripted run's frames are counted, so the overlay must not add any.
TEST_F(DebugOverlayTest, AScriptedDisplayPumpsWithoutPresentingForTheOverlay) {
  int reports = 0;
  CountingObserver observer;
  ScriptedWindowDisplay display(&window(), &renderer());
  ASSERT_TRUE(display.SetVideoMode(kGameWidth, kGameHeight));
  display.set_debug_source(std::make_unique<FakeSource>(reports));
  display.EndFrame();
  display.set_observer(&observer);

  display.PumpEvents();
  display.PumpEvents();

  EXPECT_EQ(observer.frames, 0);
  EXPECT_EQ(reports, 1);
}

}  // namespace
}  // namespace engine::window
