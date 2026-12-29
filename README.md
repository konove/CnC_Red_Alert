# Command & Conquer / Red Alert SDL

This repository is a fork of https://github.com/electronicarts/CnC_Red_Alert, partially merged with
https://github.com/electronicarts/CnC_Tiberian_Dawn. It builds more portable, somewhat functional
versions of both games.

## Dependencies

- A C++23 compiler
- CMake
- SDL3, 3.4 or newer. Where it is not installed, CMake fetches it and links it into the games. On
  Linux that takes the headers of the desktop and sound libraries SDL is to support; SDL's
  [README-linux.md](https://github.com/libsdl-org/SDL/blob/main/docs/README-linux.md) lists them.
  Without a sound library's headers (`libpulse-dev`, `libasound2-dev`) the games build but are
  silent
- Ninja
- The Rust toolchain through rustup
  (`curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh`); `rust-toolchain.toml` pins the
  version and rustup installs it on first use
- clang-tidy, or configure with `-DSTRICT_CHECKS=OFF` to build without static analysis
- Optional: cpplint (`pipx install cpplint==2.0.2`, the version CI pins) adds the `cpplint_test`
  ctest; without it CMake skips the test
- Optional: `ccache`, `clang-tidy-cache` and `mold` make builds faster; see
  [docs/BUILD_CACHES.md](docs/BUILD_CACHES.md)

```bash
sudo apt install libsdl3-dev clang-tidy ninja-build   # Debian/Ubuntu releases that have libsdl3-dev
brew install sdl3 llvm ninja                          # macOS
```

## Compiling (Everywhere)

1. `cmake -Bbuild -G Ninja`
2. `JOBS=$(($(getconf _NPROCESSORS_ONLN) / 2)) && cmake --build build --parallel $JOBS`
3. Find some data files
4. Run `tdsdl` or `rasdl`
5. (optional) Command and/or conquer

### Windows

Needs Visual Studio 2022 or newer, or its Build Tools, with the **Desktop development with C++**
workload, plus [rustup](https://rustup.rs) and git. SDL is fetched and linked into the games. In an
**x64 Native Tools Command Prompt**:

```bat
cmake -Bbuild -G Ninja -DSTRICT_CHECKS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 10
ctest --test-dir build --parallel 10
```

To use the `SDL3-devel-*-VC.zip` package of an
[SDL release](https://github.com/libsdl-org/SDL/releases) instead, add `-DSDL3_DIR=C:/SDL3/cmake`
with the folder it was unpacked to. `SDL3.dll` must then be on `PATH` during the build too, because
it runs the test programs to list their tests, and next to the `.exe` to start a game outside that
prompt.

## Code Quality Tools

This project uses [Include-What-You-Use (IWYU)](https://include-what-you-use.org/) to analyze C++
headers. Install with `sudo apt install iwyu` (Linux) or `brew install include-what-you-use`
(macOS). See [docs/IWYU.md](docs/IWYU.md) for details.

It is off by default; enable it with `cmake -Bbuild -DENABLE_IWYU=ON`.

### Markdown formatting

Use [Prettier](https://prettier.io/docs/) for Markdown. The shared `.prettierrc.json` wraps prose at
100 columns and formats lists and tables, leaving fenced code unchanged. Format Markdown files you
edit before finishing a change.

In VS Code, install the recommended **Prettier - Code formatter** extension; Markdown then formats
automatically on save. Other editors can use the same config with their Prettier integration.

Prettier versions format some files differently, so use the pinned one. From the repository root,
with Node.js/npm installed:

```bash
npx prettier@3.6.2 --write README.md
npx prettier@3.6.2 --check README.md
```

Replace `README.md` with the files you edited, or use `"**/*.md"` for all Markdown.
`.prettierignore` excludes build output, third-party files, and original license/README files.

#### Check before committing

Enable the Git hook once per clone:

```bash
git config core.hooksPath .githooks
```

The hook blocks commits when staged Markdown fails Prettier's check. It checks the staged contents,
so partial staging is supported, and does not modify files or the index. Format the reported files,
stage the fixes, and retry. The hook runs the Prettier version above through `npx`, whatever version
is installed globally, and downloads it on the first run. It takes `npx` from the committing
process's `PATH`, or else from the newest nvm-installed Node, which covers IDEs started from the
desktop without nvm's shell setup. When committing from CLion, keep its **Run Git hooks** option
enabled.

Git hooks are local and can be bypassed with `--no-verify`. For team-wide enforcement, also run
formatting checks in CI and require that check before merging.

## Status

Both games compile on Linux/macOS/Windows and run at least to the menus. I have lightly tested a few
campain missions, RA is more stable than TD.

There's some support for network multiplayer in RA. (I've successfully tested one game between
Linux/Windows.)

Code only used by later missions is likely still broken, or possibly missing entirely if it's part
of something I had to translate from assembly.

## Original README

[Over here](README-EA.md)
