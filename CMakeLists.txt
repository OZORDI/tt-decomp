cmake_minimum_required(VERSION 3.10)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 17.0 CACHE STRING "Oldest iOS that can run the app")
endif()
project(RockstarTableTennis VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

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
    # The console's compiler joins a * b + c into one instruction that rounds once, also across statements.
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffp-contract=fast")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -ffp-contract=fast")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")
endif()

# Find required packages
if(NOT APPLE)
    find_package(SDL2 REQUIRED)
    find_package(OpenGL REQUIRED)
    find_package(GLEW REQUIRED)
endif()
find_package(ZLIB REQUIRED)

# The program has to be at a fixed low address, see include/platform/host_address.h
if(UNIX AND NOT APPLE)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "The Linux build needs Clang and libc++: cmake -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++")
    endif()
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fno-pie")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fno-pie -stdlib=libc++")    # libc++: see tools/assets/layout.py
    # libc++ inside the program: the shared one frees texts of exceptions that it has allocated with the operator new of
    # src/platform/host_new.cpp with its own operator delete, and an answer that is no JSON would end the program.
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -no-pie -static-libstdc++")
endif()

# Include directories
if(NOT APPLE)
    include_directories(${SDL2_INCLUDE_DIRS} ${OPENGL_INCLUDE_DIRS} ${GLEW_INCLUDE_DIRS})
endif()
include_directories(include src)

