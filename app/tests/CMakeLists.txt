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
tp_app_cpp_test(tst_qml_plugin_deps)
target_compile_definitions(tst_qml_plugin_deps PRIVATE
    TP_BINARY_DIR="${CMAKE_BINARY_DIR}")

target_link_libraries(tst_session_attach PRIVATE TripPlannerNetwork TripPlannerAttach)

# The screening backend with a runtime under it. Registered only on a build
# that found one, because there is nothing honest for it to assert otherwise -
# the no-runtime arm is client/tests/tst_screen_backend.cpp's, and that one
# always builds. app/tests/tst_models.cpp fails if this registration goes away,
# so a build that CAN run the model cannot quietly stop proving that it does.
#
# It compiles OnnxScreenBackend and OrtSession itself, with both defines, for
# the same reason the app target does: TripPlannerClient must not acquire an
# ONNX Runtime dependency, or every ctest binary in this tree needs one.
if(TP_HAS_ORT_RUNTIME AND TP_HAS_SCREEN_MODEL)
    tp_app_cpp_test(tst_screen_runtime TIMEOUT 240)
    target_sources(tst_screen_runtime PRIVATE
        "${CMAKE_SOURCE_DIR}/client/vision-onnx/OnnxScreenBackend.cpp"
        "${CMAKE_SOURCE_DIR}/client/vision-onnx/OrtSession.cpp"
        "${CMAKE_SOURCE_DIR}/client/vision-onnx/OrtRuntime.cpp")
    target_include_directories(tst_screen_runtime PRIVATE "${TP_ORT_INCLUDE_DIR}")
    target_compile_definitions(tst_screen_runtime PRIVATE TP_HAS_ORT TP_HAS_SCREEN_MODEL)
    if(ANDROID)
        target_compile_definitions(tst_screen_runtime PRIVATE ORT_API_MANUAL_INIT)
    else()
        target_link_libraries(tst_screen_runtime PRIVATE "${TP_ORT_IMPORT_LIB}")
        add_custom_command(TARGET tst_screen_runtime POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${TP_ORT_SHARED_LIB}" "$<TARGET_FILE_DIR:tst_screen_runtime>"
            COMMENT "onnxruntime.dll beside tst_screen_runtime.exe")
    endif()
endif()

tp_add_qml_test(tst_qml_app
    SOURCES tst_qml_main.cpp
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    LIBRARIES
        TripPlannerCore TripPlannerCoreplugin
        TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerLeaveByUiplugin TripPlannerPlanplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMoneyplugin TripPlannerInTownplugin TripPlannerMemoriesplugin TripPlannerMemoriesUiplugin TripPlannerMemoryOverlaysplugin TripPlannerScreeningplugin TripPlannerSkinplugin TripPlannerPrepareplugin TripPlannerOverlaysplugin TripPlannerRouteMapplugin
        TripPlannerNetwork)

# TDD 01 step 3.12, gap S32. The width-class matrix is its own ctest so
# client/tools/width_class_check.ps1 can run it as a named gate step and print
# the classes it covered.
tp_add_qml_test(tst_qml_width_matrix
    SOURCES tst_qml_main.cpp
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml-matrix"
    LIBRARIES
        TripPlannerCore TripPlannerCoreplugin
        TripPlannerTodayplugin TripPlannerLeaveByplugin TripPlannerLeaveByUiplugin TripPlannerPlanplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMoneyplugin TripPlannerInTownplugin TripPlannerMemoriesplugin TripPlannerMemoriesUiplugin TripPlannerMemoryOverlaysplugin TripPlannerScreeningplugin TripPlannerSkinplugin TripPlannerPrepareplugin TripPlannerOverlaysplugin TripPlannerRouteMapplugin
        TripPlannerNetwork)
