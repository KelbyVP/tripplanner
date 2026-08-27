qt_add_library(TripPlannerClient STATIC
    JsonFileStore.cpp
    FixtureRepository.cpp
    FixtureTrip.cpp
    TripDataParser.cpp
    HeroResolve.cpp
    ArtworkCache.cpp
    LeaveByCache.cpp
    LeaveByNotifier.cpp
    DayIdentityCache.cpp
    SkinController.cpp
    capture/CaptureIndex.cpp
    capture/CaptureClock.cpp
    platform/PlatformServices.cpp
    TripRepositorySignals.h
)
target_include_directories(TripPlannerClient PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerClient PUBLIC TripPlannerKit Qt6::Core Qt6::Gui Qt6::Qml)
tp_forbid_network(TripPlannerClient)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(TripPlannerClient
    URI TripPlanner.Skin
    VERSION 1.0
    QML_FILES
        qml/Theme.qml
)
