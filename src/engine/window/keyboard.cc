#include "engine/window/keyboard.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "absl/base/no_destructor.h"
#include "base/array.h"
#include "base/numeric.h"
#include "engine/window/display.h"

namespace engine::window {

// A Windows virtual-key code and the key number it names.
struct WindowsKey {
  int windows_key;
  int key;
};

// The Windows virtual-key codes the original Windows game used, and the keys
// they name here. A key number is an SDL scancode, so most entries name one.
// The left and right modifier codes land on the KN_L* numbers, as the key
// numbers do; where two codes name one key, the one the Windows game wrote
// comes first, so WindowsKeyFromKey() gives it back. The mouse buttons' codes
// (1, 2 and 4) are missing: a click is not a key.
constexpr WindowsKey kWindowsKeys[] = {
    {.windows_key = 0x08, .key = SDL_SCANCODE_BACKSPACE},
    {0x09, SDL_SCANCODE_TAB},
    {0x0C, SDL_SCANCODE_KP_5},  // VK_CLEAR: keypad 5 with Num Lock off
    {0x0D, SDL_SCANCODE_RETURN},
    {0x10, KN_LSHIFT},
    {0x11, KN_LCTRL},
    {0x12, KN_LALT},
    {0x13, SDL_SCANCODE_PAUSE},
    {0x14, SDL_SCANCODE_CAPSLOCK},
    {0x1B, SDL_SCANCODE_ESCAPE},
    {0x20, SDL_SCANCODE_SPACE},
    {0x21, SDL_SCANCODE_PAGEUP},
    {0x22, SDL_SCANCODE_PAGEDOWN},
    {0x23, SDL_SCANCODE_END},
    {0x24, SDL_SCANCODE_HOME},
    {0x25, SDL_SCANCODE_LEFT},
    {0x26, SDL_SCANCODE_UP},
    {0x27, SDL_SCANCODE_RIGHT},
    {0x28, SDL_SCANCODE_DOWN},
    {0x2C, SDL_SCANCODE_PRINTSCREEN},
    {0x2D, SDL_SCANCODE_INSERT},
    {0x2E, SDL_SCANCODE_DELETE},
    {0x30, SDL_SCANCODE_0},
    {0x31, SDL_SCANCODE_1},
    {0x32, SDL_SCANCODE_2},
    {0x33, SDL_SCANCODE_3},
    {0x34, SDL_SCANCODE_4},
    {0x35, SDL_SCANCODE_5},
    {0x36, SDL_SCANCODE_6},
    {0x37, SDL_SCANCODE_7},
    {0x38, SDL_SCANCODE_8},
    {0x39, SDL_SCANCODE_9},
    {0x41, SDL_SCANCODE_A},
    {0x42, SDL_SCANCODE_B},
    {0x43, SDL_SCANCODE_C},
    {0x44, SDL_SCANCODE_D},
    {0x45, SDL_SCANCODE_E},
    {0x46, SDL_SCANCODE_F},
    {0x47, SDL_SCANCODE_G},
    {0x48, SDL_SCANCODE_H},
    {0x49, SDL_SCANCODE_I},
    {0x4A, SDL_SCANCODE_J},
    {0x4B, SDL_SCANCODE_K},
    {0x4C, SDL_SCANCODE_L},
    {0x4D, SDL_SCANCODE_M},
    {0x4E, SDL_SCANCODE_N},
    {0x4F, SDL_SCANCODE_O},
    {0x50, SDL_SCANCODE_P},
    {0x51, SDL_SCANCODE_Q},
    {0x52, SDL_SCANCODE_R},
    {0x53, SDL_SCANCODE_S},
    {0x54, SDL_SCANCODE_T},
    {0x55, SDL_SCANCODE_U},
    {0x56, SDL_SCANCODE_V},
    {0x57, SDL_SCANCODE_W},
    {0x58, SDL_SCANCODE_X},
    {0x59, SDL_SCANCODE_Y},
    {0x5A, SDL_SCANCODE_Z},
    {0x60, SDL_SCANCODE_KP_0},
    {0x61, SDL_SCANCODE_KP_1},
    {0x62, SDL_SCANCODE_KP_2},
    {0x63, SDL_SCANCODE_KP_3},
    {0x64, SDL_SCANCODE_KP_4},
    {0x65, SDL_SCANCODE_KP_5},
    {0x66, SDL_SCANCODE_KP_6},
    {0x67, SDL_SCANCODE_KP_7},
    {0x68, SDL_SCANCODE_KP_8},
    {0x69, SDL_SCANCODE_KP_9},
    {0x6A, SDL_SCANCODE_KP_MULTIPLY},
    {0x6B, SDL_SCANCODE_KP_PLUS},
    {0x6D, SDL_SCANCODE_KP_MINUS},
    {0x6E, SDL_SCANCODE_KP_PERIOD},
    {0x6F, SDL_SCANCODE_KP_DIVIDE},
    {0x70, SDL_SCANCODE_F1},
    {0x71, SDL_SCANCODE_F2},
    {0x72, SDL_SCANCODE_F3},
    {0x73, SDL_SCANCODE_F4},
    {0x74, SDL_SCANCODE_F5},
    {0x75, SDL_SCANCODE_F6},
    {0x76, SDL_SCANCODE_F7},
    {0x77, SDL_SCANCODE_F8},
    {0x78, SDL_SCANCODE_F9},
    {0x79, SDL_SCANCODE_F10},
    {0x7A, SDL_SCANCODE_F11},
    {0x7B, SDL_SCANCODE_F12},
    {0x90, SDL_SCANCODE_NUMLOCKCLEAR},
    {0x91, SDL_SCANCODE_SCROLLLOCK},
    {0xA0, KN_LSHIFT},
    {0xA1, KN_RSHIFT},
    {0xA2, KN_LCTRL},
    {0xA3, KN_RCTRL},
    {0xA4, KN_LALT},
    {0xA5, KN_RALT},
    {0xBA, SDL_SCANCODE_SEMICOLON},
    {0xBB, SDL_SCANCODE_EQUALS},
    {0xBC, SDL_SCANCODE_COMMA},
    {0xBD, SDL_SCANCODE_MINUS},
    {0xBE, SDL_SCANCODE_PERIOD},
    {0xBF, SDL_SCANCODE_SLASH},
    {0xC0, SDL_SCANCODE_GRAVE},
    {0xDB, SDL_SCANCODE_LEFTBRACKET},
    {0xDC, SDL_SCANCODE_BACKSLASH},
    {0xDD, SDL_SCANCODE_RIGHTBRACKET},
    {0xDE, SDL_SCANCODE_APOSTROPHE},
};

// The bits above the key code that a stored hotkey keeps. The Windows game's
// virtual-key bit (0x1000) and anything higher are dropped.
constexpr uint32_t kHotkeyModifierBits =
    kKeyShiftBit | kKeyCtrlBit | kKeyAltBit | kKeyReleaseBit;

InputEvent KeyBuffer::Peek() {
  // Pumping here is what lets the games' "wait for a key" loops, which only
  // call Peek(), ever see new input.
  if (HasDisplay()) {
    TheDisplay().PumpEvents();
  }

  if (head_ == tail_) {
    return {};
  }
  return base::At(events_, head_);
}

InputEvent KeyBuffer::Read() {
  // Peek() pumps SDL events, so the wait ends as soon as an event arrives.
  while (!Peek()) {
  }
  return TryRead();
}

InputEvent KeyBuffer::TryRead() {
  if (head_ == tail_) {
    return {};
  }
  last_read_ = base::At(events_, head_);
  head_ = (head_ + 1) % kBufferSize;
  return last_read_;
}

bool KeyBuffer::Put(const InputEvent& event) {
  // One slot always stays free: a full buffer would otherwise have head_ ==
  // tail_ and read as empty.
  const int next_tail = (tail_ + 1) % kBufferSize;
  if (next_tail == head_) {
    return false;
  }
  base::At(events_, tail_) = event;
  tail_ = next_tail;
  return true;
}

bool KeyBuffer::PutKey(const int key_code, const bool release) {
  // Scancode 0 is a key SDL does not know: it would be indistinguishable from
  // Peek's empty-buffer result and leave Read spinning. Scancodes above 0xFF
  // (SDL's media and browser keys) would spill into the modifier bits, where
  // "next track" reads as a shifted right click. Neither has a key code, so
  // drop them before any bit is added.
  if (key_code <= 0 || key_code > int{kScancodeMask}) {
    return false;
  }
  auto key_number = static_cast<uint32_t>(key_code);

  const KeyboardState& keyboard = CurrentKeyboardState();
  if (keyboard.IsShiftDown()) {
    key_number |= kKeyShiftBit;
  }
  if (keyboard.IsCtrlDown()) {
    key_number |= kKeyCtrlBit;
  }
  if (keyboard.IsAltDown()) {
    key_number |= kKeyAltBit;
  }
  if (release) {
    key_number |= kKeyReleaseBit;
  }

  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  return Put({.key = static_cast<KeyNumber>(key_number)});
}

bool KeyBuffer::PutClick(const MouseButton button, const bool release,
                         const int x, const int y) {
  return Put({.button = button, .release = release, .x = x, .y = y});
}

char KeyBuffer::ToAscii(const int key) {
  // A key number is a scancode in the low byte with modifier bits above it.
  const auto bits = static_cast<uint32_t>(key);
  if (bits & kKeyReleaseBit) {
    return '\0';
  }

  const auto scancode = static_cast<int>(bits & kScancodeMask);

  // SDL gives keypad keys their own keycodes, above 'z' whatever the layout,
  // so they are mapped here. As on Windows, the digits and the decimal point
  // type only with Num Lock on; with it off they are the navigation keys.
  constexpr char kKeypadDigits[] = {'1', '2', '3', '4', '5', '6',
                                    '7', '8', '9', '0', '.'};
  switch (scancode) {
    case SDL_SCANCODE_KP_DIVIDE:
      return '/';
    case SDL_SCANCODE_KP_MULTIPLY:
      return '*';
    case SDL_SCANCODE_KP_MINUS:
      return '-';
    case SDL_SCANCODE_KP_PLUS:
      return '+';
    case SDL_SCANCODE_KP_1:
    case SDL_SCANCODE_KP_2:
    case SDL_SCANCODE_KP_3:
    case SDL_SCANCODE_KP_4:
    case SDL_SCANCODE_KP_5:
    case SDL_SCANCODE_KP_6:
    case SDL_SCANCODE_KP_7:
    case SDL_SCANCODE_KP_8:
    case SDL_SCANCODE_KP_9:
    case SDL_SCANCODE_KP_0:
    case SDL_SCANCODE_KP_PERIOD:
      if ((SDL_GetModState() & SDL_KMOD_NUM) == 0) {
        return '\0';
      }
      return base::At(kKeypadDigits, scancode - SDL_SCANCODE_KP_1);
    default:
      break;
  }

  // Maps through the keyboard layout. No modifiers, so Shift never changes the
  // result; Character() has the shifted one from SDL's text input.
  const SDL_Keycode keycode = SDL_GetKeyFromScancode(
      static_cast<SDL_Scancode>(scancode), SDL_KMOD_NONE, /*key_event=*/false);

  // SDL keycodes for keys that type a character are that character; every
  // other key's code has a mask bit set and lands above 'z'.
  return keycode <= SDLK_Z ? static_cast<char>(keycode) : '\0';
}

char KeyBuffer::Character(const InputEvent& event) {
  return event.character != '\0' ? event.character : ToAscii(event.key);
}

char KeyBuffer::TypedCharacter(const KeyNumber key) const {
  return key == last_read_.key ? Character(last_read_) : ToAscii(key);
}

void KeyBuffer::Clear() { head_ = tail_; }

bool KeyBuffer::IsDown(const int key) {
  switch (key) {
    // SDL's modifier state covers both sides of the keyboard, which is what
    // the KN_R* names (equal to their KN_L* twins) ask for.
    case KN_LSHIFT:
      return IsShiftDown();
    case KN_LCTRL:
      return IsCtrlDown();
    case KN_LALT:
      return IsAltDown();
    default:
      break;
  }

  return CurrentKeyboardState().IsKeyDown(key);
}

bool KeyBuffer::HandleEvent(const SDL_Event& event) {
  switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
      MouseButton button = MouseButton::kNone;
      if (event.button.button == SDL_BUTTON_LEFT) {
        button = MouseButton::kLeft;
      } else if (event.button.button == SDL_BUTTON_RIGHT) {
        button = MouseButton::kRight;
      } else if (event.button.button == SDL_BUTTON_MIDDLE) {
        button = MouseButton::kMiddle;
      } else {
        // The extra buttons have no meaning in the games.
        return false;
      }

      PutClick(button, !event.button.down, static_cast<int>(event.button.x),
               static_cast<int>(event.button.y));
      return true;
    }

    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      // The key codes are SDL scancodes, so the scancode goes in unchanged.
      PutKey(event.key.scancode, !event.key.down);
      break;