# Source files
set(SOURCES
    # The host in place of the libraries of the console; nothing here is decompiled
    src/platform/host_assets.cpp
    src/platform/host_clock.c
    src/platform/host_crash.c
    src/platform/host_frame_time.cpp
    src/platform/host_heap.c
    src/platform/host_stack.c
    src/platform/host_text.c
    src/platform/host_thread.c
    src/platform/host_new.cpp
    src/platform/d3d_device.cpp
    src/platform/d3d_resource.cpp
    src/platform/xgraphics.cpp
    src/platform/fxl.cpp
    src/platform/movies.cpp
    src/platform/resource_files.cpp
    src/platform/virtual_functions.cpp
    src/platform/stand_in_objects.cpp
    src/platform/host_ball_test.cpp
    src/platform/host_sound_test.cpp
    src/platform/audio.cpp
    src/platform/host_mixer.cpp
    src/platform/host_xma.c
    src/platform/reverb.cpp
    src/platform/sound_effects.cpp
    src/platform/sound_source.cpp
    src/platform/xact_functions.cpp
    src/platform/xact_interface.cpp
    src/platform/xact_voices.cpp
    src/platform/button_script.cpp
    src/platform/host_play.cpp
    src/platform/touch_script.cpp
    src/platform/system.c

    # CRT layer
    src/crt/crt_init.c
    src/crt/entry.c
    src/crt/exit.c
    src/crt/heap.c
    src/crt/memory.c
    src/crt/random.c
    src/crt/startup.c
    src/crt/string.c
    src/crt/xe_tls.c
    src/crt/xapi_thread.c
    src/crt/xapi_content.c
    src/crt/xapi_session.c
    src/crt/xapi_file.c
    src/crt/xapi_memory.c
    src/crt/version.c

    # XAM (Xbox Application Model)
    src/xam/audio.c
    src/xam/content.c
    src/xam/input.c
    src/xam/user.c
    src/xam/kernel.c
    src/xam/kernel_shims.c
    src/xam/network.c
    src/xam/winsock.c
    src/xam/video.c
    src/xam/live/account_file.cpp
    src/xam/live/console_network.cpp
    src/xam/live/lists.cpp
    src/xam/live/player_script.cpp
    src/xam/live/quality.cpp
    src/xam/live/requests.cpp
    src/xam/live/service.cpp
    src/xam/live/sessions.cpp
    src/xam/live/settings.cpp
    src/xam/live/stats.cpp
    src/xam/live/voice_codec.cpp
    src/xam/voice.c
    src/xam/xhv.cpp
    src/xam/xe_buffers.c
    src/xam/xam_shims.c
    src/xam/xam_stubs.c
    src/xam/xam_utils.c
    src/xam/kernel_memory.c
    src/xam/kernel_sync.c
    src/xam/kernel_file.c
    
    # RAGE engine
    src/rage/animation/rage_anim.cpp
    src/rage/audio/aud_control_pool.cpp
    src/rage/audio/aud_driver.cpp
    src/rage/audio/xact2_bank.cpp
    src/rage/audio/xact2_effect_buses.cpp
    src/rage/audio/xact2_effects.cpp
    src/rage/audio/xact2_sound.cpp
    src/rage/audio/xact2_system.cpp
    src/xdk/xaudio/xaudio_effects.cpp
    src/rage/audio/aud_voice_stream.cpp
    src/rage/audio/aud_control3d.cpp
    src/rage/audio/aud_bank.cpp
    src/rage/audio/aud_control.cpp
    src/rage/audio/aud_control_group.cpp
    src/rage/audio/aud_control_manager.cpp
    src/rage/audio/aud_voice.cpp
    src/rage/core/archives.cpp
    src/rage/core/main.cpp
    src/rage/core/sys_param.cpp
    src/rage/core/spin_lock.c
    src/rage/core/thread_pool.cpp
    src/rage/core/sys_thread.cpp
    src/rage/core/time_manager.cpp
    src/rage/grmodel/grm_shader.cpp
    src/rage/grmodel/grm_shader_var.cpp
    src/rage/grmodel/grm_shader_fx.cpp
    src/rage/grmodel/grm_shader_preset.cpp
    src/rage/grmodel/grm_shader_factory.cpp
    src/rage/grmodel/grm_shader_group.cpp
    src/rage/grblendshapes/grb_blend_shape.cpp
    src/rage/grmodel/grm_edge_model.cpp
    src/rage/grmodel/grm_geometry.cpp
    src/rage/grmodel/grm_model.cpp
    src/rage/grmodel/grm_setup.cpp
    src/rage/rmcore/rmc_drawable.cpp
    src/rage/rmcore/rmc_type_file_parser.cpp
    src/rage/rmptx/rm_ptx_birth.cpp
    src/rage/rmptx/rm_ptx_emitter.cpp
    src/rage/rmptx/rm_ptx_system.cpp
    src/rage/mesh/msh_mesh.cpp
    src/rage/mesh/msh_strips.cpp
    src/rage/mesh/msh_mesh_serialize.cpp
    src/rage/mesh/msh_optimize.cpp
    src/rage/mesh/msh_serializer.cpp
    src/rage/data/rage_dat.cpp
    src/rage/data/xml_field_types.cpp
    src/rage/data/dat_parser.cpp
    src/rage/data/bit_set.cpp
    src/rage/data/at_pool.cpp
    src/rage/data/resource_map.cpp
    src/rage/data/serialized_fields.cpp
    src/rage/data/vertex_declaration_cache.cpp
    src/rage/data/xml_node.cpp
    src/rage/data/xml_tree.cpp
    src/rage/data/at_array.cpp
    src/rage/data/at_types.cpp
    src/rage/data/at_string.cpp
    src/rage/data/at_string_map.cpp
    src/rage/memory/resource_memory.cpp
    src/rage/memory/aligned_alloc.cpp
    src/rage/memory/array_alloc.cpp
    src/rage/memory/sysMemSimpleAllocator.cpp
    src/rage/memory/holder.cpp
    src/rage/memory/operator_new.cpp
    src/rage/memory/string_duplicate.cpp
    src/rage/io/fiAsciiTokenizer.cpp
    src/rage/io/fiBinTokenizer.cpp
    src/rage/io/parFileIO.cpp
    src/rage/io/fiAsciiTokenizerState.cpp
    src/rage/io/fiSerialize.cpp
    src/rage/io/dirty_disc.cpp
    src/rage/io/disk_cache.cpp
    src/rage/io/fiAssetManager.cpp
    src/rage/io/fiDevice.cpp
    src/rage/io/fiDeviceLocal.cpp
    src/rage/io/fiDeviceTcpIp.cpp
    src/rage/io/fiStream.cpp
    src/rage/io/fiPackfile.cpp
    src/rage/io/fiStreamBuf.cpp
    src/rage/io/pgStreamer.cpp
    src/rage/io/save_game.cpp
    src/rage/parser/par_element.cpp
    src/rage/parser/par_manager.cpp
    src/rage/parser/par_member.cpp
    src/rage/parser/par_member_array.cpp
    src/rage/parser/par_member_struct.cpp
    src/rage/parser/par_stream_in_rbf.cpp
    src/rage/parser/par_stream_in_xml.cpp
    src/rage/parser/par_stream_out_rbf.cpp
    src/rage/parser/par_stream_out_xml.cpp
    src/rage/parser/par_structure.cpp
    src/rage/parser/par_tree.cpp
    src/rage/network/hsm.cpp
    src/rage/network/rl_gamer.cpp
    src/rage/network/rl_qos_query.cpp
    src/rage/network/rl_schema.cpp
    src/rage/network/rl_session.cpp
    src/rage/network/rl_session_finder.cpp
    src/rage/network/rl_session_members.cpp
    src/rage/network/netBBAllocator.cpp
    src/rage/network/sn_arb_machine.cpp
    src/rage/network/sn_connection_manager.cpp
    src/rage/network/sn_create_machine.cpp
    src/rage/network/sn_events.cpp
    src/rage/network/sn_gamer.cpp
    src/rage/network/sn_gamer_data.cpp
    src/rage/network/sn_join_machine.cpp
    src/rage/network/sn_leave_machine.cpp
    src/rage/network/sn_messages.cpp
    src/rage/network/sn_migrate_machine.cpp
    src/rage/network/sn_session.cpp
    src/rage/network/sn_session_finder.cpp
    src/rage/network/net_compression.cpp
    src/rage/network/net_channel.cpp
    src/rage/network/net_connection_manager.cpp
    src/rage/network/net_hardware.cpp
    src/rage/network/net_packet.cpp
    src/rage/network/sn_session_manager.cpp
    src/rage/network/sn_session_messages.cpp
    src/rage/network/sn_session_states.cpp
    src/rage/swf.cpp
    src/rage/core/timer.cpp
    src/rage/core/demo_check.cpp
    src/rage/core/rage_core_utils.cpp
    src/rage/core/fsm_machine.cpp
    src/rage/core/sh_shell.cpp
    src/rage/misc/rage_cm.cpp
    src/rage/animation/anim_blend.cpp
    src/rage/animation/anim_channel.cpp
    src/rage/animation/anim_channel_packed.cpp
    src/rage/animation/anim_clip.cpp
    src/rage/animation/anim_clip_load.cpp
    src/rage/animation/anim_track.cpp
    src/rage/animation/anim_frame.cpp
    src/rage/animation/anim_frame_dofs.cpp
    src/rage/animation/motion_clip.cpp
    src/rage/animation/motion_clip_factory.cpp
    src/rage/animation/motion_points.cpp
    src/rage/animation/registered_playback.cpp
    src/rage/animation/registered_root.cpp
    src/rage/animation/registration_curve.cpp
    src/rage/animation/anim_math.cpp
    src/rage/animation/anim_player.cpp
    src/rage/animation/anim_skeleton.cpp
    src/rage/animation/anim_skeleton_load.cpp
    src/rage/animation/ik_resource.cpp
    src/rage/math/random.cpp
    src/rage/math/rage_math.cpp
    src/rage/animation/ik_bone_finder.cpp
    src/rage/animation/ik_parts.cpp
    src/rage/animation/ik_solver_limb.cpp
    src/rage/animation/ik_solver_simple.cpp
    src/rage/memory/miniheap.cpp
    src/rage/misc/rage_cm_approach.cpp
    src/rage/misc/rage_cm_arithmetic.cpp
    src/rage/misc/rage_cm_branch.cpp
    src/rage/misc/rage_cm_logic.cpp
    src/rage/misc/rage_cm_probe.cpp
    src/rage/misc/rage_cm_state.cpp
    src/rage/misc/rage_cm_reporter.cpp
    src/rage/misc/rage_cm_operator_list.cpp
    src/rage/misc/rage_cm_operator_set.cpp
    src/rage/misc/rage_cm_animation.cpp
    src/rage/misc/rage_cm_block.cpp
    src/rage/misc/rage_cm_action.cpp
    src/rage/misc/rage_cm_machine.cpp
    src/rage/misc/rage_cm_compiled_bank.cpp
    src/rage/misc/rage_cm_motor_plant.cpp
    src/rage/misc/rage_cm_runner.cpp
    src/rage/misc/rage_cm_value_set.cpp
    src/rage/misc/rage_cm_tuning_set.cpp
    src/rage/misc/rage_cm_vector.cpp

    # Game logic
    src/game/char_view/char_view.cpp
    src/game/char_view/attract_state.cpp
    src/game/char_view/char_view_camera.cpp
    src/game/char_view/char_view_data.cpp
    src/game/char_view/hud_char_view.cpp
    src/game/cutscene/pong_cutscene.cpp
    src/game/cutscene/gd_cutscene.cpp
    src/game/cutscene/gd_cutscene_anims.cpp
    src/game/cutscene/cutscene_manager.cpp
    src/game/data/gd_blend_targets.cpp
    src/game/data/gd_cr_data.cpp
    src/game/data/gd_hit_tuning.cpp
    src/game/data/gd_game_data.cpp
    src/game/data/gd_game_data_managers.cpp
    src/game/data/gd_itz_data.cpp
    src/game/data/gd_input_seq.cpp
    src/game/data/gd_unlock_conditions.cpp
    src/game/data/gd_char_data.cpp
    src/game/data/gd_char_emotion.cpp
    src/game/data/gd_level_data.cpp
    src/game/data/gd_unlock_data.cpp
    src/game/data/gd_unlock_group.cpp
    src/game/data/gd_unlock_mgr.cpp
    src/game/data/gd_asset_data.cpp
    src/game/data/gd_net_data.cpp
    src/game/data/gd_options_data.cpp
    src/game/data/gd_save_values.cpp
    src/game/data/gd_ladder.cpp
    src/game/data/gd_vibration_data.cpp
    src/game/data/gd_ai_data.cpp
    src/game/data/gd_ai_data_mgr.cpp
    src/game/data/gd_ai_logic.cpp
    src/game/data/gd_shot_set.cpp
    src/game/data/gd_shot_data.cpp
    src/game/data/gd_clip_data.cpp
    src/game/message_names.cpp
    src/game/data/gd_cheats.cpp
    src/game/random_order.cpp
    src/game/data/gd_stats.cpp
    src/game/data/gd_stats_counting.cpp
    src/game/data/gd_stats_data.cpp
    src/game/data/gd_stats_mgr.cpp
    src/game/data/gd_stats_profile.cpp
    src/game/data/player_slots.cpp
    src/game/data/xml_data_node.cpp
    src/game/data/xml_enum_types.cpp
    src/game/dialog/dialog_loader.cpp
    src/game/dialog/dialog_manager.cpp
    src/game/save/mc_memcard.cpp
    src/game/audio/pong_ambience_player.cpp
    src/game/audio/pong_announcer.cpp
    src/game/audio/pong_audio_effect_manager.cpp
    src/game/audio/pong_audio_effects.cpp
    src/game/audio/pong_audio_filters.cpp
    src/game/audio/pong_audio_manager.cpp
    src/game/audio/pong_audio_play.cpp
    src/game/audio/pong_audio_tuning.cpp
    src/game/audio/pong_control_group.cpp
    src/game/audio/pong_message_sink.cpp
    src/game/audio/pong_music_player.cpp
    src/game/audio/pong_narrator.cpp
    src/game/audio/pong_sound_tracker.cpp
    src/game/audio/pong_speech_player.cpp
    src/game/ball/pong_ball.cpp
    src/game/ball/ball_spin.cpp
    src/game/ball/ball_splash.cpp
    src/game/ball/gm_ball_robot.cpp
    src/game/ball/pong_ball_audio.cpp
    src/game/ball/pong_ball_flight.cpp
    src/game/ball/pong_ball_hit_data.cpp
    src/game/ball/pong_ball_node.cpp
    src/game/ball/pong_paddle.cpp
    src/game/ball/pong_ball_path.cpp
    src/game/ball/pong_ball_physics.cpp
    src/game/ball/pong_ball_predict.cpp
    src/game/ball/pong_shot_search.cpp
    src/game/ball/pong_shot_speed.cpp
    src/game/camera/camera_bounds.cpp
    src/game/camera/inline_camera.cpp
    src/game/camera/inline_cinematics.cpp
    src/game/camera/match_camera.cpp
    src/game/camera/pong_camera.cpp
    src/game/camera/pong_camera_conditions.cpp
    src/game/camera/pong_camera_events.cpp
    src/game/camera/gd_timeline.cpp
    src/game/camera/camera_shake.cpp
    src/game/camera/camera_viewport.cpp
    src/game/camera/cm_cam_actions.cpp
    src/game/camera/cm_cam_machine_bank.cpp
    src/game/camera/cm_cam_motor_plant.cpp
    src/game/camera/cm_cam_parameters.cpp
    src/game/camera/pong_cm_camera.cpp
    src/game/camera/replay_bar.cpp
    src/game/camera/replay_data.cpp
    src/game/camera/replay_director.cpp
    src/game/camera/replay_manager.cpp
    src/game/camera/replay_recording.cpp
    src/game/camera/dcam_polar_cam.cpp
    src/game/camera/gd_pattern_bank.cpp
    src/game/camera/gd_pattern_set.cpp
    src/game/camera/pong_camera_graph.cpp
    src/game/creature/pong_creature.cpp
    src/game/creature/pong_creature_mesh.cpp
    src/game/creature/composite_bound.cpp
    src/game/creature/creature_resource.cpp
    src/game/creature/pong_drawable_resource.cpp
    src/game/creature/fx_cloth.cpp
    src/game/creature/fx_cloth_build.cpp
    src/game/creature/fx_hair.cpp
    src/game/creature/locomotion_action.cpp
    src/game/creature/locomotion_controller.cpp
    src/game/creature/locomotion_movement.cpp
    src/game/creature/locomotion_resource.cpp
    src/game/creature/locomotion_settings.cpp
    src/game/creature/locomotion_state.cpp
    src/game/creature/locomotion_state_mf.cpp
    src/game/creature/pong_creature_play_mode.cpp
    src/game/creature/pong_creature_swing.cpp
    src/game/creature/pong_creature_replay.cpp
    src/game/creature/pong_creature_inst.cpp
    src/game/creature/pong_creature_type.cpp
    src/game/creature/pong_hair_data.cpp
    src/game/creature/pong_locomotion_controller.cpp
    src/game/creature/look_at_blend_driver.cpp
    src/game/creature/look_at_controller.cpp
    src/game/creature/look_at_driver.cpp
    src/game/creature/pong_mover.cpp
    src/game/creature/pong_mover_steering.cpp
    src/game/creature/pong_mover_update.cpp
    src/game/drill/pong_drill.cpp
    src/game/drill/drill_charging.cpp
    src/game/drill/drill_config.cpp
    src/game/drill/drill_movement.cpp
    src/game/drill/drill_shots.cpp
    src/game/drill/drill_spin.cpp
    src/game/drill/practice_target.cpp
    src/game/drill/help_tips.cpp
    src/game/drill/training_tips.cpp
    src/game/misc/cm_camera_factories.cpp
    src/game/level/lvl_level.cpp
    src/game/level/lvl_level_mgr.cpp
    src/game/level/lvl_table.cpp
    src/game/misc/asset_versions.cpp
    src/game/misc/asset_versions_load.cpp
    src/game/misc/pong_config.cpp
    src/game/misc/pong_save_file.cpp
    src/game/network/pong_network_classes.cpp
    src/game/network/pong_network_io.cpp
    src/rage/network/xonline_strings.cpp
    src/game/network/live_leaderboard.cpp
    src/game/network/msg_event_handler.cpp
    src/game/network/net_io_bit_buffer.cpp
    src/crt/dynamic_cast.cpp
    src/game/network/net_io_message_fields.cpp
    src/game/network/pong_live_gamers.cpp
    src/game/network/pong_live_manager.cpp
    src/game/network/pong_live_session_events.cpp
    src/game/network/pong_live_sessions.cpp
    src/game/network/pong_live_stats.cpp
    src/game/network/pong_gamer.cpp
    src/game/network/pong_net_ack.cpp
    src/game/network/pong_net_averager.cpp
    src/game/network/pong_net.cpp
    src/game/network/pong_net_ball_hits.cpp
    src/game/network/pong_net_ball_owner.cpp
    src/game/network/pong_net_connections.cpp
    src/game/network/pong_net_coordinator.cpp
    src/game/network/pong_net_exhibition.cpp
    src/game/network/pong_net_game_modes.cpp
    src/game/network/pong_net_round_robin.cpp
    src/game/network/pong_net_round_robin_data.cpp
    src/game/network/pong_net_spectate_request.cpp
    src/game/network/pong_net_statistics.cpp
    src/rage/network/rl_achievement.cpp
    src/rage/network/rl_friends_reader.cpp
    src/rage/network/rl_gamer_profile.cpp
    src/rage/network/rl_stats_reader.cpp
    src/rage/network/rl_stats_writer.cpp
    src/rage/network/rl_voice.cpp
    src/game/network/pong_gamer_settings.cpp
    src/game/network/pong_net_gamer_data.cpp
    src/game/network/pong_presence.cpp
    src/game/network/pong_net_singles_client.cpp
    src/game/network/pong_net_singles_events.cpp
    src/game/network/pong_net_singles_messages.cpp
    src/game/network/pong_net_clock.cpp
    src/game/network/pong_net_message_queue.cpp
    src/game/network/pong_net_tuning.cpp
    src/game/network/pong_net_data_transfer.cpp
    src/game/network/pong_net_events.cpp
    src/game/network/pong_net_session_gamers.cpp
    src/game/network/pong_net_message_requester.cpp
    src/game/network/pong_net_spectator_client.cpp
    src/game/network/pong_net_spectator_messages.cpp
    src/game/network/pong_match_properties.cpp
    src/game/network/pong_net_game_access.cpp
    src/game/network/pong_net_message.cpp
    src/game/network/pong_net_message_data.cpp
    src/game/network/pong_net_message_holders.cpp
    src/game/network/pong_net_message_registry.cpp
    src/game/network/pong_net_messages_match.cpp
    src/game/network/pong_net_messages_rally.cpp
    src/game/network/pong_net_messages_swing.cpp
    src/game/network/pong_remote_player.cpp
    src/game/network/pong_net_messages_session.cpp
    src/game/network/pong_net_messages_timing.cpp
    src/game/network/pong_net_state_machine.cpp
    src/game/network/pong_network_helpers.cpp
    src/game/network/pong_network_props.cpp
    src/game/player/pong_blender.cpp
    src/game/player/pong_blender_update.cpp
    src/game/player/ai_player.cpp
    src/game/player/ai_player_aim.cpp
    src/game/player/ai_player_choice.cpp
    src/game/player/ai_player_move.cpp
    src/game/player/player_mgr.cpp
    src/game/player/pong_player.cpp
    src/game/player/pong_player_swing.cpp
    src/game/player/pong_player_grid.cpp
    src/game/player/pong_player_helpers.cpp
    src/game/player/pong_player_input.cpp
    src/game/player/pong_player_net.cpp
    src/game/player/pong_player_move.cpp
    src/game/player/pong_player_messages.cpp
    src/game/player/pong_player_physics.cpp
    src/game/player/pong_player_process.cpp
    src/game/player/pong_player_recovery.cpp
    src/game/player/pong_player_remote.cpp
    src/game/player/pong_player_render.cpp
    src/game/player/pong_player_resource.cpp
    src/game/player/pong_player_setup.cpp
    src/game/player/pong_hit_timing.cpp
    src/game/player/pong_player_update.cpp
    src/game/player/pong_player_swing_start.cpp
    src/game/player/pong_serve_meter.cpp
    src/game/player/pong_swing_aim.cpp
    src/game/player/pong_swing_power.cpp
    src/game/player/plyr_intensity_mgr.cpp
    src/game/player/pong_player_shot.cpp
    src/game/player/pong_player_state.cpp
    src/game/player/pong_player_swing_tracker.cpp
    src/game/pong_draw_bucket.cpp
    src/game/pong_drawable.cpp
    src/game/pong_drawable_sections.cpp
    src/game/pong_draw_callbacks.cpp
    src/game/pong_graphics_manager.cpp
    src/game/pong_level_ambient.cpp
    src/game/pong_motion_blur.cpp
    src/game/pong_post_effects.cpp
    src/game/pong_post_effects_screen.cpp
    src/game/pong_reflections.cpp
    src/game/pong_shadow_bounds.cpp
    src/game/pong_shadow_map.cpp
    src/game/pong_scrn_trans_swipe_data.cpp
    src/game/screen_capture.cpp
    src/game/screen_transition.cpp
    src/game/pong_button_layouts.cpp
    src/game/pong_controls.cpp
    src/game/gm_scene_graph.cpp
    src/game/pong_frontend.cpp
    src/game/pong_frontend_dialogs.cpp
    src/game/pong_frontend_live.cpp
    src/game/pong_frontend_live_lobby.cpp
    src/game/pong_frontend_live_results.cpp
    src/game/pong_frontend_live_search.cpp
    src/game/pong_frontend_live_start.cpp
    src/game/pong_stats_context.cpp
    src/game/pong_frontend_state.cpp
    src/game/pong_lerp_queue.cpp
    src/game/pong_logos.cpp
    src/game/match/pong_states.cpp
    src/game/match/match_score.cpp
    src/game/match/pong_context.cpp
    src/game/match/pong_dialog.cpp
    src/game/match/pong_game_context.cpp
    src/game/match/pong_game_state.cpp
    src/game/match/pong_legals.cpp
    src/game/match/pong_overlays.cpp
    src/game/match/pong_ladder.cpp
    src/game/match/pong_loading.cpp
    src/game/match/pong_training_ui.cpp
    src/game/match/pong_pause.cpp
    src/game/match/gm_logic.cpp
    src/game/match/gm_logic_node.cpp
    src/game/match/match_timing.cpp
    src/game/match/pong_match.cpp
    src/game/match/pong_ui_data.cpp
    src/game/match/post_point_mgr.cpp
    src/game/match/render_thread.cpp
    src/game/pong_shell.cpp
    src/game/pong_shell_states.cpp
    src/game/match/spectator_match.cpp
    src/game/match/spectator_match_states.cpp
    src/game/match/singles_match.cpp
    src/game/match/singles_match_end.cpp
    src/game/match/singles_match_points.cpp
    src/game/match/singles_match_rally.cpp
    src/game/match/swing_practice.cpp
    src/rage/swf_button.cpp
    src/rage/swf_command.cpp
    src/rage/swf_file.cpp
    src/rage/swf_function.cpp
    src/rage/io_mapper.cpp
    src/rage/io_pad.cpp
    src/rage/swf_input.cpp
    src/rage/swf_instance.cpp
    src/rage/swf_interpreter.cpp
    src/rage/swf_name_hash.cpp
    src/rage/swf_script.cpp
    src/rage/swf_shape.cpp
    src/rage/swf_text.cpp
    src/rage/swf_transform.cpp
    src/rage/swf_value.cpp
    
    # Animation
    src/anim/pcr_anim_blenders.cpp
    src/anim/locomotion.cpp
    src/anim/clip_player.cpp
    src/anim/pcr_anim_events.cpp
    src/anim/pcr_anim_events_resource.cpp
    src/anim/pong_blend_shape_controller.cpp
    src/anim/pong_blender_resource.cpp
    src/anim/anim_library.cpp
    src/anim/pcr_face_anim_blender.cpp
    src/anim/pcr_serve_blender.cpp
    src/anim/pcr_swing_blender.cpp
    src/anim/pcr_swing_data.cpp
    src/anim/pcr_swing_resource.cpp
    src/anim/pcr_swing_solver.cpp
    src/anim/player_anim_state.cpp

    # Physics
    src/physics/ph_octree.cpp
    src/physics/ph_physics.cpp
    src/physics/ph_point_constraint.cpp
    src/physics/ph_rope.cpp
    src/physics/ph_rope_solver.cpp
    src/physics/ph_articulated_collider.cpp
    src/physics/ph_bound_capsule.cpp
    src/physics/ph_bound_geometry.cpp
    src/physics/ph_bound_geometry_capsule.cpp
    src/physics/ph_bound_geometry_impacts.cpp
    src/physics/ph_bound_geometry_load.cpp
    src/physics/ph_bound_geometry_tests.cpp
    src/physics/ph_mesh_cuts.cpp
    src/physics/ph_mesh_edge_impacts.cpp
    src/physics/ph_mesh_inertia.cpp
    src/physics/ph_mesh_vertex_impacts.cpp
    src/physics/ph_bound_octree.cpp
    src/physics/ph_bound_otgrid.cpp
    src/physics/ph_bound_primitives.cpp
    src/physics/ph_bound_quadtree.cpp
    src/physics/ph_inst_motion.cpp
    src/physics/ph_joint.cpp
    src/physics/ph_joint_1dof.cpp
    src/physics/ph_joint_3dof.cpp
    src/physics/ph_joint_3dof_solver.cpp
    src/physics/ph_update_object.cpp
    src/physics/cloth.cpp
    src/physics/environment_cloth.cpp
    src/physics/frag_cache.cpp
    src/physics/frag_cache_body.cpp
    src/physics/frag_cache_setup.cpp
    src/physics/frag_drawable.cpp
    src/physics/frag_events.cpp
    src/physics/frag_heap.cpp
    src/physics/frag_inst.cpp
    src/physics/frag_inst_activate.cpp
    src/physics/frag_inst_break.cpp
    src/physics/frag_inst_damage.cpp
    src/physics/frag_manager.cpp
    src/physics/frag_type.cpp
    src/physics/frag_type_child.cpp
    src/physics/frag_type_load.cpp
    src/physics/frag_type_resource.cpp
    src/rage/event/evt_player.cpp
    src/rage/spatialdata/spd_shaft.cpp
    src/physics/ph_archetype.cpp
    src/physics/ph_archetype_mgr.cpp
    src/physics/ph_articulated_body.cpp
    src/physics/ph_articulated_link.cpp
    src/physics/ph_articulated_response.cpp
    src/physics/ph_bound_box.cpp
    src/physics/ph_bound_composite.cpp
    src/physics/ph_bound_composite_tests.cpp
    src/physics/ph_bound_load.cpp
    src/physics/ph_bound_morph.cpp
    src/physics/ph_bound_polygon.cpp
    src/physics/ph_bound_ribbon.cpp
    src/physics/ph_material_mgr.cpp
    src/physics/ph_bound_ribbon_impacts.cpp
    src/physics/ph_bound_ribbon_tests.cpp
    src/physics/ph_bound_sphere.cpp
    src/physics/ph_impact_list.cpp
    src/physics/ph_quadtree.cpp
    src/physics/ph_segment_tests.cpp
    src/physics/ph_sphere_sweep.cpp
    src/physics/ph_polygon_overlap.cpp
    src/physics/ph_bound_box_tests.cpp
    src/physics/ph_bound_box_impacts.cpp
    src/physics/ph_bound_tapered_capsule.cpp
    src/physics/ph_cloth_topology.cpp
    src/physics/ph_collider.cpp
    src/physics/ph_constrained_collider.cpp
    src/physics/ph_constraint_solver.cpp
    src/physics/ph_impact_response.cpp
    src/physics/ph_simulator_impacts.cpp
    src/physics/ph_level.cpp
    src/physics/ph_level_iterator.cpp
    src/physics/ph_level_tests.cpp
    src/physics/ph_sleep.cpp
    src/physics/ph_contact_groups.cpp
    src/physics/ph_contact_problem.cpp
    src/physics/ph_contact_rows.cpp
    src/physics/ph_contact_solve.cpp
    src/physics/ph_contact_sort.cpp
    src/physics/ph_demo_object.cpp
    src/physics/ph_demo_world.cpp
    src/physics/ph_helpers.cpp
    src/physics/ph_math.cpp
    src/physics/ph_simulator.cpp
    src/physics/ph_spatial_math.cpp
    src/physics/ph_rotation.cpp
    src/physics/ph_verlet_cloth.cpp
    src/physics/ph_verlet_cloth_collision.cpp
    
    # Graphics
    src/graphics/color.cpp
    src/graphics/fx_amb_anim_set.cpp
    src/graphics/fx_ambient.cpp
    src/graphics/fx_ambient_mgr.cpp
    src/graphics/fx_crowd.cpp
    src/graphics/fx_crowd_anim.cpp
    src/graphics/fx_crowd_gfx.cpp
    src/graphics/fx_ball_trail.cpp
    src/graphics/fx_ball_trail_shader.cpp
    src/graphics/fx_lvl_anim.cpp
    src/graphics/fx_body_springs.cpp
    src/graphics/fx_light_shaft.cpp
    src/graphics/fx_light_shaft_beam.cpp
    src/graphics/fx_light_shaft_tune.cpp
    src/graphics/pong_light_glow.cpp
    src/graphics/fx_reticle.cpp
    src/graphics/fx_special_fx.cpp
    src/graphics/fx_strings.cpp
    src/graphics/grc_sprite.cpp
    src/graphics/fxl_effect.cpp
    src/graphics/grc_device.cpp
    src/graphics/grc_immediate.cpp
    src/graphics/gamma_control.cpp
    src/graphics/grc_draw.cpp
    src/graphics/grc_vertex_format.cpp
    src/graphics/grc_vertex_buffer.cpp
    src/graphics/grc_vertex_skinning.cpp
    src/graphics/grc_effect.cpp
    src/graphics/grc_font.cpp
    src/graphics/grc_image.cpp
    src/graphics/grc_matrix.cpp
    src/graphics/grc_setup.cpp
    src/graphics/grc_state.cpp
    src/graphics/grc_texture.cpp
    src/graphics/grc_texture_dictionary.cpp
    src/graphics/grc_texture_xenon.cpp
    src/graphics/grc_tiling.cpp
    src/graphics/grc_viewport.cpp
    
    # Scene Graph
    src/scene/sg_node.cpp
    src/scene/sg_drawable.cpp
    src/scene/sg_physical.cpp
    src/scene/sg_scene_graph.cpp
    src/rage/curve/cv_curve.cpp
    src/ui/bink_player.cpp
    src/ui/hud_front_end.cpp
    src/ui/hud_front_end_lists.cpp
    src/ui/hud_front_end_texts.cpp
    src/ui/hud_boot.cpp
    src/ui/hud_controller.cpp
    src/ui/hud_credits.cpp
    src/ui/hud_dialog.cpp
    src/ui/console_banner.cpp
    src/ui/flash_setup.cpp
    src/ui/hud_flash_base.cpp
    src/ui/hud_flash_draw.cpp
    src/ui/hud_leaderboard.cpp
    src/ui/hud_legals.cpp
    src/ui/hud_list.cpp
    src/ui/hud_live.cpp
    src/ui/hud_match.cpp
    src/ui/hud_match_meters.cpp
    src/ui/hud_match_results.cpp
    src/ui/hud_match_spectator.cpp
    src/ui/hud_match_update.cpp
    src/ui/hud_loading.cpp
    src/ui/hud_loading_pages.cpp
    src/ui/hud_loading_panels.cpp
    src/ui/spectator_hud.cpp
    src/ui/hud_training.cpp
    src/ui/hud_training_popup.cpp
    src/ui/movie_players.cpp
    src/ui/movies.cpp
    src/ui/hud_pause.cpp
    src/ui/hud_shell.cpp
    src/ui/hud_unlocks.cpp
    src/rage/text/txt_font_tex.cpp
    src/rage/text/txt_string_table.cpp
    src/ui/localized_text.cpp
    src/ui/portraits.cpp
)

