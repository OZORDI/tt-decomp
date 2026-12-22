cmake_minimum_required(VERSION 3.10)
project(RockstarTableTennis VERSION 1.0.0 LANGUAGES C CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler-specific options
if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /Od /Zi")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")
endif()

# Find required packages
find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)

# Include directories
include_directories(${SDL2_INCLUDE_DIRS})
include_directories(${OPENGL_INCLUDE_DIRS})
include_directories(${GLEW_INCLUDE_DIRS})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src/include)

# Add definitions
add_definitions(${SDL2_DEFINITIONS})
add_definitions(-DTT_PLATFORM_PC=1)

# Source files
set(SOURCES
    # CRT layer
    src/crt/crt_init.c
    src/crt/entry.c
    src/crt/exit.c
    src/crt/heap.c
    src/crt/memory.c
    src/crt/startup.c
    src/crt/string.c
    src/crt/xe_tls.c
    src/globals.c

    # XAM (Xbox Application Model)
    src/xam/audio.c
    src/xam/input.c
    src/xam/kernel.c
    src/xam/kernel_shims.c
    src/xam/network.c
    src/xam/static_init.c
    src/xam/video.c
    src/xam/voice.c
    src/xam/xam_shims.c
    src/xam/xam_stubs.c
    src/xam/xam_utils.c
    src/xam/xe_buffers.c
    src/xam/xe_graphics.c
    
    # RAGE engine
    src/rage/animation/rage_anim.cpp
    src/rage/audio/audio_control_wrappers.cpp
    src/rage/audio/rage_audio.cpp
    src/rage/audio/aud_bank.cpp
    src/rage/audio/aud_control.cpp
    src/rage/audio/aud_control_group.cpp
    src/rage/audio/aud_control_manager.cpp
    src/rage/audio/aud_scene.cpp
    src/rage/audio/aud_voice.cpp
    src/rage/core/fsmMachine.c
    src/rage/core/game_loop.c
    src/rage/core/hsm.cpp
    src/rage/core/io_input.cpp
    src/rage/core/main.c
    src/rage/rage_grm.cpp
    src/rage/data/rage_dat.cpp
    src/rage/data/rage_xml.cpp
    src/rage/data/at_types.cpp
    src/rage/data/par_xml_types.cpp
    src/rage/memory/rage_memory.cpp
    src/rage/memory/array_alloc.cpp
    src/rage/memory/sysMemSimpleAllocator.cpp
    src/rage/io/rage_par.cpp
    src/rage/io/rage_stream_manager.cpp
    src/rage/io/fiAsciiTokenizer.cpp
    src/rage/io/fiAsciiTokenizerState.cpp
    src/rage/io/fiStreamBuf.cpp
    src/rage/render_loop.c
    src/rage/scene_render.c
    src/rage/network/session_events.cpp
    src/rage/network/snSessionStates.cpp
    src/rage/core/subsystem_init.c
    src/rage/swf.cpp
    src/rage/core/timer.cpp
    src/rage/core/rage_core_utils.cpp
    src/rage/misc/rage_cm.cpp
    src/rage/animation/cm_shims.cpp
    src/rage/misc/rage_globals.cpp
    src/rage/misc/rage_misc.cpp
    src/rage/rage_engine_dtors.cpp

    # Game logic
    src/game/char_view/char_view.cpp
    src/game/char_view/pong_attract_state_shims.cpp
    src/game/cutscene/gd_cutscene_strings.cpp
    src/game/cutscene/pong_cutscene.cpp
    src/game/data/gd_data.cpp
    src/game/data/gd_data_strings.cpp
    src/game/data/gd_logic_strings.cpp
    src/game/data/gd_vib_event.cpp
    src/game/debug_strings.cpp
    src/game/dialog_strings.cpp
    src/game/dialog/dialog_validation.cpp
    src/game/pong_logos_strings.cpp
    src/game/pong_strings.cpp
    src/game/save/mc_memcard.cpp
    src/game/audio/pong_audio.cpp
    src/game/audio/pong_audio_effects.cpp
    src/game/ball/pong_ball.cpp
    src/game/camera/pong_camera.cpp
    src/game/camera/pong_camera_conditions.cpp
    src/game/camera/pong_camera_helpers.cpp
    src/game/creature/pong_creature.cpp
    src/game/drill/pong_drill.cpp
    src/game/misc/cm_operators.cpp
    src/game/misc/cm_animation_factories.cpp
    src/game/misc/cm_camera_factories.cpp
    src/game/misc/cm_condition.cpp
    src/game/misc/cm_logic_factories.cpp
    src/game/misc/cm_math_factories.cpp
    src/game/misc/cm_object_factories.cpp
    src/game/misc/cm_signal_factories.cpp
    src/game/misc/pong_misc.cpp
    src/game/network/pong_network.cpp
    src/game/network/pong_network_classes.cpp
    src/game/network/pong_network_io.cpp
    src/game/network/msg_msg_sink.cpp
    src/game/network/xonline_strings.cpp
    src/game/player/pong_player.cpp
    src/game/player/pong_player_swing.cpp
    src/game/pong_render.cpp
    src/game/pong_scrn_trans_swipe.cpp
    src/game/pong_scrn_trans_swipe_data.cpp
    src/game/pong_scrn_trans_crossfade.cpp
    src/game/match/hsm_log_strings.cpp
    src/game/match/pong_states.cpp
    src/game/match/match_rtti_strings.cpp
    src/rage/rtti_class_strings.cpp
    
    # Animation
    src/anim/pcr_anim_blenders.cpp
    src/anim/locomotion.cpp

    # Physics
    src/physics/ph_physics.cpp
    src/physics/ph_articulated_collider.cpp
    src/physics/ph_bound_capsule.cpp
    src/physics/ph_bound_geometry.cpp
    src/physics/ph_bound_octree.cpp
    src/physics/ph_bound_primitives.cpp
    src/physics/ph_instances.cpp
    src/physics/ph_joints.cpp
    src/physics/ph_object.cpp
    src/physics/ph_update_object.cpp
    
    # Graphics
    src/graphics/color.cpp
    src/graphics/grc_debug_strings.cpp
    src/graphics/grc_device.cpp
    src/graphics/grc_render.cpp
    src/graphics/texture_reference.cpp
    
    # Scene Graph
    src/scene/sg_node.cpp
    src/scene/sg_drawable.cpp
    src/scene/sg_physical.cpp
    src/scene/sg_scene_graph.cpp
)

