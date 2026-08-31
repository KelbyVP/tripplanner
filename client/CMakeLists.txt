add_subdirectory(speech)

enable_language(C)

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
    capture/CaptureHash.cpp
    capture/CaptureClock.cpp
    capture/ClockAnchor.cpp
    capture/DayShortlist.cpp
    capture/CaptureController.cpp
    capture/CaptureSession.cpp
    capture/ScanSession.cpp
    capture/CaptureStorage.cpp
    capture/MediaImport.cpp
    capture/FolderPhotoPicker.cpp
    capture/AndroidPhotoPicker.cpp
    capture/LibraryScanner.cpp
    capture/AndroidLibraryScanner.cpp
    capture/FolderLibraryScanner.cpp
    capture/ScanState.cpp
    capture/DuplicateGrouper.cpp
    capture/FrameScore.cpp
    capture/EyeState.cpp
    capture/MediaInstant.cpp
    capture/DayBinder.cpp
    capture/QtLocationSource.cpp
    capture/blockhash.c
    faces/FaceIndex.cpp
    platform/PlatformServices.cpp
    TripRepositorySignals.h
)
set_source_files_properties(capture/blockhash.c PROPERTIES LANGUAGE C)
target_include_directories(TripPlannerClient PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/capture
    ${CMAKE_CURRENT_SOURCE_DIR}/platform)
target_link_libraries(TripPlannerClient PUBLIC TripPlannerKit TripPlannerSpeech Qt6::Core Qt6::Gui Qt6::Qml)
if(WIN32)
    target_link_libraries(TripPlannerClient PRIVATE mincore)
endif()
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
