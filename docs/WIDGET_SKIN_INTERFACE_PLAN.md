# Widget Skin Interface Implementation Plan

**Status: complete (2026-10-22)**, cdb4bf5d..91098b56.

**Deviations from the text below:**

- Red Alert's `MessageLabel` names its id accessor `message_id()`; `id()` would override
  `Gadget::id()`, which `GadgetList::Input()` reports.
- `FakeWidgetSkin` is checked `constinit`, but its recording vectors are mutable, so it is not
  trivially destructible.
- The alias headers became `using game::X;` declarations before they were deleted.
- The `Draw_Shape` statics were deleted in Task 12, not Task 7.
- Task 12 landed as three commits.
- The legacy statics `Scale` and `FontStyleFor` were renamed `Gauge_Scale` and `Font_Style_For`
  during the migration.
- A final fix wave tidied the interface: `DrawButtonBox` lost the print flags neither game read,
  `game::IndexOf` became `PaletteIndexOf` (it clashed with `base::IndexOf`), every widget reads its
  skin through one `skin()` accessor, and `FakeWidgetSkin::kRedAlertMetrics` is the fake's default
  metrics.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development
> (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use
> checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the `game::*<Skin>` widget templates and the `WidgetSkin` concept with plain
`game::` widget classes that draw through an abstract `game::WidgetSkin` interface, which
`ra::UiSkin` and `td::UiSkin` implement.

**Architecture:** First the four per-game types the skins expose (`LabelData`, `PrintFlags`, `Font`,
`TextColor`) become game-neutral, so the interface can use them. Then the interface is added beside
the existing static functions, and each game's `UiSkin` implements it by forwarding to them. The
widgets then move to the interface one at a time: each takes a `const WidgetSkin&` as its first
constructor argument and keeps a pointer to it (option 1 of the 2026-10-21 discussion), its bodies
move from the header into a `.cc` in `game_ui`, and its test switches from a static test skin to a
shared fake. Callers pass their game's skin, a constant-initialized `kUiSkin`. The last task deletes
the concept, the static functions and the per-game aliases.

**Tech Stack:** C++23, GoogleTest, the GCC build (`build/`), the strict clang build
(`build-strict`), `tools/ui_check.py` (rendering).

**Spec:** the user's request of 2026-10-21 ("Is it time to have proper interface instead of
templates and both games can implement it differently?" and "write the plan with option 1": each
widget stores the skin it is given at construction). This document is the spec.

## Global Constraints

- Every commit builds with GCC (`cmake --build build --parallel 22`) and with the strict build
  (`cmake --build build-strict --parallel 14 -- -k 0`, in the foreground), and passes `ctest` in
  both. Use `tools/strict_tu.py <files>` in the edit loop.
- Rendering is unchanged: `tools/ui_check.py` passes for both games after every task without
  `--accept`, and the golden text-style tests (`ra/ui/text_printer_test.cc`,
  `td/ui/text_printer_test.cc`) pass unedited.
- Save games are unchanged: no task touches what a save holds; `ra_save_fixture_test` and
  `td_save_fixture_test` pass without a new `kSaveGameVersion`.
- New and modernized names follow the Google style: the interface's functions are `DrawShape()`,
  `TextString()`, and so on. Legacy names the plan does not touch (`TPF_*`, `RemapControlType`,
  `FontType` enumerators) stay.
- The widgets stay in namespace `game`; the interface does not include anything from `ra/` or `td/`
  (`tools/check_layers.py`).
- Format with `git clang-format -f -- <files>`; `clang-format -i` for new files.
- No commit trailers. Messages follow `git log`: imperative subject, prose body.

## Review Focus

1. **Static widgets built before the game.** The sidebar's `ShapeButton`s (`ra/map/sidebar.h`
   `UpButton`, `DownButton`, `Repair`, `Upgrade`, `Zoom`) are static and built before `main()`. The
   skin they are given must exist then: `kUiSkin` is `inline constexpr`, never a `Game` member or a
   `base::Installed` scope. Task 5's `static_assert` and Task 7's build check it.
