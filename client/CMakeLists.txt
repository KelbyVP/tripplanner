add_subdirectory(speech)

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
    capture/CaptureController.cpp
    capture/CaptureStorage.cpp
    capture/MediaImport.cpp
    capture/FolderPhotoPicker.cpp
    capture/AndroidPhotoPicker.cpp
    faces/FaceIndex.cpp
    platform/PlatformServices.cpp
    TripRepositorySignals.h
)
target_include_directories(TripPlannerClient PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/capture
    ${CMAKE_CURRENT_SOURCE_DIR}/platform)
target_link_libraries(TripPlannerClient PUBLIC TripPlannerKit TripPlannerSpeech Qt6::Core Qt6::Gui Qt6::Qml)
if(ANDROID)
    find_package(Qt6 6.11 REQUIRED COMPONENTS CorePrivate)
    target_link_libraries(TripPlannerClient PRIVATE Qt6::CorePrivate)
endif()
tp_forbid_network(TripPlannerClient)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()

find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(TripPlannerClient
    URI TripPlanner.Skin
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtMultimedia
    QML_FILES
        qml/Theme.qml
        qml/CaptureScreen.qml
        qml/capture/CameraView.qml
        qml/capture/ImportSheet.qml
)
