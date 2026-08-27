qt_add_library(TripPlannerToday STATIC
    TodayViewModel.cpp
    ashore/AshoreWindow.cpp
)
target_include_directories(TripPlannerToday PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/ashore)
target_link_libraries(TripPlannerToday PUBLIC
    TripPlannerKit
    TripPlannerClient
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
    QML_FILES
        qml/TodayScreen.qml
        qml/DiaryEntry.qml
        qml/OccasionSheet.qml
        qml/JournalPhoto.qml
        qml/JournalGrain.qml
        qml/CaptureBar.qml
)