2. **Copying and moving widgets.** A reference member would delete every widget's assignment. The
   widgets store `const WidgetSkin* skin_` (never null) and keep the copy and move operations they
   have today; Task 6 Step 1 asserts it for `CheckBox`.
3. **The games' different metrics.** Tiberian Dawn's gauge thumb grabs 8 pixels to Red Alert's 4,
   its edit fields pad 2 to Red Alert's 1, and its lists keep the selection on an out-of-range pick
   where Red Alert's select the first line. Each widget's test runs against a fake whose metrics
   differ from its defaults (Tasks 9, 10, 11).
4. **A font round trip.** A widget's `FontId` given back to the game must name the font it was built
   with; `IconListClass` compares `font() == FontType::kType` and must still compile and hold. Task
   3 tests both.
5. **The wrong colour alternative.** Red Alert's skin must never be handed a palette index nor
   Tiberian Dawn's a colour scheme; each skin reads the colour with `std::get_if` and `CHECK`s it,
   not `std::get` (which throws). Task 4 tests the accessor.

---

## Findings

Measured 2026-10-21 on `e906dc12`.

The skin is a struct of static functions, types and constants (`ra/ui/ui_skin.h`, `td/ui/ui_skin.h`,
119 and 116 lines). Nine widget templates in `src/game/ui/` (2,600 lines of headers) call 27 of its
members; the concept checks only `Draw_Shape()`. Each game aliases the specializations
(`ra/ui/text_button.h`: `using TextButton = game::TextButton<UiSkin>;`), and twelve game classes
derive from them: `IconListClass`, `CheckListClass`, `ColorListClass`, `MusicListClass`,
`EListClass` and `DropListClass`, `TDropListClass`, `WOLEditClass` in Red Alert, and
`MusicListClass`, `CheckListClass`, `ColorListClass`, `EListClass` in Tiberian Dawn. Red Alert code
also calls `UiSkin::Draw_List_Entry()` directly (`ra/ai/trigger_type.cc`, `ra/ai/team_type.cc`,
`ra/editor/trigger_type_dialog.cc`).

The skin's members split into four kinds:

| Kind             | Members                                                                                                                                                                                                                                                                                                                      | Same in both games?                                           |
| ---------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| Drawing and text | `Draw_Shape`, `Text_String`, `Text_Width`, `Text_Height`, `Draw_Button_Box`, `Print_Button_Text`, `Scale`, `Draw_Gauge_Box`, `Gauge_Fill_Color`, `FontStyleFor`, `Edit_Flags`, `Edit_Default_Color`, `Draw_Edit_Box`, `Draw_Edit_Text`, `Draw_List_Box`, `Draw_List_Entry`, `Print_Label`, `Print_Clipped`, `Draw_Check_Box` | Signatures yes, bodies no: these become the virtual functions |
| Constants        | `kTextNone` (0 in both), `kGaugeThumbPixels` (4 / 8), `kEditHeightPad` (1 / 2), `kListOutOfRangeSelectsFirst` (true / false)                                                                                                                                                                                                 | `kTextNone` yes; the rest become `WidgetMetrics`              |
| Types            | `PrintFlags`, `Font`, `TextColor`, `LabelData`                                                                                                                                                                                                                                                                               | See below                                                     |
| Game-only        | `kEditorListTabStops` (Red Alert)                                                                                                                                                                                                                                                                                            | Not used by the widgets; stays on `ra::UiSkin`                |

The four types are what keeps the widgets templates:

- **`PrintFlags`** is each game's `TextPrintType`. The two enums are identical, value for value
  (`ra/core/defines.h:2053`, `td/core/defines.h:1648`). One copy can move to `game/ui`.
- **`Font`** is each game's `FontType`, and the games have different fonts (Red Alert's `kEditor`,
  `kMetal12`, `kType`; Tiberian Dawn's `kGreen12`, `kGreen12Gradient`). The widgets only store a
  font, hand it back to the skin and compare it, so an opaque id that converts from either enum
  serves them. It follows `base::kIsFlagEnum`'s opt-in pattern (`base/flags.h`).
