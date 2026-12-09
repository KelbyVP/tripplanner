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
    TripPlannerPlan
    TripPlannerPorts
    TripPlannerPack
    TripPlannerMoney
    TripPlannerInTown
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
tp_alias_resource("${TP_CLIENT_ASSETS}/fixtures/escape_full_journey.json" "fixtures/escape_full_journey.json")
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
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/TpOnnxRuntime.cmake")

# TravelItemSection and TravelItemCard live in features/travel/qml. Listing
# that path from this directory makes qmlcachegen emit "..". Adding them with
# qt_target_qml_sources from the repository root cycles the cache .cpp through
# a tooling target. The link is the same file. The qrc path stays
# qml/components/. The bytes stay in features/travel/qml.
function(tp_link_qml_file src dest)
    # A hard link has no target to resolve, so compare bytes. git replaces
    # files on checkout, which breaks the link; relink whenever the bytes
    # differ so the module never compiles a stale copy. Editing src re-runs
    # configure through CMAKE_CONFIGURE_DEPENDS.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${src}")
    if(EXISTS "${dest}")
        file(SHA256 "${src}" _src_hash)
        file(SHA256 "${dest}" _dest_hash)
        if(_src_hash STREQUAL _dest_hash)
            return()
        endif()
        file(REMOVE "${dest}")
    endif()
    file(CREATE_LINK "${src}" "${dest}")
endfunction()
tp_link_qml_file(
    "${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemSection.qml"
    "${CMAKE_CURRENT_SOURCE_DIR}/qml/components/TravelItemSection.qml")
tp_link_qml_file(
    "${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemCard.qml"
    "${CMAKE_CURRENT_SOURCE_DIR}/qml/components/TravelItemCard.qml")

qt_add_qml_module(TripPlannerCore
    URI TripPlanner
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
        TripPlanner.Today
        TripPlanner.Skin
    QML_FILES
        qml/main.qml
        qml/AppFrame.qml
        qml/MemoriesHost.qml
        qml/components/BottomNav.qml
        qml/components/PersistentFrame.qml
        qml/components/NavIcon.qml
        qml/components/ReviewBanner.qml
        qml/components/TravelItemSection.qml
        qml/components/TravelItemCard.qml
    RESOURCES
        ${TP_CLIENT_ASSETS}/fixtures/escape_day6.json
        ${TP_CLIENT_ASSETS}/fixtures/escape_full_journey.json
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
        assets/icons/app/app-icon-master.png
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

# Detail, search, and the review tray open from the Memories tab. They used
# to register with the shell module, so every cold open paid for them.
qt_add_library(TripPlannerMemoryOverlays STATIC)
target_link_libraries(TripPlannerMemoryOverlays PUBLIC
    TripPlannerMemories
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Multimedia)
tp_forbid_network(TripPlannerMemoryOverlays)
qt_add_qml_module(TripPlannerMemoryOverlays
    URI TripPlanner.MemoryOverlays
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtMultimedia
        TripPlanner.Skin
        TripPlanner.Memories
    QML_FILES
        qml/components/PersonSearch.qml
        qml/components/ReviewTray.qml
)

qt_add_executable(TripPlannerApp main.cpp AppServices.cpp)
target_compile_definitions(TripPlannerApp PRIVATE TP_APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(TripPlannerApp PRIVATE
    TripPlannerCore TripPlannerCoreplugin
    TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerLeaveByUiplugin TripPlannerPlanplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerPrepareplugin TripPlannerMoneyplugin TripPlannerInTownplugin TripPlannerMemoriesplugin TripPlannerMemoriesUiplugin TripPlannerMemoryOverlaysplugin TripPlannerCaptureUiplugin TripPlannerScreeningplugin TripPlannerSkinplugin TripPlannerOverlaysplugin TripPlannerRouteMapplugin
    TripPlannerMediaQt TripPlannerOnnx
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
        QT_ANDROID_PACKAGE_NAME "${TP_ANDROID_PACKAGE_NAME}"
        QT_ANDROID_APP_NAME "Are We There Yet"
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE ${TP_VERSION_CODE}
        QT_ANDROID_MIN_SDK_VERSION 33
        QT_ANDROID_TARGET_SDK_VERSION 35)
    add_android_openssl_libraries(TripPlannerApp)
    find_package(Qt6 6.11 REQUIRED COMPONENTS CorePrivate)
    target_link_libraries(TripPlannerApp PRIVATE Qt6::CorePrivate)
endif()

if(ANDROID)
    target_sources(TripPlannerApp PRIVATE FaceProbe.cpp)
endif()

# The runtime, on the target. Discovery already answered where it is; this is
# the only place that says what to do with it, and the two platforms differ in
# exactly one way: Android dlopen's the shared library at run time and Windows
# links the import library, so ORT_API_MANUAL_INIT belongs to the Android arm
# alone. Defining it on Windows would leave Ort::GetApi() pointing at nothing.
if(TP_HAS_ORT_RUNTIME)
    if(ANDROID)
        target_link_libraries(TripPlannerApp PRIVATE dl log)
    else()
        target_link_libraries(TripPlannerApp PRIVATE "${TP_ORT_IMPORT_LIB}")
        # Beside the exe, because that is where Windows looks and where
        # app/tools/launch.ps1 sets the working directory. Copied on every build
        # rather than once at configure time: a cleaned build directory keeps
        # the exe and the DLL together or the app does not start.
        add_custom_command(TARGET TripPlannerApp POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${TP_ORT_SHARED_LIB}" "$<TARGET_FILE_DIR:TripPlannerApp>"
            COMMENT "onnxruntime.dll beside TripPlannerApp.exe")
    endif()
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
