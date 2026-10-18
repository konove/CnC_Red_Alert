// Tests for KeyBuffer: what Peek() and Read() report, and how mouse clicks
// and unknown keys are queued.

#include "engine/window/keyboard.h"

#include <SDL_events.h>
#include <SDL_keyboard.h>
#include <SDL_keycode.h>
#include <SDL_mouse.h>
#include <SDL_scancode.h>
#include <SDL_stdinc.h>

#include <algorithm>
#include <iterator>
#include <string_view>

#include "gtest/gtest.h"

namespace engine::window {

namespace {

// Returns a press of the SDL mouse `button` at `x`, `y`.
SDL_Event MakeClick(const Uint8 button, const Sint32 x, const Sint32 y) {
  SDL_Event click{};
  click.button.type = SDL_MOUSEBUTTONDOWN;
  click.button.button = button;
  click.button.state = SDL_PRESSED;
  click.button.x = x;
  click.button.y = y;
  return click;
}

// Returns a press, or a `release`, of the key with `scancode`.
SDL_Event MakeKey(const SDL_Scancode scancode, const bool release = false) {
  SDL_Event key{};
  key.key.type = release ? SDL_KEYUP : SDL_KEYDOWN;
  key.key.state = release ? SDL_RELEASED : SDL_PRESSED;
  key.key.keysym.scancode = scancode;
  return key;
}

// Returns the text-input event SDL sends for a key that typed `text` (UTF-8).
SDL_Event MakeText(const std::string_view text) {
  SDL_Event typed{};
  typed.text.type = SDL_TEXTINPUT;
  std::ranges::copy(text, std::begin(typed.text.text));
  return typed;
}

class KeyBufferTest : public ::testing::Test {
 protected:
  KeyBuffer keys;
};

TEST_F(KeyBufferTest, PeekReportsZeroWhenNoKeyIsPending) {
  EXPECT_FALSE(keys.Peek());
}

TEST_F(KeyBufferTest, PeekReportsThePendingKeyNumber) {
  ASSERT_TRUE(keys.Put({.key = KN_F10}));

  // The bug this guards: a bool return collapsed every key to 1.
  EXPECT_EQ(keys.Peek().key, KN_F10);
}

TEST_F(KeyBufferTest, PeekKeepsTheModifierBitsOfThePendingKey) {
  const KeyNumber shifted = Shift(KN_A);
  ASSERT_TRUE(keys.Put({.key = shifted}));

  EXPECT_EQ(keys.Peek().key, shifted);
}

TEST_F(KeyBufferTest, PeekDoesNotConsumeTheKey) {
  ASSERT_TRUE(keys.Put({.key = KN_ESC}));

  EXPECT_EQ(keys.Peek().key, KN_ESC);
  EXPECT_EQ(keys.Peek().key, KN_ESC);
  EXPECT_EQ(keys.Read().key, KN_ESC);
  EXPECT_FALSE(keys.Peek());
}

TEST_F(KeyBufferTest, PeekReportsKeysInTheOrderTheyWerePut) {
  ASSERT_TRUE(keys.Put({.key = KN_1}));
  ASSERT_TRUE(keys.Put({.key = KN_2}));

  EXPECT_EQ(keys.Peek().key, KN_1);
  EXPECT_EQ(keys.Read().key, KN_1);
  EXPECT_EQ(keys.Peek().key, KN_2);
  EXPECT_EQ(keys.Read().key, KN_2);
}

TEST_F(KeyBufferTest, TryReadTakesThePendingEventsInOrder) {
  ASSERT_TRUE(keys.Put({.key = KN_1}));
  ASSERT_TRUE(keys.Put({.key = KN_2}));

  EXPECT_EQ(keys.TryRead().key, KN_1);
  EXPECT_EQ(keys.TryRead().key, KN_2);
  EXPECT_FALSE(keys.Peek());
}

TEST_F(KeyBufferTest, TryReadOfAnEmptyBufferReturnsAnEmptyEvent) {
  keys.HandleEvent(MakeKey(SDL_SCANCODE_A));
  keys.HandleEvent(MakeText("A"));
  const InputEvent event = keys.TryRead();

  EXPECT_FALSE(keys.TryRead());
  // Nothing was read, so the last event read is still the A.
  EXPECT_EQ(keys.TypedCharacter(event.key), 'A');
}

TEST_F(KeyBufferTest, ClearDiscardsThePendingKey) {
  ASSERT_TRUE(keys.Put({.key = KN_SPACE}));
  ASSERT_EQ(keys.Peek().key, KN_SPACE);

  keys.Clear();

  EXPECT_FALSE(keys.Peek());
}

// A zero key would be indistinguishable from Peek's empty result, and Read
// would spin on it forever, so the unknown scancode must not reach the buffer.
TEST_F(KeyBufferTest, UnknownScancodeIsNotBuffered) {
  EXPECT_FALSE(keys.PutKey(0));

  EXPECT_FALSE(keys.Peek());
}

// The release of an unknown key gains kKeyReleaseBit, which must not smuggle
// the zero scancode past the check.
TEST_F(KeyBufferTest, UnknownScancodeReleaseIsNotBuffered) {
  EXPECT_FALSE(keys.PutKey(0, /*release=*/true));

  EXPECT_FALSE(keys.Peek());
}

// SDL's media keys have scancodes above 0xFF, which would spill into the
// modifier bits: "next track" (258) would read as a shifted right click.
TEST_F(KeyBufferTest, ScancodeAboveTheKeyCodeByteIsNotBuffered) {
  EXPECT_FALSE(keys.PutKey(SDL_SCANCODE_AUDIONEXT));

  EXPECT_FALSE(keys.Peek());
}

// A click is one event, whatever position it carries, so a full buffer drops
// it whole and keeps the keys already queued.
TEST_F(KeyBufferTest, ClickIntoAFullBufferIsDropped) {
  // The buffer holds 255 events.
  for (int i = 0; i < 255; ++i) {
    ASSERT_TRUE(keys.Put({.key = KN_A}));
  }
  const SDL_Event click = MakeClick(SDL_BUTTON_LEFT, 10, 20);

  keys.HandleEvent(click);

  for (int i = 0; i < 255; ++i) {
    ASSERT_EQ(keys.Read().key, KN_A);
  }
  EXPECT_FALSE(keys.Peek());
}

TEST_F(KeyBufferTest, ClickIsQueuedWithItsButtonAndPosition) {
  const SDL_Event click = MakeClick(SDL_BUTTON_RIGHT, 10, 20);

  EXPECT_TRUE(keys.HandleEvent(click));

  const InputEvent event = keys.Read();
  EXPECT_TRUE(event.IsPress(MouseButton::kRight));
  EXPECT_EQ(event.x, 10);
  EXPECT_EQ(event.y, 20);
  EXPECT_FALSE(keys.Peek());
}

// A click has no key: it is the button and where it was clicked.
TEST_F(KeyBufferTest, ClickHasNoKey) {
  ASSERT_TRUE(keys.PutClick(MouseButton::kLeft, /*release=*/true, 30, 40));

  const InputEvent event = keys.Read();
  EXPECT_EQ(event.key, KN_NONE);
  EXPECT_TRUE(event.IsRelease(MouseButton::kLeft));
  EXPECT_TRUE(event);
}

TEST_F(KeyBufferTest, ClicksAndKeysComeOutInOrder) {
  ASSERT_TRUE(keys.Put({.key = KN_Q}));
  ASSERT_TRUE(keys.PutClick(MouseButton::kMiddle, /*release=*/false, 0, 0));
  ASSERT_TRUE(keys.Put({.key = KN_Y}));

  EXPECT_EQ(keys.Read().key, KN_Q);
  EXPECT_TRUE(keys.Read().IsPress(MouseButton::kMiddle));
  EXPECT_EQ(keys.Read().key, KN_Y);
}

TEST_F(KeyBufferTest, KeyEventIsNoClick) {
  ASSERT_TRUE(keys.Put({.key = KN_ESC}));

  const InputEvent event = keys.Read();
  EXPECT_FALSE(event.IsClick());
  EXPECT_FALSE(event.IsPress(MouseButton::kLeft));
}

// Shift+1 on a US layout: the press, then the text SDL reports for it.
TEST_F(KeyBufferTest, TextInputGivesThePressItsCharacter) {
  keys.HandleEvent(MakeKey(SDL_SCANCODE_1));
  keys.HandleEvent(MakeText("!"));

  const InputEvent event = keys.Read();
  EXPECT_EQ(KeyCode(event.key), KN_1);
  EXPECT_EQ(event.character, '!');
  EXPECT_EQ(KeyBuffer::Character(event), '!');
}

TEST_F(KeyBufferTest, TypedCharacterReadsTheEventJustRead) {
  keys.HandleEvent(MakeKey(SDL_SCANCODE_A));
  keys.HandleEvent(MakeText("A"));

  const InputEvent event = keys.Read();
  EXPECT_EQ(keys.TypedCharacter(event.key), 'A');
  // Any other key falls back to ToAscii().
  EXPECT_EQ(keys.TypedCharacter(KN_B), KeyBuffer::ToAscii(KN_B));
}

// Without text input a key types what ToAscii() says.
TEST_F(KeyBufferTest, CharacterFallsBackToToAscii) {
  EXPECT_EQ(KeyBuffer::Character({.key = KN_RETURN}),
            KeyBuffer::ToAscii(KN_RETURN));
}

// The games' fonts have no characters beyond ASCII.
TEST_F(KeyBufferTest, TextBeyondAsciiIsDropped) {
  keys.HandleEvent(MakeKey(SDL_SCANCODE_E));
  keys.HandleEvent(MakeText("\u00e9"));

  EXPECT_EQ(keys.Read().character, '\0');
}

TEST_F(KeyBufferTest, TextWithoutAPendingPressIsDropped) {
  keys.HandleEvent(MakeText("a"));
  EXPECT_FALSE(keys.Peek());

  keys.HandleEvent(MakeKey(SDL_SCANCODE_A, /*release=*/true));
  keys.HandleEvent(MakeText("a"));
  EXPECT_EQ(keys.Read().character, '\0');
}

// Each text event belongs to one press; a second one does not overwrite it.
TEST_F(KeyBufferTest, SecondTextDoesNotReplaceTheFirst) {
  keys.HandleEvent(MakeKey(SDL_SCANCODE_A));
  keys.HandleEvent(MakeText("A"));
  keys.HandleEvent(MakeText("b"));

  EXPECT_EQ(keys.Read().character, 'A');
}

// ToAscii() on the keypad, whose keys have their own SDL keycodes. The
// fixture sets the Num Lock state and puts back the one it found.
class KeypadAsciiTest : public ::testing::Test {
 protected:
  void TearDown() override { SDL_SetModState(saved_); }

