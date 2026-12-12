# AGENTS.md

C++23 port of EA's Command & Conquer Red Alert and Tiberian Dawn using SDL2. Legacy 1990s game code
being modernized incrementally.

## Quick Reference

```bash
# Set this once per terminal session (works on Linux and macOS):
JOBS=$(($(getconf _NPROCESSORS_ONLN) / 2))
```

| Target                 | Command                                                                          | Output                                     |
| ---------------------- | -------------------------------------------------------------------------------- | ------------------------------------------ |
| Both games             | `cmake -Bbuild -G Ninja && cmake --build build --parallel $JOBS`                 | `build/src/ra/rasdl`, `build/src/td/tdsdl` |
| Red Alert only         | `cmake --build build --parallel $JOBS --target rasdl`                            | `build/src/ra/rasdl`                       |
| Tiberian Dawn only     | `cmake --build build --parallel $JOBS --target tdsdl`                            | `build/src/td/tdsdl`                       |
| Fast build (no checks) | `cmake -Bbuild -G Ninja -DSTRICT_CHECKS=OFF`                                     | Disables clang-tidy and warnings           |
| Unoptimized (stepping) | `cmake -Bbuild -G Ninja -DCMAKE_BUILD_TYPE=Debug`                                | `-O0 -g`; see the warning below            |
| With ASan              | `cmake -Bbuild -G Ninja -DENABLE_ASAN=ON`                                        | Memory debugging                           |
| Clean rebuild          | `rm -rf build && cmake -Bbuild -G Ninja && cmake --build build --parallel $JOBS` |                                            |

**Run and benchmark only optimized builds; the build type defaults to `RelWithDebInfo`.** `Debug` is
for stepping in a debugger: the tree's bounds checks (`base::At`, the checked container accessors,
the span `CHECK`s) sit in the innermost loops of LCW decompression, Blowfish, SHA-1 and the paletted
blit, and unoptimized a saved game loads about 25 times slower and the intro movie cannot decode in
real time (`docs/STARTUP_PERF_PLAN.md` has the measurements). The worst kernels are compiled at
`-O2` even in `Debug`, the C++ ones via `optimize_in_debug()` in `cmake/OptimizeInDebug.cmake` and
the Rust ones via `[profile.dev] opt-level = 2` in `src/rust/Cargo.toml`; add a file there only if a
Debug profile shows it hot.

## Build Rules

Dependencies and install commands are in `README.md`. The full strict build (clang-tidy and
warnings) gates every commit.

- **Build with `cmake --build <build-dir>`** and pass ninja flags after `--`
  (`cmake --build <build-dir> -- -d explain`). A bare `ninja` of another version than the one that
  configured the directory rebuilds the whole tree. The cargo step runs on every build, so
  `ninja: no work to do` never prints.
- **Check one file with `tools/strict_tu.py <files>`** in the edit loop: it builds only those
  sources' objects with the strict directory's flags and caches, in seconds, and checks a header
  through its sibling `.cc`. It proves nothing about a changed header's other includers.
- **Keep headers preprocessor-quiet.** One preprocessor warning switches `clang-tidy-cache` off for
  every translation unit that includes the header. The symptom is one
  `ERROR:clang-tidy-cache:Error executing compile command` line per unit, which is noise, not a
  failure.
- **The static analyzer runs shallow locally and deep in CI,** so a finding can appear only in CI;
  `-DCLANG_ANALYZER_MODE=deep` reproduces it.
- **Keep strict directories on `RelWithDebInfo` and let them rebuild incrementally.** They share one
  clang-tidy cache only at the same build type, and a `clean` throws away analysis nothing can
  restore. Editing `.clang-tidy` re-checks the whole tree by itself.

Read `docs/BUILD_CACHES.md` when every build rebuilds everything, when `ERROR:clang-tidy-cache`
appears, when two strict directories do not share their clang-tidy cache, to reproduce a CI-only
analyzer finding on one file, or to install `ccache`, `clang-tidy-cache` or `mold`.

## Architecture

All source lives under `src/`. CMake targets are named after the folder: `base`, `engine_<folder>`,
`game_<folder>`, and `engine_vqa` for `engine/video/vqa/`.

