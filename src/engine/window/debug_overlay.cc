// Implements DebugOverlay with Dear ImGui and its SDL_Renderer backend. The
// platform half of ImGui, which its SDL3 backend would be, is done here: the
// overlay needs only the mouse, and that backend also changes SDL hints, the
// cursor and the mouse capture, which are the game's.

#include "engine/window/debug_overlay.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <vector>

#include "base/rect.h"
#include "engine/window/debug_source.h"

namespace engine::window {

namespace {

// The window height that ImGui's text is drawn at its own size for. A taller
// window scales it up, as it does the game's picture.
constexpr float kUnscaledHeight = 800.0F;

// Where the overlay's window first opens, and how large, before scaling: tall
// enough for the first two sections.
constexpr ImVec2 kFirstPosition(10.0F, 10.0F);
constexpr ImVec2 kFirstSize(330.0F, 480.0F);

// Returns ImGui's number for an SDL mouse button, or nullopt for one the
// overlay has no use for.
std::optional<ImGuiMouseButton> ButtonFromSdl(const int button) {
  switch (button) {
    case SDL_BUTTON_LEFT:
      return ImGuiMouseButton_Left;
    case SDL_BUTTON_RIGHT:
      return ImGuiMouseButton_Right;
    case SDL_BUTTON_MIDDLE:
      return ImGuiMouseButton_Middle;
    default:
      return std::nullopt;
  }
}

// Draws `section` as a header that folds the table of its fields away.
void DrawSection(const DebugSection& section) {
  if (!ImGui::CollapsingHeader(section.title.c_str(),
                               ImGuiTreeNodeFlags_DefaultOpen) ||
      !ImGui::BeginTable(section.title.c_str(), 2,
                         ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable)) {
    return;
  }
  ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 1.0F);
  ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 2.0F);
  for (const DebugField& field : section.fields) {
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(field.name.c_str());
    ImGui::TableNextColumn();
    ImGui::PushTextWrapPos(0.0F);
    ImGui::TextUnformatted(field.value.c_str());
    ImGui::PopTextWrapPos();
  }
  ImGui::EndTable();
}

}  // namespace

void DebugOverlay::ContextDeleter::operator()(
    ImGuiContext* context) const noexcept {
  ImGui::SetCurrentContext(context);
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui::DestroyContext(context);
}

DebugOverlay::DebugOverlay(SDL_Window& window, SDL_Renderer& renderer)
    : window_(&window),
      renderer_(&renderer),
      last_frame_(std::chrono::steady_clock::now()) {
  IMGUI_CHECKVERSION();
  ImGuiContext* context = ImGui::CreateContext();
  ImGui::SetCurrentContext(context);
  ImGui_ImplSDLRenderer3_Init(renderer_);
  // From here on the deleter may shut the backend down.
  context_.reset(context);

  ImGuiIO& io = ImGui::GetIO();
  // The game's folder gets no imgui.ini.
  io.IniFilename = nullptr;
  // The edges ImGui would grab lie outside bounds(), where a click is the
  // game's; the corner lies inside.
  io.ConfigWindowsResizeFromEdges = false;
}

DebugOverlay::~DebugOverlay() = default;

bool DebugOverlay::HandleEvent(const SDL_Event& event) {
  ImGui::SetCurrentContext(context_.get());
  ImGuiIO& io = ImGui::GetIO();
  switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
      MoveMouse(event.motion.x, event.motion.y);
      return false;

    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
      MoveMouse(event.button.x, event.button.y);
      if (!IsMouseOver()) {
        return false;
      }
      held_buttons_ |= SDL_BUTTON_MASK(uint32_t{event.button.button});
      if (const auto button = ButtonFromSdl(event.button.button)) {
        io.AddMouseButtonEvent(*button, true);
      }
      return true;
    }

    case SDL_EVENT_MOUSE_BUTTON_UP: {
      MoveMouse(event.button.x, event.button.y);
      // A press on the game's picture is released there too, wherever the
      // mouse went meanwhile, and the same for one on the overlay.
      const uint32_t mask = SDL_BUTTON_MASK(uint32_t{event.button.button});
      if ((held_buttons_ & mask) == 0) {
        return false;
      }
      held_buttons_ &= ~mask;
      if (const auto button = ButtonFromSdl(event.button.button)) {
        io.AddMouseButtonEvent(*button, false);
      }
      return true;
    }

    case SDL_EVENT_MOUSE_WHEEL:
      if (!IsMouseOver()) {
        return false;
      }
      io.AddMouseWheelEvent(event.wheel.x, event.wheel.y);
      return true;

    default:
      return false;
  }
}

void DebugOverlay::Draw(DebugSource& source) {
  const std::vector<DebugSection> report = source.Report();

  ImGui::SetCurrentContext(context_.get());
  UpdateFrameInput();
  ImGui_ImplSDLRenderer3_NewFrame();
  ImGui::NewFrame();
  const float scale = ImGui::GetStyle().FontScaleMain;
  ImGui::SetNextWindowPos(kFirstPosition, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(kFirstSize.x * scale, kFirstSize.y * scale),
                           ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_NoNav)) {
    for (const DebugSection& section : report) {
      DrawSection(section);
    }
  }
  const ImVec2 position = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  bounds_ =
      base::Rect(static_cast<int>(position.x), static_cast<int>(position.y),
                 static_cast<int>(size.x), static_cast<int>(size.y));
  ImGui::End();
  ImGui::Render();

  // The logical size would scale the overlay up with the picture and clip it
  // to the picture's edges.
  int logical_width = 0;
  int logical_height = 0;
  SDL_RendererLogicalPresentation presentation =
      SDL_LOGICAL_PRESENTATION_DISABLED;
  SDL_GetRenderLogicalPresentation(renderer_, &logical_width, &logical_height,
                                   &presentation);
  SDL_SetRenderLogicalPresentation(renderer_, 0, 0,
                                   SDL_LOGICAL_PRESENTATION_DISABLED);
  ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer_);
  SDL_SetRenderLogicalPresentation(renderer_, logical_width, logical_height,
                                   presentation);
}

void DebugOverlay::UpdateFrameInput() {
  ImGuiIO& io = ImGui::GetIO();

  int width = 0;
  int height = 0;
  SDL_GetWindowSize(window_, &width, &height);
  int output_width = 0;
  int output_height = 0;
  SDL_GetRenderOutputSize(renderer_, &output_width, &output_height);
  io.DisplaySize =
      ImVec2(static_cast<float>(width), static_cast<float>(height));
  // On a high-DPI display a window unit spans several output pixels.
  if (width > 0 && height > 0) {
    io.DisplayFramebufferScale =
        ImVec2(static_cast<float>(output_width) / static_cast<float>(width),
               static_cast<float>(output_height) / static_cast<float>(height));
  }
  ImGui::GetStyle().FontScaleMain =
      std::max(1.0F, static_cast<float>(height) / kUnscaledHeight);

  // ImGui insists on time passing between frames.
  constexpr float kShortestFrame = 0.0001F;
  const auto now = std::chrono::steady_clock::now();
  io.DeltaTime = std::max(
      kShortestFrame, std::chrono::duration<float>(now - last_frame_).count());
  last_frame_ = now;
}

void DebugOverlay::MoveMouse(const float x, const float y) {
  mouse_x_ = static_cast<int>(x);
  mouse_y_ = static_cast<int>(y);
  ImGui::GetIO().AddMousePosEvent(x, y);
}

}  // namespace engine::window