  static void SetNumLock(const bool on) {
    SDL_SetModState(on ? KMOD_NUM : KMOD_NONE);
  }

 private:
  SDL_Keymod saved_ = SDL_GetModState();
};

TEST_F(KeypadAsciiTest, DigitsTypeWithNumLockOn) {
  SetNumLock(true);

  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_0), '0');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_1), '1');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_5), '5');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_9), '9');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_PERIOD), '.');
}

// With Num Lock off the digits are Home, End, the arrows and so on.
TEST_F(KeypadAsciiTest, DigitsTypeNothingWithNumLockOff) {
  SetNumLock(false);

  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_0), '\0');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_7), '\0');
  EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_PERIOD), '\0');
}

TEST_F(KeypadAsciiTest, OperatorsTypeWhateverTheNumLock) {
  for (const bool num_lock : {true, false}) {
    SetNumLock(num_lock);

    EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_DIVIDE), '/') << num_lock;
    EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_MULTIPLY), '*') << num_lock;
    EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_MINUS), '-') << num_lock;
    EXPECT_EQ(KeyBuffer::ToAscii(SDL_SCANCODE_KP_PLUS), '+') << num_lock;
  }
}

// Modifier bits do not change the character; a release types none.
TEST_F(KeypadAsciiTest, KeepsModifiersAndDropsReleases) {
  SetNumLock(true);

  EXPECT_EQ(KeyBuffer::ToAscii(Shift(KN_E_HOME)), '7');
  EXPECT_EQ(KeyBuffer::ToAscii(Released(KN_E_HOME)), '\0');
}

