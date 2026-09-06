# Tests and build-android.ps1 read this file for the ORT pin.
set(TP_ONNXRUNTIME_VERSION "1.21.0")
set(TP_ONNXRUNTIME_WIN_X64_SHA256 "5c07bb2805cd666dda75fa9bfa60e75f2f90d478b952298dd9d55c00740d81bf")

# Device-only arm64 probe. Linked on Android, never this list.
set(TP_CORE_SOURCES
    Fonts.cpp
)
set(TP_SOURCES ${TP_CORE_SOURCES})
qt_add_library(TripPlannerCore STATIC ${TP_CORE_SOURCES})
target_include_directories(TripPlannerCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerCore PUBLIC
    TripPlannerToday
    TripPlannerLeaveBy
    TripPlannerPorts
    TripPlannerPack
    TripPlannerMemories
    TripPlannerScreening
    TripPlannerHost
    TripPlannerClient
    TripPlannerKit
    Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerCore)

function(tp_alias_resource abs alias)
    set_source_files_properties("${abs}" PROPERTIES QT_RESOURCE_ALIAS "${alias}")
endfunction()

set(TP_CLIENT_ASSETS "${CMAKE_SOURCE_DIR}/client")
tp_alias_resource("${TP_CLIENT_ASSETS}/fixtures/escape_day6.json" "fixtures/escape_day6.json")
tp_alias_resource("${TP_CLIENT_ASSETS}/fixtures/roadtrip_west.json" "fixtures/roadtrip_west.json")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/leaveby/walk_manifest.json" "assets/leaveby/walk_manifest.json")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/artwork/artwork_manifest.json" "assets/artwork/artwork_manifest.json")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/artwork/day4-halifax.830fb332.webp" "assets/artwork/day4-halifax.830fb332.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/captions/captions_manifest.json" "assets/captions/captions_manifest.json")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_port.webp" "assets/placeholders/plate_port.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_sea.webp" "assets/placeholders/plate_sea.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_embark.webp" "assets/placeholders/plate_embark.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_disembark.webp" "assets/placeholders/plate_disembark.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_drive.webp" "assets/placeholders/plate_drive.webp")
tp_alias_resource("${TP_CLIENT_ASSETS}/assets/placeholders/plate_rest.webp" "assets/placeholders/plate_rest.webp")
# I-2. The synced-collection pack, from kit/data where the curated packs live.
# `SyncedCollections::shipped()` reads it at this alias: a device has no source
# tree, and with no registry nothing may leave it.
set(TP_SYNC_PACK "${CMAKE_SOURCE_DIR}/kit/data/sync_collections/packs/2026.09.1.json")
tp_alias_resource("${TP_SYNC_PACK}" "assets/sync/synced_collections.json")
# Brief 19 PR 2. The screening model, and the one condition under which this
# build may claim to have one.
#
# The prompt table is committed and always ships: without it the backend has
# nothing to refuse with, and its refusal is the shipped behaviour. The weights
# are 89 MB, gitignored, and fetched by app/tools/fetch-models.ps1 under a
# pinned sha256, so a clean clone has the table and no model.
#
# TP_HAS_SCREEN_MODEL is defined only when the file is present AND the table's
# own model_sha256 is the hash of that exact file. Present-and-wrong is the
# dangerous state, not the absent one: a stale download beside a fresh table
# would produce scores, and scores from the wrong weights look exactly like
# scores from the right ones. Refusing the pair is `ready() == false`, which
# holds every item back, which is the same as having no model at all.
set(TP_SCREEN_PROMPTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/screen_prompts.json")
set(TP_SCREEN_MODEL "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/clip_vision_int8.onnx")
set(TP_SCREEN_RESOURCES "assets/models/screen_prompts.json")
#
# EXISTS is answered once, here, when the build system is generated. Fetching
# the weights afterwards and building again therefore changes nothing at all,
# because nothing re-runs this block - so the absent case says so out loud
# rather than staying silent, which is how a developer who did everything right
# ends up staring at a share control that will not turn on.
set(TP_HAS_SCREEN_MODEL OFF)
if(NOT EXISTS "${TP_SCREEN_MODEL}")
    message(STATUS
        "No screening model: app/assets/models/clip_vision_int8.onnx is absent. "
        "Every item is held back and share stays unavailable, which is a shipped "
        "state. To enable it, run app/tools/fetch-models.ps1 and then configure again "
        "- the model is only looked for at configure time, so building again is not enough.")
endif()
if(EXISTS "${TP_SCREEN_MODEL}" AND EXISTS "${TP_SCREEN_PROMPTS}")
    file(SHA256 "${TP_SCREEN_MODEL}" _tp_screen_model_sha)
    file(READ "${TP_SCREEN_PROMPTS}" _tp_screen_prompts_json)
    string(JSON _tp_screen_pin ERROR_VARIABLE _tp_screen_json_error
        GET "${_tp_screen_prompts_json}" "model_sha256")
    if(_tp_screen_json_error)
        message(WARNING "screen_prompts.json names no model_sha256; screening stays unavailable")
    elseif(_tp_screen_pin STREQUAL _tp_screen_model_sha)
        set(TP_HAS_SCREEN_MODEL ON)
        list(APPEND TP_SCREEN_RESOURCES "assets/models/clip_vision_int8.onnx")
    else()
        message(WARNING
            "clip_vision_int8.onnx does not match screen_prompts.json's model_sha256; "
            "screening stays unavailable. Re-run app/tools/fetch-models.ps1.")
    endif()
endif()

qt_add_qml_module(TripPlannerCore
    URI TripPlanner
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
        TripPlanner.Today
        TripPlanner.LeaveBy
        TripPlanner.Ports
        TripPlanner.Pack
        TripPlanner.Memories
        TripPlanner.Screening
        TripPlanner.Skin
    QML_FILES
        qml/main.qml
        qml/AppFrame.qml
        qml/StubScreen.qml
        qml/components/JillBottomNav.qml
        qml/components/PersistentFrame.qml
        qml/components/NavIcon.qml
        qml/components/MemoryDetail.qml
        qml/components/PersonSearch.qml
        qml/components/ReviewTray.qml
        qml/components/ReviewBanner.qml
    RESOURCES
        ${TP_CLIENT_ASSETS}/fixtures/escape_day6.json
        ${TP_CLIENT_ASSETS}/fixtures/roadtrip_west.json
        ${TP_CLIENT_ASSETS}/assets/leaveby/walk_manifest.json
        ${TP_SYNC_PACK}
        ${TP_CLIENT_ASSETS}/assets/artwork/artwork_manifest.json
        ${TP_CLIENT_ASSETS}/assets/captions/captions_manifest.json
        ${TP_CLIENT_ASSETS}/assets/artwork/day4-halifax.830fb332.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_port.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_sea.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_embark.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_disembark.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_drive.webp
        ${TP_CLIENT_ASSETS}/assets/placeholders/plate_rest.webp
        assets/icons/capture_mic.png
        assets/icons/capture_camera.png
        assets/icons/capture_video.png
        assets/fonts/SourceSerif4-Regular.otf
        assets/fonts/SourceSerif4-Semibold.otf
        assets/fonts/SourceSerif4-Bold.otf
        assets/fonts/Inter-Regular.ttf
        assets/fonts/Inter-Medium.ttf
        assets/fonts/Inter-SemiBold.ttf
        assets/fonts/Inter-Italic.ttf
        assets/fonts/DancingScript-Regular.ttf
        assets/models/yunet.onnx
        assets/models/sface.onnx
        assets/models/ocec.onnx
        assets/models/probe_face.jpg
        ${TP_SCREEN_RESOURCES}
)

qt_add_library(TripPlannerAttach STATIC SessionAttach.cpp)
target_include_directories(TripPlannerAttach PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerAttach PUBLIC TripPlannerNetwork TripPlannerCore)

find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)
qt_add_executable(TripPlannerApp main.cpp)
target_sources(TripPlannerApp PRIVATE
    "${CMAKE_SOURCE_DIR}/client/capture/QtMediaSource.cpp"
    "${CMAKE_SOURCE_DIR}/client/capture/QtScreenMedia.cpp"
    "${CMAKE_SOURCE_DIR}/client/faces/OnnxFaceBackend.cpp"
    "${CMAKE_SOURCE_DIR}/client/faces/OrtSession.cpp"
    "${CMAKE_SOURCE_DIR}/client/capture/OcecEyeBackend.cpp"
    "${CMAKE_SOURCE_DIR}/client/screening/OnnxScreenBackend.cpp")
