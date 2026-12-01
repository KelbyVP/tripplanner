qt_add_library(TripPlannerOnnx STATIC
    OnnxFaceBackend.cpp
    OrtSession.cpp
    OrtRuntime.cpp
    OcecEyeBackend.cpp
    OnnxScreenBackend.cpp
)
target_include_directories(TripPlannerOnnx PUBLIC
    ${CMAKE_SOURCE_DIR}/client
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerOnnx PUBLIC
    TripPlannerVisionCore
    TripPlannerScreeningCore
    Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerOnnx)

if(TP_HAS_ORT_RUNTIME)
    target_include_directories(TripPlannerOnnx PUBLIC "${TP_ORT_INCLUDE_DIR}")
    target_compile_definitions(TripPlannerOnnx PUBLIC TP_HAS_ORT)
    if(ANDROID)
        target_compile_definitions(TripPlannerOnnx PUBLIC ORT_API_MANUAL_INIT)
    endif()
endif()
if(TP_HAS_SCREEN_MODEL)
    target_compile_definitions(TripPlannerOnnx PUBLIC TP_HAS_SCREEN_MODEL)
endif()
