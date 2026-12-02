qt_add_library(TripPlannerLeaveBy STATIC
    LeaveByViewModel.cpp
    LeaveByEngine.cpp
    LeaveByInputs.cpp
    LeaveByService.cpp
    LeaveByGroupVM.cpp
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
)

# The screen is a second module so importing the singleton does not register it.
qt_add_library(TripPlannerLeaveByUi STATIC)
target_link_libraries(TripPlannerLeaveByUi PUBLIC
    TripPlannerLeaveBy
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerLeaveByUi)
qt_add_qml_module(TripPlannerLeaveByUi
    URI TripPlanner.LeaveByUi
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
        TripPlanner.LeaveBy
    QML_FILES
        qml/LeaveByScreen.qml
)
