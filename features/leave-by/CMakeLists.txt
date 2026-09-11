qt_add_library(TripPlannerLeaveBy STATIC
    LeaveByViewModel.cpp
    LeaveByEngine.cpp
    LeaveByWalkPack.cpp
    GroupLine.cpp
    RouteMetricsService.cpp
)
target_include_directories(TripPlannerLeaveBy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerLeaveBy PUBLIC
    TripPlannerKit
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerLeaveBy)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()

qt_add_qml_module(TripPlannerLeaveBy
    URI TripPlanner.LeaveBy
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
    QML_FILES
        qml/LeaveByScreen.qml
)
