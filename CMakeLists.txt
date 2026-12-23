# Linkpoint Viewer for Oculus Rift
cmake_minimum_required(VERSION 3.21)
project(linkpoint-oculus VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- OpenXR -------------------------------------------------------------
# Optional at configure time: without the SDK the app still builds
# with the honest no-runtime probe stub (LINKPOINT_OCULUS_HAVE_OPENXR
# undefined) — the mirror window opens and says no runtime was found.
# Install the OpenXR SDK on a Windows dev machine and pass
# -DOPENXR_SDK_DIR=<path> (or have openxr_loader on the CMake path).
set(OPENXR_SDK_DIR "" CACHE PATH "OpenXR SDK root (include/ + loader lib)")
# CI sets this ON (M19.2): a configure that silently falls back to
# the stub there would stop compiling the real probe path without
# anyone noticing, which is the exact failure M19 exists to catch.
option(LINKPOINT_OCULUS_REQUIRE_OPENXR
       "Fail configure if the OpenXR SDK is not found" OFF)
find_package(OpenXR QUIET)
if(OpenXR_FOUND)
    set(LPOCULUS_HAVE_OPENXR ON)
    message(STATUS "linkpoint-oculus: OpenXR SDK found "
                   "(${OpenXR_VERSION}) — building the real probe")
elseif(OPENXR_SDK_DIR)
    set(LPOCULUS_HAVE_OPENXR ON)
    message(STATUS "linkpoint-oculus: OpenXR SDK at ${OPENXR_SDK_DIR} "
                   "— building the real probe")
elseif(LINKPOINT_OCULUS_REQUIRE_OPENXR)
    message(FATAL_ERROR
        "linkpoint-oculus: LINKPOINT_OCULUS_REQUIRE_OPENXR is ON but "
        "no OpenXR SDK was found (set CMAKE_PREFIX_PATH to an SDK "
        "install or OPENXR_SDK_DIR to an SDK root)")
else()
    set(LPOCULUS_HAVE_OPENXR OFF)
    message(STATUS "linkpoint-oculus: OpenXR SDK not found — building with "
                   "the no-runtime probe stub (honest Absent, no fake session)")
endif()

# On Windows the loader is a DLL (Khronos default DYNAMIC_LOADER=ON):
# an executable linked against it will not even start unless
# openxr_loader.dll sits beside it. Copy runtime DLLs next to every
# executable we ship or test, so the harness runs under ctest and
# the uploaded viewer starts on a machine with no SDK installed.
function(lpoculus_copy_runtime_dlls target)
    if(WIN32 AND LPOCULUS_HAVE_OPENXR)
        if(OpenXR_FOUND)
            # Not $<TARGET_RUNTIME_DLLS:${target}>: the loader is
            # linked PUBLIC through the static lpoculus_core, and
            # that generator came up empty for the executables on
            # the first M19.2 CI run (copy_if_different with no
            # source file). Name the loader DLL directly.
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:OpenXR::openxr_loader>
                    $<TARGET_FILE_DIR:${target}>)
        elseif(EXISTS "${OPENXR_SDK_DIR}/bin/openxr_loader.dll")
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${OPENXR_SDK_DIR}/bin/openxr_loader.dll"
                    $<TARGET_FILE_DIR:${target}>)
        endif()
    endif()
endfunction()

# --- linkpoint-base -------------------------------------------------------
# The shared core compiles to a native Windows DLL (mingwX64) with a
# C ABI; the shell loads it at runtime through src/base_bridge.cpp,
# so no link-time dependency exists. LINKPOINT_BASE_DIR only tells
# the packaging step where to copy linkpoint_base.dll from.
set(LINKPOINT_BASE_DIR "" CACHE PATH
    "Directory holding linkpoint_base.dll (from linkpoint-base mingwX64)")