```
base/        vocabulary types and small value classes; strings/ [depends: abseil, magic_enum]
engine/      the shared libraries, one folder per domain
  platform/  OS services; win32/ is the Win32 API emulation [depends: base]
  stream/    ByteSink/ByteSource/ByteStream and their adapters [depends: engine_platform]
  codec/     compression, encoding, the .AUD decoders (links lzo, engine_rs_cxx) [depends: engine_stream]
  crypto/    Blowfish, SHA-1, PKey over Rust kernels (links engine_rs_cxx); sibling of codec/,
             neither includes the other [depends: engine_stream]
  file/      disk and game files, MIX archives, search paths, string table, INI [depends: engine_codec, engine_crypto]
  net/       packets and sockets; serial/ is the null-modem driver [depends: engine_platform]
  gfx/       pixel buffers and everything that draws into them; no SDL [depends: engine_file]
  audio/     the audio mixer (links SDL2) [depends: engine_file, engine_codec]
  window/    the SDL2 window: presenting, palette, cursor, keyboard, event loop [depends: engine_gfx]
  video/     movie-file glue for VQA playback (links SDL2) [depends: engine_file, engine_audio, engine_vqa]
    vqa/     the standalone VQA codec, a library of its own [depends: engine_stream, engine_codec, SDL2]
game/        the code both games share, namespace game::, above the engine and below the games
  core/      containers, object pools, the frame clock, cell/pixel sizes [depends: base, engine_stream]
  sim/       direction types, the shared simulation enums, small simulation helpers [depends: game_core]
  ui/        input, gadgets and widgets, which draw through the WidgetSkin interface each game's
             UiSkin implements; the standard palette color names [depends: game_core]
rust/        engine_rs, the Rust kernels behind codec/, crypto/ and vqa/, linked through the cxx
             bridge as CMake target engine_rs_cxx (Corrosion) [depends: nothing in the tree]
ra/          Red Alert, namespace ra:: [depends: game_core, game_sim, game_ui, engine_net, engine_window, engine_video]
td/          Tiberian Dawn, namespace td:: [depends: the same as ra/]
```

The `[depends: ...]` lists are enforced: `tools/check_layers.py` (the `engine_layers_test` ctest)
reads the table in `tools/engine_layout.py` and fails on an include of a folder the file's own
library does not link, on `ra/` and `td/` including each other, on `game/` including either, and on
a header guard that does not match its path.

Each game's code is in one flat namespace (only `main`/`WinMain` stay global). Both games use the
same subfolders, for navigation only: `objects/` (the object hierarchy, types, houses), `data/` (the
`*data.cc` tables, rules, INI), `map/` (the display chain, layers, pathfinding), `ai/` (teams,
triggers, scenario), `ui/` (widgets, dialog helpers), `screens/` (menus, full-screen dialogs),
`net/`, `editor/`, `saveload/`, `assets/`, `startup/` (main, init, the main loop), `core/` (defines,
inline helpers, heaps) and `debug/`; Red Alert also has `wol/` (Westwood Online).

**Class hierarchy:**
`AbstractClass → ObjectClass → TechnoClass → FootClass → InfantryClass/AircraftClass/DriveClass` and
`TechnoClass → BuildingClass`. Heavy virtual function usage.

