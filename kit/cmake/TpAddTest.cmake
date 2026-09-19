# Shared Qt Test wiring. Included from the repo root when TP_BUILD_TESTS so
# every home can register tests. Does not link TripPlannerCore or
# TripPlannerAttach: those targets are app, and a Feature/Client/Host/kit test
# that linked them would be an illegal DAG edge. The caller passes LIBRARIES.

set(TP_FIXTURE_JSON "${CMAKE_SOURCE_DIR}/client/fixtures/escape_day6.json")
set(TP_CLIENT_ROOT "${CMAKE_SOURCE_DIR}/client")
set(TP_REPO_ROOT "${CMAKE_SOURCE_DIR}")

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
set(TP_QT_CONF "${CMAKE_BINARY_DIR}/tp_qt.conf")
file(WRITE "${TP_QT_CONF}" "[Paths]\nPrefix=${TP_QT_PREFIX}\n")

# Qt writes a fatal message to a modal message box when a console looks absent.
# A modal box blocks an automated gate for ever, so force stderr logging. The
# run then fails with a non-zero exit code instead of waiting for a click.
set(TP_TEST_ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen"
    "QT_ASSUME_STDERR_HAS_CONSOLE=1"
    "QT_FORCE_STDERR_LOGGING=1"
    "QT_LOGGING_TO_CONSOLE=1")

# Brief 10 K24. A user-level TP_URL or TP_ARTWORK_PASSWORD would configure the
# artwork, caption, and day-identity channels inside a ctest run, flip
# tst_theme.qml off the idle look-lock path, and let a leftover last-good file
# repaint Today. Strip both from every test process, so the ambient environment
# cannot choose what the suite measures.
set(TP_TEST_ENV_MODIFICATION
    "PATH=path_list_prepend:${TP_QT_BIN_DIR_NATIVE}"
    "TP_URL=unset:"
    "TP_ARTWORK_PASSWORD=unset:")

# Applies the headless platform and the Qt DLL path to one ctest test.
function(tp_set_test_environment name)
    cmake_parse_arguments(ARG "" "TIMEOUT" "" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "${TP_TEST_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "${TP_TEST_ENV_MODIFICATION}"
        TIMEOUT ${ARG_TIMEOUT})
endfunction()

# Puts a qt.conf beside the test binary so a by-hand run finds the plugins.
function(tp_install_qt_conf name)
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${TP_QT_CONF}" "$<TARGET_FILE_DIR:${name}>/qt.conf"
        VERBATIM)
endfunction()

