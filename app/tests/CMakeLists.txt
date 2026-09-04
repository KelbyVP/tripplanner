set(TP_TEST_FAKES
    "${CMAKE_SOURCE_DIR}/client/tests"
    "${CMAKE_SOURCE_DIR}/client/tests/fake"
    "${CMAKE_SOURCE_DIR}/host/tests"
    "${CMAKE_SOURCE_DIR}/host/tests/fake")

function(tp_app_cpp_test name)
    cmake_parse_arguments(ARG "" "TIMEOUT" "" ${ARGN})
    if(ARG_TIMEOUT)
        tp_add_cpp_test(${name} ${name}.cpp TIMEOUT ${ARG_TIMEOUT}
            LIBRARIES TripPlannerCore TripPlannerCoreplugin
            INCLUDES ${TP_TEST_FAKES})
    else()
        tp_add_cpp_test(${name} ${name}.cpp
            LIBRARIES TripPlannerCore TripPlannerCoreplugin
            INCLUDES ${TP_TEST_FAKES})
    endif()
endfunction()

tp_app_cpp_test(tst_models)
tp_app_cpp_test(tst_android_manifest)
tp_app_cpp_test(tst_android_cmake TIMEOUT 240)
tp_app_cpp_test(tst_build_android)
tp_app_cpp_test(tst_face_probe)
tp_app_cpp_test(tst_fonts)
tp_app_cpp_test(tst_session_attach)
target_link_libraries(tst_session_attach PRIVATE TripPlannerNetwork TripPlannerAttach)

tp_add_qml_test(tst_qml_app
    SOURCES tst_qml_main.cpp
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    LIBRARIES
        TripPlannerCore TripPlannerCoreplugin
        TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMemoriesplugin TripPlannerClientplugin)

# TDD 01 step 3.12, gap S32. The width-class matrix is its own ctest so
# client/tools/width_class_check.ps1 can run it as a named gate step and print
# the classes it covered.
tp_add_qml_test(tst_qml_width_matrix
    SOURCES tst_qml_main.cpp
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml-matrix"
    LIBRARIES
        TripPlannerCore TripPlannerCoreplugin
        TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMemoriesplugin TripPlannerClientplugin)
