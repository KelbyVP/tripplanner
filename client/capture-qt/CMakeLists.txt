find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)

qt_add_library(TripPlannerMediaQt STATIC
    QtMediaSource.cpp
    QtScreenMedia.cpp
    JpegExif.cpp
    CameraPermissions.cpp
)
target_include_directories(TripPlannerMediaQt PUBLIC
    ${CMAKE_SOURCE_DIR}/client
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerMediaQt PUBLIC
    TripPlannerCaptureCore
    TripPlannerScreeningCore
    Qt6::Core Qt6::Gui Qt6::Multimedia)
tp_forbid_network(TripPlannerMediaQt)