# Library code of the console, see docs/LIBRARY_CODE.md. What was decompiled of it is compiled like the rest, but only
# the files that the game needs get into the program: most of them work with structures in the layout of the console, and
# src/platform has a version of its own for the host. Hidden, so that the two do not count as duplicates.
set(LIBRARY_SOURCES
    src/xdk/xmv/cal_library_misc.cpp
    src/xdk/d3d/d3d_device_access.cpp
    src/xdk/xmv/cal_movie_player.cpp
    src/xdk/xmv/cal_movie_step.cpp
    src/xdk/xmv/cal_movie_threads.cpp
    src/xdk/xmv/cal_object.cpp
    src/xdk/xact/xact_bank.cpp
    src/xdk/xact/xact_cue.cpp
    src/xdk/xact/xact_engine_lists.cpp
    src/xdk/xact/xact_engine_api.cpp
    src/xdk/xact/xact_limits.cpp
    src/xdk/xact/xact_prepare.cpp
    src/xdk/xact/xact_selector.cpp
    src/xdk/xact/xact_settings_file.cpp
    src/xdk/xact/xact_sound.cpp
    src/xdk/xact/xact_transition.cpp
    src/xdk/xact/xact_wave.cpp
    src/xdk/d3d/d3d_state.cpp
    src/xdk/xact/xact_api.cpp
    src/xdk/xaudio/xaudio_api.cpp
    src/xdk/xhv/voice_chat.c
    src/xdk/x3daudio/x3daudio.cpp
    src/xdk/xact/xact_effect_parameter.cpp
    src/xdk/xact/xact_engine.cpp
    src/xdk/xact/xact_memory_wave_bank.cpp
    src/xdk/xact/xact_notifications.cpp
    src/xdk/xact/xact_parameter_event.cpp
    src/xdk/xact/xact_play_event.cpp
    src/xdk/xact/xact_rpc_curve.cpp
    src/xdk/xact/xact_settings.cpp
    src/xdk/xact/xact_sound_bank.cpp
    src/xdk/xact/xact_streaming_bank.cpp
    src/xdk/xact/xact_streaming_wave.cpp
    src/xdk/xact/xact_varied_play_event.cpp
    src/xdk/xact/xact_wave_events.cpp
    src/xdk/xact/xact_wave_instance.cpp
)
add_library(tt_library_code STATIC ${LIBRARY_SOURCES})
if(NOT MSVC)
    target_compile_options(tt_library_code PRIVATE -fvisibility=hidden)