- **`TextColor`** is Red Alert's `RemapControlType*` (a colour scheme) and Tiberian Dawn's
  `PaletteIndex`. `RemapControlType` (`ra/core/defines.h:2570`) is plain data, palette indices and
  tables, with nothing Red Alert-specific; it moves to `game/ui`, and the colour becomes a variant
  of the two.
- **`LabelData`** is message-list state parked on `TextLabel`: Red Alert's timeout and message id,
  Tiberian Dawn's timeout, received segments and CRC (`ra/ui/msglist.cc`, `td/ui/msglist.cc`). It
  belongs to the message lists, which get a `TextLabel` subclass of their own.

## Decisions

- **The interface:** `class game::WidgetSkin` with `constexpr WidgetSkin() = default;`, a protected
  non-virtual defaulted destructor and the copy operations deleted. The destructor stays trivial so
  a skin can be `constexpr`; nobody deletes a skin through the interface.
- **The skin objects:** `inline constexpr UiSkin kUiSkin{};` in each game's `ui/ui_skin.h`. Callers
  write `TextButton ok(kUiSkin, kOkButtonId, ...)`. A test passes a `FakeWidgetSkin`.
- **The widget's copy:** `const WidgetSkin* skin_` set from the constructor's
  `const WidgetSkin& skin`, read through a protected `const WidgetSkin& skin() const`.
- **The migration window:** until Task 12, each `UiSkin` has both the legacy static functions (for
  the widgets not yet moved) and the virtual overrides, which forward to them. The concept is
  renamed `StaticWidgetSkin` in Task 5 so the interface can take the name `WidgetSkin`.
- **Bodies move out of the headers.** Each moved widget gets a `.cc` in `src/game/ui/`, picked up by
  the `GAME_UI_SOURCES` glob; `button.cc` and `control.cc` are the pattern.
- **The per-game aliases go last** (Task 12). Until then `ra::CheckBox` is
  `using CheckBox = game::CheckBox;`, so the per-widget tasks touch only construction sites.

## File Structure

| File                                                   | Responsibility                                                                       |
| ------------------------------------------------------ | ------------------------------------------------------------------------------------ |
| `src/game/ui/text_print_type.h` (new)                  | `game::TextPrintType`, the print style flags, shared by both games                   |
| `src/game/ui/font_id.h` (new), `font_id_test.cc`       | `game::FontId` and `game::kIsFontEnum`                                               |
| `src/game/ui/text_color.h` (new), `text_color_test.cc` | `game::RemapControlType` (moved) and `game::TextColor`                               |
| `src/game/ui/widget_skin.h`                            | The `WidgetSkin` interface and `WidgetMetrics` (the concept, renamed, until Task 12) |
| `src/game/ui/fake_widget_skin.h` (new)                 | `game::FakeWidgetSkin`, a recording fake for the widget tests                        |
| `src/game/ui/<widget>.h`, `<widget>.cc` (new)          | Each widget as a plain class                                                         |
| `src/{ra,td}/ui/ui_skin.{h,cc}`                        | `UiSkin final : public game::WidgetSkin`, `kUiSkin`                                  |
| `src/{ra,td}/ui/msglist.{h,cc}`                        | `MessageLabel`, the label with the list's own fields                                 |

---

### Task 1: Message lists keep their own label data

**Files:**

- Modify: `src/game/ui/text_label.h` (drop `label_data()`, `label_data_` and `final`),
  `src/game/ui/text_label_test.cc`, `src/{ra,td}/ui/ui_skin.h` (drop `LabelData`)
- Modify: `src/ra/ui/msglist.{h,cc}`, `src/td/ui/msglist.{h,cc}`
- Test: `src/td/ui/msglist_test.cc`

**Interfaces:**

- Produces: `ra::MessageLabel final : public TextLabel` with `int64_t expires_at()` /
  `set_expires_at(int64_t)` (0 = never; was `UserData1`) and `int32_t id()` / `set_id(int32_t)` (was
  `UserData2`). `td::MessageLabel final : public TextLabel` with `expires_at` (was `UserData`),
  `uint8_t segments()` / `set_segments(uint8_t)` and `uint16_t crc()` / `set_crc(uint16_t)`. Each
  takes `TextLabel`'s constructor arguments.

