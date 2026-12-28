cmake_minimum_required(VERSION 3.14)
# The cxx bridge's headers are generated in src/rust and compiled by targets in
# other directories; before this policy only src/rust would know they are
# generated, and a fresh configure would fail to find them.
if (POLICY CMP0118)
    cmake_policy(SET CMP0118 NEW)
endif ()
project(CnCRedAlert)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(OptimizeInDebug)
include(EmbedFile)

# Without a build type a single-config generator passes no -O flag at all, and
# the bounds checks this tree relies on (base::At, the checked container
# accessors, the span CHECKs) are then real out-of-line calls in the innermost
# loops of LCW decompression, Blowfish, SHA-1 and the paletted blit. Measured
# 2026-09-17 on Red Alert: loading a saved game took 483 ms unoptimized and
# 19 ms at -O2, bootstrap 1836 ms against 45 ms, and the intro movie could not
# decode in real time, stretching 10.5 s of video to 22 s. The empty default is
# never what anyone wants, so pick one. FORCE because the value being replaced
# is the empty string rather than a deliberate choice; -DCMAKE_BUILD_TYPE=Debug
# on the command line still wins, since it is set before this runs.
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING
            "Build type: Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
    message(STATUS "No build type set - defaulting to RelWithDebInfo")
endif ()
set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
        Debug Release RelWithDebInfo MinSizeRel)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)

# Tree-wide clang-tidy and -W sweeps read compile_commands.json. Unlike
# `ninja -t compdb`, it holds the plain compiler command, without the
# `cmake -E __run_co_compile` wrapper the strict checks put around it.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Option to enable strict checks (clang-tidy + extra warnings)
# Disable for quick iteration: cmake -DSTRICT_CHECKS=OFF ..
# Declared before Speedup so it can skip the clang-tidy cache when the checks
# themselves are off.
option(STRICT_CHECKS "Enable clang-tidy and extra compiler warnings" ON)

# ccache / ctcache / mold. Must come before the first target is created so the
# fetched dependencies below are built through them too.
include(Speedup)

# Fetch Abseil
# Option to enable AddressSanitizer for debugging memory issues. It comes before
# the dependencies so Abseil is instrumented too: under ASan its headers add
# generation fields to the hash containers, and a library built without the
# flag disagrees with the game about their layout.
option(ENABLE_ASAN "Enable AddressSanitizer for memory debugging" OFF)

if (ENABLE_ASAN)
    message(STATUS "AddressSanitizer enabled")
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address)
endif ()

include(FetchContent)
FetchContent_Declare(
        abseil-cpp
        GIT_REPOSITORY https://github.com/abseil/abseil-cpp.git
        GIT_TAG 20260107.0
        SYSTEM
)
set(ABSL_PROPAGATE_CXX_STD ON)
set(ABSL_BUILD_TESTING OFF)
FetchContent_MakeAvailable(abseil-cpp)

# GoogleTest for unit testing
FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.17.0
        SYSTEM
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# magic_enum: compile-time enum reflection (enum_values, enum_count, enum_name).
FetchContent_Declare(
        magic_enum
        GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
        GIT_TAG v0.9.7
        SYSTEM
)
FetchContent_MakeAvailable(magic_enum)
# The game's enums are array indices 0..N-1, sometimes preceded by a negative
# "none" value. Reflecting from 0 makes enum_count/enum_values see exactly the
# index values, so nothing needs FIRST/COUNT sentinels.
target_compile_definitions(magic_enum INTERFACE MAGIC_ENUM_RANGE_MIN=0)

# Dear ImGui: draws the debug overlay (src/engine/window/debug_overlay.h). It
# ships no CMake project, so the target is made here, with the one backend the
# overlay needs: the overlay feeds it the mouse itself, because
# imgui_impl_sdl2 reads the mouse in window units while SDL scales the events
# to the game's resolution. Made before the strict checks below, which are not
# for third-party code.
FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.93.1
        SYSTEM
)
FetchContent_MakeAvailable(imgui)
find_package(SDL2 REQUIRED)
add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer2.cpp
)
target_include_directories(imgui SYSTEM PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC SDL2::SDL2)

# Corrosion: builds the Rust crate in src/rust with cargo and links it like
# any other library, with the C++ side of its cxx bridge as a target.
FetchContent_Declare(
        Corrosion
        GIT_REPOSITORY https://github.com/corrosion-rs/corrosion.git
        GIT_TAG v0.6.1
)
# Corrosion asks rustup for the active toolchain from CMake's working
# directory, which need not be in this tree, so it would miss the pin in
# rust-toolchain.toml. Pass the pin itself, forced so a bump reaches existing
# build directories.
file(STRINGS ${CMAKE_SOURCE_DIR}/rust-toolchain.toml RUST_TOOLCHAIN_CHANNEL
        REGEX "^channel = ")