# --- Filament (M19.22) ----------------------------------------------------
# Optional: default empty = today's behaviour (no Filament headers,
# LINKPOINT_OCULUS_HAVE_FILAMENT undefined, the seam/engine plans
# report Filament not linked by name). Point it at a Filament
# install/source-build prefix (include/filament/Engine.h,
# include/backend/platforms/VulkanPlatform.h, lib/) to compile the
# platform subclass + Engine wrapper and link Filament. Set but
# incomplete fails configure loudly, mirroring
# LINKPOINT_OCULUS_REQUIRE_OPENXR: silently falling back to
# not-linked would stop compiling the Engine leg unnoticed. Note
# the 1.81 release tarballs do not ship bluevk/BlueVK.h, which
# VulkanPlatform.h includes (M19.20 finding) — M19.23's CI leg
# supplements the release prefix with libs/bluevk/include from
# the same v1.81.0 source tag (bluevk + the vendored vulkan/
# headers), so the prefix must carry that header too or
# configure fails here instead of mid-compile.
set(LINKPOINT_OCULUS_FILAMENT_DIR "" CACHE PATH
    "Filament install prefix (include/ + lib/) for the Engine leg")
if(LINKPOINT_OCULUS_FILAMENT_DIR)
    foreach(_lpoculus_filament_header
            include/filament/Engine.h
            include/backend/platforms/VulkanPlatform.h
            include/bluevk/BlueVK.h)
        if(NOT EXISTS
           "${LINKPOINT_OCULUS_FILAMENT_DIR}/${_lpoculus_filament_header}")
            message(FATAL_ERROR
                "linkpoint-oculus: LINKPOINT_OCULUS_FILAMENT_DIR is set "
                "(${LINKPOINT_OCULUS_FILAMENT_DIR}) but "
                "${_lpoculus_filament_header} is missing under it — "
                "point it at a Filament install prefix or unset it")
        endif()
    endforeach()
    set(LPOCULUS_HAVE_FILAMENT ON)
    message(STATUS "linkpoint-oculus: Filament at "
                   "${LINKPOINT_OCULUS_FILAMENT_DIR} — building the "
                   "Engine leg (LINKPOINT_OCULUS_HAVE_FILAMENT)")
else()
    set(LPOCULUS_HAVE_FILAMENT OFF)
    message(STATUS "linkpoint-oculus: Filament not configured — "
                   "seam/engine plans report not linked (honest, no "
                   "fake Engine)")
endif()

add_library(lpoculus_core STATIC
    src/xr_probe.cpp
    src/vulkan_session_plan.cpp
    src/vulkan_loader_probe.cpp
    src/vulkan_instance.cpp
    src/vulkan_device_probe.cpp
    src/xr_vulkan_session_probe.cpp
    src/xr_swapchain_probe.cpp
    src/xr_frame_probe.cpp
    src/xr_locate_views_probe.cpp
    src/xr_projection_layer_probe.cpp
    src/xr_swapchain_clear_probe.cpp
    src/xr_layer_submit_probe.cpp
    src/filament_seam_probe.cpp
    src/filament_platform.cpp
    src/filament_swapchain_registry.cpp
    src/filament_depth_plan.cpp
    src/filament_engine_plan.cpp
    src/filament_engine.cpp
    src/filament_scene_plan.cpp
    src/filament_cube_plan.cpp
    src/filament_ray_plan.cpp
    src/filament_panel_plan.cpp
    src/filament_teleport_marker_plan.cpp
    src/filament_ground_grid_plan.cpp
    src/filament_origin_marker_plan.cpp
    src/filament_distance_rings_plan.cpp
    src/filament_cardinal_pillars_plan.cpp
    src/filament_compass_letters_plan.cpp
    src/filament_corner_posts_plan.cpp
    src/filament_edge_rails_plan.cpp
    src/filament_floor_strips_plan.cpp
    src/filament_corner_caps_plan.cpp
    src/filament_teleport_range_ring_plan.cpp
    src/filament_distance_labels_plan.cpp
    src/filament_height_ruler_plan.cpp
    src/filament_height_labels_plan.cpp
    src/filament_controller_plan.cpp
    src/filament_scene.cpp
    src/filament_frame_plan.cpp
    src/filament_frame_probe.cpp
    src/xr_touch_actions_probe.cpp
    src/xr_session.cpp
    src/xr_swapchain.cpp
    src/xr_scene.cpp
    src/xr_input.cpp
    src/xr_rig.cpp
    src/xr_ui.cpp
    src/xr_pick.cpp
    src/xr_gizmo.cpp
    src/xr_inventory.cpp
    src/xr_search.cpp
    src/xr_appearance.cpp
    src/xr_app.cpp
    src/xr_frame_input.cpp
    src/xr_keyboard_dispatch.cpp
    src/xr_media.cpp
    src/xr_comfort.cpp
    src/xr_frame_timing.cpp
    src/xr_recenter.cpp
    src/xr_boundary.cpp
    src/xr_keyboard.cpp
    src/xr_idle.cpp
    src/xr_settings.cpp
    src/xr_settings_panel.cpp
    src/xr_session_resume.cpp
    src/xr_mirror_status.cpp
    src/xr_logout.cpp
    src/xr_teleport_panel.cpp
    src/xr_onboarding.cpp
    src/xr_onboarding_gate.cpp
    src/xr_toast.cpp
    src/xr_radar.cpp
    src/xr_friends_panel.cpp
    src/xr_teleport_history.cpp
    src/xr_region_panel.cpp
    src/xr_session_clock.cpp
    src/xr_play_time_session.cpp
    src/xr_context_menu.cpp
    src/xr_chat_panel.cpp
    src/xr_chat_toast.cpp
    src/xr_avatar_details.cpp
    src/xr_mute_panel.cpp
    src/xr_gesture.cpp
    src/xr_gesture_picker.cpp
    src/xr_typing.cpp
    src/xr_chat_scope.cpp
    src/xr_voice_levels.cpp
    src/xr_mic.cpp
    src/xr_mic_store.cpp
    src/xr_canned_phrases.cpp
    src/xr_custom_phrases.cpp
    src/xr_help_panel.cpp
    src/xr_chat_filter.cpp
    src/xr_session_summary.cpp
    src/xr_nametag.cpp
    src/xr_nametag_panel.cpp
    src/xr_nametag_store.cpp
    src/xr_panel_manager.cpp
    src/xr_router.cpp
    src/xr_social.cpp
    src/xr_chat.cpp
    src/base_bridge.cpp
    src/diagnostics.cpp
    src/diagnostics_prefs.cpp
    src/tos_acceptance.cpp
    src/login_controller.cpp)
