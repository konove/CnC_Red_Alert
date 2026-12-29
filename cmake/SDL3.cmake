# SDL3: the window, the renderer, input and the sound device. The system's
# package is used where there is one new enough; otherwise, as on Windows and
# older Linux releases, SDL is fetched and built here. Either way the target is
# SDL3::SDL3.
#
# Included before the strict checks, which are not for third-party code.

# The fetched SDL is linked into the programs, so that an installed game needs
# no library beside it.
set(SDL_STATIC ON)
set(SDL_SHARED OFF)
set(SDL_TESTS OFF)
set(SDL_TEST_LIBRARY OFF)
set(SDL_EXAMPLES OFF)
set(SDL_INSTALL OFF)
# Lets SDL type and move the mouse for the user, which no game here does. SDL
# would insist on the libXtst headers for it.
set(SDL_X11_XTEST OFF)

FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.22
        GIT_SHALLOW TRUE
        SYSTEM
        FIND_PACKAGE_ARGS 3.4 CONFIG
)
FetchContent_MakeAvailable(SDL3)
