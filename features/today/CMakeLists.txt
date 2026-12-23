qt_add_library(TripPlannerToday STATIC
    TodayViewModel.cpp
    DiaryVM.cpp
    ActiveDay.cpp
    OccasionFilterService.cpp
)
target_include_directories(TripPlannerToday PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerToday PUBLIC
    TripPlannerKit
    TripPlannerClient
    TripPlannerPorts
    TripPlannerHost
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerToday)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()

qt_add_qml_module(TripPlannerToday
    URI TripPlanner.Today
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
        TripPlanner.Skin
        TripPlanner.Ports
    QML_FILES
        qml/TodayScreen.qml
        qml/DiaryEntry.qml
        qml/OccasionSheet.qml
        qml/DayEventSheet.qml
        qml/JournalPhoto.qml
        qml/CaptureBar.qml
)
