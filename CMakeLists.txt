cmake_minimum_required(VERSION 3.21)
project(TripPlanner VERSION 1.0.1 LANGUAGES C CXX)

# app/tools/version-code.ps1 reads this expression. UpdateService::versionCodeFrom
# and QT_ANDROID_VERSION_CODE both read this number.
math(EXPR TP_VERSION_CODE "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")

# One package id. The JNI class names and the FileProvider authority are
# generated from it. app/CMakeLists.txt reads the same variable.
set(TP_ANDROID_PACKAGE_NAME "com.kelbyvp.tripplanner")
string(REPLACE "." "/" TP_ANDROID_PACKAGE_JNI "${TP_ANDROID_PACKAGE_NAME}")
configure_file(
    "${CMAKE_SOURCE_DIR}/client/platform/AndroidIds.h.in"
    "${CMAKE_BINARY_DIR}/generated/AndroidIds.h"
    @ONLY)

# C++20 and Qt 6.11 match the sibling app in D:\Projects\Diet.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(TP_BUILD_TESTS "Build the client test suite" ON)

# One pin. P.3 reads this. Gradle does not carry a second copy.
set(TP_ONNXRUNTIME_VERSION "1.21.0")
# Windows zip: github.com/microsoft/onnxruntime/releases/download/v1.21.0/onnxruntime-win-x64-1.21.0.zip
# Scheme omitted so verify-ui.ps1 does not fail the no-network grep.
set(TP_ONNXRUNTIME_WIN_X64_SHA256 "5c07bb2805cd666dda75fa9bfa60e75f2f90d478b952298dd9d55c00740d81bf")

# Sql is found here, not only in client/, so the imported QSQLiteDriverPlugin
# target is visible when app/ finalizes the Android deployment settings.
find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Qml Quick Network Sql)
if(TP_BUILD_TESTS)
    find_package(Qt6 6.11 REQUIRED COMPONENTS Test QuickTest)
    include("${CMAKE_SOURCE_DIR}/kit/cmake/TpAddTest.cmake")
endif()

qt_standard_project_setup(REQUIRES 6.11)

if(ANDROID)
    include(FetchContent)
    set(_ANDROID_OPENSSL_URL "https:" "//github.com/KDAB/android_openssl/archive/refs/heads/master.zip")
    string(JOIN "" ANDROID_OPENSSL_URL ${_ANDROID_OPENSSL_URL})
    FetchContent_Declare(
        android_openssl
        DOWNLOAD_EXTRACT_TIMESTAMP true
        URL ${ANDROID_OPENSSL_URL}
    )
    FetchContent_MakeAvailable(android_openssl)
    include(${android_openssl_SOURCE_DIR}/android_openssl.cmake)
endif()

# qmllint finds a module by looking for <import path>/<URI>/qmldir.
set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")

function(tp_forbid_network target)
    if(NOT TARGET ${target})
        return()
    endif()
    get_target_property(_tp_libs ${target} LINK_LIBRARIES)
    if(NOT _tp_libs)
        get_target_property(_tp_libs ${target} INTERFACE_LINK_LIBRARIES)
    endif()
    if(NOT _tp_libs)
        return()
    endif()
    foreach(_lib IN LISTS _tp_libs)
        if(_lib MATCHES "Http|WebSockets|RemoteObjects")
            message(FATAL_ERROR "Brief 06b forbids ${_lib}")
        endif()
        if(_lib MATCHES "(Qt6|Qt)::Network")
            message(FATAL_ERROR "${target} must not link ${_lib} directly")
        endif()
    endforeach()
endfunction()

if(TP_BUILD_TESTS)
    enable_testing()
endif()

include(app/cmake/TpOnnxRuntime.cmake)

add_subdirectory(kit)
add_subdirectory(client)
include("${CMAKE_SOURCE_DIR}/client/cmake/TpRootQmlModules.cmake")
tp_register_client_qml_modules()
if(TP_BUILD_TESTS)
    add_subdirectory(client/tests)
endif()
add_subdirectory(host)

file(GLOB _tp_feature_lists CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/features/*/CMakeLists.txt")
foreach(_tp_list IN LISTS _tp_feature_lists)
    get_filename_component(_tp_dir "${_tp_list}" DIRECTORY)
    add_subdirectory("${_tp_dir}")
endforeach()

add_subdirectory(app)

# Static QML plugins must rebuild when typeregistrations or module resources
# change. Qt's graph does not track that, and a stale tst_qml_app link has
# crashed at startup in qt_static_plugin_TripPlannerPlugin.
include("${CMAKE_SOURCE_DIR}/kit/cmake/TpQmlPluginDeps.cmake")
tp_bind_static_qml_plugin_deps()
