# armyoftworecomp - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(armyoftworecomp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Fix git symlinks on Windows (libmspack in SDK uses symlinks)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/fix_symlinks.cmake)

include(cmake/build_optimizations.cmake)

# Build ReXGlue SDK from source (git submodule)
set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rexglue-sdk" CACHE PATH "Path to rexglue-sdk source tree" FORCE)

# Enable both graphics backends
if(WIN32)
    set(REXGLUE_USE_D3D12 ON CACHE BOOL "Enable D3D12 graphics backend")
    set(REXGLUE_USE_D3D11 ON CACHE BOOL "Enable D3D11 graphics backend [experimental]")
endif()
set(REXGLUE_USE_VULKAN ON CACHE BOOL "Enable Vulkan graphics backend")

include(generated/rexglue.cmake)

set(ARMYOFTWORECOMP_SOURCES
    src/main.cpp
    src/game_patches.cpp
    src/game_cvars.cpp
    src/language_hook.cpp
    # Shared: game memory, guest calls, UE3 objects, the pad poll's ticks.
    src/common/guest_call.cpp
    src/common/pad_poll.cpp
    src/common/pad_state.cpp
    src/common/ue3/engine.cpp
    src/common/ue3/reflect.cpp
    # Game speed and the frame limiter.
    src/timing/fps_limiter.cpp
    src/timing/frame_time.cpp
    src/timing/limiter_sleep.cpp
    # Hangs and crashes.
    src/stability/audio_listener_guard.cpp
    src/stability/control_movie.cpp
    src/stability/pad_poll_guard.cpp
    src/stability/physx_worker.cpp
    src/stability/render_fence.cpp
    src/stability/render_idle.cpp
    # Menus and cutscenes.
    src/ui/cutscene_skip.cpp
    src/ui/menu_state.cpp
    src/ui/menu_mouse/focus_walk.cpp
    src/ui/menu_mouse/front_end_quads.cpp
    src/ui/menu_mouse/menu_mouse.cpp
    src/ui/menu_mouse/menu_widgets.cpp
    src/ui/ui_blur.cpp
    src/mouse/menu_pointer.cpp
    src/mouse/mouse_look.cpp
    src/mouse/mouse_look_hook.cpp
    src/render/anisotropic_hook.cpp
    # Ultrawide (display_aspect).
    src/render/aspect/frame_aspect.cpp
    src/render/aspect/frame_canvas.cpp
    src/render/aspect/movie_hook.cpp
    src/render/aspect/screen_effects.cpp
    src/render/aspect/wide_tiles.cpp
    src/render/fov_dialog.cpp
    src/render/fov_hook.cpp
    src/render/gpu_wait_hook.cpp
    src/render/native_memory_hook.cpp
    src/render/occlusion_wait.cpp
    src/render/player_view.cpp
    src/render/shader_prepare_hooks.cpp
)

if(WIN32)
    list(APPEND ARMYOFTWORECOMP_SOURCES
        src/armyoftworecomp.rc
    )
endif()

if(WIN32)
    add_executable(armyoftworecomp WIN32 ${ARMYOFTWORECOMP_SOURCES})
else()
    add_executable(armyoftworecomp ${ARMYOFTWORECOMP_SOURCES})
endif()

rexglue_setup_target(armyoftworecomp GPU_PLUGINS xenos native)

rexglue_add_launcher(armyoftworecomp ICON_RC src/armyoftworecomp.rc)

# SDL looks for this file (name set by settings/mapping.toml's
# hid_mappings_file) next to the exe at startup to fill in gamepads it
# doesn't already recognize. Sourced from
# https://github.com/mdqinc/SDL_GameControllerDB, see settings/README.md.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/settings/gamecontrollerdb.txt")
    add_custom_command(TARGET armyoftworecomp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/settings/gamecontrollerdb.txt"
                "$<TARGET_FILE_DIR:armyoftworecomp>/gamecontrollerdb.txt"
        COMMENT "Copying gamecontrollerdb.txt next to armyoftworecomp.exe")
endif()