// The hotkeys a Steam install's REDALERT.INI stores, as Windows virtual-key
// codes, and the keys they name.
TEST(WindowsKeyTest, TranslatesTheShippedHotkeys) {
  EXPECT_EQ(KeyFromWindowsKey(18), KN_LALT);     // VK_MENU
  EXPECT_EQ(KeyFromWindowsKey(17), KN_LCTRL);    // VK_CONTROL
  EXPECT_EQ(KeyFromWindowsKey(16), KN_LSHIFT);   // VK_SHIFT
  EXPECT_EQ(KeyFromWindowsKey(83), KN_S);        // 'S'
  EXPECT_EQ(KeyFromWindowsKey(49), KN_1);        // '1'
  EXPECT_EQ(KeyFromWindowsKey(48), KN_0);        // '0'
  EXPECT_EQ(KeyFromWindowsKey(36), KN_HOME);     // VK_HOME
  EXPECT_EQ(KeyFromWindowsKey(103), KN_E_HOME);  // VK_NUMPAD7
  EXPECT_EQ(KeyFromWindowsKey(120), KN_F9);      // VK_F9
  EXPECT_EQ(KeyFromWindowsKey(38), KN_UP);       // VK_UP
  EXPECT_EQ(KeyFromWindowsKey(27), KN_ESC);      // VK_ESCAPE
  EXPECT_EQ(KeyFromWindowsKey(32), KN_SPACE);    // VK_SPACE
}

TEST(WindowsKeyTest, NoKeyStaysNoKey) {
  EXPECT_EQ(KeyFromWindowsKey(0), KN_NONE);
  EXPECT_EQ(WindowsKeyFromKey(KN_NONE), 0);
}