target_include_directories(lpoculus_core PUBLIC include)
if(LPOCULUS_HAVE_OPENXR)
    target_compile_definitions(lpoculus_core PUBLIC LINKPOINT_OCULUS_HAVE_OPENXR)
    if(OpenXR_FOUND)
        target_link_libraries(lpoculus_core PUBLIC OpenXR::openxr_loader)
    else()
        target_include_directories(lpoculus_core PUBLIC ${OPENXR_SDK_DIR}/include)
        target_link_libraries(lpoculus_core PUBLIC
            ${OPENXR_SDK_DIR}/lib/openxr_loader.lib)
    endif()
endif()
if(UNIX)
    target_link_libraries(lpoculus_core PUBLIC dl)
endif()
if(LPOCULUS_HAVE_FILAMENT)
    # Filament 1.81 headers use designated initializers
    # (backend/DriverEnums.h), which MSVC only accepts from
    # C++20; the not-linked build stays C++17.
    target_compile_features(lpoculus_core PUBLIC cxx_std_20)
    target_compile_definitions(lpoculus_core PUBLIC
        LINKPOINT_OCULUS_HAVE_FILAMENT)
    target_include_directories(lpoculus_core PUBLIC
        ${LINKPOINT_OCULUS_FILAMENT_DIR}/include)
    # Link the Filament static libraries the install provides;
    # the main library must be there or the prefix is not a
    # usable install — fail loudly rather than link half an
    # Engine. Release prefixes nest the libraries by arch and
    # sometimes by configuration (lib/x86_64, lib/x86_64/release);
    # search those, in release-first order, and only those.
    foreach(_lpoculus_filament_lib
            filament backend bluevk bluegl filabridge filaflat
            utils geometry smol-v vkshaders shaders ibl perfetto
            zstd)
        find_library(_lpoculus_filament_found
            NAMES ${_lpoculus_filament_lib}
            PATHS ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/x86_64/md
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/x86_64/release
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/x86_64/Release
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/release
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/Release
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/x86_64
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib/arm64
                  ${LINKPOINT_OCULUS_FILAMENT_DIR}/lib
            NO_DEFAULT_PATH)
        if(_lpoculus_filament_found)
            target_link_libraries(lpoculus_core PUBLIC
                ${_lpoculus_filament_found})
        elseif(_lpoculus_filament_lib STREQUAL "filament")
            message(FATAL_ERROR
                "linkpoint-oculus: LINKPOINT_OCULUS_FILAMENT_DIR is set "
                "but no filament library was found under "
                "${LINKPOINT_OCULUS_FILAMENT_DIR}/lib")
        endif()
        unset(_lpoculus_filament_found CACHE)
    endforeach()
    if(WIN32)
        # bluegl's WGL loader and Filament's Win32 platform code
        # resolve against these system libraries.
        target_link_libraries(lpoculus_core PUBLIC
            opengl32 gdi32 user32)
    endif()
    # M19.27 cube material: compile materials/cube.mat with
    # the prefix's matc (desktop + Vulkan — the seam's only
    # backend) and embed the package as a generated header,
    # so the viewer carries its material instead of looking
    # for a loose .filamat beside the exe. A prefix without
    # matc fails configure loudly, same rule as the headers.
    find_program(_lpoculus_matc
        NAMES matc matc.exe
        PATHS ${LINKPOINT_OCULUS_FILAMENT_DIR}/bin
        NO_DEFAULT_PATH)
    if(NOT _lpoculus_matc)
        message(FATAL_ERROR
            "linkpoint-oculus: LINKPOINT_OCULUS_FILAMENT_DIR is set "
            "(${LINKPOINT_OCULUS_FILAMENT_DIR}) but no matc was found "
            "under its bin/ — the cube material cannot be compiled; "
            "point it at a full Filament prefix or unset it")
    endif()
    set(_lpoculus_cube_filamat
        ${CMAKE_CURRENT_BINARY_DIR}/generated/cube.filamat)
    set(_lpoculus_cube_header
        ${CMAKE_CURRENT_BINARY_DIR}/generated/cube_material_package.h)
    add_custom_command(
        OUTPUT ${_lpoculus_cube_filamat}
        COMMAND ${CMAKE_COMMAND} -E make_directory
            ${CMAKE_CURRENT_BINARY_DIR}/generated
        COMMAND ${_lpoculus_matc} -p desktop -a vulkan
            -o ${_lpoculus_cube_filamat}
            ${CMAKE_CURRENT_SOURCE_DIR}/materials/cube.mat
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/materials/cube.mat
        COMMENT "matc: materials/cube.mat -> cube.filamat"
        VERBATIM)
    add_custom_command(
        OUTPUT ${_lpoculus_cube_header}
        COMMAND ${CMAKE_COMMAND}
            -DINPUT=${_lpoculus_cube_filamat}
            -DOUTPUT=${_lpoculus_cube_header}
            -DSYMBOL=kCubeMaterialPackage
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_binary.cmake
        DEPENDS ${_lpoculus_cube_filamat}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_binary.cmake
        COMMENT "embed: cube.filamat -> cube_material_package.h"
        VERBATIM)
    target_sources(lpoculus_core PRIVATE ${_lpoculus_cube_header})
    target_include_directories(lpoculus_core PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated)
