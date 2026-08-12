cmake_minimum_required(VERSION 3.21)
project(TripPlannerClient VERSION 0.6.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick)

qt_standard_project_setup(REQUIRES 6.8)

set(TP_SOURCES
    src/main.cpp
    src/TodayViewModel.cpp
    src/fixture/FixtureTrip.cpp
    src/theme/SkinCatalogue.cpp
    src/theme/SkinController.cpp
    src/LeaveByViewModel.cpp
)

qt_add_executable(TripPlannerApp ${TP_SOURCES})

set_source_files_properties(qml/theme/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)


qt_add_qml_module(TripPlannerApp
    URI TripPlanner
    VERSION 1.0
    QML_FILES
        qml/main.qml
        qml/AppFrame.qml
        qml/screens/TodayScreen.qml
        qml/screens/LeaveByScreen.qml
        qml/theme/Theme.qml
        qml/components/ScopeChip.qml
        qml/components/SyncChip.qml
        qml/components/OccasionCard.qml
        qml/components/SlackBar.qml
        qml/components/BridgePanel.qml
        qml/components/DisabledDestination.qml
        qml/components/InboxBell.qml
        qml/components/SkinSwatchRow.qml
        qml/components/GrayGridMap.qml
        qml/components/WhyPopover.qml
        qml/components/JillBottomNav.qml
        qml/screens/StubScreen.qml
    RESOURCES
        fixtures/escape_day6.json
        assets/placeholders/hero_day6.png
        assets/placeholders/occ_sete.png
        assets/placeholders/occ_lunch.png
        assets/placeholders/occ_dinner.png
        assets/placeholders/occ_show.png
        assets/fonts/SourceSerif4-Regular.otf
        assets/fonts/SourceSerif4-Semibold.otf
        assets/fonts/SourceSerif4-Bold.otf
        assets/fonts/Inter-Regular.ttf
        assets/fonts/Inter-Medium.ttf
        assets/fonts/Inter-SemiBold.ttf
        assets/fonts/Inter-Italic.ttf
)

target_include_directories(TripPlannerApp PRIVATE src src/fixture src/theme)
target_link_libraries(TripPlannerApp PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)

get_target_property(_tp_libs TripPlannerApp LINK_LIBRARIES)
foreach(_lib IN LISTS _tp_libs)
    if(_lib MATCHES "Network|Http|WebSockets|RemoteObjects")
        message(FATAL_ERROR "Brief 06 forbids network Qt modules: ${_lib}")
    endif()
endforeach()

install(TARGETS TripPlannerApp RUNTIME DESTINATION bin)
