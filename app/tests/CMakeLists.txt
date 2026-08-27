# Brief 06 client tests. Qt Test for C++ seams, Qt Quick Test for QML behavior.
# The fixture is read from the source tree so a test never depends on a deployed
# resource. design fixture - not sync still holds: no network, no PocketBase.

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
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "${TP_TEST_ENVIRONMENT}"
        ENVIRONMENT_MODIFICATION "${TP_TEST_ENV_MODIFICATION}"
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
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${name} PRIVATE TripPlannerCore TripPlannerCoreplugin Qt6::Test)
    target_compile_definitions(${name} PRIVATE
        TP_FIXTURE_JSON="${TP_FIXTURE_JSON}"
        TP_CLIENT_ROOT="${TP_CLIENT_ROOT}"
        TP_REPO_ROOT="${TP_REPO_ROOT}")
    add_test(NAME ${name} COMMAND ${name})
    # Qt Test needs a platform plugin; the gate runs headless.
    tp_set_test_environment(${name})
    tp_install_qt_conf(${name})
endfunction()

tp_add_cpp_test(tst_fixture_trip tst_fixture_trip.cpp)
tp_add_cpp_test(tst_trip_repository tst_trip_repository.cpp)
tp_add_cpp_test(tst_skin_catalogue tst_skin_catalogue.cpp)
tp_add_cpp_test(tst_today_view_model tst_today_view_model.cpp)
target_link_libraries(tst_today_view_model PRIVATE TripPlannerNetwork TripPlannerAttach)
# Brief 13 PR 3. The Leave-by painter over the engine. FakeTripRepository is how
# a day row the fixture cannot express - an unknown port, a missing all-aboard,
# a missing offset - reaches the ViewModel. No transport, no Network module.
tp_add_cpp_test(tst_leave_by_view_model tst_leave_by_view_model.cpp)
target_include_directories(tst_leave_by_view_model PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")
# Brief 13 PR 4. ArtworkSession lives in TripPlannerNetwork, and the K26 cross
# attach is asserted from the Leave-by side. This links that module and nothing
# lower: Leave-by's own half of the seam is a plain function pointer, so the
# ViewModel still names no transport.
target_link_libraries(tst_leave_by_view_model PRIVATE TripPlannerNetwork TripPlannerAttach)
tp_add_cpp_test(tst_hero_chrome tst_hero_chrome.cpp)

# Seam: last-good caption text. Fake transport. No Network module.
tp_add_cpp_test(tst_caption_channel tst_caption_channel.cpp)
target_include_directories(tst_caption_channel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 10 seam 1: pure day-identity projection. No Network module.
tp_add_cpp_test(tst_day_identity_project tst_day_identity_project.cpp)

# Brief 10 seam 2: last-good day calendar on disk. Temp root. No Network module.
tp_add_cpp_test(tst_day_identity_cache tst_day_identity_cache.cpp)

# Brief 10 seam 3: the day-identity descriptor on AssetChannel. Fake transport.
# No Network module on this binary (K18).
tp_add_cpp_test(tst_day_identity_descriptor tst_day_identity_descriptor.cpp)
target_include_directories(tst_day_identity_descriptor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 10 seam 3b: DayTripRepository source order and pager. Fake transport.
# No Network module on this binary (K18).
tp_add_cpp_test(tst_day_trip_repository tst_day_trip_repository.cpp)
target_include_directories(tst_day_trip_repository PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# TDD 01 6.4.3: the pure ship-time seam, plus the I3 guard that keeps the h12
# wrap and the hand parse in exactly one file. No transport, no clock, no
# Network module on this binary.
tp_add_cpp_test(tst_time_domain tst_time_domain.cpp)

# Brief 12 seam 1: the pure ashore sentence, plus the K22 guards that keep the
# h12 wrap and the hand parse in exactly one file. No transport, no clock, no
# Network module on this binary.
tp_add_cpp_test(tst_ashore_window tst_ashore_window.cpp)

# Brief 13 seam 1: the curated walk-minutes pack and its loader. Reads the pack
# from the qml module's qrc and from the source tree; no transport, no clock,
# and no Network module on this binary.
tp_add_cpp_test(tst_leave_by_walk_pack tst_leave_by_walk_pack.cpp)

# The look-lock plates and the fixture they were captured from. Nothing in the
# build produces a PNG, so this is the only thing tying the six hand-captured
# leave-by plates to the data they paint; without it a fixture edit leaves them
# stale in silence, which is exactly how they came to say "18 min" for weeks.
tp_add_cpp_test(tst_look_lock_plates tst_look_lock_plates.cpp)

# Brief 13 seam 2: the pure leave-by engine. Both clocks arrive as arguments, so
# there is no wall clock, no file and no transport on this binary, and no
# Network module.
tp_add_cpp_test(tst_leave_by_engine tst_leave_by_engine.cpp)

# Brief 14 seam 3: the pure leave-by group composer. Raw check-in rows in,
# composed lines out, with `now` as an argument - so there is no clock, no file
# and no transport on this binary either, and no Network module.
tp_add_cpp_test(tst_group_line tst_group_line.cpp)

# Brief 14 seam 5: the checkins descriptor on AssetChannel - the actor gate, the
# id resolution, the append-only pending create, and the {listed, items} store.
# Fake transport. No Network module on this binary (K15).
tp_add_cpp_test(tst_group_channel tst_group_channel.cpp)
target_include_directories(tst_group_channel PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 13 seam 5: the atomic JSON store and the per-date leave-by cache, plus
# the ViewModel's use of both. Temp roots only; FakeTripRepository supplies the
# live rows a fixture cannot express. No transport and no Network module.
tp_add_cpp_test(tst_leave_by_cache tst_leave_by_cache.cpp)
target_include_directories(tst_leave_by_cache PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 13 seam 7a: the leave-by trigger arithmetic, the four locked bodies, the
# fired record, and the production desktop no-op platform. FakeTripRepository
# supplies the live day the painted alarm state is read over. No transport, no
# Network module: a local alarm never touches a socket.
tp_add_cpp_test(tst_leave_by_notifier tst_leave_by_notifier.cpp)
target_include_directories(tst_leave_by_notifier PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 11 seam 1: the pure occasion mapper. No transport, no file, no clock,
# and no Network module on this binary.
tp_add_cpp_test(tst_occasion_mapper tst_occasion_mapper.cpp)

# Brief 11 seam 2: the occasion descriptor on AssetChannel, and the repository
# that serves its rows. Fake transport. No Network module on this binary (K20).
tp_add_cpp_test(tst_occasion_descriptor tst_occasion_descriptor.cpp)
target_include_directories(tst_occasion_descriptor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

# Brief 11 seam 2b: the repository's own prefetch walk (K23) and re-list timer
# (K24). Fake transport. No Network module on this binary (K20).
tp_add_cpp_test(tst_occasion_repository tst_occasion_repository.cpp)
target_include_directories(tst_occasion_repository PRIVATE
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

# Phase 3.4: Core has no direct Qt6::Network; transport lives on TripPlannerNetwork.
tp_add_cpp_test(tst_link_boundary tst_link_boundary.cpp)

# Phase P.3: build-android.ps1 exists, reads the pin, fails closed. No APK in ctest.
tp_add_cpp_test(tst_build_android tst_build_android.cpp)

# Phase P.4 / P.5: probe source, Android-only link, stage 2, verify-ui exemption.
tp_add_cpp_test(tst_face_probe tst_face_probe.cpp)

# Seam 1b: production transport against a local QTcpServer. Never port 8091.
qt_add_executable(tst_artwork_channel tst_artwork_channel.cpp)
set_target_properties(tst_artwork_channel PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(tst_artwork_channel PRIVATE
    TripPlannerCore TripPlannerCoreplugin TripPlannerNetwork TripPlannerAttach Qt6::Test Qt6::Network)
target_compile_definitions(tst_artwork_channel PRIVATE
    TP_FIXTURE_JSON="${TP_FIXTURE_JSON}"
    TP_CLIENT_ROOT="${TP_CLIENT_ROOT}"
    TP_REPO_ROOT="${TP_REPO_ROOT}")
add_test(NAME tst_artwork_channel COMMAND tst_artwork_channel)
tp_set_test_environment(tst_artwork_channel)
tp_install_qt_conf(tst_artwork_channel)

# Qt Quick Test: one binary that runs every tst_*.qml in qml/.
qt_add_executable(tst_qml tst_qml_main.cpp)
set_target_properties(tst_qml PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(tst_qml PRIVATE
    TripPlannerCore TripPlannerCoreplugin
    TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerClientplugin
    Qt6::QuickTest Qt6::Qml)
target_compile_definitions(tst_qml PRIVATE
    QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
add_test(NAME tst_qml COMMAND tst_qml)
tp_set_test_environment(tst_qml)
tp_install_qt_conf(tst_qml)