endif()

# --- The viewer ------------------------------------------------------------
if(WIN32)
    add_executable(linkpoint-oculus WIN32
        src/main.cpp
        src/mirror_window.cpp
        src/http_winhttp.cpp)
    target_link_libraries(linkpoint-oculus PRIVATE lpoculus_core winhttp)
    # main.cpp's entry is wWinMain and every Win32 call in the shell
    # is the explicit W form; without UNICODE/_UNICODE the MSVC
    # linker picks WinMainCRTStartup and the link fails looking for
    # a WinMain that does not exist.
    target_compile_definitions(linkpoint-oculus PRIVATE UNICODE _UNICODE)
    if(LINKPOINT_BASE_DIR)
        add_custom_command(TARGET linkpoint-oculus POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${LINKPOINT_BASE_DIR}/linkpoint_base.dll
                $<TARGET_FILE_DIR:linkpoint-oculus>)
    endif()
else()
    # Non-Windows: a console entry that prints the probe + base
    # status. This exists so the shell logic is exercisable on the
    # Linux development VM; it is NOT the Windows viewer.
    add_executable(linkpoint-oculus src/main.cpp)
    target_link_libraries(linkpoint-oculus PRIVATE lpoculus_core)
    message(STATUS "linkpoint-oculus: non-Windows build is the console "
                   "status entry only — the mirror window is Win32")
