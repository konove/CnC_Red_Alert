# Build Caches and Strict-Build Troubleshooting

Reference for the optional build accelerators and the ways the strict (clang-tidy) build misbehaves.
`AGENTS.md` keeps the rules; this file has the reasons, the symptoms and the fixes.

## Setup

`ccache` (compile cache), `clang-tidy-cache` (clang-tidy cache) and `mold` (linker) are picked up
automatically by `cmake/Speedup.cmake` when installed — no per-machine configuration, and the build
works unchanged without them.

```bash
sudo apt install ccache mold        # Linux
brew install ccache mold            # macOS (mold is Linux-only; the module skips it elsewhere)
```

On Windows, unpack the `windows-x86_64` zip of a
[ccache release](https://github.com/ccache/ccache/releases) and put its directory on `PATH`, or name
the program with `-DCCACHE_PROGRAM=<path>/ccache.exe`. With MSVC the module also switches the debug
information from `/Zi` to `/Z7`, as ccache cannot cache a compile that writes to a shared PDB.

`clang-tidy-cache` has no distro or PyPI package — install it from
[matus-chochlik/ctcache](https://github.com/matus-chochlik/ctcache) and put `clang-tidy-cache` on
`PATH` (`ctcache` is also accepted as the binary name).

Configure output confirms them (`-- ccache enabled: ...`, `-- clang-tidy cache enabled: ...`,
`-- mold linker enabled: ...`). Disable any of them with `-DUSE_CCACHE=OFF` / `-DUSE_CTCACHE=OFF` /
`-DUSE_MOLD=OFF`. Check the compile cache with `ccache -s`; resize with `ccache -M 25G`.

## Rebuild loops

**Removing a system header package can make every build rebuild everything.** ccache restores the
depfile it stored with a cached object, and its hash does not cover headers that were only probed
with `__has_include` and are now missing. After `libtbb-dev` was purged (2026-09-13), libstdc++'s
`pstl_config.h` probe of `<tbb/tbb.h>` kept hitting old cache entries whose `.d` files still listed
`/usr/include/tbb/tbb.h`; ninja treated the missing file as dirty, rebuilt, and got the same depfile
back, so no build ever reached `ninja: no work to do`. Check with
`ninja -C <build-dir> -t deps | grep -c /usr/include/tbb/tbb.h` (or whichever header was removed),
and fix with one `CCACHE_RECACHE=1 cmake --build <build-dir>`, which recompiles and replaces those
entries.

**Build a directory with the ninja that configured it.** Ninja versions hash commands differently in
`.ninja_log`, so alternating two of them marks every object "command line changed" and rebuilds the
tree. CLion-configured directories record CLion's bundled ninja (1.13.2 as of 2026-09-14) in
`CMAKE_MAKE_PROGRAM`, while `/usr/bin/ninja` is 1.11.1. `cmake --build` always uses the recorded
one; don't run bare `ninja` in those directories, and pass ninja flags through instead:
`cmake --build <build-dir> -- -d explain`. Also, `ninja -n` always prints "Re-running CMake..."
because a dry run can't check whether the glob verification changed anything; only a real build
shows whether CMake re-runs.

Corrosion's cargo step runs on every build and lets cargo decide what is stale (under 0.1 s), so
`cmake --build` never prints `ninja: no work to do`; that is not the rebuild loop described above.

## clang-tidy, the analyzer and their cache

ccache caches only the compile; clang-tidy runs as a separate pass in front of it and is cached by
`clang-tidy-cache` (below). IWYU is off by default, `STRICT_CHECKS` included: its suggestions never
fail a build, `misc-include-cleaner` already enforces `.cc` includes as an error, and it re-parses
every TU uncached (~950 CPU-s per full strict pass). Turn it on with `-DENABLE_IWYU=ON` to review
header includes by hand.

**The static analyzer runs shallow locally and deep in CI.** `CLANG_ANALYZER_MODE` (`shallow` by
default, or `deep`) sets clang-tidy's `-analyzer-config mode=`. Shallow halves the analyzer's cost
and takes `ra/saveload/ioobj.cc` from 62 s to 4 s; the CI lint job configures `deep`, so a path only
deep mode explores still fails there. To reproduce a CI-only analyzer finding, reconfigure a strict
dir with `-DCLANG_ANALYZER_MODE=deep` or run clang-tidy on the one TU with
`--extra-arg=-Xclang --extra-arg=-analyzer-config --extra-arg=-Xclang --extra-arg=mode=deep`.

**`clang-tidy-cache` only caches a translation unit whose preprocess is silent.** It derives its
hash by re-running the compiler to preprocess the TU and gives up on any compiler output to stderr
(`hash_inputs` returns `None`), and under `-Weverything` a single preprocessor warning in a widely
included header is enough to disable it tree-wide. The `_MAX_PATH`-style defines in the former
`src/port/ex_string.h` used to do exactly that: 14/40 RA TUs were cacheable. With them renamed
(`kMaxPath` and friends) and the reserved MIDL macros in `src/engine/platform/win32/win32_com.h` and
`src/ra/wol/wolapi.h` wrapped in `#pragma clang diagnostic ignored "-Wreserved-macro-identifier"`,
all 908 project TUs preprocess silently. Measured 2026-09-12 over the first 40 RA objects, deleted
before each run with a fresh `CTCACHE_DIR`: 33.3 s cold, 8.7 s warm (compile from ccache and IWYU
still run). Keep new headers preprocessor-quiet, or the cache silently stops working for everything
that includes them.

That bail-out is also what prints `ERROR:clang-tidy-cache:Error executing compile command: #[...]`
during a strict build — one line per translation unit whose preprocess warns. It is noise, not a
failure: the build continues uncached. Since every unit is quiet today, seeing it again means some
header started warning and caching is off for the units that include it.
`CTCACHE_LOG_LEVEL=CRITICAL` hides the message; `-DUSE_CTCACHE=OFF` drops the wrapper entirely.

**Every strict build dir shares one clang-tidy cache,** `~/.cache/ctcache` (set another with
`-DCTCACHE_DIR=...`). `cmake/Speedup.cmake` runs `clang-tidy-cache` under `cmake -E env` with
`CTCACHE_STRIP` (the build dir), `CTCACHE_STRIP_SRC` and `CTCACHE_EXCLUDE_HASH_REGEX` (`-O*`, `-g*`,
color flags), so the same source state hashes the same in `build-strict` and CLion's strict dir, and
whichever builds second skips clang-tidy. Sharing needs the same compiler, analyzer mode and
optimized-or-not build type (`-O0` changes `__OPTIMIZE__`, `Release` skips `.env`), so keep both
dirs on `RelWithDebInfo`. `clang-tidy-cache --show-stats` reports on its server mode, not this
cache; to check that two dirs agree, compare `CTCACHE_DUMP=1 CTCACHE_DUMP_DIR=<dir>` dumps of one
TU.

**To check one file without re-analyzing the tree,** run `tools/strict_tu.py <files>`. It builds
only the objects those sources produce, with the strict directory's own flags, caches and ninja —
seconds, against the four minutes a change to a header with a 372-TU fan-out
(`engine/gfx/pixel_buffer.h`) costs at `-j14`. A header is checked through its sibling `.cc`. It
proves nothing about the other includers of a changed header, so it is for the edit loop; the full
strict build still gates the commit.

Editing `.clang-tidy` re-checks the whole tree on the next build — its hash rides along in the
clang-tidy command line, so a config change makes every object stale. No `clean` needed (and `clean`
is expensive: it throws away objects ccache can restore for free, but nothing can restore the
analysis).

## CLion

**CLion:** nothing to configure — reload the CMake project (_File | Reload CMake Project_) and check
the CMake tool window for the status lines. Ensure CLion's toolchain PATH sees `/usr/bin`; if
`ccache` shows as not found there but works in a terminal, set the full path in _Settings | Build,
Execution, Deployment | CMake | Environment_ via `CMAKE_CXX_COMPILER_LAUNCHER=/usr/bin/ccache`.
