cmake_minimum_required(VERSION 3.28)
project(Mirage C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MIRAGE_HEADLESS configures only mirage_vmaf, mirage_hlscheck,
# mirage_dashcheck and mirage_tests: not the player, nor the dependencies only the player uses,
# OpenGL, GLFW, glad, stb, Dear ImGui and nativefiledialog-extended
# (DECISIONS.md D-031); mirage_tests links none of them. The macos-headless
# and linux-release presets set it; the player builds on macOS only.
option(MIRAGE_HEADLESS
    "Build mirage_vmaf, mirage_hlscheck, mirage_dashcheck and mirage_tests only, without the player" OFF)

# ── Dependencies ─────────────────────────────────────────────────────────────

find_package(PkgConfig REQUIRED)

# FFmpeg (via homebrew / system pkg-config)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat
    libavcodec
    libavutil
    libswresample
    libswscale
    libavfilter
)

# libvmaf (via homebrew — brew install libvmaf)
pkg_check_modules(VMAF REQUIRED IMPORTED_TARGET libvmaf)

# libvmaf's package version, which can differ from the version the library
# reports through vmaf_version() (DECISIONS.md D-006). Read from the real path
# of the library pkg-config resolved, e.g. a Homebrew Cellar path. Where that
# path carries no version, a build gives it with -DMIRAGE_LIBVMAF_PACKAGE=,
# as docker/Dockerfile does for the release it builds (D-038); "unknown" when
# neither does. mirage_vmaf records it in its reports.
set(MIRAGE_LIBVMAF_PACKAGE "" CACHE STRING
    "libvmaf's package version, where the library's path names none (DECISIONS.md D-038)")
set(MIRAGE_LIBVMAF_PACKAGE_VERSION "unknown")
foreach(_vmaf_lib IN LISTS VMAF_LINK_LIBRARIES)
    file(REAL_PATH "${_vmaf_lib}" _vmaf_real)
    if(_vmaf_real MATCHES "/Cellar/libvmaf/([^/]+)/")
        set(MIRAGE_LIBVMAF_PACKAGE_VERSION "${CMAKE_MATCH_1}")
    endif()
endforeach()
if(MIRAGE_LIBVMAF_PACKAGE)
    if(MIRAGE_LIBVMAF_PACKAGE_VERSION STREQUAL "unknown")
        set(MIRAGE_LIBVMAF_PACKAGE_VERSION "${MIRAGE_LIBVMAF_PACKAGE}")
    elseif(NOT MIRAGE_LIBVMAF_PACKAGE STREQUAL MIRAGE_LIBVMAF_PACKAGE_VERSION)
        message(WARNING "MIRAGE_LIBVMAF_PACKAGE=${MIRAGE_LIBVMAF_PACKAGE} ignored: the library's "
                        "path names version ${MIRAGE_LIBVMAF_PACKAGE_VERSION}")
    endif()
endif()
message(STATUS "libvmaf package version: ${MIRAGE_LIBVMAF_PACKAGE_VERSION}")

# Where the libvmaf package keeps its model files; mirage_tests loads one
# through mirage_vmaf's --model-file path, and skips that test without it.
pkg_get_variable(MIRAGE_LIBVMAF_PREFIX libvmaf prefix)
set(MIRAGE_LIBVMAF_MODEL_DIR "${MIRAGE_LIBVMAF_PREFIX}/share/libvmaf/model")

include(FetchContent)

# miniaudio and stb used to follow their master branch. Both are pinned to the
# commit the Phase 0 baseline build fetched (eval/baseline/environment.txt);
# the other dependencies are pinned by release tag. Only the player uses stb,
# which is with its dependencies below.

# miniaudio — single header, no build step
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        9634bedb5b5a2ca38c1ee7108a9358a4e233f14d   # on master, committed 2026-03-04
)
FetchContent_MakeAvailable(miniaudio)

# pugixml — lightweight XML parser for DASH MPD parsing
FetchContent_Declare(pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG        v1.14
)
FetchContent_MakeAvailable(pugixml)

# Catch2 — unit testing framework
FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
)
FetchContent_MakeAvailable(Catch2)

# ── The player's dependencies ────────────────────────────────────────────────

