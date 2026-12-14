set(MHP3RD_PROFILE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

option(MHP3RD_UI_ZH_CN "Include the Simplified Chinese host interface catalog" ON)
set(MHP3RD_CHEATS ON)
add_library(mhp3rd_ui_localization STATIC host/ui/localization.cpp)
target_include_directories(mhp3rd_ui_localization PUBLIC "${MHP3RD_PROFILE_DIR}/host")
if(MHP3RD_UI_ZH_CN)
    target_compile_definitions(mhp3rd_ui_localization PUBLIC MHP3RD_UI_ZH_CN=1)
endif()
if(MSVC)
    target_compile_options(mhp3rd_ui_localization PRIVATE /utf-8)
endif()

# The AOT corpus is derived from the user's executable and is not committed.
if(PSPRECOMP_COVERAGE)
    # Public coverage never compiles the user's game-derived corpus.
    set(MHP3RD_GENERATED)
else()
    file(GLOB MHP3RD_GENERATED CONFIGURE_DEPENDS "${MHP3RD_PROFILE_DIR}/generated/*.cpp")
endif()

if(PSPRECOMP_BUILD_TESTS AND PSPRECOMP_BUILD_PROFILE_TESTS)
    add_executable(mhp2g_qol_tests tests/qol_tests.cpp
        host/game/guest_ram.cpp host/game/monster_state.cpp host/game/control_context.cpp
        host/camera/free_camera.cpp host/camera/lock_on.cpp
        host/gpu/frame_interpolation.cpp host/gpu/game_hud.cpp host/gpu/hud_layout.cpp
        host/cheats/cwcheat.cpp host/cheats/code_patches.cpp
        host/input/bindings.cpp host/input/chords.cpp host/input/presets.cpp
        host/input/adaptive_attack.cpp host/input/touch_adaptive.cpp host/input/touch_action.cpp
        host/input/touch_geometry.cpp host/input/touch_controls.cpp host/platform/utf8_path.cpp)
    target_include_directories(mhp2g_qol_tests PRIVATE "${MHP3RD_PROFILE_DIR}/host")
    target_link_libraries(mhp2g_qol_tests PRIVATE psprecomp_core)
    if(MSVC)
        target_compile_options(mhp2g_qol_tests PRIVATE /utf-8)
    endif()
    add_test(NAME mhp2g_qol_tests COMMAND mhp2g_qol_tests)
endif()

if(MHP3RD_GENERATED)
    list(LENGTH MHP3RD_GENERATED MHP3RD_GENERATED_COUNT)
    message(STATUS "mhp2g: ${MHP3RD_GENERATED_COUNT} generated AOT units")
    if(MSVC)
        if(PSPRECOMP_GENERATED_OPT_LEVEL STREQUAL "0")
            set(MHP3RD_GENERATED_OPTIONS "/Od;/bigobj")
        else()
            set(MHP3RD_GENERATED_OPTIONS "/O${PSPRECOMP_GENERATED_OPT_LEVEL};/Ob0;/bigobj")
        endif()
    else()
        set(MHP3RD_GENERATED_OPTIONS "-O${PSPRECOMP_GENERATED_OPT_LEVEL};-g0")
    endif()
    set_source_files_properties(${MHP3RD_GENERATED} PROPERTIES COMPILE_OPTIONS "${MHP3RD_GENERATED_OPTIONS}")

elseif(TARGET mhp2g_qol_tests AND NOT MHP3RD_ANDROID_APP)
    message(STATUS "mhp2g: no generated AOT units, configuring tests only")
    return()
else()
    message(FATAL_ERROR "Generate the P2G executable first (build.ps1)")
endif()

# Renderer: SDL3 for the window and Vulkan for drawing. Both are optional so the
# profile still builds headless on a machine without them.
option(MHP3RD_RENDERER "Build the Vulkan renderer" ON)
set(MHP3RD_RENDERER_SOURCES)
if(MHP3RD_RENDERER)
    find_package(SDL3 QUIET)
    find_package(Vulkan QUIET)
    find_program(MHP3RD_GLSLANG NAMES glslangValidator glslang)
    if(SDL3_FOUND AND Vulkan_FOUND AND MHP3RD_GLSLANG)
        set(MHP3RD_SHADER_INC "${CMAKE_CURRENT_BINARY_DIR}/generated_shaders/ge_shaders.inc")
        set(MHP3RD_SHADERS
            "kGeVertexShader=${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.vert"
            "kGeRawVertexShader=GE_RAW_VERTICES@${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.vert"
            "kGeCheckVertexShader=GE_RAW_VERTICES,GE_CHECK_DECODE@${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.vert"
            "kGeFragmentShader=${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.frag"
            "kGeFragmentShaderPlain=GE_NO_SPECIALIZATION@${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.frag"
            "kGeFragmentShaderPlainAlphaFree=GE_NO_SPECIALIZATION,GE_NO_ALPHA_TEST@${MHP3RD_PROFILE_DIR}/host/gpu/shaders/ge.frag")
        if(ANDROID)
            # Pre-rotation of the finished frame for a display turned sideways.
            list(APPEND MHP3RD_SHADERS
                "kRotateVertexShader=${MHP3RD_PROFILE_DIR}/host/gpu/shaders/rotate.vert"
                "kRotateFragmentShader=${MHP3RD_PROFILE_DIR}/host/gpu/shaders/rotate.frag")
        endif()
        set(MHP3RD_SHADER_SOURCES ${MHP3RD_SHADERS})
        list(TRANSFORM MHP3RD_SHADER_SOURCES REPLACE "^[A-Za-z]+=([A-Z_,]+@)?" "")
        list(REMOVE_DUPLICATES MHP3RD_SHADER_SOURCES)
        add_custom_command(
            OUTPUT "${MHP3RD_SHADER_INC}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated_shaders"
            COMMAND python3 "${MHP3RD_PROFILE_DIR}/tools/embed_shaders.py" "${MHP3RD_GLSLANG}" "${MHP3RD_SHADER_INC}"
                    ${MHP3RD_SHADERS}
            DEPENDS ${MHP3RD_SHADER_SOURCES}
                    "${MHP3RD_PROFILE_DIR}/tools/embed_shaders.py"
            COMMENT "Compiling GE shaders to SPIR-V")
        add_custom_target(mhp3rd_shaders DEPENDS "${MHP3RD_SHADER_INC}")
        # Dear ImGui (third_party/imgui, unmodified) draws the port's own
        # interface over the game.
        set(MHP3RD_RENDERER_SOURCES
            host/gpu/descriptor_pools.cpp
            host/gpu/device_report.cpp
            host/gpu/frame_pacing.cpp
            host/gpu/replacement_textures.cpp
            host/gpu/mmpx.cpp
            host/gpu/ui_textures.cpp
            host/gpu/vulkan_renderer.cpp
            host/input/gamepad_devices.cpp
            host/ui/bindings_editor.cpp
            host/ui/controllers_screen.cpp
            host/ui/file_browser.cpp
            host/ui/font_menu.cpp
            host/ui/input_script.cpp
            host/ui/layer.cpp
            host/ui/menu_fonts.cpp
            host/ui/menu.cpp
            host/ui/combat_overlay.cpp
            host/ui/save_screen.cpp
            host/ui/setup_screens.cpp
            host/ui/text_input.cpp
            host/ui/touch_editor.cpp
            host/ui/hud_editor.cpp
            host/ui/touch_overlay.cpp
            host/ui/touch_adaptive.cpp
            host/ui/texture_pack_screen.cpp
            host/ui/widgets.cpp
            third_party/imgui/imgui.cpp
            third_party/imgui/imgui_draw.cpp
            third_party/imgui/imgui_tables.cpp
            third_party/imgui/imgui_widgets.cpp
            third_party/imgui/backends/imgui_impl_sdl3.cpp
            third_party/imgui/backends/imgui_impl_vulkan.cpp)
        message(STATUS "mhp2g: Vulkan renderer enabled")
    else()
        message(FATAL_ERROR "The P2G launcher needs SDL3, Vulkan and glslang")
    endif()
endif()

# The build the in-game menu shows: `git describe` of the checkout, refreshed
# on every build but rewritten only when it changes, so only the menu
# recompiles after a commit.
set(MHP3RD_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated_version/yakumo_version.hpp")
add_custom_target(mhp3rd_version
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -DOUTPUT=${MHP3RD_VERSION_HEADER}
            -P "${MHP3RD_PROFILE_DIR}/tools/write_version.cmake"
    BYPRODUCTS "${MHP3RD_VERSION_HEADER}"
    COMMENT "Checking the build version")

# FFmpeg decodes the game's music and its movies; by default it is built with
# the project (see cmake/FFmpeg.cmake).
include("${MHP3RD_PROFILE_DIR}/cmake/FFmpeg.cmake")

# GE parsing, texture decoding and the audio mixer are backend independent and
# always built; only the device the sink opens depends on SDL.
set(MHP3RD_HOST_SOURCES
    host/app_paths.cpp
    host/audio/atrac_decoder.cpp
    host/movie/avc_decoder.cpp
    host/movie/psmf_demuxer.cpp
    host/audio/audio_sink.cpp
    host/audio/sas_core.cpp
    host/camera_probe.cpp
    host/camera/lock_on.cpp
    host/camera/free_camera.cpp
    host/gpu/game_hud.cpp
    host/gpu/hud_layout.cpp
    host/gpu/frame_interpolation.cpp
    host/gpu/ge_state.cpp
    host/gpu/texture_decode.cpp
    host/input/bindings.cpp
    host/input/chords.cpp
    host/input/presets.cpp
    host/input/gamepad_mapping.cpp
    host/input/adaptive_attack.cpp
    host/input/touch_adaptive.cpp
    host/input/touch_geometry.cpp host/input/touch_action.cpp
    host/input/touch_controls.cpp
    host/input/touch_swipe_navigation.cpp
    host/gpu/texture_pack.cpp
    host/gpu/texture_pack_import.cpp
    host/gpu/screenshot.cpp
    host/perf/frame_stats.cpp
    host/perf/perf_overlay.cpp
    host/platform/utf8_path.cpp
    host/mhp3rd_profile.cpp
    host/kernel/kernel.cpp
    host/kernel/load_trace.cpp
    host/kernel/fast_loading.cpp
    host/kernel/fast_forward.cpp
    host/kernel/fast_forward_switch.cpp
    host/kernel/load_detector.cpp
    host/kernel/iso_image.cpp
    host/hle/hle_common.cpp
    host/hle/hle_threadman.cpp
    host/hle/hle_sysmem.cpp
    host/hle/hle_io.cpp
    host/hle/hle_system.cpp
    host/hle/hle_media.cpp
    host/audio/guest_pcm.cpp
    host/hle/hle_atrac.cpp
    host/hle/hle_mpeg.cpp
    host/fonts/game_font.cpp
    host/hle/hle_font.cpp
    host/hle/hle_utility.cpp
    host/hle/hle_savedata.cpp
    host/hle/hle_adhoc.cpp
    host/adhoc/client.cpp
    host/adhoc/discovery.cpp
    host/adhoc/host.cpp
    host/adhoc/server.cpp
    host/save_data/aes128.cpp
    host/save_data/param_sfo.cpp
    host/save_data/savedata_crypto.cpp
    host/save_data/savedata_store.cpp
    host/save_data/save_transfer.cpp
    host/install/front_end.cpp
    host/install/installer.cpp
    host/install/installer_dialogs.cpp
    host/install/user_data.cpp
    host/settings/settings.cpp
    host/text/language.cpp
    host/game/monster_state.cpp
    host/game/guest_ram.cpp
    host/game/game_data.cpp
    host/game/equipment_models.cpp
    host/game/weapon_state.cpp
    host/game/control_context.cpp
    host/game/layered_armor.cpp
    host/game/layered_armor_hook.cpp
    third_party/tiny_aes/aes.c
)
if(MHP3RD_CHEATS)
    list(APPEND MHP3RD_HOST_SOURCES
        host/cheats/module.cpp host/cheats/cwcheat.cpp host/cheats/code_patches.cpp)
    if(MHP3RD_RENDERER)
        list(APPEND MHP3RD_RENDERER_SOURCES host/ui/cheats_screen.cpp)
    endif()
endif()
# tiny-AES-c is C; the project only enables C++, which compiles it unchanged.
set_source_files_properties(third_party/tiny_aes/aes.c PROPERTIES LANGUAGE CXX)

# The recompiled game code gets a target of its own. It needs only the
# psprecomp headers, so definitions and include paths the host adds to
# Yakumo (a renderer switch, a new library's headers) do not change its
# compile commands and rebuild all of it. Its objects still link straight into
# the executable, which exports their symbols to the overlay libraries.
add_library(mhp3rd_generated OBJECT ${MHP3RD_GENERATED})
target_include_directories(mhp3rd_generated PRIVATE
    "${PROJECT_SOURCE_DIR}/include"
    "${MHP3RD_PROFILE_DIR}/generated")
set_target_properties(mhp3rd_generated PROPERTIES JOB_POOL_COMPILE psprecomp_generated)

# An Android app is a shared library, libp2g.so, that SDL's Java activity
# loads and calls; the command-line executable still builds for Android without
# this and runs from adb shell.
option(MHP3RD_ANDROID_APP "Build the Android app's libp2g.so instead of an executable" OFF)
if(MHP3RD_ANDROID_APP AND NOT (ANDROID AND MHP3RD_RENDERER))
    message(FATAL_ERROR "MHP3RD_ANDROID_APP needs the Android NDK toolchain and the renderer (SDL3 and Vulkan)")
endif()
set(MHP3RD_PROGRAM_SOURCES
    host/main.cpp
    ${MHP3RD_HOST_SOURCES}
    ${MHP3RD_RENDERER_SOURCES}
    $<TARGET_OBJECTS:mhp3rd_generated>)
if(MHP3RD_ANDROID_APP)
    add_library(Yakumo SHARED ${MHP3RD_PROGRAM_SOURCES} host/platform/android_app.cpp
        host/platform/android_jni.cpp host/platform/android_documents.cpp host/platform/android_performance.cpp
        host/platform/android_fatal.cpp)
    target_sources(Yakumo PRIVATE host/platform/android_display.cpp)
    target_compile_definitions(Yakumo PRIVATE MHP3RD_ANDROID_APP=1)
    option(MHP2G_PHONE_IME "Offer the Android input method for text entry" ON)
    if(MHP2G_PHONE_IME)
        target_compile_definitions(Yakumo PRIVATE MHP_PHONE_IME=1)
    endif()
    set_target_properties(Yakumo PROPERTIES
        OUTPUT_NAME p2g
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
else()
    add_executable(Yakumo ${MHP3RD_PROGRAM_SOURCES})
    set_target_properties(Yakumo PROPERTIES OUTPUT_NAME MHP2G-Relink)
endif()
target_compile_definitions(Yakumo PRIVATE $<$<BOOL:${MHP3RD_CHEATS}>:MHP3RD_CHEATS=1>)
if(WIN32)
    set(MHP3RD_WINDOWS_ICON "${MHP3RD_PROFILE_DIR}/packaging/windows/emblem.ico")
    configure_file(packaging/windows/Yakumo.rc.in Yakumo.rc @ONLY)
    target_sources(Yakumo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/Yakumo.rc")
endif()
if(MHP3RD_RENDERER)
    add_dependencies(Yakumo mhp3rd_shaders mhp3rd_version)
    target_link_libraries(Yakumo PRIVATE mhp3rd_ui_localization)
    # The sink opens its own SDL audio subsystem, so it only needs SDL to exist.
    target_compile_definitions(Yakumo PRIVATE MHP3RD_HAS_RENDERER=1 MHP3RD_HAS_SDL_AUDIO=1 MHP3RD_HAS_SDL=1)
    target_include_directories(Yakumo PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/generated_shaders"
        "${CMAKE_CURRENT_BINARY_DIR}/generated_version"
        "${MHP3RD_PROFILE_DIR}/third_party/imgui")
    target_link_libraries(Yakumo PRIVATE SDL3::SDL3 Vulkan::Vulkan)
endif()
# The host only: the generated code never sees FFmpeg.
mhp3rd_use_ffmpeg(Yakumo)
target_include_directories(Yakumo PRIVATE
    "${MHP3RD_PROFILE_DIR}/host"
    "${MHP3RD_PROFILE_DIR}/third_party"
    "${MHP3RD_PROFILE_DIR}/generated")
target_link_libraries(Yakumo PRIVATE psprecomp_core ${CMAKE_DL_LIBS})
if(WIN32)
    # The ad hoc client's and server's sockets, and the list of interfaces;
    # CommandLineToArgvW for the arguments as UTF-8.
    target_link_libraries(Yakumo PRIVATE ws2_32 iphlpapi shell32)
endif()
find_package(Threads REQUIRED)
target_link_libraries(Yakumo PRIVATE Threads::Threads)
# The NID table is compiled in, so the program reads nothing from the checkout
# it was built in.
set(MHP3RD_NIDS_CSV "${PROJECT_SOURCE_DIR}/configs/nids.csv")
set(MHP3RD_NIDS_INC "${CMAKE_CURRENT_BINARY_DIR}/generated_nids/nid_table.inc")
add_custom_command(
    OUTPUT "${MHP3RD_NIDS_INC}"
    COMMAND ${CMAKE_COMMAND} -DINPUT=${MHP3RD_NIDS_CSV} -DOUTPUT=${MHP3RD_NIDS_INC}
            -P "${MHP3RD_PROFILE_DIR}/tools/embed_nids.cmake"
    DEPENDS "${MHP3RD_NIDS_CSV}" "${MHP3RD_PROFILE_DIR}/tools/embed_nids.cmake"
    COMMENT "Embedding the NID table")
target_sources(Yakumo PRIVATE "${MHP3RD_NIDS_INC}")
target_include_directories(Yakumo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated_nids")

# A release build runs from wherever it is unpacked: it has no fallback to
# this checkout's game directory, and on Linux it finds the libraries it ships
# in lib/ next to the executable and nothing else.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_target_properties(Yakumo PROPERTIES
        BUILD_WITH_INSTALL_RPATH TRUE
        INSTALL_RPATH "$ORIGIN/lib")
    # The C++ runtime is linked in statically, so a build made against an old
    # glibc runs wherever that glibc does, and its symbols stay private: the
    # executable exports its own symbols to the overlay libraries, and a
    # second, exported libstdc++ would clash with the system's one that the
    # graphics driver loads.
    set(MHP3RD_RELEASE_LINK_OPTIONS -static-libstdc++ "LINKER:--exclude-libs,libstdc++.a:libsupc++.a")
    target_link_options(Yakumo PRIVATE ${MHP3RD_RELEASE_LINK_OPTIONS})
endif()
set_target_properties(Yakumo PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    JOB_POOL_COMPILE psprecomp_generated)

if(MSVC)
    target_compile_options(Yakumo PRIVATE /utf-8)
    target_link_options(Yakumo PRIVATE /STACK:67108864)
endif()
if(WIN32 AND MHP3RD_RENDERER)
    add_custom_command(TARGET Yakumo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3>" "$<TARGET_FILE_DIR:Yakumo>"
        COMMAND ${CMAKE_COMMAND} -E touch "$<TARGET_FILE_DIR:Yakumo>/portable.txt")
endif()
