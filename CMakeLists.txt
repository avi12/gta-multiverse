cmake_minimum_required(VERSION 3.25)
project(gta_multiverse LANGUAGES CXX)

# GTA San Andreas 1.0 US is a 32-bit process; its plugins must be too.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Configure for x86 (run tools/build.cmd or use the "
                      "x86 developer prompt).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_options(/W4 /WX /permissive- /utf-8 /EHsc)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)

# Only the header-only injector from plugin-sdk is used so far.
add_library(plugin_sdk_injector INTERFACE)
target_include_directories(plugin_sdk_injector SYSTEM INTERFACE
                           ${PROJECT_SOURCE_DIR}/third_party/plugin-sdk)

# Engine-agnostic helpers shared by every game module.
add_library(multiverse_core STATIC
  src/core/files/bitmap.cc
  src/core/files/log.cc
  src/core/monitor.cc
  src/core/files/paths.cc
  src/core/memory/patch.cc
  src/core/files/fault.cc
  src/core/files/shadow_copy.cc
)
target_include_directories(multiverse_core PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(multiverse_core PUBLIC plugin_sdk_injector dbghelp)

# Portals: guest engines on the host's device and the doorway that shows them.
add_library(multiverse_portal STATIC
  src/portal/guest_world.cc
  src/portal/portal_math.cc
  src/portal/portal_renderer.cc
)
target_link_libraries(multiverse_portal PUBLIC multiverse_core d3d9)

# Off-screen stand-in for the San Andreas host, to check portals against the
# real guest engines.
add_executable(portal_preview tools/portal_preview/portal_preview.cc)
target_link_libraries(portal_preview PRIVATE multiverse_portal)

# The off-process driver for in-game tests. tools/test_host/build.cmd builds it
# on demand; the target keeps it in the compile database that lint reads.
add_executable(test_host EXCLUDE_FROM_ALL tools/test_host/test_host.cc
               tools/test_host/crash_report.cc
               src/core/files/bitmap.cc)
target_include_directories(test_host PRIVATE ${PROJECT_SOURCE_DIR}/src
                                             ${PROJECT_SOURCE_DIR}/tools)
target_link_libraries(test_host PRIVATE d3d9 dbghelp)

# San Andreas 1.0 US engine integration.
add_library(multiverse_sa STATIC
  src/sa/boot/boot_flow.cc
  src/sa/world/camera.cc
  src/sa/window/display_setup.cc
  src/sa/input/escape_guard.cc
  src/sa/hooks/frame_events.cc
  src/sa/window/frame_limiter.cc
  src/sa/input/host_input.cc
  src/sa/input/latched_keys.cc
  src/sa/world/player.cc
  src/sa/boot/prologue_skip.cc
  src/sa/hooks/scene_events.cc
  src/sa/script/script_space.cc
  src/sa/hooks/startup.cc
  src/sa/boot/user_files.cc
  src/sa/window/window_behavior.cc
)
target_link_libraries(multiverse_sa PUBLIC multiverse_core)

# Test-only: mute the game and save frames to BMP so automated launches can
# run unseen. Off for release builds.
option(MULTIVERSE_TEST_HARNESS "Build the test harness into plugins" OFF)
if(MULTIVERSE_TEST_HARNESS)
  target_sources(multiverse_sa PRIVATE src/sa/testing/test_harness.cc)
  target_compile_definitions(multiverse_sa PUBLIC MULTIVERSE_TEST_HARNESS)
  target_link_libraries(multiverse_sa PRIVATE psapi)
endif()

# The milestone-1 plugin: boot straight into free roam.
add_library(multiverse_quickstart SHARED
  src/plugins/quickstart/options.cc
  src/plugins/quickstart/plugin_main.cc
)
target_link_libraries(multiverse_quickstart PRIVATE multiverse_sa)
set_target_properties(multiverse_quickstart PROPERTIES SUFFIX ".asi")

# The doorway on Grove Street into another game.
add_library(multiverse_portals SHARED
  src/plugins/portals/host.cc
  src/plugins/portals/plugin_main.cc
)
target_link_libraries(multiverse_portals PRIVATE multiverse_sa multiverse_portal)
set_target_properties(multiverse_portals PROPERTIES SUFFIX ".asi")

# The half of the portals the running game swaps in when rebuilt.
add_library(multiverse_gameplay SHARED
            src/plugins/portals/gameplay/engines.cc
            src/plugins/portals/gameplay/exports.cc
            src/plugins/portals/gameplay/frames.cc
            src/plugins/portals/gameplay/handover.cc
            src/plugins/portals/gameplay/places.cc
            src/plugins/portals/gameplay/travel.cc)
target_link_libraries(multiverse_gameplay
                      PRIVATE multiverse_sa multiverse_portal comctl32)

# `cmake --install build --prefix "<San Andreas folder>"` drops the plugin
# into the game's scripts folder, where the ASI loader picks it up.
install(TARGETS multiverse_quickstart multiverse_portals
        RUNTIME DESTINATION scripts LIBRARY DESTINATION scripts)
# The `live` component is all that can be replaced while the game runs.
install(TARGETS multiverse_gameplay
        RUNTIME DESTINATION scripts/multiverse COMPONENT live)
# The guest engines the portals load, with their shared audio libraries, when
# built (engines\\build.cmd re3, revc).
set(REVC ${PROJECT_SOURCE_DIR}/engines/checkout/revc/vendor)
install(FILES
          ${PROJECT_SOURCE_DIR}/build/engines/re3/src/multiverse_re3.dll
          ${PROJECT_SOURCE_DIR}/build/engines/revc/src/multiverse_reVC.dll
          ${PROJECT_SOURCE_DIR}/build/openal/multiverse_openal.dll
          ${REVC}/mpg123/dist/Win32/libmpg123-0.dll
        DESTINATION scripts/multiverse COMPONENT live OPTIONAL)