    case SDL_EVENT_TEXT_INPUT: {
      // SDL reports what a key typed in an event of its own, straight after
      // the key's press and within the same pump, so the press is still the
      // newest entry in the buffer. Only a lone printable ASCII character is
      // kept: the games' fonts have nothing else, and a UTF-8 lead byte is
      // negative as a char, so it fails the range test.
      const std::string_view text = event.text.text;
      if (text.size() != 1 || text.front() < ' ' || text.front() > '~' ||
          head_ == tail_) {
        break;
      }
      InputEvent& newest =
          base::At(events_, (tail_ + kBufferSize - 1) % kBufferSize);
      if (newest.key != KN_NONE && !IsRelease(newest.key) &&
          newest.character == '\0') {
        newest.character = text.front();
      }
      break;
    }

    default:
      break;
  }

  return false;
}

KeyNumber KeyFromWindowsKey(const int windows_key) {
  const auto bits = static_cast<uint32_t>(windows_key);
  const auto code = static_cast<int>(bits & kScancodeMask);
  for (const auto& [windows_code, key] : kWindowsKeys) {
    if (windows_code == code) {
      // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
      return static_cast<KeyNumber>(static_cast<uint32_t>(key) |
                                    (bits & kHotkeyModifierBits));
    }
  }
  return KN_NONE;
}