string(REGEX REPLACE "^channel = \"(.*)\"$" "\\1" RUST_TOOLCHAIN_CHANNEL
        "${RUST_TOOLCHAIN_CHANNEL}")
set(Rust_TOOLCHAIN ${RUST_TOOLCHAIN_CHANNEL} CACHE STRING
        "The rustup toolchain (from rust-toolchain.toml)" FORCE)
FetchContent_MakeAvailable(Corrosion)

if (STRICT_CHECKS)
    # Resolve the binary at configure time so a missing clang-tidy is one clear
    # message rather than a failure on every compile. Override with
    # -DCLANG_TIDY_PROGRAM=/path/to/clang-tidy-NN to pin a version.
    find_program(CLANG_TIDY_PROGRAM NAMES clang-tidy DOC "Path to clang-tidy")
    if (NOT CLANG_TIDY_PROGRAM)
        message(FATAL_ERROR "STRICT_CHECKS is ON but clang-tidy was not found. "
                "Install it or configure with -DSTRICT_CHECKS=OFF.")
    endif ()
    set(CMAKE_CXX_CLANG_TIDY
            "${CLANG_TIDY_PROGRAM}"
            "--header-filter=${CMAKE_SOURCE_DIR}/src/(base|engine|game|ra|td)/.*"
    )
    # Ninja decides what is stale from the command line and the declared inputs,
    # and .clang-tidy is neither: editing it leaves every object untouched and
    # the build reports "no work to do". Hash the config into the tidy
    # invocation so any edit changes the command, and re-run CMake when the file
    # changes so the hash is refreshed. The -D is never referenced by any code;
    # it exists only to carry the hash into the command line.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${CMAKE_SOURCE_DIR}/.clang-tidy")
    file(SHA256 "${CMAKE_SOURCE_DIR}/.clang-tidy" CLANG_TIDY_CONFIG_HASH)
    list(APPEND CMAKE_CXX_CLANG_TIDY
            "--extra-arg=-DCLANG_TIDY_CONFIG_HASH=${CLANG_TIDY_CONFIG_HASH}")

    # The static analyzer's budget. Shallow inlines only tiny callees and caps
    # the paths it explores; deep is clang's default. Measured 2026-09-19 over
    # the tree, the analyzer's own cost is ~1080 CPU-s deep and ~540 shallow,
    # and ra/saveload/ioobj.cc alone drops from 62 s to 4 s. Shallow is the local
    # default for the edit loop; the CI lint job runs deep as the backstop, so
    # a path only deep mode finds still fails before it lands.
    set(CLANG_ANALYZER_MODE "shallow" CACHE STRING
            "Static analyzer mode under clang-tidy: shallow (local) or deep (CI)")
    set_property(CACHE CLANG_ANALYZER_MODE PROPERTY STRINGS shallow deep)
    if (NOT CLANG_ANALYZER_MODE MATCHES "^(shallow|deep)$")
        message(FATAL_ERROR "CLANG_ANALYZER_MODE must be shallow or deep, "
                "not '${CLANG_ANALYZER_MODE}'.")
    endif ()
    list(APPEND CMAKE_CXX_CLANG_TIDY
            "--extra-arg=-Xclang" "--extra-arg=-analyzer-config"
            "--extra-arg=-Xclang" "--extra-arg=mode=${CLANG_ANALYZER_MODE}")

    # ctcache takes the clang-tidy invocation as its arguments, so it goes in
    # front of the list rather than replacing anything in it. Set by Speedup,
    # with the environment that shares the cache between build dirs.
    if (CTCACHE_COMMAND)
        set(CMAKE_CXX_CLANG_TIDY ${CTCACHE_COMMAND} ${CMAKE_CXX_CLANG_TIDY})
    endif ()
    message(STATUS "Strict checks enabled (clang-tidy + warnings)")
else ()
    message(STATUS "Strict checks disabled (quick build mode)")
endif ()

# Include What You Use integration (opt-in with -DENABLE_IWYU=ON)
include(cmake/IWYU.cmake)

# Development .env file support (disabled in Release builds)
include(cmake/DotEnv.cmake)

if (ENABLE_IWYU AND IWYU_PATH)
    set(CMAKE_CXX_INCLUDE_WHAT_YOU_USE "${IWYU_COMMAND}")
endif ()

if (MSVC)
    add_compile_options(
            /wd4996 # yes, this code is old and uses "unsafe" functions
            /wd4068 /wd4081 # old #pragmas for another compiler
            /wd4661 # missing template definitions, 10000s of these
    )
    # <windows.h> defines min/max macros that break std::min/std::max, and
    # VK_* key codes that collide with the SDL-based ones in
    # engine/window/keyboard.h.
    add_compile_definitions(NOMINMAX NOVIRTUALKEYCODES)
