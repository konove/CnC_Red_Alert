# SDL3 Migration Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or
> superpowers:executing-plans to implement this plan task by task. Steps use checkbox (`- [ ]`)
> syntax for tracking.

**Goal:** Both games, `vqaplay` and the tests build and run on SDL3 instead of SDL2, looking and
sounding the same (T-764).

**Architecture:** SDL2 and SDL3 cannot share a binary, so one commit does the switch. A commit
before it, still on SDL2, puts the code that SDL3 changes behind helpers, so the switch edits fewer
places. SDL stays inside `engine/window/`, `engine/audio/`, `engine/video/` and `vqaplay`.

**Tech stack:** SDL 3.4, Dear ImGui's `imgui_impl_sdlrenderer3`, CMake `FetchContent`.

## Decision

SDL3 comes from the system package, with `FetchContent` as the fallback (user, 2026-12-29). CI
installs `libsdl3-dev` on Linux (Ubuntu 26.04 has 3.4.2) and uses `setup-sdl` elsewhere. Mint 22 has
no package, so it builds the fallback.

## Findings

Checked 2026-12-29 on Mint 22.3 against the SDL 3.4.22 source and with a probe program linked to it.

**The fallback builds here with no new packages.** A static SDL3 configures and builds in 6.5 s. It
needs `SDL_X11_XTEST=OFF`, because `libxtst-dev` is missing and SDL stops without it.

**These changes compile, or nearly do, but behave differently:**

