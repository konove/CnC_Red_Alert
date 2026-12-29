// Tests for the debug overlay: that a WindowDisplay draws it over the picture,
// and which mouse events it keeps from the game.

#include "engine/window/debug_overlay.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

#include "absl/base/attributes.h"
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

// Returns the press or release of the left button at `x`, `y` in window units,
// as SDL reports it.
SDL_Event ButtonEvent(const Uint32 type, const int x, const int y) {
  SDL_Event event{};
  event.type = type;
  event.button.button = SDL_BUTTON_LEFT;
  event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
  event.button.x = static_cast<float>(x);
  event.button.y = static_cast<float>(y);
  return event;
}

SDL_Event MotionEvent(const int x, const int y) {
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_MOTION;
  event.motion.x = static_cast<float>(x);
  event.motion.y = static_cast<float>(y);
  return event;
}

SDL_Event WheelEvent(const int turns) {
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_WHEEL;
  event.wheel.y = static_cast<float>(turns);
  return event;
}

// A window of SDL's dummy video driver, twice the size of the game's picture.
class DebugOverlayTest : public ::testing::Test {
 protected:
  void SetUp() override {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    window_.reset(
        SDL_CreateWindow("", kGameWidth * kScale, kGameHeight * kScale, 0));
    ASSERT_NE(window_, nullptr);
    renderer_.reset(SDL_CreateRenderer(window_.get(), SDL_SOFTWARE_RENDERER));
    ASSERT_NE(renderer_, nullptr);
    SDL_SetRenderLogicalPresentation(renderer_.get(), kGameWidth, kGameHeight,
                                     SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
  }

  void TearDown() override {
    renderer_.reset();
    window_.reset();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
  }

  [[nodiscard]] SDL_Window& window() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *window_;
  }
  [[nodiscard]] SDL_Renderer& renderer() const ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return *renderer_;
  }

  // Whether anything but black was drawn.
  [[nodiscard]] bool HasPicture() const {
    const SdlPtr<SDL_Surface> picture(
        SDL_RenderReadPixels(renderer_.get(), nullptr));
    EXPECT_NE(picture, nullptr);
    // Three bytes a pixel and no alpha, so that black is all zeros.
    const SdlPtr<SDL_Surface> colors(
        SDL_ConvertSurface(picture.get(), SDL_PIXELFORMAT_RGB24));
    EXPECT_NE(colors, nullptr);
    return colors != nullptr &&
           std::ranges::any_of(SurfaceBytes(*colors),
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
  SDL_RendererLogicalPresentation presentation =
      SDL_LOGICAL_PRESENTATION_DISABLED;
  SDL_GetRenderLogicalPresentation(&renderer(), &width, &height, &presentation);
  EXPECT_EQ(width, kGameWidth);
  EXPECT_EQ(height, kGameHeight);
  EXPECT_EQ(presentation, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
}

TEST_F(DebugOverlayTest, TakesAPressOverItsWindowAndItsRelease) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = overlay.bounds().x() + 5;
  const int y = overlay.bounds().y() + 5;

  EXPECT_TRUE(
      overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y)));
  // Let go outside the window.
  EXPECT_TRUE(
      overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_UP, 639, 399)));
}

TEST_F(DebugOverlayTest, LeavesThePressesBesideItToTheGame) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = overlay.bounds().x() + 5;
  const int y = overlay.bounds().y() + 5;

  EXPECT_FALSE(
      overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, 639, 399)));
  // The game gets the release of a button it saw pressed, even over the
  // overlay.
  EXPECT_FALSE(
      overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_UP, x, y)));
}

TEST_F(DebugOverlayTest, TakesTheWheelOnlyOverItsWindow) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = overlay.bounds().x() + 5;
  const int y = overlay.bounds().y() + 5;

  EXPECT_FALSE(overlay.HandleEvent(MotionEvent(639, 399)));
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
  const int x = before.x() + (before.width() / 2);
  const int y = before.y() + 8;

  overlay.HandleEvent(MotionEvent(x, y));
  overlay.Draw(source);
  overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y));
  overlay.Draw(source);
  overlay.HandleEvent(MotionEvent(x + 20, y + 10));
  overlay.Draw(source);

  EXPECT_EQ(overlay.bounds(), base::Rect(before.x() + 20, before.y() + 10,
                                         before.width(), before.height()));
}

TEST_F(DebugOverlayTest, TakesNothingWhileHidden) {
  int reports = 0;
  FakeSource source(reports);
  DebugOverlay overlay(window(), renderer());
  overlay.Draw(source);
  const int x = overlay.bounds().x() + 5;
  const int y = overlay.bounds().y() + 5;

  overlay.Hide();

  EXPECT_FALSE(
      overlay.HandleEvent(ButtonEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y)));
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

// Presses and releases the left button at `x`, `y` in window units, the way
// the system reports it.
void PushClick(SDL_Window& window, const int x, const int y) {
  for (const Uint32 type :
       {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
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
  EXPECT_THAT(client.types, ::testing::ElementsAre(SDL_EVENT_MOUSE_BUTTON_DOWN,
                                                   SDL_EVENT_MOUSE_BUTTON_UP));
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
