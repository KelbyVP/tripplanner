qt_add_library(TripPlannerToday STATIC
    ashore/AshoreWindow.cpp
)
target_include_directories(TripPlannerToday PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ashore)
target_link_libraries(TripPlannerToday PUBLIC TripPlannerKit Qt6::Core)
tp_forbid_network(TripPlannerToday)