endif()

# The client of the online service reads JSON with the library that the server has.
set_property(SOURCE
    src/xam/live/account_file.cpp
    src/xam/live/lists.cpp
    src/xam/live/service.cpp
    src/xam/live/sessions.cpp
    src/xam/live/settings.cpp
    src/xam/live/stats.cpp
    APPEND PROPERTY INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/tools/tt-server/third_party)

# The installer: reads the disc and makes everything that the game reads (docs/apple/INSTALLER.md). Portable; only the shaders
# and movies need the system, so it is used on Apple's systems for now.
set(TT_INSTALLER_SOURCES
    src/installer/asset_converter.cpp
    src/installer/asset_store.cpp
    src/installer/byte_source.cpp
    src/installer/class_tables.cpp
    src/installer/disc_image.cpp
    src/installer/game_source.cpp
    src/installer/installation.cpp
    src/installer/mods.cpp
    src/installer/resource_reader.cpp
    src/installer/resource_writer.cpp
    src/installer/rpf_archive.cpp
    src/installer/sha256.cpp
    src/installer/shader_translator.cpp
    src/installer/texture_tiles.cpp
    tools/XenosRecomp/XenosRecomp/shader_recompiler.cpp
)

# One implementation of each interface in include/platform; see include/platform/platform.h
if(APPLE)
    set(TT_APPLE_KIND macos)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(TT_APPLE_KIND ios)
        set(TT_WINDOW src/platform/apple/host_window_ios.mm)
        set(TT_INSTALLER_WINDOW src/platform/apple/installer_ios.mm)
        # There UIKit has the first thread and starts the game on another one.
        set_property(SOURCE src/rage/core/rage_core_utils.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=hostApp_RunGame)
    else()
        set(TT_WINDOW src/platform/apple/host_window_macos.mm src/platform/apple/pointer_rest.mm
            src/platform/apple/touch_surface.mm)
        set(TT_INSTALLER_WINDOW src/platform/apple/installer_macos.mm)
    endif()
    list(APPEND SOURCES
        src/platform/apple/achievement_list.cpp
        src/platform/apple/achievement_queue.cpp
        src/platform/apple/block_pictures.cpp
        src/platform/apple/controls_page.cpp
        src/platform/apple/device_shaders.mm
        src/platform/apple/flick_detector.cpp
        src/platform/apple/graphics_page.cpp
        src/platform/apple/graphics_settings.mm
        src/platform/apple/host_achievements.mm
        src/platform/apple/host_files.mm
        src/platform/apple/host_latency.cpp
        src/platform/apple/host_lights.cpp
        src/platform/apple/host_scene.cpp
        src/platform/apple/host_shadows.cpp
        src/platform/apple/host_surroundings.cpp
        ${TT_WINDOW}
        src/platform/apple/metal_effects.mm
        src/platform/apple/metal_pipelines.mm
        src/platform/apple/metal_presenter.mm
        src/platform/apple/metal_renderer.mm
        src/platform/apple/metal_textures.mm
        src/platform/apple/host_audio.mm
        src/platform/apple/host_http.mm
        src/platform/apple/host_input.mm
        src/platform/apple/host_microphone.mm
        src/platform/apple/host_movies.mm
        src/platform/apple/host_screens.mm
        src/platform/apple/install_setup.mm
        src/platform/apple/installer_art.mm
        src/platform/apple/installer_sounds.mm
        src/platform/apple/installer_view.mm
        ${TT_INSTALLER_WINDOW}
        src/platform/apple/motion_controls.cpp
        src/platform/apple/motion_reader.mm
        src/platform/apple/movie_converter.mm
        src/platform/apple/touch_controls.mm
        src/platform/apple/touch_input.mm
        src/platform/apple/touch_menus.mm
        ${TT_INSTALLER_SOURCES}
    )
    set(TT_OBJCXX_SOURCES ${SOURCES})
    list(FILTER TT_OBJCXX_SOURCES INCLUDE REGEX "\\.mm$")
    set_source_files_properties(${TT_OBJCXX_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")

    # The renderer's own shaders, as a list of bytes for metal_pipelines.mm. Those of the game: tools/assets/shader_library.py
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(TT_METAL_SDK iphoneos)
        set(TT_METAL_TARGET air64-apple-ios17.0)
    else()
        set(TT_METAL_SDK macosx)
        set(TT_METAL_TARGET air64-apple-macos14.0)
    endif()
    set(TT_HOST_SHADERS ${CMAKE_BINARY_DIR}/generated/host_shaders)
    set(TT_HOST_SHADER_SOURCES
        ${CMAKE_SOURCE_DIR}/src/platform/apple/host_shaders.metal
        ${CMAKE_SOURCE_DIR}/src/platform/apple/interpolate_shaders.metal
        ${CMAKE_SOURCE_DIR}/src/platform/apple/liberty_effects.metal
        ${CMAKE_SOURCE_DIR}/src/platform/apple/scene_shaders.metal
        ${CMAKE_SOURCE_DIR}/src/platform/apple/smaa_shaders.metal)
    add_custom_command(OUTPUT ${TT_HOST_SHADERS}.inc
        COMMAND xcrun -sdk ${TT_METAL_SDK} metal -target ${TT_METAL_TARGET}
                -o ${TT_HOST_SHADERS}.metallib ${TT_HOST_SHADER_SOURCES}
        COMMAND xxd -i < ${TT_HOST_SHADERS}.metallib > ${TT_HOST_SHADERS}.inc
        DEPENDS ${TT_HOST_SHADER_SOURCES} src/platform/apple/host_shader_types.h)
    set_source_files_properties(src/platform/apple/metal_pipelines.mm PROPERTIES
        INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR}/generated OBJECT_DEPENDS ${TT_HOST_SHADERS}.inc)

    # The fonts of the installer's screens.
    set(TT_FONTS ${CMAKE_BINARY_DIR}/generated/font_squada_one.inc ${CMAKE_BINARY_DIR}/generated/font_urbanist.inc)
    add_custom_command(OUTPUT ${TT_FONTS}
        COMMAND xxd -i < SquadaOne-Regular.ttf > ${CMAKE_BINARY_DIR}/generated/font_squada_one.inc
        COMMAND xxd -i < Urbanist.ttf > ${CMAKE_BINARY_DIR}/generated/font_urbanist.inc
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/src/platform/apple/fonts
        DEPENDS src/platform/apple/fonts/SquadaOne-Regular.ttf src/platform/apple/fonts/Urbanist.ttf)
    set_source_files_properties(src/platform/apple/installer_art.mm PROPERTIES
        INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR}/generated OBJECT_DEPENDS "${TT_FONTS}")