int WindowsKeyFromKey(const KeyNumber key) {
  const auto bits = static_cast<uint32_t>(key);
  const auto code = static_cast<int>(bits & kScancodeMask);
  for (const WindowsKey& entry : kWindowsKeys) {
    if (entry.key == code) {
      return static_cast<int>(static_cast<uint32_t>(entry.windows_key) |
                              (bits & kHotkeyModifierBits));
    }
  }
  return 0;
}

namespace {

// The real keyboard, read from SDL's live state.
class SdlKeyboardState final : public KeyboardState {
 public:
  [[nodiscard]] bool IsShiftDown() const override {
    return (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
  }
  [[nodiscard]] bool IsCtrlDown() const override {
    return (SDL_GetModState() & SDL_KMOD_CTRL) != 0;
  }
  [[nodiscard]] bool IsAltDown() const override {
    return (SDL_GetModState() & SDL_KMOD_ALT) != 0;
  }
  [[nodiscard]] bool IsKeyDown(const int key) const override {
    int key_count = 0;
    const bool* key_states = SDL_GetKeyboardState(&key_count);
    if (key < 0 || key >= key_count) {
      return false;
    }
    // SDL_GetKeyboardState returns exactly key_count states.
    // NOLINTNEXTLINE(clang-diagnostic-unsafe-buffer-usage-in-container)
    const std::span states(key_states, base::ToSize(key_count));
    return base::At(states, key);
  }
};

// The keyboard state in use, which starts as the real keyboard's.
KeyboardState*& CurrentKeyboardStateSlot() {
  static absl::NoDestructor<SdlKeyboardState> sdl_keyboard;
  static KeyboardState* current = sdl_keyboard.get();
  return current;
}

}  // namespace

KeyboardState::~KeyboardState() = default;

KeyboardState& CurrentKeyboardState() { return *CurrentKeyboardStateSlot(); }

KeyboardState& ExchangeCurrentKeyboardState(KeyboardState& state) {
  return *std::exchange(CurrentKeyboardStateSlot(), &state);
}

bool IsShiftDown() { return CurrentKeyboardState().IsShiftDown(); }

bool IsCtrlDown() { return CurrentKeyboardState().IsCtrlDown(); }

bool IsAltDown() { return CurrentKeyboardState().IsAltDown(); }

}  // namespace engine::window