if(NOT MIRAGE_HEADLESS)
    find_package(OpenGL REQUIRED)

    # GLFW (via homebrew)
    pkg_check_modules(GLFW REQUIRED IMPORTED_TARGET glfw3)

    # GLAD2 — the OpenGL 4.1 Core loader glad 2.0.8 generated, committed under
    # third_party/glad (DECISIONS.md D-031) and built as glad's own CMake
    # function built it, so the build runs no Python. third_party/glad/README.md
    # says how it was generated and how to regenerate it.
    add_library(glad_gl_core_41 STATIC third_party/glad/src/gl.c)
    target_include_directories(glad_gl_core_41 PUBLIC third_party/glad/include)
    target_link_libraries(glad_gl_core_41 PUBLIC ${CMAKE_DL_LIBS})

    # stb — single-header utilities (stb_easy_font for debug HUD text rendering)
    FetchContent_Declare(stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG        a7d4c2175630e1ea5b6f8dd00ab96fed0b97b96d   # on master, committed 2026-10-19
    )
    FetchContent_MakeAvailable(stb)

    # Dear ImGui — immediate-mode GUI
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.9
    )
    FetchContent_MakeAvailable(imgui)

    # nativefiledialog-extended — native OS file/folder picker
    FetchContent_Declare(nfd
        GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
        GIT_TAG        v1.2.1
    )
    FetchContent_MakeAvailable(nfd)

    add_library(imgui_impl STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui_impl PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    # Use GLAD2 as the OpenGL loader for the ImGui OpenGL3 backend.
    target_compile_definitions(imgui_impl PRIVATE IMGUI_IMPL_OPENGL_LOADER_GLAD2)
    target_link_libraries(imgui_impl PUBLIC PkgConfig::GLFW OpenGL::GL glad_gl_core_41)
    if(APPLE)
        target_compile_definitions(imgui_impl PRIVATE GL_SILENCE_DEPRECATION)
    endif()
endif()

# ── Executable ───────────────────────────────────────────────────────────────

if(NOT MIRAGE_HEADLESS)
    add_executable(mirage
        src/main.cpp
        src/MediaSession.cpp
        src/Demuxer.cpp
        src/Decoder.cpp
        src/AudioDecoder.cpp
        src/LoudnessTap.cpp
        src/AudioPlayer.cpp
        src/VideoRenderer.cpp
        src/ScrubBar.cpp
        src/DebugHUD.cpp
        src/ThumbnailStrip.cpp
        src/Sync.cpp
        src/NetworkLogger.cpp
        src/NetDescribe.cpp
        src/NetInspector.cpp
        src/NetInspectorAlign.cpp
        src/NetInspectorConform.cpp
        src/NetInspectorResponse.cpp
        src/NetProbe.cpp
        src/TrackPanel.cpp
        src/FrameInfo.cpp
        src/FrameInspector.cpp
        src/PixelView.cpp
        src/Scopes.cpp
        src/ScopesPanel.cpp
        src/FramesPanel.cpp
        src/LoudnessPanel.cpp
        src/TrackGroups.cpp
        src/ManifestParser.cpp
        src/PlayerUI.cpp
        src/VMAFAlign.cpp
        src/VMAFAnalyzer.cpp
        src/VMAFColor.cpp
        src/VMAFPool.cpp
        src/FileHash.cpp
        src/ScrubDecoder.cpp
        src/SubtitleDecoder.cpp
        src/SubtitleSelect.cpp
        src/SubtitleOverlay.cpp
        src/SidecarSubtitles.cpp
        src/UiFonts.cpp
        src/UiFormat.cpp
        src/UiIcons.cpp
        src/UiWidgets.cpp
        src/ThumbPlan.cpp
        src/FfOpen.cpp
        src/DashGate.cpp
        src/HlsMaster.cpp
        src/HlsVariants.cpp
        src/HlsAlign.cpp
        src/HlsMarkers.cpp
        src/HlsReportHtml.cpp
        src/HlsConform.cpp
        src/HlsConformProbe.cpp
        src/DashMpd.cpp
        src/DashConform.cpp
        src/DashConformProbe.cpp
        src/DashJson.cpp
        src/DashJsonModel.cpp
        src/DashJsonPlay.cpp
        src/JsonText.cpp
        src/DemuxRetry.cpp
        src/PipelineState.cpp
        src/KeyframeIndex.cpp
        src/FrameScan.cpp
        src/LoudnessMeter.cpp
        src/TimelineModel.cpp
        src/TimelineAxis.cpp
        src/TimelineQuery.cpp
        src/TimelineDetect.cpp
        src/TimelineBuild.cpp
        src/TimelineDoc.cpp
        src/JsonRead.cpp
        src/LadderReportRead.cpp
        src/PlaylistEvents.cpp
        src/Scte35.cpp
        src/Scte35Events.cpp
        src/SessionPlan.cpp
        src/TimelineLoad.cpp
        src/TimelineView.cpp
        src/TimelineMatch.cpp
        src/TimelinePanel.cpp
    )

    target_include_directories(mirage PRIVATE
        ${miniaudio_SOURCE_DIR}
        ${stb_SOURCE_DIR}
    )

    target_link_libraries(mirage PRIVATE
        OpenGL::GL
        glad_gl_core_41
        PkgConfig::GLFW
        PkgConfig::FFMPEG
        PkgConfig::VMAF
        pugixml
        imgui_impl
        nfd
    )

    if(APPLE)
        target_compile_definitions(mirage PRIVATE GL_SILENCE_DEPRECATION)
        # VideoToolbox zero-copy path: CVPixelBuffer + IOSurface + CGLTexImageIOSurface2D.
        target_link_libraries(mirage PRIVATE
            "-framework CoreVideo"
            "-framework IOSurface"
        )
    endif()
endif()

# ── Headless VMAF scorer ─────────────────────────────────────────────────────

# The pooled values are computed as eval/pooling/pooling.py computes them,
# each multiplication and addition rounded on its own: no fused multiply-add
# (src/VMAFPool.cpp). The player, mirage_vmaf and mirage_tests all compile it.
set_source_files_properties(src/VMAFPool.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")

# On Linux, GCC and Clang predefine the macro `unix` as 1 in the GNU dialects
# (-std=gnu++20, what CMAKE_CXX_STANDARD 20 gives here), and two files name a
# parameter and a variable `unix`: src/Scte35Events.cpp (micros(), in_micros)
# and src/PlaylistEvents.cpp (a tag's time), so neither compiles there. The
# macro is undefined for those two files alone and on Linux alone, which
# leaves the sources and the macOS build as they are; renaming the three
# names would make this unnecessary (DECISIONS.md D-143; not built on Linux).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_source_files_properties(src/Scte35Events.cpp src/PlaylistEvents.cpp
        PROPERTIES COMPILE_OPTIONS "-Uunix")
endif()

# mirage_vmaf: the player's VMAF analyzer without a window, GL or ImGui
# (DECISIONS.md D-017). Links FFmpeg and libvmaf only. Its ladder scoring
# (D-029) reads master playlists itself, with HlsMaster's URI resolution,
# not through the player's ManifestParser. The player's network logger is
# compiled in unchanged for the timeline's session fetch (src/SessionFetch.h),
# which installs it for the fetch alone and times each file with it (D-104).
add_executable(mirage_vmaf
    tools/mirage_vmaf.cpp
    src/VMAFAlign.cpp
    src/VMAFAnalyzer.cpp
    src/DashGate.cpp
    src/VMAFColor.cpp
    src/VMAFLadder.cpp
    src/VMAFPool.cpp
    src/VMAFProcess.cpp
    src/FileHash.cpp
    src/HlsMaster.cpp
    src/VMAFCli.cpp
    src/VMAFReport.cpp
    src/JsonText.cpp
    src/HlsAlign.cpp
    src/NetworkLogger.cpp
    src/TimelineModel.cpp
    src/TimelineAxis.cpp
    src/TimelineQuery.cpp
    src/TimelineDetect.cpp
    src/TimelineBuild.cpp
    src/TimelineDoc.cpp
    src/JsonRead.cpp
    src/LadderReportRead.cpp
    src/PlaylistEvents.cpp
    src/Scte35.cpp
    src/Scte35Events.cpp
    src/SessionPlan.cpp
    src/TimelineMedia.cpp
    src/SessionFetch.cpp
    src/TimelineCli.cpp
)

target_include_directories(mirage_vmaf PRIVATE src)

target_link_libraries(mirage_vmaf PRIVATE
    PkgConfig::FFMPEG
    PkgConfig::VMAF
)

target_compile_definitions(mirage_vmaf PRIVATE
    MIRAGE_LIBVMAF_PACKAGE_VERSION="${MIRAGE_LIBVMAF_PACKAGE_VERSION}"
)

# ── Headless HLS conformance check ───────────────────────────────────────────

# mirage_hlscheck: the network inspector's conformance check without the
# player (src/HlsConform.h): a master playlist's declarations against its
# media, as a table, findings and a JSON report. Links FFmpeg only.
add_executable(mirage_hlscheck
    tools/mirage_hlscheck.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/HlsReportHtml.cpp
    src/NetworkLogger.cpp
    src/JsonText.cpp
)

target_include_directories(mirage_hlscheck PRIVATE src)

target_link_libraries(mirage_hlscheck PRIVATE
    PkgConfig::FFMPEG
)

# ── Headless DASH conformance check ──────────────────────────────────────────

# mirage_dashcheck: the same check for an MPEG-DASH MPD (src/DashConform.h):
# its Representations' declarations against their media, as a table,
# findings and a JSON report. Links FFmpeg and pugixml. It reads a JSON MPD
# too (src/DashJson.h, DECISIONS.md D-141), with the repository's JSON reader.
add_executable(mirage_dashcheck
    tools/mirage_dashcheck.cpp
    src/DashMpd.cpp
    src/DashConform.cpp
    src/DashConformProbe.cpp
    src/DashJson.cpp
    src/JsonRead.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/NetworkLogger.cpp
    src/JsonText.cpp
)

target_include_directories(mirage_dashcheck PRIVATE src)

target_link_libraries(mirage_dashcheck PRIVATE
    PkgConfig::FFMPEG
    pugixml
)

# mirage_crosscheck: an HLS master playlist against a DASH MPD of the same
# presentation (src/CrossManifest.h), the manifests only. Links FFmpeg (the
# requests) and pugixml. It reads a JSON MPD too, as mirage_dashcheck does.
add_executable(mirage_crosscheck
    tools/mirage_crosscheck.cpp
    src/CrossManifest.cpp
    src/DashMpd.cpp
    src/DashJson.cpp
    src/JsonRead.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/NetworkLogger.cpp
    src/JsonText.cpp
)

target_include_directories(mirage_crosscheck PRIVATE src)

target_link_libraries(mirage_crosscheck PRIVATE
    PkgConfig::FFMPEG
    pugixml
)

# mirage_mpdjson: the DASH-IF JSON representation of the MPD (DECISIONS.md
# D-141): a JSON MPD written as XML and an XML MPD as JSON (src/DashJson.h),
# by the table generated from the MPD schema (src/DashJsonModel.h), and an
# XML MPD and a JSON MPD compared as dash::parse_mpd reads them and as XML
# trees (src/MpdJsonCli.h, src/DashXmlCompare.h), and a JSON MPD patch applied
# to a JSON MPD (src/DashJsonPatch.h, src/JsonDoc.h). The manifests only.
# Links FFmpeg (the requests) and pugixml.
add_executable(mirage_mpdjson
    tools/mirage_mpdjson.cpp
    src/MpdJsonCli.cpp
    src/DashJson.cpp
    src/DashJsonModel.cpp
    src/DashJsonFromXml.cpp
    src/DashJsonPatch.cpp
    src/JsonDoc.cpp
    src/DashXmlTree.cpp
    src/DashXmlCompare.cpp
    src/JsonRead.cpp
    src/DashMpd.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/NetworkLogger.cpp
    src/JsonText.cpp
)

target_include_directories(mirage_mpdjson PRIVATE src)

target_link_libraries(mirage_mpdjson PRIVATE
    PkgConfig::FFMPEG
    pugixml
)

# ── Unit tests ────────────────────────────────────────────────────────────────

include(CTest)
include(Catch)

# The synthetic ladders' generator of the attribution tests is compiled with
# optimization in every build type, Debug included (DECISIONS.md D-080):
# testgen's prototype took 16.941 s to make a ladder without it, against
# 2.312 s at -O2 (eval/phase3-survey/testgen.md §3.4).
set_source_files_properties(tests/SyntheticLadder.cpp PROPERTIES COMPILE_OPTIONS "-O2")

add_executable(mirage_tests
    tests/test_network_logger.cpp
    tests/test_dash_gate.cpp
    tests/test_open_stall.cpp
    tests/test_dash_open_net.cpp
    tests/test_manifest_parser.cpp
    tests/test_subtitle_decoder.cpp
    tests/test_yuv_matrix.cpp
    tests/test_colour_interpretation.cpp
    tests/test_frame_info.cpp
    tests/test_scopes.cpp
    tests/test_sync.cpp
    tests/test_audio_player.cpp
    tests/test_audio_decoder.cpp
    tests/test_decoder.cpp
    tests/test_queue.cpp
    tests/test_ui_format.cpp
    tests/test_thumb_plan.cpp
    tests/test_subtitle_select.cpp
    tests/test_demux_retry.cpp
    tests/test_demuxer_switch.cpp
    tests/test_demuxer_seek.cpp
    tests/test_track_groups.cpp
    tests/test_pipeline_state.cpp
    tests/test_hls_variants.cpp
    tests/test_hls_master.cpp
    tests/test_keyframe_index.cpp
    tests/test_scrub_follow.cpp
    tests/test_hls_align.cpp
    tests/test_hls_markers.cpp
    tests/test_hls_report_html.cpp
    tests/test_hls_conform.cpp
    tests/test_dash_conform.cpp
    tests/test_cross_manifest.cpp
    tests/test_dash_json.cpp
    tests/test_dash_json_schema.cpp
    tests/test_dash_json_from_xml.cpp
    tests/test_dash_json_patch.cpp
    tests/test_json_doc.cpp
    tests/test_dash_json_play.cpp
    tests/test_frame_scan.cpp
    tests/test_loudness_meter.cpp
    tests/test_json_text.cpp
    tests/test_vmaf_cli.cpp
    tests/test_vmaf_report.cpp
    tests/test_vmaf_align.cpp
    tests/test_vmaf_analyzer.cpp
    tests/test_vmaf_color.cpp
    tests/test_vmaf_ladder.cpp
    tests/test_vmaf_pool.cpp
    tests/test_rtmp_input.cpp
    tests/test_vmaf_segments.cpp
    tests/test_file_hash.cpp
    tests/test_timeline_headers.cpp
    tests/test_timeline_model.cpp
    tests/test_timeline_axis.cpp
    tests/test_timeline_query.cpp
    tests/test_timeline_detect.cpp
    tests/test_timeline_build.cpp
    tests/test_timeline_doc.cpp
    tests/test_json_read.cpp
    tests/test_parse_bench.cpp
    tests/test_ladder_report_read.cpp
    tests/test_playlist_events.cpp
    tests/test_scte35.cpp
    tests/test_scte35_events.cpp
    tests/test_session_plan.cpp
    tests/test_session_fetch.cpp
    tests/test_timeline_media.cpp
    tests/test_timeline_cli.cpp
    tests/test_timeline_load.cpp
    tests/test_timeline_view.cpp
    tests/test_timeline_match.cpp
    tests/test_hls_seek_behaviour.cpp
    tests/test_synthetic_ladder.cpp
    tests/test_attribution_acceptance.cpp
    tests/test_attribution_session.cpp
    tests/SyntheticLadder.cpp
    src/Demuxer.cpp
    src/NetworkLogger.cpp
    src/NetDescribe.cpp
    src/NetProbe.cpp
    src/ManifestParser.cpp
    src/FrameInfo.cpp
    src/PixelView.cpp
    src/Scopes.cpp
    src/SubtitleDecoder.cpp
    src/Sync.cpp
    src/AudioPlayer.cpp
    src/AudioDecoder.cpp
    src/LoudnessTap.cpp
    src/Decoder.cpp
    src/UiFormat.cpp
    src/SubtitleSelect.cpp
    src/SidecarSubtitles.cpp
    src/ThumbPlan.cpp
    src/FfOpen.cpp
    src/DashGate.cpp
    src/HlsMaster.cpp
    src/HlsVariants.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/HlsReportHtml.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/DashMpd.cpp
    src/DashConform.cpp
    src/DashConformProbe.cpp
    src/DashJson.cpp
    src/DashJsonModel.cpp
    src/DashJsonFromXml.cpp
    src/DashJsonPatch.cpp
    src/JsonDoc.cpp
    src/DashJsonPlay.cpp
    src/DashXmlTree.cpp
    src/DashXmlCompare.cpp
    src/MpdJsonCli.cpp
    src/CrossManifest.cpp
    src/DemuxRetry.cpp
    src/TrackGroups.cpp
    src/PipelineState.cpp
    src/KeyframeIndex.cpp
    src/ScrubDecoder.cpp
    src/FrameScan.cpp
    src/LoudnessMeter.cpp
    src/JsonText.cpp
    src/VMAFCli.cpp
    src/VMAFReport.cpp
    src/VMAFAlign.cpp
    src/VMAFAnalyzer.cpp
    src/VMAFColor.cpp
    src/VMAFLadder.cpp
    src/VMAFPool.cpp
    src/VMAFProcess.cpp
    src/FileHash.cpp
    src/TimelineModel.cpp
    src/TimelineAxis.cpp
    src/TimelineQuery.cpp
    src/TimelineDetect.cpp
    src/TimelineBuild.cpp
    src/TimelineDoc.cpp
    src/JsonRead.cpp
    src/LadderReportRead.cpp
    src/PlaylistEvents.cpp
    src/Scte35.cpp
    src/Scte35Events.cpp
    src/SessionPlan.cpp
    src/TimelineMedia.cpp
    src/SessionFetch.cpp
    src/TimelineCli.cpp
    src/TimelineLoad.cpp
    src/TimelineView.cpp
    src/TimelineMatch.cpp
)

target_include_directories(mirage_tests PRIVATE
    src
    ${pugixml_SOURCE_DIR}/src
    ${miniaudio_SOURCE_DIR}
)

target_link_libraries(mirage_tests PRIVATE
    Catch2::Catch2WithMain
    PkgConfig::FFMPEG
    PkgConfig::VMAF
    pugixml
)

target_compile_definitions(mirage_tests PRIVATE
    MIRAGE_LIBVMAF_MODEL_DIR="${MIRAGE_LIBVMAF_MODEL_DIR}"
    # The built mirage_vmaf, which tests/test_vmaf_ladder.cpp runs as a program.
    MIRAGE_VMAF_PATH="$<TARGET_FILE:mirage_vmaf>"
    # The headless configuration leaves out the tests that need the player's
    # hardware (VideoToolbox decoding, tests/test_decoder.cpp).
    $<$<BOOL:${MIRAGE_HEADLESS}>:MIRAGE_HEADLESS>
)
add_dependencies(mirage_tests mirage_vmaf)

# mpd_parse_bench: the harness of eval/json-mpd/run_parse.py, which measures
# the sizes and the parse times of the XML and the JSON form of the same MPDs
# (DECISIONS.md P-107). No tool of Mirage's: its source is beside the tests',
# as snapshot_diff's is, and it is built in every configuration, the headless
# one included. mirage_mpdjson's sources without its main(); its repetition
# rule (tests/ParseBench.h) is unit-tested in tests/test_parse_bench.cpp.
add_executable(mpd_parse_bench
    tests/mpd_parse_bench.cpp
    src/MpdJsonCli.cpp
    src/DashJson.cpp
    src/DashJsonModel.cpp
    src/DashJsonFromXml.cpp
    src/DashJsonPatch.cpp
    src/JsonDoc.cpp
    src/DashXmlTree.cpp
    src/DashXmlCompare.cpp
    src/JsonRead.cpp
    src/DashMpd.cpp
    src/HlsConform.cpp
    src/HlsConformProbe.cpp
    src/HlsAlign.cpp
    src/HlsMarkers.cpp
    src/NetworkLogger.cpp
    src/JsonText.cpp
)

target_include_directories(mpd_parse_bench PRIVATE src tests)

target_link_libraries(mpd_parse_bench PRIVATE
    PkgConfig::FFMPEG
    pugixml
)

# The player's HW-vs-SW snapshot check, not in the headless configuration.
if(NOT MIRAGE_HEADLESS)
    # Small standalone: pixel-diff two PNGs via stb_image, used by
    # tests/pathb_snapshot_regression.sh to catch HW-vs-SW render drift.
    add_executable(snapshot_diff tests/snapshot_diff.cpp)
    target_include_directories(snapshot_diff PRIVATE ${stb_SOURCE_DIR})

    # Convenience target: run the HW-vs-SW visual regression check. Requires a
    # display (mirage opens a GLFW window) — not wired into ctest for this reason.
    #   cmake --build --preset macos-debug --target pathb_regression
    add_custom_target(pathb_regression
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/pathb_snapshot_regression.sh
                ${CMAKE_CURRENT_BINARY_DIR}
        DEPENDS mirage snapshot_diff
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Running HW vs SW snapshot regression check"
        USES_TERMINAL
    )
endif()

catch_discover_tests(mirage_tests)