- [ ] **Step 1:** Run `td/ui/msglist_test.cc`'s five `TdMessageListTest`s, which pin the segments
      and CRC merging that reads Tiberian Dawn's label data; they pass on today's code and must pass
      unedited after Step 3. Red Alert's message list has no test; the build and `tools/ui_check.py`
      cover it.
- [ ] **Step 2:** Declare `MessageLabel` in each `msglist.h`, store every label the list reads
      message data from as one (`Labels`, and `EditLabel` where it reads them), and replace each
      `label_data().X` with the accessor. Tiberian Dawn's "force it to be removed" assignments
      become `set_expires_at(1)`.
- [ ] **Step 3:** Remove `LabelData` from both skins, `TextLabel` and the test skin in
      `text_label_test.cc`; `TextLabel` is no longer `final`.
- [ ] **Step 4:** GCC build, `ctest`, strict build. Expected: all pass.
- [ ] **Step 5:** Commit: "Keep the message lists' data on their own labels".

### Task 2: Share TextPrintType

**Files:**

- Create: `src/game/ui/text_print_type.h`
- Modify: `src/ra/core/defines.h:2050-2071`, `src/td/core/defines.h:1645-1666`

**Interfaces:**

- Produces: `enum class CNC_FLAG_ENUM game::TextPrintType` with the existing `TPF_*` enumerators and
  values, registered with `base::kIsFlagEnum`. Each game's `defines.h` writes
  `using game::TextPrintType;` and `using enum game::TextPrintType;`, so `TextPrintType` and
  `TPF_CENTER` still resolve in `ra::` and `td::`.

- [ ] **Step 1:** Move Red Alert's definition (with its comment) to the new header; delete both
      games' definitions and registrations; add the using-declarations.
- [ ] **Step 2:** GCC build, `ctest` (the golden text-style tests pass unedited), strict build.
- [ ] **Step 3:** Commit: "Share one TextPrintType between the games".

### Task 3: FontId

**Files:**

- Create: `src/game/ui/font_id.h`, `src/game/ui/font_id_test.cc` (add to `game_ui_test`)
- Modify: `src/ra/core/defines.h`, `src/td/core/defines.h` (register `FontType`)

**Interfaces:**

- Produces:

```cpp
namespace game {
template <class E>
inline constexpr bool kIsFontEnum = false;
template <class E>
concept FontEnum = std::is_enum_v<E> && kIsFontEnum<E>;

// A game's font as the widgets carry it: the value of the game's FontType,
// which only that game turns back into a font.
class FontId {
 public:
  template <FontEnum E>
  constexpr FontId(E font);  // Implicit, so a FontType argument converts.
  template <FontEnum E>
  [[nodiscard]] constexpr E As() const;
  friend constexpr bool operator==(FontId, FontId) = default;
 private:
  int value_;
};
}  // namespace game
```

Each game: `template <> inline constexpr bool game::kIsFontEnum<ra::FontType> = true;` (and `td::`).

- [ ] **Step 1:** Write `font_id_test.cc`, with a test-local `enum class TestFont { kA, kB }`
      registered as a font enum and an unregistered `enum class Other { kA }`:
      `EXPECT_EQ(FontId(TestFont::kB).As<TestFont>(), TestFont::kB)`;
      `EXPECT_TRUE(FontId(TestFont::kA) == TestFont::kA)`;
      `EXPECT_FALSE(FontId(TestFont::kA) == TestFont::kB)`;
      `static_assert(!std::is_convertible_v<Other, FontId>)`. Run it: fails to compile.
- [ ] **Step 2:** Write `font_id.h`; the converting constructor carries
      `// NOLINT(google-explicit-constructor)` with the reason. Register both `FontType`s.
- [ ] **Step 3:** Run `game_ui_test`: passes. Strict-check the new files with `tools/strict_tu.py`.
- [ ] **Step 4:** Commit: "Add FontId, a font the shared widgets can carry".

### Task 4: TextColor

**Files:**

