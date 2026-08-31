# Pin the compile-kit Qt next to TripPlannerApp.exe.
# Why: Explorer and shortcuts start the raw build-tree exe. Tests already
# prepend Qt6::qmake's bin and copy qt.conf; the app target did not.
# Ambient PATH can supply another Qt (C:\Program Files\Perforce is 6.5.3;
# C:\Qt\6.10 and 6.11 also sit on this machine). The loader then dies
# with Entry Point Not Found on AOTCompiledContext::constructValueType.
# Never hardcode a kit version here.

if(NOT WIN32)
    return()
endif()

if(NOT TARGET TripPlannerApp)
    message(FATAL_ERROR "DeployQtRuntime.cmake expects target TripPlannerApp.")
endif()

set(_tp_qt_bin "")
if(TARGET Qt6::qmake)
    get_target_property(_tp_qmake Qt6::qmake IMPORTED_LOCATION)
    if(_tp_qmake)
        get_filename_component(_tp_qt_bin "${_tp_qmake}" DIRECTORY)
    endif()
endif()
if(NOT _tp_qt_bin AND DEFINED QT6_INSTALL_PREFIX AND DEFINED QT6_INSTALL_BINS)
    set(_tp_qt_bin "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
endif()
if(NOT _tp_qt_bin)
    message(FATAL_ERROR "Cannot derive the Qt bin directory for TripPlannerApp.")
endif()

get_filename_component(_tp_qt_prefix "${_tp_qt_bin}" DIRECTORY)
file(TO_CMAKE_PATH "${_tp_qt_prefix}" _tp_qt_prefix)

set(_tp_app_qt_conf "${CMAKE_BINARY_DIR}/tp_app_qt.conf")
file(WRITE "${_tp_app_qt_conf}" "[Paths]\nPrefix=${_tp_qt_prefix}\n")

find_program(_tp_windeployqt
    NAMES windeployqt6 windeployqt
    HINTS "${_tp_qt_bin}"
    NO_DEFAULT_PATH)
if(NOT _tp_windeployqt)
    message(FATAL_ERROR "windeployqt not found in ${_tp_qt_bin}")
endif()

find_program(_tp_qtpaths
    NAMES qtpaths6 qtpaths
    HINTS "${_tp_qt_bin}"
    NO_DEFAULT_PATH)
if(NOT _tp_qtpaths)
    message(FATAL_ERROR "qtpaths not found in ${_tp_qt_bin}")
endif()

get_filename_component(_tp_qml_src "${CMAKE_CURRENT_LIST_DIR}/../qml" ABSOLUTE)
# CameraView.qml imports QtMultimedia; app/qml does not, so windeployqt
# would skip Qt6MultimediaQuick.dll and the smoke load would fail.
get_filename_component(_tp_client_qml "${CMAKE_CURRENT_LIST_DIR}/../../client/qml" ABSOLUTE)

# windeployqt writes Prefix=.; overwrite with the compile-kit Prefix after.
# Local DLLs still win the Windows loader (app dir before PATH).
add_custom_command(TARGET TripPlannerApp POST_BUILD
    COMMAND "${_tp_windeployqt}"
        --no-translations
        --no-compiler-runtime
        --no-opengl-sw
        --include-plugins qoffscreen
        --qtpaths "${_tp_qtpaths}"
        --qmldir "${_tp_qml_src}"
        --qmldir "${_tp_client_qml}"
        "$<TARGET_FILE:TripPlannerApp>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${_tp_app_qt_conf}"
        "$<TARGET_FILE_DIR:TripPlannerApp>/qt.conf"
    COMMENT "Deploy compile-kit Qt runtime beside TripPlannerApp"
    VERBATIM)