**Naming (legacy convention):** Existing classes end in `Class`, type definitions end in `Type` or
`TypeClass`, and enums often end in `Type`. This describes the original code — new code is not
required to follow these suffixes (see [Naming](#naming) below).

## Code Style & Documentation

**Follow [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)** (primary) and
[C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines). If they
conflict, ask user.

### Naming

Use [Google C++ naming](https://google.github.io/styleguide/cppguide.html#Naming) for new and
modernized code:

| Entity                  | Style                               | Example                              |
| ----------------------- | ----------------------------------- | ------------------------------------ |
| Functions               | `PascalCase`                        | `AttachObject()`, `DetachObject()`   |
| Accessors / mutators    | named like the variable             | `attached_count()`, `set_count(int)` |
| Variables (local/param) | `snake_case`                        | `cargo_hold`, `target_cell`          |
| Class data members      | `snake_case_` (trailing underscore) | `attached_count_`, `cargo_hold_`     |
| Constants               | `kPascalCase`                       | `kMaxPassengers`                     |
| Enumerators             | `kPascalCase`, always qualified     | `MultiStyle::kAnd`                   |
| Classes / types         | `PascalCase`                        | `Cargo`, `RTTIType`                  |

Legacy code uses `PascalCase` methods/members (`How_Many()`, `Quantity`) — leave it unless you are
modernizing that code, then rename to the Google scheme. Do not mass-rename untouched legacy code.

New and modernized enums are `enum class` with `kPascalCase` enumerators written `Enum::kName`; do
not add `using enum`. Legacy enums still carry `SCREAMING_CASE` enumerators hoisted by a
`using enum` after the definition; `/rename-google-style` converts them.

### Classes

In a `class`, every data member is private (not protected) and reached through accessors; only
constants may be public. A type that is only passive data is a `struct` with public `snake_case`
fields. Declarations follow the style guide's
[Declaration Order](https://google.github.io/styleguide/cppguide.html#Declaration_Order), and a
`.cc` defines its functions in the order its header declares them. `/restructure-class` applies this
to legacy classes.

### Includes

Chromium-style paths relative to the `src/` include root (configured via
`include_directories(${CMAKE_SOURCE_DIR}/src)`), so omit the `src/` prefix:

```cpp
#include "ra/objects/object.h"      // Correct
#include "engine/gfx/pixel_buffer.h"
#include "object.h"                 // WRONG - no relative paths
#include "src/ra/objects/object.h"  // WRONG - src/ is the include root, don't repeat it
```

clang-tidy's `misc-include-cleaner` requires every `.cc` file to include the headers it uses
directly and nothing more. It misses three kinds of use: a complete type needed only for an implicit
derived-to-base conversion, a header that supplies template definitions for an explicit
instantiation, and a comparison C++20 rewrites to a header's `operator<=>` (`ra/map/power.cc`'s
`Power_Fraction() < 1`). Keep those with `#include "base/fixed.h"  // IWYU pragma: keep`.

### New Files

- NO Electronic Arts copyright header (only applies to original EA code)
- Use `#ifndef` guards: `<PROJECT>_<PATH>_<FILE>_H_` (e.g., `CNC_RED_ALERT_BASE_TYPES_H_`,
  `CNC_RED_ALERT_ENGINE_GFX_PIXEL_BUFFER_H_`); `engine_layers_test` fails on a guard that does not
  match its path, so a moved header needs its guard renamed

### Documentation (Google Style - REQUIRED for new code)

```cpp
// File: Brief description of the collection of abstractions.

// Class: Purpose and usage. Include example for complex APIs.
//
// Example:
//   MyClass obj(args);
//   obj.DoThing();
class MyClass {

// Function declaration (.h): What it does, inputs, outputs, nullptr handling.
// Returns the cell at coordinates, or nullptr if out of bounds.
CellClass* Get_Cell_At(int x, int y);

// Function definition (.cc): HOW it works, not WHAT (don't repeat .h comment).
// IMPORTANT: If a .cc file has a "what" comment on a function that belongs
// in the .h declaration, MOVE it to the .h file—don't just delete it.

// Variables: Document sentinel values.
int max_units_;      // -1 means unlimited
ObjectClass* sel_;   // nullptr if nothing selected

// Implementation: Explain WHY, not WHAT.
// Fixed-point math prevents multiplayer desync.
int dist = IsqrtFixed(dx * dx + dy * dy);

// TODO: bug 12345 - Remove after v2 migration.
```

### Safe String Pattern

The C printf family is a clang-tidy error (`cppcoreguidelines-pro-type-vararg`). Format with Abseil,
which checks a literal format against its arguments at compile time:

```cpp
// sprintf(buf, "%s.INI", src)     →  absl::SNPrintF(buf, sizeof(buf), "%s.INI", src);
// std::string result              →  absl::StrFormat("%s.INI", src);
// printf / fprintf(fp, ...)       →  absl::PrintF(...) / absl::FPrintF(fp, ...);
// strcpy + strcat                 →  base::SafeCopy / base::SafeAppend (base/strings/safe_string.h)
// run-time format (string table) →  base::FormatRuntime(Text_String(id), args...) (base/strings/format.h)
```

Game printers (`Fancy_Text_Print`, `Smart_Printf`, `Fatal`, ...) are variadic templates over the
same machinery, so their call sites look unchanged but are type-checked.

## Testing

New code gets unit tests, written with [Google Test](https://google.github.io/googletest/). Beyond
`ctest`:

- **To list the lines no test reaches:** `tools/coverage.py <files>` (its own clang build in
  `build-coverage`; `--tests <regex>` narrows the run, `--release-too` also counts the build without
  the scenario editor and cheat keys). `/cover-files` uses it to take a file to 100%.
- **Code that blocks in its own loop until the player answers** (a dialog, a menu, a timed screen):
  test it with `UiFixture` (`<game>/startup/ui_test_util.h`). Queue a `ScriptedPlayer` script, call
  the dialog, check what it did, as `ra/screens/special_options_test.cc` does. A loop the script
  cannot end throws `ScriptOverrun`.
- **After changing what a screen looks like:** `tools/ui_check.py`, which replays the scripts in
  `src/<game>/testdata/ui/` and compares screenshots; `--accept` records a change that was meant. It
  needs the game data, so it is not a ctest.
- **After changing what a save holds:** bump `kSaveGameVersion` and regenerate the fixture as
  `src/<game>/testdata/README.md` says, or `<game>_save_fixture_test` fails.
- **After touching `ra/net/`, `EventClass` or anything a packet carries:** `tools/net_check.py`,
  which plays a two-player game between two local instances and requires identical per-frame logs.

`docs/TEST_HARNESS_PLAN.md` has the design of the fixture and the script tools.

## Abseil

Auto-fetched via CMake. Prefer Abseil over std or custom implementations: `absl/log/log.h`,
`absl/log/check.h`, `absl/strings/` (`StrCat`, `StrSplit`, `StrFormat`, `AsciiStrToLower`) and
`absl/container/` (`flat_hash_map`, `flat_hash_set`).

**Strings:** a temporary string is a `std::string` built with Abseil functions
(`std::string lower = absl::AsciiStrToLower(input);`), never `strdup`/`free`.

**Logging:** use `DLOG` for debug messages; the original game kept most logging out of release
builds, and `DLOG` compiles out the same way. `CHECK` is for programmer errors and invariants, not
for validating user input.

## magic_enum

Auto-fetched via CMake (`magic_enum::magic_enum`, linked into `rasdl`). Enums hold only real values:
no `X_FIRST`/`X_COUNT` sentinels and no aliases. A negative `X_NONE` is fine; the build sets
`MAGIC_ENUM_RANGE_MIN=0`, so reflection sees exactly the index values 0..N-1 (and
`enum_name(X_NONE)` is empty).

- Array size or count: `magic_enum::enum_count<E>()`. It is a `size_t`; when comparing with an `int`
  index write `static_cast<int>(magic_enum::enum_count<E>())` rather than adding a sign-compare
  warning.
- Iteration: `for (E e : magic_enum::enum_values<E>())`. First/last value:
  `enum_values<E>().front()` / `.back()`.
- Names in debug output: `magic_enum::enum_name(value)` in `DLOG`.
- Enums with values above 127 need an `enum_range` specialization next to the enum (see VocType and
  TemplateType in `ra/core/defines.h`). Enums whose values are not 0..N-1 (bit flags, shape indices)
  are not index enums; give them constants instead.
- Each reflected enum costs ~40 ms of compile time per translation unit; `defines.h` includes the
  header, `.cc` files that reflect include `magic_enum/magic_enum.hpp` themselves.

## Legacy Code

You will encounter: `strcpy`/`strcat`/`sprintf`, raw `new`/`delete`, C-style casts, globals in
`ra/externs.h`, missing const, `WIN32`/`PORTABLE` ifdefs.

**Acceptable changes:** Safe string functions, buffer overflow fixes, add `override`, IWYU fixes,
self-contained headers, fixed-width integer types (`long` → `int32_t`, etc.).

**Const:** Declare locals, range-for variables and references `const` when they are never modified;
clang-tidy's `misc-const-correctness` enforces it. Write `const` before the type (`const int x`,
`const T* p`); `.clang-format` sets `QualifierAlignment: Left`. Make pointers point to `const` when
the target is never written, though the check does not require it: LLVM 23 misses writes through
`*p++`, so pointee warnings are off. Declare member functions `const` when they leave the object's
state alone; `readability-make-member-function-const` enforces it. A function that exists to change
game, network or UI state stays non-const even if it writes no field of its own — suppress the check
with a comment naming that state.

**Avoid unless requested:** Class hierarchy refactoring, smart pointers everywhere, STL containers
everywhere, removing globals.

## Integer Types

`int` is the default integer type. Other sizes are the fixed-width types of `<cstdint>`, written
without `std::`. Use `int64_t` for a value that could exceed 2^31, intermediate results included.
Unsigned types are for bit patterns, flags and modular arithmetic; a value that is merely
non-negative is signed, with an assertion.

| Legacy Type                 | Replacement                                           |
| --------------------------- | ----------------------------------------------------- |
| `int`                       | Keep as `int`                                         |
| `long` / `long int`         | `int32_t` or `int64_t`                                |
| `unsigned long`             | `uint32_t` (bitfield) or `int32_t`/`int64_t` (number) |
| `short`                     | `int16_t` or `int`                                    |
| `unsigned int/short`        | Prefer signed; `uint*_t` only for bit patterns        |
| `size_t` (index/count/size) | `base::ssize`                                         |

`base::ssize` (`base/types.h`, a `std::ptrdiff_t`; link the `base` library) is the type of indices,
counts and sizes: it compares cleanly with signed values and allows a negative sentinel.

A color that names a palette slot is an `engine::gfx::PaletteIndex` (`engine/gfx/palette_index.h`),
not an integer: the drawing functions, the text printers and the `game::k...` colors
(`game/ui/standard_colors.h`) all use it. Write a literal slot as `PaletteIndex{12}`, a computed one
as `PaletteIndex::FromInt(n)`, and "no color" as `std::optional<PaletteIndex>`, not `-1`. Pixel
data, remap tables and fading tables stay bytes; a player's color choice (`PlayerColorType`) is an
id, not a slot.

Convert between integer types with brace initialization (`int32_t{value}`) when narrowing should
fail to compile, and with `static_cast<int32_t>(value)` when narrowing is intended; C-style casts
are a clang-tidy error. `docs/TYPE_MIGRATION.md` has the full rules.

## Tools Configuration

| Tool       | Config File                          | Notes                                                                                          |
| ---------- | ------------------------------------ | ---------------------------------------------------------------------------------------------- |
| clang-tidy | `.clang-tidy`                        | Many checks disabled for legacy code                                                           |
| IWYU       | `cmake/IWYU.cmake`, `.iwyu_mappings` | Opt-in (`-DENABLE_IWYU=ON`); advice only, never fails                                          |
| cpplint    | `CPPLINT.cfg` (root)                 | `cpplint_test` ctest via `tools/run_cpplint.py`; filters and ratchet in `docs/CPPLINT_PLAN.md` |

## Key Files

| Purpose      | File(s)                                                                         |
| ------------ | ------------------------------------------------------------------------------- |
| Build config | `CMakeLists.txt`, `ra/CMakeLists.txt`, `td/CMakeLists.txt`                      |
| Global state | `ra/externs.h`                                                                  |
| Streams      | `engine/stream/byte_sink.h`, `engine/stream/byte_source.h`                      |
| Graphics     | `engine/gfx/pixel_buffer.h`, `engine/gfx/palette_index.h` (the type of a color) |
| Video        | `engine/video/vqa/vqa_player.h`                                                 |

## TODO List

Open work is kept by Not My TODO's machine-wide store, outside the repository (this repository is
the project `cnc_red_alert`), so nothing about the list is ever committed. Reach it only through the
`notmytodo-store` MCP server's `todo_*` tools, which default to this project; never edit, script or
grep the store's files. `/add-todo` (`.claude/commands/add-todo.md`) has the conventions and the
call for each operation: read it before creating, changing or re-anchoring items.

- **Picking work:** `status: open`, `blocked: false`, `withoutTags: needs-decision`, highest
  priority first, least effort within it.
- **An item tagged `needs-decision` waits for the user.** Fix it only when the user picks it: ask
  what it waits for, record the answer with `todo_decided`, then do the work. If fixing any other
  item turns out to need the user's call, set `toDecide` instead of guessing.
- **Closing an item costs one call and no commit.** Name the item in the message of the commit that
  fixes it (`Fix T-479: Tally Red Alert's vessel kills as vessels`), and in that commit only: the
  store links the newest commit that mentions the id, so refer to an earlier fix by its hash. Then
  make one `todo_update` with `status: fixed`, `resolution` and, when the fix edited or moved the
  anchored lines, the new anchor. Finished items are set to `fixed` for review, never deleted.
- **Record what you notice, in every session.** Something seen while doing another task and not
  fixed as part of it (a bug, a suspicious unchecked value, duplicated code, a missing test, a stale
  comment or doc, a tool that misbehaved) becomes a TODO item rather than a line in the final
  report. When the user is there to answer, ask whether it belongs in the list (one question for
  everything noticed so far) and carry on with the task meanwhile; in auto mode, or when the session
  runs unattended, add it without asking. Either way check for an existing item first and name the
  new ids in the report.

## Git Commits

Commit messages and pull request descriptions carry no `Co-Authored-By` or other AI attribution
lines.
