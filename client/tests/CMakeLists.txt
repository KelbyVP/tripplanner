# Brief 06 client tests. Qt Test for C++ seams, Qt Quick Test for QML behavior.
# The fixture is read from the source tree so a test never depends on a deployed
# resource. design fixture - not sync still holds: no network, no PocketBase.

set(TP_FIXTURE_JSON "${CMAKE_CURRENT_SOURCE_DIR}/../fixtures/escape_day6.json")
set(TP_CLIENT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

# On Windows the Qt DLLs are not on PATH, so a test binary dies with a loader
# error before main() runs. Derive the Qt bin directory from the imported qmake
# target and prepend it to PATH for every test. Never hardcode a Qt version.
set(TP_QT_BIN_DIR "")
if(TARGET Qt6::qmake)
    get_target_property(_tp_qmake_exe Qt6::qmake IMPORTED_LOCATION)
    if(_tp_qmake_exe)
        get_filename_component(TP_QT_BIN_DIR "${_tp_qmake_exe}" DIRECTORY)
    endif()
endif()
if(NOT TP_QT_BIN_DIR AND DEFINED QT6_INSTALL_PREFIX AND DEFINED QT6_INSTALL_BINS)
    set(TP_QT_BIN_DIR "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
endif()
if(NOT TP_QT_BIN_DIR AND DEFINED _qt_bin_dir)
    set(TP_QT_BIN_DIR "${_qt_bin_dir}")
endif()
if(NOT TP_QT_BIN_DIR)
    message(FATAL_ERROR "Cannot derive the Qt bin directory for the test PATH.")
endif()
# ENVIRONMENT_MODIFICATION splits on ';', so give it the native separator form.
file(TO_NATIVE_PATH "${TP_QT_BIN_DIR}" TP_QT_BIN_DIR_NATIVE)

# The DLL path alone is not enough. Qt also has to find the platforms/ plugin
# directory, or QGuiApplication aborts with "no Qt platform plugin could be
# initialized". A qt.conf beside each test binary carries the Qt prefix, so a
# by-hand run finds the platform plugin.
get_filename_component(TP_QT_PREFIX "${TP_QT_BIN_DIR}" DIRECTORY)
set(TP_QT_CONF "${CMAKE_CURRENT_BINARY_DIR}/tp_qt.conf")
file(WRITE "${TP_QT_CONF}" "[Paths]\nPrefix=${TP_QT_PREFIX}\n")

# Qt writes a fatal message to a modal message box when a console looks absent.
# A modal box blocks an automated gate for ever, so force stderr logging. The
# run then fails with a non-zero exit code instead of waiting for a click.
set(TP_TEST_ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen"
    "QT_ASSUME_STDERR_HAS_CONSOLE=1"
    "QT_FORCE_STDERR_LOGGING=1"
    "QT_LOGGING_TO_CONSOLE=1")

# Applies the headless platform and the Qt DLL path to one ctest test.
function(tp_set_test_environment name)
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "${TP_TEST_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${TP_QT_BIN_DIR_NATIVE}"
        # Backstop: no test may stall the gate, whatever the cause.
        TIMEOUT 120)
endfunction()

# Puts a qt.conf beside the test binary so a by-hand run finds the plugins.
function(tp_install_qt_conf name)
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${TP_QT_CONF}" "$<TARGET_FILE_DIR:${name}>/qt.conf"
        VERBATIM)
endfunction()

function(tp_add_cpp_test name source)
    qt_add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE TripPlannerCore TripPlannerCoreplugin Qt6::Test)
    target_compile_definitions(${name} PRIVATE
        TP_FIXTURE_JSON="${TP_FIXTURE_JSON}"
        TP_CLIENT_ROOT="${TP_CLIENT_ROOT}")
    add_test(NAME ${name} COMMAND ${name})
    # Qt Test needs a platform plugin; the gate runs headless.
    tp_set_test_environment(${name})
    tp_install_qt_conf(${name})
endfunction()

tp_add_cpp_test(tst_fixture_trip tst_fixture_trip.cpp)
tp_add_cpp_test(tst_skin_catalogue tst_skin_catalogue.cpp)
tp_add_cpp_test(tst_today_view_model tst_today_view_model.cpp)
tp_add_cpp_test(tst_leave_by_view_model tst_leave_by_view_model.cpp)
tp_add_cpp_test(tst_hero_chrome tst_hero_chrome.cpp)