else()
    list(APPEND SOURCES
        src/platform/desktop/host_achievements.c
        src/platform/desktop/app_files.cpp
        src/platform/desktop/host_audio_sdl.c
        src/platform/desktop/host_files.c
        src/platform/desktop/host_http.c
        src/platform/desktop/host_input_sdl.cpp
        src/platform/desktop/host_installer.c
        src/platform/desktop/host_microphone_sdl.c
        src/platform/desktop/host_movies.cpp
        src/platform/desktop/host_screens.c
        src/platform/desktop/host_window.cpp
        src/platform/opengl/gl_renderer.cpp
        src/platform/opengl/gl_textures.cpp
        src/platform/opengl/glsl_translator.cpp
        tools/XenosRecomp/XenosRecomp/shader_recompiler.cpp
    )
endif()

if(APPLE)
    set(TT_LAYOUT_KIND ${TT_APPLE_KIND})
else()
    set(TT_LAYOUT_KIND linux)
endif()
# The digests of the class layouts in this program, for the loader of the converted files (tools/assets).
set(TT_LAYOUTS ${CMAKE_BINARY_DIR}/generated/resource_layouts.inc)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/generated)
find_program(TT_PYTHON python3)
execute_process(COMMAND ${TT_PYTHON} -c "import elftools" RESULT_VARIABLE TT_NO_ELFTOOLS ERROR_QUIET)
# The same for the installer: the layouts of the classes on the disc and here, and what is done with each member.
set(TT_TABLES ${CMAKE_BINARY_DIR}/generated/class_tables.inc)
if(TT_NO_ELFTOOLS)
    message(FATAL_ERROR "The installer needs the layouts of the classes: python3 -m pip install pyelftools")