if(TP_HAS_SCREEN_MODEL)
    target_compile_definitions(TripPlannerApp PRIVATE TP_HAS_SCREEN_MODEL)
endif()
target_link_libraries(TripPlannerApp PRIVATE
    TripPlannerCore TripPlannerCoreplugin
    TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMemoriesplugin TripPlannerScreeningplugin TripPlannerClientplugin
    TripPlannerNetwork TripPlannerAttach
    Qt6::Multimedia)

if(WIN32)
    target_sources(TripPlannerApp PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.rc")
    set(TP_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.ico")
    set(TP_APP_ICON_MASTER "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/app-icon-master.png")
    set_source_files_properties(
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.rc"
        PROPERTIES OBJECT_DEPENDS "${TP_APP_ICON}")
endif()

if(ANDROID)
    set(QT_ANDROID_ABIS "arm64-v8a")
    set_target_properties(TripPlannerApp PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_ABIS "arm64-v8a"
        QT_ANDROID_PACKAGE_NAME "com.kelbyvp.tripplanner"
        QT_ANDROID_MIN_SDK_VERSION 33
        QT_ANDROID_TARGET_SDK_VERSION 35)
endif()

if(ANDROID)
    target_sources(TripPlannerApp PRIVATE FaceProbe.cpp)
    set(_tp_ort_inc "")
    if(DEFINED TP_ORT_INCLUDE AND EXISTS "${TP_ORT_INCLUDE}/onnxruntime_cxx_api.h")
        set(_tp_ort_inc "${TP_ORT_INCLUDE}")
    endif()
    if(NOT _tp_ort_inc)
        set(_tp_ort_cache "$ENV{LOCALAPPDATA}/TripPlanner/ort-cache")
        if(EXISTS "${_tp_ort_cache}")
            file(GLOB_RECURSE _tp_ort_hxx "${_tp_ort_cache}/*.h")
            foreach(_h IN LISTS _tp_ort_hxx)
                get_filename_component(_tp_ort_name "${_h}" NAME)
                if(_tp_ort_name STREQUAL "onnxruntime_cxx_api.h")
                    get_filename_component(_tp_ort_inc "${_h}" DIRECTORY)
                    break()
                endif()
            endforeach()
        endif()
    endif()
    if(NOT _tp_ort_inc)
        set(_tp_gradle_ort
            "$ENV{USERPROFILE}/.gradle/caches/modules-2/files-2.1/com.microsoft.onnxruntime/onnxruntime-android")
        file(GLOB_RECURSE _tp_aars "${_tp_gradle_ort}/*.aar")
        set(_tp_aar "")
        foreach(_cand IN LISTS _tp_aars)
            if(_cand MATCHES "${TP_ONNXRUNTIME_VERSION}")
                set(_tp_aar "${_cand}")
                break()
            endif()
        endforeach()
        if(NOT _tp_aar)
            message(FATAL_ERROR "ONNX Runtime headers missing for pin ${TP_ONNXRUNTIME_VERSION}")
        endif()
        set(_tp_ort_extract "${CMAKE_BINARY_DIR}/ort-aar-prefab")
        file(MAKE_DIRECTORY "${_tp_ort_extract}")
        file(ARCHIVE_EXTRACT INPUT "${_tp_aar}" DESTINATION "${_tp_ort_extract}")
        if(EXISTS "${_tp_ort_extract}/headers/onnxruntime_cxx_api.h")
            set(_tp_ort_inc "${_tp_ort_extract}/headers")
        else()
            file(GLOB_RECURSE _tp_ort_hxx2 "${_tp_ort_extract}/*.h")
            foreach(_h IN LISTS _tp_ort_hxx2)
                get_filename_component(_tp_ort_name2 "${_h}" NAME)
                if(_tp_ort_name2 STREQUAL "onnxruntime_cxx_api.h")
                    get_filename_component(_tp_ort_inc "${_h}" DIRECTORY)
                    break()
                endif()
            endforeach()
        endif()
    endif()
    if(NOT _tp_ort_inc)
        message(FATAL_ERROR "ONNX Runtime headers missing for pin ${TP_ONNXRUNTIME_VERSION}")
    endif()
    target_include_directories(TripPlannerApp PRIVATE "${_tp_ort_inc}")
    target_compile_definitions(TripPlannerApp PRIVATE ORT_API_MANUAL_INIT TP_HAS_ORT)
    target_link_libraries(TripPlannerApp PRIVATE dl log)
endif()

foreach(_tp_target TripPlannerCore TripPlannerAttach TripPlannerApp)
    get_target_property(_tp_libs ${_tp_target} LINK_LIBRARIES)
    if(NOT _tp_libs)
        get_target_property(_tp_libs ${_tp_target} INTERFACE_LINK_LIBRARIES)
    endif()
    foreach(_lib IN LISTS _tp_libs)
        if(_lib MATCHES "Http|WebSockets|RemoteObjects")
            message(FATAL_ERROR "Brief 06b forbids ${_lib}")
        endif()
        if((_tp_target STREQUAL "TripPlannerCore") AND _lib MATCHES "(Qt6|Qt)::Network")
            message(FATAL_ERROR "${_tp_target} must not link ${_lib} directly")
        endif()
    endforeach()
endforeach()

if(TP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(TARGETS TripPlannerApp
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployQtRuntime.cmake")