endif()
lpoculus_copy_runtime_dlls(linkpoint-oculus)

# --- M1 probe harness -------------------------------------------------------
# Platform-independent logic/link check: XR math vs the base seam's
# test vectors, the session graph, probe honesty, bridge honesty,
# the worker-thread login controller (against the mock base
# library below — no grid, no network, no sockets), the ToS /
# critical-message acceptance gate (terms-URL table, per-grid
# persisted acceptance, session-only critical record, controller
# refusal — no UI, no network), the
# diagnostics module (buffer/redactor/reporter/queue/crash marker
# against a fake HTTP post — no network), the persisted auto-send
# toggle (default ON, exact "auto_send=0" only, malformed lines
# ignored — no UI, no network), the M2 stereo
# swapchain spike (format negotiation, per-eye frames, frame-loop
# order — no OpenXR calls, no Filament), and the M2 coloured scene
# (per-eye clears, flat-shaded cube mesh, per-eye scene assembly,
# the renderer seam + recording test double — no OpenXR calls, no
# Filament), and the M3 Touch input seam (controller pose/action
# state, thumbstick deadzone, aim ray, button edges, locomotion
# intent: move + snap turn + teleport — no OpenXR calls), and the
# M3 avatar rig (applying that intent to the avatar: smooth move,
# snap turn, teleport to the aim-ray ground target, head pose for
# the frame loop — no OpenXR calls, no grid traffic), and the M3
# laser-pointer UI interaction (ray/panel hit test, hover + press /
# release / click events on the aim ray — no OpenXR calls, no
# rendering), and the M4 social presence roster (nearby avatars,
# speaking hysteresis, name-tag geometry, local mute — no OpenXR
# calls, no grid traffic), and the M4 text chat / chat bubbles
# (history cap + retention, local echo, unread badge, bubble
# lifetime / anchor / visibility — no OpenXR calls, no grid
# traffic, no text entry), and the M5 in-world object picking
# (ray/sphere hit, hover + press / release / click / context /
# deselect on the aim ray — no OpenXR calls, no grid traffic,
# no sit / pay execution), and the M5 prim transform gizmo
# (handle geometry, grab / drag / release, translate / rotate /
# scale with snapping — no OpenXR calls, no grid traffic, no
# object-update execution), and the M5 inventory browser (tree
# walk + navigation, wear / attach / rez state — no OpenXR
# calls, no grid traffic, no inventory execution), and the M5
# search / directory + landmarks (ranked results, kind filter,
# result snapshot, landmark store + teleport target — no
# OpenXR calls, no grid traffic, no teleport execution), and
# the M5 avatar appearance / wearables (one wearable per slot,
# replace on wear, outfit snapshots, bake-dirty flag — no
# OpenXR calls, no grid traffic, no appearance execution), and
# the M5 media on a prim / MOAP (one URL per prim, play / pause
# / stop, volume, seek, duration, loop wrap, end-of-media — no
# OpenXR calls, no grid traffic, no media execution), and
# the M6 comfort settings (snap / smooth turn, snap angle
# steps, smooth / teleport locomotion, seated / standing eye
# heights, walk speed, movement vignette — no OpenXR calls,
# no grid traffic, no rendering), and the M6 settings
# persistence (save / load the comfort settings, exact
# key=value lines, malformed lines ignored, missing file
# means defaults, setters gate every value — no OpenXR
# calls, no grid traffic, no rendering), and the M6 recenter /
# play-space calibration (yaw offset makes the rig's forward
# the headset's forward, floor offset from the tracked eye
# height clamped to [-1, +1] m, identity before any recenter,
# refusals leave the calibration untouched — no OpenXR calls,
# no grid traffic, no rendering), and the M6 frame timing /
# performance HUD (rolling mean / p95 frame time over the
# last 120 frames, dropped-frame count past 2x the target
# interval, the one-line HUD string — statistics only, no
# OpenXR calls, no grid traffic, no rendering), and the M6
# boundary / guardian proximity (play-space rectangle,
# signed distance to the nearest edge, three-level proximity
# with hysteresis so the warning does not flicker — no
# OpenXR calls, no grid traffic, no rendering), and the M6
# in-VR text entry (fixed 5-row key map, one-shot shift,
# edit buffer with a cap, submit / dismiss, posting the
# draft to the chat log as a local echo — no OpenXR calls,
# no grid traffic, no rendering), and the M6 idle /
# auto-away (idle timer from the last controller input,
# away after a configurable threshold, auto-away clears
# on the next input, backwards clock refused — no
# OpenXR calls, no grid traffic, no rendering), and the
# M7 in-VR settings panel (the M6 comfort settings wired
# to the M3 laser-pointer UI: seven clickable rows, click
# to toggle / cycle / step / reset, labels for the
# Filament leg — no OpenXR calls, no grid traffic, no
# rendering), and the M7 session resume / reconnect (the
# login controller extended: a dropped session reconnects
# on an exponential backoff, the settings and roster
# survive the drop, the mirror window shows reconnecting
# vs failed — no OpenXR calls, no rendering; the login
# replay runs against the mock base library), and the
# M7 mirror-window status consolidation (one five-line
# status block — login + frame timing + boundary + idle
# + comfort — assembled from the subsystems that already
# exist, with a warning signal — no OpenXR calls, no
# rendering, no grid traffic), and the M7 in-VR logout /
# quit flow (a confirm panel on the M7.1 pattern, the
# session teardown in order — frame loop stops, resumer
# stops, bridge logs out, bridge unloads — no OpenXR
# calls, no rendering; the logout runs against the mock
# base library), and the M7 quick teleport panel
# (landmarks + home on one panel, the M5.5 store wired to
# the M3 rig through the M7.1 panel pattern — no OpenXR
# calls, no rendering, no grid traffic; the rig move is
# local only until the core agent-update path exists; the
# M11.7 Back / Forward rows step the M8.4 history, the
# departure recorded on every panel teleport), and
# the M7 first-run onboarding in VR (a four-step walkthrough
# — welcome, Terms, comfort defaults, done — on the M7.1
# panel pattern, the M1 ToS record + the M6 defaults, the
# Terms step skipped when the grid is already accepted, the
# completion persisted — no OpenXR calls, no rendering, no
# grid traffic), and the M8 toast / notification queue
# (transient system messages in the headset — four kinds,
# 5 s default lifetime, a four-toast cap with the oldest
# dropping, a repeated kind + text refreshing the live toast
# instead of stacking, an exclusive expiry boundary,
# backwards-clock refusal — no OpenXR calls, no rendering,
# no grid traffic), and the M8 nearby radar (the M4 roster
# + the M5.5 landmarks as facing-relative bearings and
# ground-plane distances from the rig's head pose, nearest
# first, distances clamped to a configurable range — no
# OpenXR calls, no rendering, no grid traffic), and the M8
# nearby / friends panel (the roster as clickable rows on
# the M7.1 panel pattern — distance, speaking, mute, click
# to face the avatar — no OpenXR calls, no rendering, no
# grid traffic; the turn is local only until the core
# agent-update path exists), and the M8 teleport history
# (back / forward through the rig positions visited this
# session — a capped stack, a new teleport pushing the old
# feet and clearing the forward path — no OpenXR calls, no
# rendering, no grid traffic; the rig move is local only
# until the core agent-update path exists), and the M8 region
# info panel (region / parcel / owner as a read-only panel on
# the M7.1 pattern, position and facing read live from the
# rig — no OpenXR calls, no rendering, no grid traffic; the
# region / parcel data itself waits on an lp_* surface in
# linkpoint-base), and the M8 session clock / play-time
# (elapsed in-world time this session and total play-time,
# H:MM:SS formatting, a mirror-window line and in-VR readout
# lines, the persisted total in play_time.txt — no OpenXR
# calls, no rendering, no grid traffic), and the M8 object
# context menu (the M5.1 picker's context action as a real
# menu — touch / sit / pay on the M7.1 panel pattern,
# per-object availability, choosing closes the menu — no
# OpenXR calls, no rendering, no grid traffic; executing the
# action waits on the lp_* object-action surface in
# linkpoint-base), and the M9 in-VR chat panel (the M4 chat
# log as rows on the M7.1 panel pattern — one row per recent
# message, a Type row that asks the app to open the M6
# keyboard, a Close row; opening the panel marks the log
# read, message rows are read-only, labels truncated to 80
# characters — no OpenXR calls, no rendering, no grid
# traffic; sending chat waits on the lp_* chat surface in
# linkpoint-base), and the M9 avatar details panel (one
# nearby avatar as rows on the M7.1 panel pattern — name,
# distance, speaking state, the local mute toggle, Close;
# opened from a friends-panel click — no OpenXR calls, no
# rendering, no grid traffic; the mute is local only until
# the lp_* presence surface in linkpoint-base exists), and
# the M9 mute / block panel (the local mute set as rows on
# the M7.1 panel pattern — unmute per avatar, unmute-all,
# Close, name order, muted avatars who left shown by id +
# " (left)", display cap 32 — no OpenXR calls, no rendering,
# no grid traffic; grid-side block/mute waits on the lp_*
# presence surface in linkpoint-base), and the M9 gestures /
# emotes (one gesture at a time, one-shot vs looping, start /
# stop / tick over an absolute clock, replace stops the old
# gesture first, backwards-clock refusal — no OpenXR calls,
# no rendering, no grid traffic; sending a gesture to the
# grid waits on the lp_* animation surface in linkpoint-base),
# and the M9 typing indicator (the wearer's local typing state
# from the keyboard draft, the per-avatar typing records the
# core will report, the typing line for the mirror window —
# no OpenXR calls, no rendering, no grid traffic; the remote
# feed waits on the lp_* typing surface in linkpoint-base),
# and the M9 chat scope selector (nearby / whisper / shout on
# the M7.1 panel pattern — the scope the next message goes to,
# the whisper target from the roster in ground-plane nearest
# order, ready_to_send() false for Whisper with no listed
# target — no OpenXR calls, no rendering, no grid traffic;
# sending with a scope waits on the lp_* chat surface in
# linkpoint-base), and the M9 voice level meter (the roster's
# speaking levels as a readout — who is loud, who is quiet, a
# per-avatar level bar, the wearer's own mic level — no OpenXR
# calls, no rendering, no grid traffic; the levels themselves
# wait on the lp_* voice surface in linkpoint-base), and the
# M10 gesture picker panel (the M9.4 gesture player as rows on
# the M7.1 panel pattern — one row per gesture, Stop, Close,
# click to start / stop a gesture from inside the headset — no
# OpenXR calls, no rendering, no grid traffic; sending a
# gesture to the grid waits on the lp_* animation surface in
# linkpoint-base), and the M10 push-to-talk / mic mute (the
# local half of voice chat — mic mute toggle + push-to-talk
# hold, mute wins over hold, the state survives a session
# drop, as the shell state the M5.6 transport will read — no
# OpenXR calls, no audio capture, no rendering, no grid
# traffic; the transport stays a base/core question), and the
# M10 canned chat phrases (eight fixed quick replies on the
# M7.1 panel pattern — a click dropping the phrase into the
# M6 keyboard draft with a space separator or posting it
# straight to the M4 log as a local echo, the target
# switchable, the draft cap and the log's backwards-clock
# refusal honoured — no OpenXR calls, no rendering, no grid
# traffic; sending to the grid waits on the lp_* chat surface
# in linkpoint-base), and the M10 in-VR help / controls
# reference panel (a read-only panel on the M7.1 pattern
# listing the Touch bindings the seams already implement —
# left stick move, right stick snap / smooth turn from the
# live M6 comfort settings, squeeze + trigger teleport,
# trigger click / select, squeeze + trigger on an object for
# the object menu — binding-row clicks are no-ops, Close
# hides the panel — no OpenXR calls, no rendering, no grid
# traffic), and the M10 session summary (end-of-session
# stats — in-world + total play time from the M8.6 clock,
# messages sent / received, gestures played, teleports —
# counted as the app forwards them, the counts surviving
# the M4 log's cap / prune, history navigation never counted
# as a teleport — no OpenXR calls, no rendering, no grid
# traffic), and the M10 name-tag display options (show /
# hide name tags, the distance cutoff, the speaking
# highlight, on the M4 roster, wired to the M7.1 panel
# pattern — no OpenXR calls, no rendering, no grid
# traffic; the Filament leg drawing the tags is
# Windows-gated), and the M11 squeeze+trigger input
# routing (one decision per gesture by the aim target
# latched at the squeeze press — object menu, UI click,
# or teleport — no OpenXR calls, no grid traffic, no
# rendering), and the M11 play-time session wiring (the
# M8.6 store + clock joined: the persisted total seeds
# the clock at construction, every finished session's
# elapsed is written back at stop — no OpenXR calls, no
# rendering, no grid traffic), and the M11 chat panel
# search row + keyboard wiring (a Search row on the M9.1
# chat panel that opens the M6 keyboard, the typed query
# feeding the M10.5 filter, the filtered rows replacing
# the panel rows while the filter is live — no OpenXR
# calls, no rendering, no grid traffic; sending chat
# waits on the lp_* chat surface in linkpoint-base),
# and the M11 panel manager (one open panel at a time —
# opening a panel closes the one already open, Close
# closes it, the app holds which panel is open as state —
# no OpenXR calls, no rendering, no grid traffic), and the
# M11 mirror status voice line (the M7.3 block gains a sixth
# line — the wearer's mic + the chat scope + the speaking
# count from the roster, all from data the shell already
# holds — no OpenXR calls, no rendering, no grid traffic;
# the voice levels themselves wait on the lp_* voice surface
# in linkpoint-base), and the M12 VrApp session lifecycle
# + per-frame tick (the app object owning the play-time
# session + idle tracker, with the resumer / panel manager
# / mirror status optional — start / stop in the M7.4
# teardown order, tick as the per-frame heartbeat with
# away / returned forwarded as the app's events, the mirror
# block read live — no OpenXR calls, no rendering, no grid
# traffic; the Win32 leg calling tick() once per frame is
# Windows-gated).
add_executable(probe_harness
    tools/probe_harness.cpp)