| SDL2                                                  | SDL3                                                                              | What the port does                                                                       |
| ----------------------------------------------------- | --------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- |
| Calls return 0 on success                             | They return `true`                                                                | Turn every `!= 0` and `== 0` check on an SDL call around                                 |
| New textures scale with nearest pixel                 | They scale linearly, which would blur the picture                                 | Set `SDL_SCALEMODE_NEAREST` on `window_texture_` and on `vqaplay`'s texture              |
| Mouse events arrive in game pixels                    | They arrive in window units, as `float`                                           | `WindowDisplay::PumpEvents()` converts them after the overlay has seen them              |
| Text input is on from the start                       | It is off, so Shift+1 would type `1`                                              | `SDL_StartTextInput()` in `WindowDisplay::Init()`                                        |
| `SDL_RenderGetScale()` includes the logical scale     | It does not: it says 1 for a picture drawn twice as large                         | `PictureScale()` divides the logical presentation rectangle's width by the logical width |
| An 8-bit surface is made with a palette               | It has none until `SDL_CreateSurfacePalette()`                                    | One helper makes the surface and its palette                                             |
| The software renderer reports vsync and does not wait | SDL waits out a 60 Hz frame itself (60 presents: 993 ms with vsync, 5 ms without) | `ScriptedWindowDisplay` asks for no vsync, or scripted runs slow down                    |
| The device callback fills a buffer of a fixed size    | It is asked for a varying number of bytes (280 to 768 on this machine's device)   | The mixer always mixes 512 frames at a time, because a fade takes one step per buffer    |
| The device may choose another rate or channel count   | The stream keeps the format asked for and SDL converts                            | `output_spec_` is what `Open()` was asked for                                            |
| `SDL_AudioQuit()` leaves streams alone                | It destroys every stream that is left                                             | Close the mixer before audio quits, as every caller does already                         |
| `SDL_CreateWindow()` takes a position                 | It does not                                                                       | `SDL_SetWindowPosition(CENTERED)` while the window is still hidden                       |

**No change needed:**

- The 512-sample device buffer needs no hint. SDL3 picks 1024 frames at 44.1 or 48 kHz, 21 to 23 ms,
  which is what `AudioMixer::Open()` chose 512 at 22,050 Hz for. Closing the device took 40 ms.
- `SDL_VIDEODRIVER` and `SDL_AUDIODRIVER`, which the tools set, still work: SDL3 falls back to the
  old names.
- Color 0 of a cursor stays see-through, and a keyed blit still leaves color 0 transparent.
- `tools/ui_check.py` hashes should not change: `Display::Capture()` reads the paletted pixels.

**Found on the way:** `startup/sdlstub.cc` no longer includes SDL in either game, so only tests need
the direct link that `ra_engine` and `td_engine` have.

## Global Constraints

- SDL headers are included as `<SDL3/SDL_events.h>`, one per area, never the umbrella `SDL.h`.
- No SDL2 compatibility: no `SDL_oldnames.h`, no version `#if`.
- Game code in `src/ra`, `src/td` and `src/game` gains no SDL include outside tests.
- Every commit passes the strict build and `ctest`.
- Commit messages carry no AI attribution. Only the switch commit is named `Fix T-764: ...`.

## Review Focus

Each has a test in the task that owns the code.

1. Typing a shifted character into a name field gives that character (Task 2, window).
2. A click lands on the game pixel under the mouse at any window size, borders included (Task 2,
   window).
3. A machine with no sound device still opens the window (Task 2, window).
4. The picture stays sharp when scaled up (Task 2, window).
5. Sounds and fades run at the right speed whatever amount the device asks for (Task 2, audio).

## Tasks

### Task 1: Prepare on SDL2

**Files:** `src/engine/audio/audio_mixer.{h,cc}`, `src/engine/video/mixer_vqa_audio.h`,
`src/engine/window/{sdl_util,window_display,headless_display,hardware_cursor}.*`, the test helper
that declares `engine::audio::SilentScore`, and the tests that call `SDL_AudioInit("dummy")`.

**Produces:**

- `void AudioMixer::lock()` and `void AudioMixer::unlock()`, which hold off the audio thread;
  `device_id()` is deleted.
- `static constexpr int AudioMixer::kMixFrames = 512`, used by `Open()`, `OpenWithoutDevice()`,
  `RefillConverter()` and `FadeOut()` in place of `output_spec_.samples`.
- `SdlPtr<SDL_Surface> MakePalettedSurface(int width, int height)` in `sdl_util.h`: an 8-bit surface
  with a 256-color palette, or null.
- `class DummyAudioDriver`, an RAII test helper beside `SilentScore`: starts SDL audio on the dummy
  driver and quits it when destroyed.

Steps:

- [ ] Write `SdlUtilTest.MakesAnEightBitSurfaceWithAPalette` in a new `sdl_util_test.cc`: width 3,
      height 2, 256 palette colors. Run it and see it fail to compile.
- [ ] Add the four pieces above and move the callers over: two `SetVideoMode()`s, `MakeCursor()`,
      the cursor test's `MakeSurface()`, `MixerVqaAudio`, and the audio, theme and focus tests.
- [ ] Run the strict build and `ctest`. Both pass.
- [ ] Commit: `Put the SDL calls that SDL3 changes behind helpers`.

### Task 2: Switch to SDL3

One commit. The steps are in the order that gets each library compiling.

**Files:** `cmake/SDL3.cmake` (new), every `CMakeLists.txt` that names SDL2, every file under `src/`
that includes SDL, `.github/workflows/cmake-multi-platform.yml`, `tools/check_layers.py` and its
test, `README.md`, `AGENTS.md`, `CONTEXT.md`.

#### Build

- [ ] Write `cmake/SDL3.cmake` and include it from the root before ImGui. It declares SDL3 with
      `GIT_TAG release-3.4.22 SYSTEM FIND_PACKAGE_ARGS 3.4 CONFIG`. For the fallback it sets
      `SDL_STATIC=ON` and `SDL_SHARED=OFF`, so the installed games need no library beside them, and
      `SDL_X11_XTEST`, `SDL_TESTS`, `SDL_TEST_LIBRARY`, `SDL_EXAMPLES` and `SDL_INSTALL` to `OFF`.
- [ ] Delete every `find_package(SDL2)`, link `SDL3::SDL3`, and build `imgui_impl_sdlrenderer3.cpp`.
      Move the games' direct SDL link to the test targets that include it. `vqaplay` drops
      `SDL_MAIN_HANDLED` and `SDL_SetMainReady()`.
- [ ] CI: `libsdl3-dev` in both Linux jobs, `version: 3-latest` for `setup-sdl`, and `SDL3.dll` in
      the PATH comment.

#### Audio

**Produces:** `void AudioMixer::Feed(SDL_AudioStream& stream, int bytes_wanted)`, public for tests
as `Mix()` is. It queues whole buffers of `kMixFrames` until at least `bytes_wanted` bytes are
queued, and nothing for 0. The device callback calls it with `additional_amount`.

- [ ] Write `AudioMixerTest.FeedsWholeBuffersForAnyRequest`: on a mono mixer, a request for 0, 100
      and 1,100 bytes queues 0, 1,024 and 2,048 bytes.
- [ ] Replace `device_` with an `SDL_AudioStream* stream_` from `SDL_OpenAudioDeviceStream()`.
      `lock()` and `unlock()` lock that stream, `Pause()` and `Resume()` act on its device, and
      `Close()` destroys it before the channels' converters.
- [ ] Port the converters in `audio_mixer.cc` and `vqa/audio_output.cc` to
      `SDL_CreateAudioStream()`. `movie_test.cc` uses `SDL_AUDIO_UNKNOWN` as the format SDL cannot
      convert to.
- [ ] `engine_audio_test`, `engine_vqa` and `engine_video` tests pass.

#### Window

- [ ] Change `DebugOverlay`'s tests to send events in window units, and drop
      `SDL_RenderLogicalToWindow()` from `MoveMouse()`, which takes `float` window units.
- [ ] Write the tests of the review focus in `display_test.cc` and `debug_overlay_test.cc`:
  - `InitTurnsTextInputOn`: after `Init()` on the dummy driver, `SDL_TextInputActive()` is true for
    the program's window.
  - `AClickReachesTheClientInGamePixels`: 320x200 in a 700x450 window is drawn twice as large with
    borders of 30 and 25; a click at (130, 45) reaches the client at (50, 10).
  - `InitOpensAWindowWithoutSound`: with the audio driver hint naming no driver, `Init()` returns
    true.
  - `AScaledUpPictureStaysSharp`: a 2x2 picture in two colors on an 8x8 target gives only those two
    colors.
- [ ] Port `window_display.cc`. `Init()` starts video, which must succeed, and audio, which may
      fail, with separate `SDL_InitSubSystem()` calls. A new
      `protected virtual bool WantsVsync() const` returns true, and false in
      `ScriptedWindowDisplay`. The movie texture uses `SDL_SCALEMODE_LINEAR`. `redraw_timer_`
      becomes a `uint32_t`.
- [ ] Port `window_events.cc`: `UpdateScale()` runs on `SDL_EVENT_WINDOW_RESIZED`,
      `PIXEL_SIZE_CHANGED`, `DISPLAY_CHANGED` and `DISPLAY_SCALE_CHANGED`. Positions are cast to
      `int`, which rounds toward 0 as SDL2 did.
- [ ] Port `keyboard.cc`: `event.key.scancode`, `.down`, `SDL_KMOD_*`, `event.text.text` read as a
      `std::string_view`, and `SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false)`.
- [ ] Port `hardware_cursor.cc`, `headless_display.cc`, `debug_overlay.cc` and `sdl_util.cc`.
- [ ] `engine_window` tests pass.

#### The rest

- [ ] Port `vqaplay.cc`: letterbox presentation, nearest scaling, and a redraw on any event from
      `SDL_EVENT_WINDOW_FIRST` to `SDL_EVENT_WINDOW_LAST`.
- [ ] Search `src/` for SDL calls compared with 0 and for `SDL2`. Neither is left.
- [ ] `tools/check_layers.py` recognizes `SDL3/`; its test uses SDL3 include paths. Update the three
      documents and the comments that say SDL2.
- [ ] Run the whole Verification section, then commit:
      `Fix T-764: Move both games from SDL2 to SDL3`.

## Verification

Automatic:

- The strict build with `ctest`, a GCC build with `ctest`, and the ASan build with `ctest`.
- `tools/ui_check.py` for both games: no hash changes, and no slower than before the switch.
- `tools/net_check.py`, `tools/ra_saveload_smoke.sh` and `tools/td_saveload_smoke.sh`.
- `cmake --install` into an empty folder gives games that start from there.
- The CI run on Windows, macOS and Linux. It is the only check of the system-package path and needs
  a push, which waits for the user.

By hand on a real display, by the user:

- The picture is sharp and centered, also after resizing and in a maximized window.
- The cursor has the right size and colors, and clicks land where it points, at the edges too.
- The map scrolls at the window's edges, and the mouse stays inside the window during a mission.
- Losing and regaining the focus pauses and resumes the sound.
- Sound effects are prompt, a score fades out smoothly, and the intro movie stays in sync.
- A name with capitals and symbols can be typed in a save dialog.
- The debug overlay (Ctrl+D) can be dragged, resized and scrolled.
- All of this on a Wayland session too, if one is used: SDL3 prefers Wayland where SDL2 used X11.