# Seam: last-good caption text. Fake transport. No Network module.
tp_add_cpp_test(tst_caption_channel tst_caption_channel.cpp)
target_include_directories(tst_caption_channel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Seam 1: fake transport. Do not link the Network module on this binary.
tp_add_cpp_test(tst_artwork_transport tst_artwork_transport.cpp)
target_include_directories(tst_artwork_transport PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Seam 5: on-device cache. Temp root. No Network module.
tp_add_cpp_test(tst_artwork_cache tst_artwork_cache.cpp)

# Pipeline file log. Temp path. No Network module.
tp_add_cpp_test(tst_artwork_pipeline_log tst_artwork_pipeline_log.cpp)

# Phase P.0: three models, probe image, and the ONNX Runtime pin.
tp_add_cpp_test(tst_models tst_models.cpp)

# Phase P.1: Android manifest, eight permissions, and the ORT gradle coordinate.
tp_add_cpp_test(tst_android_manifest tst_android_manifest.cpp)

# Phase P.2: if(ANDROID) beside if(WIN32), ABI, and androiddeployqt settings.
tp_add_cpp_test(tst_android_cmake tst_android_cmake.cpp)
set_tests_properties(tst_android_cmake PROPERTIES TIMEOUT 240)

# Phase P.3: build-android.ps1 exists, reads the pin, fails closed. No APK in ctest.
tp_add_cpp_test(tst_build_android tst_build_android.cpp)

# Phase P.4 / P.5: probe source, Android-only link, stage 2, verify-ui exemption.
tp_add_cpp_test(tst_face_probe tst_face_probe.cpp)

# Stamp math is pure. No Network.
tp_add_cpp_test(tst_capture_clock tst_capture_clock.cpp)

# Disk store uses a temp root and a fake inject.
tp_add_cpp_test(tst_capture_index tst_capture_index.cpp)
target_include_directories(tst_capture_index PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Fake sources, locked toasts, idle drain. No Multimedia.
tp_add_cpp_test(tst_capture_controller tst_capture_controller.cpp)
target_include_directories(tst_capture_controller PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Voice contract through fakes. No Multimedia.
tp_add_cpp_test(tst_capture_voice tst_capture_voice.cpp)
target_include_directories(tst_capture_voice PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Copy-whole import through the async picker seam. No Multimedia.
tp_add_cpp_test(tst_media_import tst_media_import.cpp)
target_include_directories(tst_media_import PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Diet owner seam. Null back end. No file adapter.
tp_add_cpp_test(tst_speech_controller tst_speech_controller.cpp)

# Voice take keeps the file. v1 transcript stays empty.
tp_add_cpp_test(tst_capture_transcript tst_capture_transcript.cpp)
target_include_directories(tst_capture_transcript PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Library scan gate, watermark, relevance, approve, Windows identity.
tp_add_cpp_test(tst_library_scan tst_library_scan.cpp)
target_include_directories(tst_library_scan PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Thumbnail blockhash grouping and sharpness score.
tp_add_cpp_test(tst_duplicate_group tst_duplicate_group.cpp)

# Photo A1-A4 and video V1-V5. No system zone.
tp_add_cpp_test(tst_media_instant tst_media_instant.cpp)

# Day window, missing offset, occasion chips.
tp_add_cpp_test(tst_day_binder tst_day_binder.cpp)

# Fake eye stage. Nothing is hidden.
tp_add_cpp_test(tst_eye_state tst_eye_state.cpp)
target_include_directories(tst_eye_state PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Clock anchors on clocks[]. Not photo.
tp_add_cpp_test(tst_clock_anchor tst_clock_anchor.cpp)
target_include_directories(tst_clock_anchor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Day shortlist ladder R0-R6.
tp_add_cpp_test(tst_day_shortlist tst_day_shortlist.cpp)
target_include_directories(tst_day_shortlist PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Offscreen probe of the app media wrapper. Core does not compile this file.
qt_add_executable(tst_qt_capture_sources
    tst_qt_capture_sources.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../src/capture/QtMediaSource.cpp")
target_link_libraries(tst_qt_capture_sources PRIVATE
    TripPlannerCore TripPlannerCoreplugin Qt6::Test Qt6::Multimedia)
target_compile_definitions(tst_qt_capture_sources PRIVATE
    TP_CLIENT_ROOT="${TP_CLIENT_ROOT}")
add_test(NAME tst_qt_capture_sources COMMAND tst_qt_capture_sources)
tp_set_test_environment(tst_qt_capture_sources)
tp_install_qt_conf(tst_qt_capture_sources)

# Seam 1b: production transport against a local QTcpServer. Never port 8091.
qt_add_executable(tst_artwork_channel tst_artwork_channel.cpp)
target_link_libraries(tst_artwork_channel PRIVATE
    TripPlannerCore TripPlannerCoreplugin Qt6::Test Qt6::Network)
target_compile_definitions(tst_artwork_channel PRIVATE
    TP_FIXTURE_JSON="${TP_FIXTURE_JSON}")
add_test(NAME tst_artwork_channel COMMAND tst_artwork_channel)
tp_set_test_environment(tst_artwork_channel)
tp_install_qt_conf(tst_artwork_channel)

# Qt Quick Test: one binary that runs every tst_*.qml in qml/.
qt_add_executable(tst_qml tst_qml_main.cpp)
target_link_libraries(tst_qml PRIVATE TripPlannerCore TripPlannerCoreplugin Qt6::QuickTest Qt6::Qml)
target_compile_definitions(tst_qml PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
add_test(NAME tst_qml COMMAND tst_qml)
tp_set_test_environment(tst_qml)
tp_install_qt_conf(tst_qml)