- Create: `src/game/ui/text_color.h`, `src/game/ui/text_color_test.cc` (add to `game_ui_test`)
- Modify: `src/ra/core/defines.h:2565-2586` (move `RemapControlType` out)

**Interfaces:**

- Produces: `struct game::RemapControlType` (moved unchanged, `using game::RemapControlType;` in
  `ra/core/defines.h`), and
  `using game::TextColor = std::variant<engine::gfx::PaletteIndex, const RemapControlType*>;`.
  Helpers the skins use: `const RemapControlType& SchemeOf(const TextColor&)` and
  `engine::gfx::PaletteIndex IndexOf(const TextColor&)`, each `CHECK`ing that the colour holds that
  alternative.

- [ ] **Step 1:** Write `text_color_test.cc`: `IndexOf(TextColor{PaletteIndex{12}})` is
      `PaletteIndex{12}`; `&SchemeOf(TextColor{&scheme}) == &scheme`; a `RemapControlType*`
      (non-const) converts to `TextColor`; `EXPECT_DEATH(IndexOf(TextColor{&scheme}), "")`. Run it:
      fails to compile.
- [ ] **Step 2:** Move the struct, write the header. Run the test: passes.
- [ ] **Step 3:** GCC build, `ctest`, strict build.
- [ ] **Step 4:** Commit: "Add TextColor, a colour either game's widgets can hold".

### Task 5: The WidgetSkin interface

**Files:**

