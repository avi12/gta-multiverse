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
  src/core/audio/default_device.cc
  src/core/files/bitmap.cc
  src/core/files/log.cc
  src/core/monitor.cc
  src/core/windows/foreground.cc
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
  src/portal/depth_mesh.cc
  src/portal/portal_renderer.cc
  src/portal/straighten.cc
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
  src/sa/window/camera_size.cc
  src/sa/window/display_setup.cc
  src/sa/input/escape_guard.cc
  src/sa/hooks/frame_events.cc
  src/sa/window/frame_limiter.cc
  src/sa/input/host_input.cc
  src/sa/input/latched_keys.cc
  src/sa/world/player.cc
  src/sa/boot/prologue_skip.cc
  src/sa/boot/single_instance.cc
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
  target_sources(multiverse_sa PRIVATE src/sa/testing/exception_log.cc
                                       src/sa/testing/test_harness.cc)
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
            src/plugins/portals/gameplay/bridge/doorway.cc
            src/plugins/portals/gameplay/swap/engines.cc
            src/plugins/portals/gameplay/exports.cc
            src/plugins/portals/gameplay/bridge/peer.cc
            src/plugins/portals/gameplay/frames.cc
            src/plugins/portals/gameplay/hooks/after_effects.cc
            src/plugins/portals/gameplay/places.cc
            src/plugins/portals/gameplay/swap/handover.cc
            src/plugins/portals/gameplay/travel.cc)
target_link_libraries(multiverse_gameplay
                      PRIVATE multiverse_sa multiverse_portal
                              multiverse_bridge comctl32)

# RTX Remix: a loader, and the sun, lamps and options it swaps in.
add_library(multiverse_rtx SHARED src/sa/rtx/loader.cc)
target_link_libraries(multiverse_rtx PRIVATE multiverse_sa)
set_target_properties(multiverse_rtx PROPERTIES SUFFIX ".asi")
add_library(multiverse_rtx_live SHARED
  src/sa/rtx/lamps.cc
  src/sa/rtx/live.cc
  src/sa/rtx/settings.cc
  src/sa/rtx/sun.cc
)
target_link_libraries(multiverse_rtx_live PRIVATE multiverse_sa)
# Only into a Remix copy of the game (tools/rtx/setup.ps1).
install(TARGETS multiverse_rtx RUNTIME DESTINATION scripts
        COMPONENT rtx-loader EXCLUDE_FROM_ALL)
install(TARGETS multiverse_rtx_live RUNTIME DESTINATION scripts/multiverse
        COMPONENT rtx EXCLUDE_FROM_ALL)

# Makes San Andreas' DirectSound (DSOAL, fetched by engines/openal.ts) follow
# the default audio device. The forwarders come from OpenAL Soft's export list.
set(OPENAL_DEF
    ${PROJECT_SOURCE_DIR}/build/openal/openal-soft-1.25.2-bin/libs/Win32/OpenAL32.def)
file(STRINGS ${OPENAL_DEF} OPENAL_EXPORTS REGEX "^[ \t]+al")
set(FORWARDS "// Generated by CMakeLists.txt: OpenAL Soft's exports, passed on.\n")
foreach(line IN LISTS OPENAL_EXPORTS)
  string(STRIP "${line}" name)
  if(NOT name MATCHES "^alc(Open|Close)Device$")
    string(APPEND FORWARDS
           "#pragma comment(linker, \"/export:${name}=dsoal_openal.${name}\")\n")
  endif()
endforeach()
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/generated/openal_forwards.h
     CONTENT "${FORWARDS}")
add_library(multiverse_audio_follow SHARED src/plugins/audio_follow/shim.cc)
target_include_directories(multiverse_audio_follow
                           PRIVATE ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(multiverse_audio_follow PRIVATE multiverse_core ole32)
set_target_properties(multiverse_audio_follow PROPERTIES OUTPUT_NAME dsoal-aldrv)
# Beside gta_sa.exe. New files, so this installs while the game runs; it takes
# effect the next time the game starts.
install(TARGETS multiverse_audio_follow RUNTIME DESTINATION . COMPONENT audio)
install(FILES ${PROJECT_SOURCE_DIR}/build/dsoal/dsound.dll
              ${PROJECT_SOURCE_DIR}/build/dsoal/dsoal_openal.dll
        DESTINATION . COMPONENT audio)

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

# The cross-process frame bridge, built on request (tools/bridge_test/run.cmd).
add_subdirectory(tools/bridge_test EXCLUDE_FROM_ALL)
