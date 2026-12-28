add_executable(tdsdl WIN32 startup/startup.cc)
add_library(td_engine OBJECT)

file(GLOB_RECURSE TD_SOURCES
        CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
)
list(FILTER TD_SOURCES EXCLUDE REGEX "_test(_util)?\\.cc$")
list(REMOVE_ITEM TD_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/startup/startup.cc"
        "${CMAKE_CURRENT_SOURCE_DIR}/startup/ccdde.cc"
        "${CMAKE_CURRENT_SOURCE_DIR}/startup/dde.cc"
)

file(GLOB_RECURSE TD_HEADERS
        CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)
list(REMOVE_ITEM TD_HEADERS
        "${CMAKE_CURRENT_SOURCE_DIR}/startup/dde.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/net/phone.h"
)

target_sources(td_engine PRIVATE
        ${TD_SOURCES}
)

target_sources(td_engine PUBLIC
        FILE_SET HEADERS
        BASE_DIRS ${CMAKE_SOURCE_DIR}/src
        FILES ${TD_HEADERS}
)

set_target_properties(tdsdl PROPERTIES
        ENABLE_EXPORTS ON
)

if (WIN32)
    target_sources(td_engine PRIVATE
            startup/dde.cc
            startup/ccdde.cc
    )
    target_sources(tdsdl PRIVATE cc_icon.rc)
    target_link_libraries(td_engine PUBLIC wsock32)
endif ()

apply_dotenv_settings(td_engine)
apply_dotenv_settings(tdsdl)
# The window icon; cc_icon.rc gives the Windows executable its file icon.
embed_file(td_engine conquer.ico kConquerIcon)
# startup/sdlstub.cc includes SDL headers directly, so td_engine links SDL2 itself
# rather than relying on it arriving transitively through engine_window/
# engine_video.
find_package(SDL2 REQUIRED)
target_link_libraries(td_engine PUBLIC game_core game_sim game_ui engine_net engine_window engine_video SDL2::SDL2 absl::strings absl::algorithm absl::check absl::core_headers absl::log absl::log_initialize absl::no_destructor absl::random_random absl::span)
target_link_libraries(tdsdl PRIVATE td_engine)

install(TARGETS tdsdl)