- Modify: `src/game/ui/widget_skin.h` (rename the concept `StaticWidgetSkin`, update the nine widget
  templates' `template <WidgetSkin Skin>` to match, add the interface)
- Create: `src/game/ui/fake_widget_skin.h`, `src/game/ui/widget_skin_test.cc`
- Modify: `src/{ra,td}/ui/ui_skin.{h,cc}`

**Interfaces:**

- Produces, in `game`:

```cpp
struct WidgetMetrics {
  int gauge_thumb_pixels;                 // A press this near the thumb grabs it.
  int edit_height_pad;                    // Edit field height above the font's.
  bool list_out_of_range_selects_first;   // Else the selection stays.
};

class WidgetSkin {
 public:
  static constexpr int kTextNone = 0;     // Both games' TXT_NONE.
  WidgetSkin(const WidgetSkin&) = delete;
  WidgetSkin& operator=(const WidgetSkin&) = delete;

  virtual WidgetMetrics Metrics() const = 0;
  virtual void DrawShape(PixelView& view, std::span<const std::byte> shapes,
                         int frame, int x, int y) const = 0;
  virtual const char* TextString(int id) const = 0;  // nullptr if none.
  virtual int TextWidth(FontId font, TextPrintType flags,
                        std::string_view text) const = 0;
  virtual int TextHeight(FontId font, TextPrintType flags) const = 0;
  virtual FontStyle FontStyleFor(FontId font, TextPrintType flags) const = 0;
  virtual void DrawButtonBox(PixelView& view, const base::Rect& box,
                             FontId font, TextPrintType flags, bool disabled,
                             bool pressed) const = 0;
  virtual void PrintButtonText(PixelView& view, std::string_view text,
                               base::Point at, FontId font,
                               TextPrintType flags, bool disabled,
                               bool pressed, bool on) const = 0;
  virtual int Scale(int amount, int numerator, int denominator) const = 0;
  virtual void DrawGaugeBox(PixelView& view, const base::Rect& box,
                            bool raised) const = 0;
  virtual engine::gfx::PaletteIndex GaugeFillColor() const = 0;
  virtual TextPrintType EditFlags(TextPrintType flags) const = 0;
  virtual TextColor EditDefaultColor() const = 0;
  virtual void DrawEditBox(PixelView& view, const base::Rect& box) const = 0;
  virtual void DrawEditText(PixelView& view, std::string_view text,
                            base::Point at, int width, TextColor color,
                            FontId font, TextPrintType flags, bool focused,
                            int max_length) const = 0;
  virtual void DrawListBox(PixelView& view, const base::Rect& box) const = 0;
  virtual void DrawListEntry(PixelView& view, std::string_view text,
                             const base::Rect& line, FontId font,
                             TextPrintType flags, bool selected,
                             std::span<const int> tabs) const = 0;
  virtual void PrintLabel(PixelView& view, std::string_view text,
                          base::Point at, TextColor color, FontId font,
                          TextPrintType flags) const = 0;
  virtual void PrintClipped(PixelView& view, std::string_view text,
                            base::Point at, TextColor color, FontId font,
                            TextPrintType flags, int width) const = 0;
  virtual void DrawCheckBox(PixelView& view, const base::Rect& box,
                            bool on) const = 0;

 protected:
  constexpr WidgetSkin() = default;
  ~WidgetSkin() = default;
};
```

`FakeWidgetSkin final : public WidgetSkin`: a constructor taking `WidgetMetrics` (default
`{4, 1, true}`), overrides that record their last arguments in public fields named after the
function (`last_check_box`, `last_button_text`, ...) and a call count per function, `TextString()`
returning `"text <id>"` (nullptr for 999), `TextWidth()` returning `6 * text.size()`, `TextHeight()`
8, `Scale()` exact integer arithmetic. `ra::UiSkin final : public game::WidgetSkin` and `td::UiSkin`
likewise, each with `inline constexpr UiSkin kUiSkin{};` after the class; the overrides forward to
the static functions, converting `FontId` with `As<FontType>()` and `TextColor` with `SchemeOf()`
(Red Alert) or `IndexOf()` (Tiberian Dawn).

- [ ] **Step 1:** Write `widget_skin_test.cc`: `static_assert(!std::is_abstract_v<FakeWidgetSkin>)`;
      `static_assert(std::is_trivially_destructible_v<FakeWidgetSkin>)`;
      `constexpr FakeWidgetSkin kSkin{};` compiles; `kSkin.Metrics().gauge_thumb_pixels == 4`. Run
      it: fails to compile.
- [ ] **Step 2:** Rename the concept, add the interface and the fake, make both `UiSkin`s implement
      it. `static_assert(std::is_trivially_destructible_v<UiSkin>)` in each `ui_skin.cc`.
- [ ] **Step 3:** GCC build, `ctest`, strict build.
- [ ] **Step 4:** Commit: "Add the WidgetSkin interface beside the static skins".

### Tasks 6-11: Move the widgets onto the interface

One task per row, in this order, each the same five steps. Each widget's constructor gains
`const WidgetSkin& skin` as its first parameter; `Font` parameters become `FontId`, `PrintFlags`
become `TextPrintType`, `TextColor` becomes `game::TextColor`.

| Task | Widget(s)                          | Game code that changes besides constructions                                                                                                                                                              | Statics removed from both skins                                                                         |
| ---- | ---------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| 6    | `CheckBox`                         | none                                                                                                                                                                                                      | `Draw_Check_Box`                                                                                        |
| 7    | `ShapeButton`                      | the static sidebar buttons pass `kUiSkin`                                                                                                                                                                 | `Draw_Shape`                                                                                            |
| 8    | `TextLabel`                        | `ra::MessageLabel`, `td::MessageLabel` constructors; `msglist.cc` reads `color()` through `SchemeOf()`/`IndexOf()` and `font()` through `As<FontType>()`                                                  | `Print_Label`, `Print_Clipped`                                                                          |
| 9    | `Gauge`, `TriColorGauge`, `Slider` | none                                                                                                                                                                                                      | `Scale`, `Draw_Gauge_Box`, `Gauge_Fill_Color`, `kGaugeThumbPixels`                                      |
| 10   | `EditField`                        | `DropListClass`, `TDropListClass`, `WOLEditClass`; `set_color()` callers in `ra/net/`                                                                                                                     | `Edit_Flags`, `Edit_Default_Color`, `Draw_Edit_Box`, `Draw_Edit_Text`, `FontStyleFor`, `kEditHeightPad` |
| 11   | `ListBox`                          | the five Red Alert and four Tiberian Dawn subclasses; `IconListClass`, `ColorListClass` read `font()` through `As<FontType>()`; the direct `UiSkin::Draw_List_Entry` calls become `kUiSkin.DrawListEntry` | `Draw_List_Box`, `Draw_List_Entry`, `kListOutOfRangeSelectsFirst`                                       |

`TextButton` moves in Task 12 with the cleanup, because it is the widget with the most callers
(about 370) and the last user of `Text_String`, `Text_Width`, `Text_Height`, `Draw_Button_Box` and
`Print_Button_Text`.

- [ ] **Step 1: Rewrite the test against the fake.** Replace the widget's test skin with
      `FakeWidgetSkin` and construct the widget with it. Keep every existing assertion. Add the
      Review Focus cases for the task: Task 6:
      `static_assert(std::is_copy_constructible_v<CheckBox> == <today's value>)`, the same for move,
      so the pointer member changes nothing. Task 9: a press 6 pixels past the thumb's start grabs
      the thumb of a gauge built with `FakeWidgetSkin({.gauge_thumb_pixels = 8, ...})` and misses a
      default one's. Task 10: with `edit_height_pad = 2` an edit field is 1 pixel taller than
      with 1. Task 11: with `list_out_of_range_selects_first = false` an out-of-range
      `SelectItem(int)` keeps the selection; with `true` it selects line 0. Run `game_ui_test`:
      fails to compile.
- [ ] **Step 2: Make the widget a class.** Drop the template head, the
      `NOLINTBEGIN/END(portability-template-virtual-member-function)` pair and `this->`; store
      `skin_`; call `skin().DrawCheckBox(...)` and friends. Move every member function body longer
      than an accessor into `src/game/ui/<widget>.cc`, in declaration order.
- [ ] **Step 3: Update the game.** Each game's alias header becomes
      `using CheckBox = game::CheckBox;`. Build, and fix each construction the compiler reports by
      passing `kUiSkin` first, plus the column-three changes. Delete the skin statics in column four
      from both games' `ui_skin.{h,cc}`, inlining their bodies into the overrides that forwarded to
      them.
- [ ] **Step 4: Verify.** GCC build, `ctest`, strict build, then `tools/ui_check.py` for both games:
      every screenshot matches its recorded hash.
- [ ] **Step 5: Commit:** "Draw the <widget> through the WidgetSkin interface".

### Task 12: TextButton and the cleanup

**Files:**

- Modify: `src/game/ui/text_button.{h,cc}`, `text_button_test.cc`, `widget_skin.h`,
  `src/{ra,td}/ui/ui_skin.{h,cc}`, every file that names a per-game widget alias, `CLAUDE.md`
- Delete:
  `src/{ra,td}/ui/{checkbox,edit_field,gauge,list_box,shape_button,slider,text_button,text_label}.h`

- [ ] **Step 1:** Move `TextButton` as in Tasks 6-11 (two commits' worth of call sites, one commit).
      Its test adds: a button built from text id 999 (the fake's missing text) is blank and
      `FittedWidth()` wide for an empty caption, i.e. 8 pixels.
- [ ] **Step 2:** Delete the `StaticWidgetSkin` concept and the remaining statics and type aliases
      (`Font`, `PrintFlags`, `TextColor`, `kTextNone`) from both skins; `UiSkin` keeps only its
      overrides and Red Alert's `kEditorListTabStops`. Rewrite `widget_skin.h`'s file comment: the
      interface, who implements it, and that `kUiSkin` is constant-initialized for the static
      sidebar buttons.
- [ ] **Step 3:** Replace the per-game aliases with the `game::` names (`TextButton` →
      `game::TextButton`; compiler-driven, the alias headers deleted first) and fix the includes
      `misc-include-cleaner` reports.
- [ ] **Step 4:** In `CLAUDE.md`'s Architecture, change `game/ui/`'s line from "the widgets as
      templates over each game's UiSkin (...), aliased per game" to "the widgets, which draw through
      the WidgetSkin interface each game's UiSkin implements".
- [ ] **Step 5:** GCC build, `ctest`, full strict build, `tools/ui_check.py` for both games.
- [ ] **Step 6:** Commit Step 1 as "Draw the TextButton through the WidgetSkin interface" and Steps
      2-4 as "Retire the static widget skins".
