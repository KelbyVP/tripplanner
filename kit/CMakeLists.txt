qt_add_library(TripPlannerKit STATIC
    TimeDomain.cpp
    SlackLadder.cpp
    SyncChip.cpp
    SkinCatalogue.cpp
    DayIdentityProject.cpp
    AshoreWindow.cpp
)
target_include_directories(TripPlannerKit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerKit PUBLIC Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerKit)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()