if(LPOCULUS_HAVE_FILAMENT)
    # Isolated TU: filament_engine.h pulls windows.h macros
    # that break probe_harness.cpp under MSVC (M19.23).
    target_sources(probe_harness PRIVATE
        tools/filament_link_check.cpp)
endif()
target_link_libraries(probe_harness PRIVATE lpoculus_core)
lpoculus_copy_runtime_dlls(probe_harness)
if(MSVC)
    # The harness is one giant main() with ~9700 checks; MSVC
    # allocates its locals in one frame and the default 1 MB
    # stack segfaulted on Windows at M19.14 (Linux 8 MB was
    # fine). Give the harness the same headroom.
    target_link_options(probe_harness PRIVATE /STACK:16777216)
    # At M19.110 the harness TU also crossed the COFF
    # section limit (fatal error C1128 on both Windows
    # CI jobs); /bigobj raises it.
    target_compile_options(probe_harness PRIVATE /bigobj)
else()
    # Dec 23, 2026: the ubuntu CI Build step was cancelled
    # (runner terminated) three times compiling this 55k-line
    # TU at Release -O3, even capped at --parallel 2, while
    # both Windows jobs passed. The harness is test code with
    # no performance requirement, so compile it at -O0 on
    # GCC/Clang (later flag wins over the config's -O3) to
    # cut compiler memory (-O1 still OOM-killed cc1plus locally
    # Dec 23); the shipped viewer and core keep full Release
    # optimisation.
    target_compile_options(probe_harness PRIVATE -O0)
endif()

enable_testing()
# Fake linkpoint-base for the harness: answers lp_login from the
# request alone (success after a 50 ms delay so the harness can
# observe kRunning / auth failure / 300 ms slow login).
# Never shipped; the real DLL comes from linkpoint-base mingwX64.
# Built on every platform: the harness's mock-backed blocks read
# the library path from argv[1], so ctest must pass it on Windows
# too (it previously passed nothing there, which would have handed
# the harness a null argv[1]).
add_library(mock_base SHARED tools/mock_base.cpp)
target_include_directories(mock_base PRIVATE include)
set_target_properties(mock_base PROPERTIES
    OUTPUT_NAME "mock_base"
    # The mock's lp_* entry points are plain extern "C" with no
    # __declspec(dllexport); without this a Windows DLL exports
    # nothing and BaseBridge::load cannot resolve them.
    WINDOWS_EXPORT_ALL_SYMBOLS ON)
add_test(NAME probe_harness
         COMMAND probe_harness $<TARGET_FILE:mock_base>)
