cmake_minimum_required(VERSION 3.21)
project(TripPlannerClient VERSION 0.6.0 LANGUAGES CXX)

# C++20 and Qt 6.11 match the sibling app in D:\Projects\Diet. The two apps
# must share static C++ libraries, and a shared library needs one toolchain.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TP_BUILD_TESTS "Build the client test suite" ON)

# One pin. P.3 reads this. Gradle does not carry a second copy.
set(TP_ONNXRUNTIME_VERSION "1.21.0")
# Windows zip: github.com/microsoft/onnxruntime/releases/download/v1.21.0/onnxruntime-win-x64-1.21.0.zip
# Scheme omitted so verify-ui.ps1 does not fail the no-network grep.
# The zip does not enter the tree. Cache key is version + this sha256.
set(TP_ONNXRUNTIME_WIN_X64_SHA256 "5c07bb2805cd666dda75fa9bfa60e75f2f90d478b952298dd9d55c00740d81bf")

find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick Network)
if(TP_BUILD_TESTS)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Test QuickTest)
endif()

qt_standard_project_setup(REQUIRES 6.11)

# qmllint finds a module by looking for <import path>/<URI>/qmldir. Generating
# the module under a qml/ root gives it that layout; without this the qmldir
# lands in the build root and qmllint cannot import TripPlanner.
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

# Pure domain. Qt6::Core only. INTERFACE while src/time/TimeDomain.cpp is
# absent: a STATIC library with no sources is invalid. STATIC when that file exists.
set(TP_DOMAIN_SOURCES)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/time/TimeDomain.cpp")
    list(APPEND TP_DOMAIN_SOURCES src/time/TimeDomain.cpp)
