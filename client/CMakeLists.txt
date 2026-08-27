qt_add_library(TripPlannerClient STATIC
    JsonFileStore.cpp
    FixtureRepository.cpp
    FixtureTrip.cpp
    TripDataParser.cpp
    HeroResolve.cpp
    ArtworkCache.cpp
    TripRepositorySignals.h
)
target_include_directories(TripPlannerClient PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerClient PUBLIC TripPlannerKit Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerClient)