endif()
add_custom_command(OUTPUT ${TT_LAYOUTS}
    COMMAND ${TT_PYTHON} -m tools.assets.layout --table ${TT_LAYOUT_KIND} ${TT_LAYOUTS}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    DEPENDS tools/assets/types.cpp tools/assets/layout.py
    DEPFILE ${TT_LAYOUTS}.d)
add_custom_command(OUTPUT ${TT_TABLES}
    COMMAND ${TT_PYTHON} -B -m tools.assets.export_tables ${TT_LAYOUT_KIND} ${TT_TABLES}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    DEPENDS ${TT_LAYOUTS} tools/assets/export_tables.py tools/assets/rules.py tools/assets/convert.py)
set_source_files_properties(src/installer/class_tables.cpp PROPERTIES
    INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR}/generated OBJECT_DEPENDS ${TT_TABLES})

# The translator of the game's shaders, with the texts that it puts in front of them.
set(TT_SHADER_TEXTS ${CMAKE_BINARY_DIR}/generated/shader_common.inc ${CMAKE_BINARY_DIR}/generated/liberty_shadows.inc)
add_custom_command(OUTPUT ${TT_SHADER_TEXTS}
    COMMAND xxd -i < tools/XenosRecomp/XenosRecomp/shader_common.h > ${CMAKE_BINARY_DIR}/generated/shader_common.inc
    COMMAND xxd -i < tools/assets/liberty_shadows.metal > ${CMAKE_BINARY_DIR}/generated/liberty_shadows.inc
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    DEPENDS tools/XenosRecomp/XenosRecomp/shader_common.h tools/assets/liberty_shadows.metal)
set(TT_TRANSLATOR ${CMAKE_SOURCE_DIR}/tools/XenosRecomp/XenosRecomp)
set_source_files_properties(src/installer/shader_translator.cpp src/platform/opengl/glsl_translator.cpp
    tools/XenosRecomp/XenosRecomp/shader_recompiler.cpp PROPERTIES
    COMPILE_OPTIONS "-std=c++20;-include;${TT_TRANSLATOR}/pch.h;-fms-extensions;-Wno-switch;-Wno-unused-variable;-Wno-null-arithmetic"
    COMPILE_DEFINITIONS "NDEBUG;XENOS_RECOMP_LIBRARY"
    INCLUDE_DIRECTORIES "${CMAKE_BINARY_DIR}/generated;${TT_TRANSLATOR}"
    OBJECT_DEPENDS "${TT_SHADER_TEXTS}")