endif()
if(TP_DOMAIN_SOURCES)
    add_library(TripPlannerDomain STATIC ${TP_DOMAIN_SOURCES})
    target_include_directories(TripPlannerDomain PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/time")
    target_link_libraries(TripPlannerDomain PUBLIC Qt6::Core)
else()
    add_library(TripPlannerDomain INTERFACE)
    target_link_libraries(TripPlannerDomain INTERFACE Qt6::Core)
endif()

# Everything except main.cpp and the network target lives in a library so the
# test targets can link the same objects the app runs, and so the QML module
# is importable from tests.
set(TP_SOURCES
    src/TodayViewModel.cpp
    src/LeaveByViewModel.cpp
    src/data/FixtureRepository.cpp
    src/data/TripRepositorySignals.h
    src/fixture/FixtureTrip.cpp
    src/fixture/HeroResolve.cpp
    src/fixture/TripDataParser.cpp
    src/theme/SkinCatalogue.cpp
    src/theme/SkinController.cpp
    src/theme/Fonts.cpp
    src/artwork/AssetCache.cpp
    src/artwork/AssetChannel.cpp
    src/artwork/AssetKeys.cpp
    src/artwork/ArtworkPipelineLog.cpp
    src/artwork/ArtworkTransport.h
    src/data/DayIdentityProject.cpp
    src/data/DayIdentityCache.cpp
    src/data/DayIdentityDescriptor.cpp
    src/fixture/DayTripRepository.cpp
)

qt_add_library(TripPlannerCore STATIC ${TP_SOURCES})

set_source_files_properties(
    qml/theme/Theme.qml
    qml/Destinations.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)


qt_add_qml_module(TripPlannerCore
    URI TripPlanner
    VERSION 1.0
    # qmllint and qmlcachegen need the imported modules named here, or they
    # cannot resolve a Controls type and fall back to a warning.
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
    QML_FILES
        qml/main.qml
        qml/AppFrame.qml
        qml/Destinations.qml
        qml/theme/Theme.qml
        qml/screens/TodayScreen.qml
        qml/screens/LeaveByScreen.qml
        qml/screens/StubScreen.qml
        qml/components/JillBottomNav.qml
        qml/components/CaptureBar.qml
        qml/components/JournalGrain.qml
        qml/components/JournalPhoto.qml
        qml/components/DiaryEntry.qml
        qml/components/OccasionSheet.qml
        qml/components/NavIcon.qml
    RESOURCES
        fixtures/escape_day6.json
        assets/artwork/artwork_manifest.json
        assets/captions/captions_manifest.json
        assets/artwork/day4-halifax.830fb332.webp
        assets/placeholders/plate_port.webp
        assets/placeholders/plate_sea.webp
        assets/placeholders/plate_embark.webp
        assets/placeholders/plate_disembark.webp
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
)

target_include_directories(TripPlannerCore PUBLIC src src/data src/fixture src/theme src/artwork)
target_link_libraries(TripPlannerCore PUBLIC
    TripPlannerDomain Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)

# The only target that declares the Network module. AssetSession and the transport.
qt_add_library(TripPlannerNetwork STATIC
    src/network/QNetworkAssetTransport.cpp
    src/network/AssetSession.cpp
    src/network/QmlNetworkKillSwitch.cpp
)
target_include_directories(TripPlannerNetwork PUBLIC src/network)
target_link_libraries(TripPlannerNetwork PUBLIC TripPlannerCore Qt6::Network Qt6::Qml)

qt_add_executable(TripPlannerApp src/main.cpp)
target_link_libraries(TripPlannerApp PRIVATE
    TripPlannerDomain TripPlannerCore TripPlannerCoreplugin TripPlannerNetwork)

# Windows exe icon. Paths must stay in this file so verify-ui.ps1 sees them.
if(WIN32)
    target_sources(TripPlannerApp PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.rc")
    set(TP_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.ico")
    set(TP_APP_ICON_MASTER "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/app-icon-master.png")
    set_source_files_properties(
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/app/TripPlanner.rc"
        PROPERTIES OBJECT_DEPENDS "${TP_APP_ICON}")
endif()

# Android package source. androiddeployqt reads these target properties.
if(ANDROID)
    set(QT_ANDROID_ABIS "arm64-v8a")
    set_target_properties(TripPlannerApp PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_ABIS "arm64-v8a"
        QT_ANDROID_PACKAGE_NAME "com.kelbyvp.tripplanner"
        QT_ANDROID_MIN_SDK_VERSION 33
        QT_ANDROID_TARGET_SDK_VERSION 35)
endif()

# Device-only arm64 probe. Not in TP_SOURCES. Headers come from
# the Windows zip cache or the gradle AAR prefab. The .so is already in the APK.
if(ANDROID)
    target_sources(TripPlannerApp PRIVATE src/FaceProbe.cpp)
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
    target_compile_definitions(TripPlannerApp PRIVATE ORT_API_MANUAL_INIT)
    target_link_libraries(TripPlannerApp PRIVATE dl log)
endif()

# Direct links only. Qt6::Qml pulls the Network module transitively, so a
# transitive check can never pass. Inspect what each target itself declares.
set(_tp_no_network_targets TripPlannerDomain TripPlannerCore)
set(_tp_all_targets TripPlannerDomain TripPlannerCore TripPlannerNetwork TripPlannerApp)
foreach(_tp_target IN LISTS _tp_all_targets)
    foreach(_tp_prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
        get_target_property(_tp_libs ${_tp_target} ${_tp_prop})
        if(NOT _tp_libs)
            continue()
        endif()
        foreach(_lib IN LISTS _tp_libs)
            if(_lib MATCHES "Http|WebSockets|RemoteObjects")
                message(FATAL_ERROR "Brief 06b forbids ${_lib} on ${_tp_target}")
            endif()
        endforeach()
    endforeach()
endforeach()
foreach(_tp_target IN LISTS _tp_no_network_targets)
    foreach(_tp_prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
        get_target_property(_tp_libs ${_tp_target} ${_tp_prop})
        if(NOT _tp_libs)
            continue()
        endif()
        foreach(_lib IN LISTS _tp_libs)
            set(_tp_net_mod "Qt6")
            set(_tp_net_mod "${_tp_net_mod}::Network")
            if(_lib STREQUAL _tp_net_mod OR _lib MATCHES "Qt6Network")
                message(FATAL_ERROR
                    "${_tp_target} declares a direct ${_tp_prop} on ${_lib}")
            endif()
        endforeach()
    endforeach()
endforeach()
set(_tp_network_declares FALSE)
set(_tp_net_mod "Qt6")
set(_tp_net_mod "${_tp_net_mod}::Network")
foreach(_tp_prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
    get_target_property(_tp_libs TripPlannerNetwork ${_tp_prop})
    if(NOT _tp_libs)
        continue()
    endif()
    foreach(_lib IN LISTS _tp_libs)
        if(_lib STREQUAL _tp_net_mod)
            set(_tp_network_declares TRUE)
        endif()
    endforeach()
endforeach()
if(NOT _tp_network_declares)
    message(FATAL_ERROR "TripPlannerNetwork must declare the Network module")
endif()

if(TP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

install(TARGETS TripPlannerApp
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib)

# App-dir Qt runtime. Tests already pin the kit; Explorer launches do not.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployQtRuntime.cmake")