# Loads the save in testdata/ that an earlier binary wrote: a change to what a
# save holds without a new kSaveGameVersion fails here. The script exits with
# 77 where there is no game data (CI), which ctest reports as skipped.
if (UNIX)
    add_test(NAME td_save_fixture_test
            COMMAND "${CMAKE_SOURCE_DIR}/tools/td_saveload_smoke.sh"
            --load-fixture $<TARGET_FILE:tdsdl>)
    # The script's own limit on the load stays just under this TIMEOUT.
    set_tests_properties(td_save_fixture_test
            PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif ()

# Tests
include(Testing)
# Real engine serializers, with startup helpers but no game entry point.
add_gtest(
    NAME td_archive_roundtrip_test
    SOURCES saveload/archive_roundtrip_test.cc data/scenario_ini_test.cc data/options_test.cc startup/setup_options_test.cc net/mplayer_settings_test.cc data/number_parse_test.cc net/queue_alignment_test.cc ui/cheklist_test.cc ui/msglist_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_archive_roundtrip_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_archive_roundtrip_test)

add_gtest(
    NAME td_text_style_test
    SOURCES ui/text_style_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_text_style_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_text_style_test)

# The serializers' value tests. They derive from and construct AbstractClass,
# whose vtable lives with its out-of-line destructor in the engine, so the
# test links the engine without its entry point.
add_gtest(
    NAME td_saveload_test
    SOURCES saveload/savevalues_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_saveload_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_saveload_test)

add_gtest(
    NAME td_game_test
    SOURCES startup/game_test.cc startup/conquer_test.cc core/target_test.cc
            objects/mission_test.cc objects/radio_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_game_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_game_test)

# Delivers teams and launches an air strike in a real Game.
# What a test that builds a real Game compiles in: GameFixture with the text
# table and loose files it can install; a test of a dialog adds UiFixture and
# its font.
set(TD_GAME_TEST_UTIL
    startup/game_test_util.cc
    ${CMAKE_SOURCE_DIR}/src/engine/file/string_table_test_util.cc
    ${CMAKE_SOURCE_DIR}/src/engine/file/game_files_test_util.cc
)
set(TD_UI_TEST_UTIL
    startup/ui_test_util.cc
    ${CMAKE_SOURCE_DIR}/src/engine/gfx/font_test_util.cc
)

# Golden bytes of the events and packets that cross the wire.
add_gtest(
    NAME td_wire_format_test
    SOURCES net/wire_format_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_wire_format_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_wire_format_test)

# Moves and scatters coordinates in a real Game, for its random numbers.
add_gtest(
    NAME td_coord_test
    SOURCES core/coord_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_coord_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_coord_test)

# Asks the music player of a real Game what it would play next.
add_gtest(
    NAME td_theme_test
    SOURCES assets/theme_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_theme_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_theme_test)

# Reads scenario objects from INI text and writes them back in a real Game.
add_gtest(
    NAME td_scenario_objects_ini_test
    SOURCES data/scenario_objects_ini_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_scenario_objects_ini_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_scenario_objects_ini_test)

# Plays a score through SDL's dummy audio device in a real Game.
add_gtest(
    NAME td_focus_test
    SOURCES startup/focus_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_focus_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_focus_test)

# Draws the health bar of a vehicle in a real Game.
add_gtest(
    NAME td_techno_test
    SOURCES objects/techno_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_techno_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_techno_test)

# Opens an APC's door and aims and fires vehicles' turrets in a real Game.
add_gtest(
    NAME td_unit_test
    SOURCES objects/unit_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_unit_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_unit_test)

# Saves the options and plays the visual controls dialog and editor menus.
add_gtest(
    NAME td_options_dialogs_test
    SOURCES screens/options_dialogs_test.cc screens/menus_test.cc
            ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_options_dialogs_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_options_dialogs_test)

# Draws edit field text with UiSkin onto a page of its own, in UiFixture's
# block font.
add_gtest(
    NAME td_ui_skin_test
    SOURCES ui/ui_skin_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine
)
target_compile_definitions(td_ui_skin_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_ui_skin_test)

# Prints with TextPrinter onto a page of its own, in UiFixture's block font.
add_gtest(
    NAME td_text_printer_test
    SOURCES ui/text_printer_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_text_printer_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_text_printer_test)

# Plays MessageDialog's keys and clicks on UiFixture's headless screen.
add_gtest(
    NAME td_message_dialog_test
    SOURCES ui/message_dialog_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine base
)
target_compile_definitions(td_message_dialog_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_message_dialog_test)

# Plays the developer options dialog in a real Game.
add_gtest(
    NAME td_special_options_test
    SOURCES screens/special_options_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine base
)
target_compile_definitions(td_special_options_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_special_options_test)

# Reads scenarios in a real Game on a headless screen.
add_gtest(
    NAME td_scenario_test
    SOURCES ai/scenario_test.cc ai/trigger_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_scenario_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_scenario_test)

add_gtest(
    NAME td_team_type_test
    SOURCES ai/team_type_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_team_type_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_team_type_test)

add_gtest(
    NAME td_prebuilt_base_test
    SOURCES ai/prebuilt_base_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_prebuilt_base_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_prebuilt_base_test)

add_gtest(
    NAME td_reinforcements_test
    SOURCES ai/reinforcements_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_reinforcements_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_reinforcements_test)

add_gtest(
    NAME td_assets_test
    SOURCES assets/assets_test.cc assets/assets.cc
    # SDL for the scancodes engine/window/keyboard.h names its keys by.
    LIBS base engine_file SDL2::SDL2 magic_enum::magic_enum absl::check absl::log absl::strings
)

# How the map view relates to the screen, in a real Game.
add_gtest(
    NAME td_display_test
    SOURCES map/display_test.cc ${TD_GAME_TEST_UTIL} startup/startup.cc
    LIBS td_engine base
)
target_compile_definitions(td_display_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_display_test)

# Presses the debug keys in a real Game on a headless screen.
add_gtest(
    NAME td_debug_keys_test
    SOURCES debug/debug_keys_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine base
)
target_compile_definitions(td_debug_keys_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_debug_keys_test)

# Reads a real Game's state for the debug overlay.
add_gtest(
    NAME td_debug_report_test
    SOURCES debug/debug_report_test.cc ${TD_GAME_TEST_UTIL} ${TD_UI_TEST_UTIL}
            startup/startup.cc
    LIBS td_engine base engine_window
)
target_compile_definitions(td_debug_report_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_debug_report_test)

add_gtest(
    NAME td_debug_state_test
    SOURCES debug/debug_state_test.cc
    LIBS base
)

add_gtest(
    NAME td_palettes_test
    SOURCES assets/palettes_test.cc
    LIBS base
)

add_gtest(
    NAME td_screen_test
    SOURCES assets/screen_test.cc assets/screen.cc
    LIBS base engine_window
)

add_gtest(
    NAME td_support_test
    SOURCES core/support_test.cc core/support.cc
    LIBS base engine_gfx absl::check
)


add_gtest(
    NAME td_coord_inline_test
    SOURCES core/coordinate_test.cc core/cell_test.cc
    LIBS base engine_stream absl::check absl::log
)

# Real cell array from the engine, without a game entry point.
add_gtest(
    NAME td_cell_adjacent_test
    SOURCES objects/cell_adjacent_test.cc startup/startup.cc
    LIBS td_engine absl::core_headers
)
target_compile_definitions(td_cell_adjacent_test PRIVATE TD_NO_ENTRY_POINT=1)
apply_dotenv_settings(td_cell_adjacent_test)