set_source_files_properties(src/platform/host_assets.cpp PROPERTIES
    INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR}/generated OBJECT_DEPENDS ${TT_LAYOUTS})

# The game's own code is built with -O2 in a release. The console's compiler joined a * b + c into one operation that rounds
# once. At -O3 clang joins fewer places than it did, at -O2 nearly the same ones: 12 in the original of the shelving filter
# (0x821AE630), 11 at -O2, 4 at -O3. So the last bits are nearer to the original. Measured in the menu and the ball test it is
# no slower; a match is not measured yet.
if(NOT MSVC)
    set(TT_GAME_CODE ${SOURCES} ${LIBRARY_SOURCES})
    list(FILTER TT_GAME_CODE INCLUDE REGEX "^src/(game|physics|rage/math|anim)/")
    if(CMAKE_GENERATOR STREQUAL "Xcode")
        # It has no options for one file and one configuration, so a debug build gets it as well.
        set_property(SOURCE ${TT_GAME_CODE} APPEND PROPERTY COMPILE_OPTIONS "-O2")
    else()
        set_property(SOURCE ${TT_GAME_CODE} APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-O2>")
    endif()
endif()

# Create executable
add_executable(${PROJECT_NAME} ${SOURCES})
target_link_libraries(${PROJECT_NAME} tt_library_code)

# Link libraries
target_link_libraries(${PROJECT_NAME}
    ${SDL2_LIBRARIES}
    ZLIB::ZLIB
    pthread  # For POSIX threads on Linux/macOS
)
if(NOT APPLE)
    target_link_libraries(${PROJECT_NAME} ${OPENGL_LIBRARIES} GLEW::GLEW)
    # Requests to the online service. Without it the game runs, and only the local network works.
    find_package(CURL)
    if(CURL_FOUND)
        set_source_files_properties(src/platform/desktop/host_http.c PROPERTIES COMPILE_DEFINITIONS TT_HAS_LIBCURL=1)
        target_link_libraries(${PROJECT_NAME} CURL::libcurl)
    else()
        message(WARNING "libcurl was not found: the game cannot sign in to a server")
    endif()
endif()

# FFmpeg: libavcodec decodes XMA, the format of most sounds, and with libavformat the installer reads the movies of the disc.
# tools/assets/ffmpeg/build.sh makes a small one that goes into the program; without it the Mac takes the one of the system.
set(TT_FFMPEG ${CMAKE_SOURCE_DIR}/build_ffmpeg/${TT_APPLE_KIND} CACHE PATH "Folder that tools/assets/ffmpeg/build.sh has made")
if(APPLE AND EXISTS ${TT_FFMPEG}/lib/libavformat.a)
    set(TT_HAS_FFMPEG ON)
    set_property(SOURCE src/platform/host_xma.c src/platform/apple/movie_converter.mm
        APPEND PROPERTY INCLUDE_DIRECTORIES ${TT_FFMPEG}/include)
    target_link_libraries(${PROJECT_NAME} ${TT_FFMPEG}/lib/libavformat.a ${TT_FFMPEG}/lib/libavcodec.a ${TT_FFMPEG}/lib/libavutil.a)
elseif(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
        pkg_check_modules(AVCODEC IMPORTED_TARGET libavformat libavcodec libavutil)
    endif()
    if(AVCODEC_FOUND)
        set(TT_HAS_FFMPEG ON)
        target_link_libraries(${PROJECT_NAME} PkgConfig::AVCODEC)
    endif()
endif()
if(TT_HAS_FFMPEG)
    set_property(SOURCE src/platform/host_xma.c APPEND PROPERTY COMPILE_DEFINITIONS TT_HAS_LIBAVCODEC=1)
    set_property(SOURCE src/platform/apple/movie_converter.mm src/platform/desktop/host_movies.cpp
        APPEND PROPERTY COMPILE_DEFINITIONS TT_HAS_LIBAVFORMAT=1)
else()
    message(WARNING "FFmpeg was not found: the sounds in XMA will be silent, and the installer cannot convert movies. "
                    "Run tools/assets/ffmpeg/build.sh")
endif()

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
    # Apple systems
    find_library(METAL_LIBRARY Metal REQUIRED)
    find_library(QUARTZCORE_LIBRARY QuartzCore REQUIRED)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        find_library(UIKIT_LIBRARY UIKit REQUIRED)
        find_library(FOUNDATION_LIBRARY Foundation REQUIRED)
        find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)
        find_library(COREGRAPHICS_LIBRARY CoreGraphics REQUIRED)
        find_library(CORETEXT_LIBRARY CoreText REQUIRED)
        set(TT_SYSTEM_LIBRARIES ${UIKIT_LIBRARY} ${FOUNDATION_LIBRARY} ${COREFOUNDATION_LIBRARY}
            ${COREGRAPHICS_LIBRARY} ${CORETEXT_LIBRARY})
    else()
        find_library(COCOA_LIBRARY Cocoa REQUIRED)
        find_library(IOKIT_LIBRARY IOKit REQUIRED)
        set(TT_SYSTEM_LIBRARIES ${COCOA_LIBRARY} ${IOKIT_LIBRARY})
    endif()
    find_library(COREVIDEO_LIBRARY CoreVideo REQUIRED)
    find_library(AVFAUDIO_LIBRARY AVFAudio REQUIRED)
    find_library(AVFOUNDATION_LIBRARY AVFoundation REQUIRED)
    find_library(AUDIOTOOLBOX_LIBRARY AudioToolbox REQUIRED)
    find_library(COREMEDIA_LIBRARY CoreMedia REQUIRED)
    find_library(COREHAPTICS_LIBRARY CoreHaptics REQUIRED)
    find_library(GAMECONTROLLER_LIBRARY GameController REQUIRED)
    find_library(GAMEKIT_LIBRARY GameKit REQUIRED)
    find_library(SECURITY_LIBRARY Security REQUIRED)
    find_library(UNIFORMTYPES_LIBRARY UniformTypeIdentifiers REQUIRED)
    find_library(VIDEOTOOLBOX_LIBRARY VideoToolbox REQUIRED)
    target_link_libraries(${PROJECT_NAME}
        ${METAL_LIBRARY}
        ${QUARTZCORE_LIBRARY}
        ${TT_SYSTEM_LIBRARIES}
        ${COREVIDEO_LIBRARY}
        ${AVFAUDIO_LIBRARY}
        ${AVFOUNDATION_LIBRARY}
        ${AUDIOTOOLBOX_LIBRARY}
        ${COREMEDIA_LIBRARY}
        ${COREHAPTICS_LIBRARY}
        ${GAMECONTROLLER_LIBRARY}
        ${GAMEKIT_LIBRARY}
        ${SECURITY_LIBRARY}
        ${UNIFORMTYPES_LIBRARY}
        ${VIDEOTOOLBOX_LIBRARY}
    )
    # Older systems lack a part of it; see metal_effects.mm.
    find_library(METALFX_LIBRARY MetalFX)
    if(METALFX_LIBRARY)
        target_link_libraries(${PROJECT_NAME} "-weak_framework MetalFX")
    endif()
elseif(UNIX)
    # Linux-specific libraries
    target_link_libraries(${PROJECT_NAME}
        GL
        dl
        X11
    )
endif()

# An app for Apple's systems. Game Center needs one that is signed by a team of the Apple Developer Program: then give
# TT_APPLE_TEAM_ID and TT_APPLE_BUNDLE_ID and use the generator Xcode, which gets the profile. Without a team the
# entitlement is left out, because macOS does not start a program that claims it without a profile. See docs/PLATFORMS.md.
if(APPLE)
    set(TT_APPLE_TEAM_ID "" CACHE STRING "Team of the Apple Developer Program that signs the app")
    set(TT_APPLE_BUNDLE_ID "local.table-tennis" CACHE STRING "Bundle identifier of the app")

    # The achievements in Game Center are called after the app, see docs/ACHIEVEMENTS.md. The test needs neither.
    string(REPLACE "-" "_" TT_ACHIEVEMENT_PREFIX "${TT_APPLE_BUNDLE_ID}.")
    set_source_files_properties(src/platform/apple/achievement_list.cpp PROPERTIES
        COMPILE_DEFINITIONS TT_ACHIEVEMENT_PREFIX="${TT_ACHIEVEMENT_PREFIX}")
    add_executable(test_achievements EXCLUDE_FROM_ALL tools/achievements/test_achievement_queue.cpp
        src/platform/apple/achievement_list.cpp src/platform/apple/achievement_queue.cpp)

    set(TT_IS_APP OFF)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS" OR TT_APPLE_TEAM_ID)
        set(TT_IS_APP ON)
    endif()
    option(TT_APPLE_BUNDLE "Make an app instead of a single program" ${TT_IS_APP})
    if(TT_APPLE_BUNDLE)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            MACOSX_BUNDLE ON
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/src/platform/apple/Info-${TT_APPLE_KIND}.plist.in
            MACOSX_BUNDLE_GUI_IDENTIFIER "${TT_APPLE_BUNDLE_ID}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${TT_APPLE_BUNDLE_ID}"
        )
        if(TT_APPLE_TEAM_ID)
            if(NOT CMAKE_GENERATOR STREQUAL "Xcode")
                message(FATAL_ERROR "TT_APPLE_TEAM_ID needs the generator Xcode: cmake -G Xcode ...")
            endif()
            set_target_properties(${PROJECT_NAME} PROPERTIES
                XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${TT_APPLE_TEAM_ID}"
                XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
                XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS
                    ${CMAKE_SOURCE_DIR}/src/platform/apple/game_center_${TT_APPLE_KIND}.entitlements
            )
        endif()
    endif()