# Transition arithmetic preserves separate single-precision instructions.
# Swipe color interpolation uses explicit std::fma; other pairs stay separate.
if(MSVC)
    set_property(SOURCE
        src/game/pong_scrn_trans_swipe.cpp src/game/pong_scrn_trans_crossfade.cpp
        APPEND_STRING PROPERTY COMPILE_FLAGS " /fp:strict")
else()
    set_property(SOURCE
        src/game/pong_scrn_trans_swipe.cpp src/game/pong_scrn_trans_crossfade.cpp
        APPEND_STRING PROPERTY COMPILE_FLAGS " -ffp-contract=off")
endif()

# Create executable
add_executable(${PROJECT_NAME} ${SOURCES})

# Link libraries
target_link_libraries(${PROJECT_NAME}
    ${SDL2_LIBRARIES}
    ${OPENGL_LIBRARIES}
    GLEW::GLEW
    pthread  # For POSIX threads on Linux/macOS
)

# Platform-specific linking
if(WIN32)
    # Windows-specific libraries
    target_link_libraries(${PROJECT_NAME}
        opengl32
        glew32
        SDL2main
        SDL2
    )
elseif(APPLE)
    # macOS-specific libraries
    find_library(COCOA_LIBRARY Cocoa)
    find_library(IOKIT_LIBRARY IOKit)
    find_library(COREVIDEO_LIBRARY CoreVideo)
    target_link_libraries(${PROJECT_NAME}
        ${COCOA_LIBRARY}
        ${IOKIT_LIBRARY}
        ${COREVIDEO_LIBRARY}
    )
elseif(UNIX)
    # Linux-specific libraries
    target_link_libraries(${PROJECT_NAME}
        GL
        dl
        X11
    )
endif()

# Set output directory
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Copy SDL2 DLLs on Windows
if(WIN32)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${SDL2_LIBRARY_DIRS}/SDL2.dll
        $<TARGET_FILE_DIR:${PROJECT_NAME}>
    )
endif()

# Install rules
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)

# Print configuration info
message(STATUS "Rockstar Presents Table Tennis - Cross-Platform Rewrite")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "SDL2 version: ${SDL2_VERSION}")
message(STATUS "OpenGL found: ${OPENGL_FOUND}")
message(STATUS "GLEW found: ${GLEW_FOUND}")

# Optional focused regressions; also configurable directly from tools/tests.
option(TT_BUILD_NATIVE_TESTS "Build the isolated native render regression tests" OFF)
if(TT_BUILD_NATIVE_TESTS)
    enable_testing()
    add_subdirectory(tools/tests)
endif()