TEST(WindowsKeyTest, UnknownCodesNameNoKey) {
  EXPECT_EQ(KeyFromWindowsKey(0xFF), KN_NONE);
  EXPECT_EQ(KeyFromWindowsKey(0x0E), KN_NONE);
}

TEST(WindowsKeyTest, CarriesTheModifierBitsAndDropsTheVirtualKeyBit) {
  // 0x41 is 'A'; 0x1000 marked a virtual key in the Windows game.
  EXPECT_EQ(KeyFromWindowsKey(static_cast<int>(0x41U | 0x1000U | kKeyCtrlBit)),
            KN_A | KN_CTRL_BIT);
  EXPECT_EQ(WindowsKeyFromKey(KN_A | KN_SHIFT_BIT | KN_RLSE_BIT),
            static_cast<int>(0x41U | kKeyShiftBit | kKeyReleaseBit));
}

// The Windows game could store a mouse button as a hotkey; the port has no
// key for one.
TEST(WindowsKeyTest, MouseButtonCodesNameNoKey) {
  EXPECT_EQ(KeyFromWindowsKey(1), KN_NONE);  // VK_LBUTTON
  EXPECT_EQ(KeyFromWindowsKey(2), KN_NONE);  // VK_RBUTTON
  EXPECT_EQ(KeyFromWindowsKey(4), KN_NONE);  // VK_MBUTTON
}

// Saving a hotkey and loading it back gives the same key, for every key a
// default binding uses.
TEST(WindowsKeyTest, RoundTripsTheDefaultBindings) {
  for (const KeyNumber key :
       {KN_LALT, KN_LCTRL, KN_LSHIFT, KN_X, KN_S, KN_G, KN_N,  KN_B,
        KN_F,    KN_HOME,  KN_E_HOME, KN_H, KN_R, KN_A, KN_F9, KN_F10,
        KN_F11,  KN_F12,   KN_E,      KN_T, KN_Y, KN_U, KN_UP, KN_DOWN,
        KN_ESC,  KN_SPACE, KN_Q,      KN_1, KN_2, KN_3, KN_4,  KN_5,
        KN_6,    KN_7,     KN_8,      KN_9, KN_0}) {
    EXPECT_EQ(KeyFromWindowsKey(WindowsKeyFromKey(key)), key) << key;
  }
}

// The left and right modifier keys share a key number, which is written back
// as the generic code the Windows game used.
TEST(WindowsKeyTest, WritesTheGenericModifierCode) {
  EXPECT_EQ(KeyFromWindowsKey(0xA5), KN_RALT);  // VK_RMENU
  EXPECT_EQ(WindowsKeyFromKey(KN_RALT), 0x12);  // VK_MENU
}

// The helpers are constexpr so that dialogs can use them as case labels.
static_assert(Alt(KN_X) == (KN_X | KN_ALT_BIT));
static_assert(KeyCode(Alt(Shift(KN_UP))) == KN_UP);
static_assert(ButtonId(ButtonKey(42)) == 42);

TEST(KeyModifierTest, AddsAndReportsEachModifier) {
  EXPECT_TRUE(HasShift(Shift(KN_A)));
  EXPECT_TRUE(HasCtrl(Ctrl(KN_A)));
  EXPECT_TRUE(HasAlt(Alt(KN_A)));
  EXPECT_TRUE(IsRelease(Released(KN_A)));

  EXPECT_FALSE(HasShift(KN_A));
  EXPECT_FALSE(HasCtrl(Alt(KN_A)));
  EXPECT_FALSE(HasAlt(Ctrl(KN_A)));
  EXPECT_FALSE(IsRelease(Shift(KN_A)));
}

TEST(KeyModifierTest, KeyCodeDropsEveryFlag) {
  EXPECT_EQ(KeyCode(Released(Ctrl(Alt(Shift(KN_Q))))), KN_Q);
  EXPECT_EQ(KeyCode(Released(KN_ESC)), KN_ESC);
  EXPECT_EQ(KeyCode(KN_NONE), KN_NONE);
}

TEST(KeyModifierTest, WithoutModifiersKeepsTheRelease) {
  EXPECT_EQ(WithoutModifiers(Ctrl(Alt(Shift(KN_Q)))), KN_Q);
  EXPECT_EQ(WithoutModifiers(Released(Alt(KN_Q))), Released(KN_Q));
}

TEST(KeyModifierTest, ButtonIdUndoesButtonKey) {
  EXPECT_EQ(ButtonId(ButtonKey(0)), 0);
  EXPECT_EQ(ButtonId(ButtonKey(100)), 100);
}

}  // namespace
}  // namespace engine::window