# Production ViewModels and FixtureTrip::instance() read the qml-module qrc
# under /qt/qml/TripPlanner. Feature/Client/Host/kit tests must not link
# TripPlannerCore (app), so the same prefix is compiled into the test binary.
function(tp_add_trip_qml_resources target)
    set(_tp_client "${CMAKE_SOURCE_DIR}/client")
    set(_tp_app "${CMAKE_SOURCE_DIR}/app")
    # I-2. The synced-collection pack the write queue's registry is built from.
    # It lives under kit/data with the other curated packs, so it is aliased to
    # the same path the app publishes it under - one qrc path, whichever target
    # the reader was linked into. The version stays inside the file.
    set(_tp_sync_pack
        "${CMAKE_SOURCE_DIR}/kit/data/sync_collections/packs/2026.09.1.json")
    set_source_files_properties("${_tp_sync_pack}" PROPERTIES
        QT_RESOURCE_ALIAS "assets/sync/synced_collections.json")
    qt_add_resources(${target} tp_sync_pack
        PREFIX "/qt/qml/TripPlanner"
        FILES "${_tp_sync_pack}")
    qt_add_resources(${target} tp_client_qml_assets
        PREFIX "/qt/qml/TripPlanner"
        BASE "${_tp_client}"
        FILES
            "${_tp_client}/fixtures/escape_day6.json"
            "${_tp_client}/fixtures/escape_full_journey.json"
            "${_tp_client}/fixtures/roadtrip_west.json"
            "${_tp_client}/assets/leaveby/walk_manifest.json"
            "${_tp_client}/assets/artwork/artwork_manifest.json"
            "${_tp_client}/assets/artwork/day4-halifax.830fb332.webp"
            "${_tp_client}/assets/captions/captions_manifest.json"
            "${_tp_client}/assets/placeholders/plate_port.webp"
            "${_tp_client}/assets/placeholders/plate_sea.webp"
            "${_tp_client}/assets/placeholders/plate_embark.webp"
            "${_tp_client}/assets/placeholders/plate_disembark.webp"
            "${_tp_client}/assets/placeholders/plate_drive.webp"
            "${_tp_client}/assets/placeholders/plate_rest.webp")
    qt_add_resources(${target} tp_app_qml_fonts
        PREFIX "/qt/qml/TripPlanner"
        BASE "${_tp_app}"
        FILES
            "${_tp_app}/assets/fonts/SourceSerif4-Regular.otf"
            "${_tp_app}/assets/fonts/SourceSerif4-Semibold.otf"
            "${_tp_app}/assets/fonts/SourceSerif4-Bold.otf"
            "${_tp_app}/assets/fonts/Inter-Regular.ttf"
            "${_tp_app}/assets/fonts/Inter-Medium.ttf"
            "${_tp_app}/assets/fonts/Inter-SemiBold.ttf"
            "${_tp_app}/assets/fonts/Inter-Italic.ttf"
            "${_tp_app}/assets/fonts/DancingScript-Regular.ttf")
endfunction()

function(tp_add_cpp_test name source)
    cmake_parse_arguments(ARG "RESOURCES" "TIMEOUT" "LIBRARIES;INCLUDES" ${ARGN})
    qt_add_executable(${name} ${source})
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${name} PRIVATE Qt6::Test Qt6::Gui ${ARG_LIBRARIES})
    target_include_directories(${name} PRIVATE
        "${CMAKE_SOURCE_DIR}/kit/tests"
        ${ARG_INCLUDES})
    target_compile_definitions(${name} PRIVATE
        TP_FIXTURE_JSON="${TP_FIXTURE_JSON}"
        TP_CLIENT_ROOT="${TP_CLIENT_ROOT}"
        TP_REPO_ROOT="${TP_REPO_ROOT}")
    if(ARG_RESOURCES)
        tp_add_trip_qml_resources(${name})
    endif()
    add_test(NAME ${name} COMMAND ${name})
    if(ARG_TIMEOUT)
        tp_set_test_environment(${name} TIMEOUT ${ARG_TIMEOUT})
    else()
        tp_set_test_environment(${name})
    endif()
    tp_install_qt_conf(${name})
endfunction()

function(tp_add_qml_test name)
    cmake_parse_arguments(ARG "RESOURCES" "SOURCE_DIR" "LIBRARIES;SOURCES" ${ARGN})
    if(NOT ARG_SOURCES)
        set(ARG_SOURCES "${CMAKE_SOURCE_DIR}/kit/tests/tst_qml_main.cpp")
    endif()
    qt_add_executable(${name} ${ARG_SOURCES})
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${name} PRIVATE
        Qt6::QuickTest Qt6::Qml Qt6::Quick ${ARG_LIBRARIES})
    target_include_directories(${name} PRIVATE "${CMAKE_SOURCE_DIR}/kit/tests")
    target_compile_definitions(${name} PRIVATE
        QUICK_TEST_SOURCE_DIR="${ARG_SOURCE_DIR}"
        TP_FIXTURE_JSON="${TP_FIXTURE_JSON}"
        TP_CLIENT_ROOT="${TP_CLIENT_ROOT}"
        TP_REPO_ROOT="${TP_REPO_ROOT}")
    if(ARG_RESOURCES)
        tp_add_trip_qml_resources(${name})
    endif()
    add_test(NAME ${name} COMMAND ${name})
    tp_set_test_environment(${name})
    tp_install_qt_conf(${name})
endfunction()
