qt_add_library(TripPlannerLeaveBy STATIC
    LeaveByEngine.cpp
    LeaveByWalkPack.cpp
    GroupLine.cpp
)
target_include_directories(TripPlannerLeaveBy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerLeaveBy PUBLIC TripPlannerKit Qt6::Core)
tp_forbid_network(TripPlannerLeaveBy)