else ()
    if (STRICT_CHECKS)
        if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            # GCC warnings
            add_compile_options(
                    -Wall
                    -Wextra
                    -Wpedantic
                    -Wcast-align
                    -Wcast-qual
                    -Wconversion
                    -Wdouble-promotion
                    -Wduplicated-branches
                    -Wduplicated-cond
                    -Wformat=2
                    -Wimplicit-fallthrough=5
                    -Wlogical-op
                    -Wmissing-declarations
                    -Wnoexcept
                    -Wnoexcept-type
                    -Wnon-virtual-dtor
                    -Wnull-dereference
                    -Wold-style-cast
                    -Woverloaded-virtual
                    -Wredundant-decls
                    -Wshadow=compatible-local
                    -Wsign-conversion
                    -Wsuggest-override
                    -Wswitch-default
                    -Wswitch-enum
                    -Wundef
                    -Wuninitialized
                    -Wuseless-cast
                    -Wzero-as-null-pointer-constant
            )
        elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            add_compile_options(
                    -Weverything
                    -Wno-c++98-compat
                    -Wno-c++98-compat-pedantic
                    -Wno-padded
                    # -Wswitch-enum wants every enumerator listed, while GCC's
                    # -Wswitch-default wants a default label. Clang flags that
                    # combination as redundant; the GCC requirement wins.
                    -Wno-covered-switch-default
                    # clang-tidy reports a clang-diagnostic-* only when the
                    # compile command enables it, so these are off for its pass
                    # too. Abseil's CHECK_EQ-style macros expand to
                    # absl_nullable (_Nullable), a Clang extension. Static
                    # tables and function-local statics are how both games hold
                    # their data (docs/CLANG_TIDY_PRIORITIES.md, P4 policy
                    # decisions).
                    -Wno-nullability-extension
                    -Wno-exit-time-destructors
                    -Wno-global-constructors
                    # clang-tidy reports these as errors, and a NOLINT accepts
                    # a site, but the compiler would still print every accepted
                    # site again: the base::At overloads alone once per element
                    # access in every translation unit, about 8,800 lines over
                    # a strict build. .clang-tidy turns them back on for its
                    # own pass through ExtraArgs; keep the two lists equal.
                    -Wno-lifetime-safety-intra-tu-constructor-suggestions
                    -Wno-lifetime-safety-invalidation
                    -Wno-lifetime-safety-lifetimebound-violation
                    -Wno-overloaded-virtual
                    -Wno-switch-default
                    -Wno-unsafe-buffer-usage
                    -Wno-unsafe-buffer-usage-in-container
                    -Wno-unsafe-buffer-usage-in-libc-call
            )
        endif ()
    else ()
        # Disable all warnings for quick build
        add_compile_options(-w)
    endif ()
endif ()

# Use Chromium-style includes: all paths relative to src root
include_directories(${CMAKE_SOURCE_DIR}/src)

# Testing support
include(GoogleTest)
enable_testing()

add_subdirectory(src/base)
add_subdirectory(src/rust)
add_subdirectory(src/engine)
add_subdirectory(src/game)
add_subdirectory(third_party)

add_subdirectory(src/tools)
add_subdirectory(src/ra)
add_subdirectory(src/td)

# The engine's dependency order (docs/ENGINE_FOLDERS_PLAN.md). Linking cannot
# enforce it: every target shares the src/ include root, so a header-only
# include from a folder a library may not see still builds. The checker reads
# the include lines against the rule table in tools/engine_layout.py; the
# second test covers the checker itself.
find_package(Python3 3.10 COMPONENTS Interpreter)
if (Python3_Interpreter_FOUND)
    add_test(NAME engine_layers_test
            COMMAND Python3::Interpreter
            "${CMAKE_SOURCE_DIR}/tools/check_layers.py"
            --src "${CMAKE_SOURCE_DIR}/src")
    add_test(NAME engine_layers_checker_test
            COMMAND Python3::Interpreter
            "${CMAKE_SOURCE_DIR}/tools/check_layers_test.py")
    # Both import tools/engine_layout.py; keep its bytecode out of the tree.
    set_tests_properties(engine_layers_test engine_layers_checker_test
            PROPERTIES ENVIRONMENT PYTHONDONTWRITEBYTECODE=1)
else ()
    message(WARNING "Python 3.10 or newer not found: the engine_layers_test "
            "check of the engine's include order will not run.")
endif ()

# The Google style checks that clang-format and clang-tidy leave out
# (docs/CPPLINT_PLAN.md); the settings are in CPPLINT.cfg. Optional: CI's
# Linux job installs cpplint, and the test is skipped where it is missing.
find_program(CPPLINT_PROGRAM cpplint)
if (Python3_Interpreter_FOUND AND CPPLINT_PROGRAM)
    add_test(NAME cpplint_test
            COMMAND Python3::Interpreter
            "${CMAKE_SOURCE_DIR}/tools/run_cpplint.py"
            --cpplint "${CPPLINT_PROGRAM}"
            --src "${CMAKE_SOURCE_DIR}/src")
else ()
    message(STATUS "cpplint not found: cpplint_test will not run.")
endif ()