endif()

# Converts the archives of the disc where there is no installer with a window
if(NOT APPLE)
    find_package(Threads REQUIRED)
    add_executable(convert_archives EXCLUDE_FROM_ALL tools/assets/convert_archives.cpp ${TT_INSTALLER_SOURCES})
    target_link_libraries(convert_archives PRIVATE ZLIB::ZLIB Threads::Threads)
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
    BUNDLE DESTINATION .
)

# Print configuration info
message(STATUS "Rockstar Presents Table Tennis - Cross-Platform Rewrite")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
if(APPLE)
    message(STATUS "Renderer: Metal")
else()
    message(STATUS "SDL2 version: ${SDL2_VERSION}")
    message(STATUS "OpenGL found: ${OPENGL_FOUND}")
    message(STATUS "GLEW found: ${GLEW_FOUND}")
endif()

# The log of the original is an empty function. Only this file knows about the option.
option(TT_DEBUG_LOG "Print what the game passes to rage_DebugLog" OFF)
if(TT_DEBUG_LOG)
    set_property(SOURCE src/rage/core/rage_core_utils.cpp APPEND PROPERTY COMPILE_DEFINITIONS TT_DEBUG_LOG)
endif()

# Optional focused regressions; also configurable directly from tools/tests. That folder is not in the public repository.
if(EXISTS ${CMAKE_SOURCE_DIR}/tools/tests/CMakeLists.txt)
    option(TT_BUILD_NATIVE_TESTS "Build the isolated native render regression tests" OFF)
    if(TT_BUILD_NATIVE_TESTS)
        enable_testing()
        add_subdirectory(tools/tests)
    endif()
endif()

# A console without a game, for tools/tt-server/tests/client_test.py. The linker takes only what src/xam needs of the game.
if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    add_library(tt_game_objects STATIC EXCLUDE_FROM_ALL $<TARGET_OBJECTS:${PROJECT_NAME}>)
    set_target_properties(tt_game_objects PROPERTIES LINKER_LANGUAGE CXX)
    add_executable(client_console EXCLUDE_FROM_ALL tools/tt-server/tests/client_console.cpp)
    target_include_directories(client_console PRIVATE tools/tt-server/third_party)
    get_target_property(TT_GAME_LIBRARIES ${PROJECT_NAME} LINK_LIBRARIES)
    target_link_libraries(client_console PRIVATE tt_game_objects ${TT_GAME_LIBRARIES} "-Wl,-e,_RunConsole")

    # The installer without a window.
    add_executable(install_game EXCLUDE_FROM_ALL tools/assets/install_game.mm ${TT_INSTALLER_SOURCES}
        src/platform/apple/device_shaders.mm src/platform/apple/host_files.mm src/platform/apple/install_setup.mm
        src/platform/apple/movie_converter.mm)
    target_link_libraries(install_game PRIVATE ${TT_GAME_LIBRARIES})
endif()
