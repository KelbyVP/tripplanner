add_subdirectory(speech)

enable_language(C)

set(TP_CLIENT_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/capture
    ${CMAKE_CURRENT_SOURCE_DIR}/platform
    ${CMAKE_BINARY_DIR}/generated)

qt_add_library(TripPlannerMedia STATIC
    media/ScreenVerdict.cpp
    capture/MediaInstant.cpp
)
target_include_directories(TripPlannerMedia PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerMedia PUBLIC Qt6::Core)
tp_forbid_network(TripPlannerMedia)

qt_add_library(TripPlannerPlatform STATIC
    platform/PlatformServices.cpp
    platform/SleepCounters.cpp
    platform/NotificationPermission.cpp
    platform/NotificationPermission.h
    platform/ICapabilities.h
)
target_include_directories(TripPlannerPlatform PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerPlatform PUBLIC Qt6::Core TripPlannerCoreKernel)
tp_forbid_network(TripPlannerPlatform)

qt_add_library(TripPlannerDeviceStore STATIC
    JsonFileStore.cpp
    store/CaptureSchema.cpp
    store/CaptureIndexImport.cpp
    store/DeviceSchema.cpp
    store/DeviceStore.cpp
    store/FileKeyValueStore.cpp
    store/ScopedCatalogStore.cpp
    store/SqliteConnection.cpp
    store/SqliteKeyValueStore.cpp
    store/SqliteRecordStore.cpp
)
find_package(Qt6 6.11 REQUIRED COMPONENTS Sql)
target_include_directories(TripPlannerDeviceStore PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerDeviceStore PUBLIC Qt6::Core Qt6::Sql TripPlannerKit)
tp_forbid_network(TripPlannerDeviceStore)

qt_add_library(TripPlannerTripCore STATIC
    PortAgentDirectory.cpp
    PortPack.cpp
    FixtureRepository.cpp
    FixtureTrip.cpp
    FixtureTripLoader.cpp
    ArtworkManifest.cpp
    CaptionsManifest.cpp
    TripDataParser.cpp
    ArtworkCache.cpp
    ArtworkPendingQueue.cpp
    AppPaths.cpp
    ISettingsStore.cpp
    LeaveByCache.cpp
    LeaveByNotifier.cpp
    DayIdentityCache.cpp
    LastDateStore.cpp
    TripCatalogStore.cpp
    SegmentCatalogStore.cpp
    DayEventStore.cpp
    DayEventCodec.cpp
    ExpenseStore.cpp
    ExpenseCodec.cpp
    PackItemStore.cpp
    PackItemCodec.cpp
    SegmentCatalogCodec.cpp
    TripCatalogCodec.cpp
    PortPhrasebookService.cpp
    ShipClockHorizonService.cpp
    TripRepositorySignals.h
)
target_include_directories(TripPlannerTripCore PUBLIC
    ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerTripCore PUBLIC
    TripPlannerDeviceStore TripPlannerPlatform TripPlannerKit Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerTripCore)

qt_add_library(TripPlannerSyncChannel STATIC
    sync/SyncedCollections.cpp
    sync/WriteProject.cpp
    sync/WriteQueue.cpp
    conflict/ContestedSheetModel.cpp
)
target_include_directories(TripPlannerSyncChannel PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerSyncChannel PUBLIC TripPlannerTripCore Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerSyncChannel)

qt_add_library(TripPlannerVisionCore STATIC
    faces/EyeState.cpp
    faces/FaceIndex.cpp
    faces/FaceSignatureStore.cpp
    faces/YunetDecode.cpp
    faces/FaceSignature.cpp
)
target_include_directories(TripPlannerVisionCore PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerVisionCore PUBLIC
    TripPlannerMedia TripPlannerDeviceStore TripPlannerKit Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerVisionCore)

qt_add_library(TripPlannerScreeningCore STATIC
    screening/ScreenImagePrep.cpp
    screening/ScreenPrompts.cpp
    screening/NullScreenBackend.cpp
    screening/MetadataScreenRule.cpp
    screening/Tier0Screen.cpp
    screening/VideoSampler.cpp
    screening/ScreeningService.cpp
    screening/FileScreenMedia.cpp
)
target_include_directories(TripPlannerScreeningCore PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerScreeningCore PUBLIC
    TripPlannerMedia TripPlannerVisionCore TripPlannerKit Qt6::Core Qt6::Gui)
tp_forbid_network(TripPlannerScreeningCore)

qt_add_library(TripPlannerCaptureCore STATIC
    capture/CaptureIndex.cpp
    capture/CaptureRecordCodec.cpp
    backup/DriveBackupController.cpp
    backup/DriveTargetStore.cpp
    backup/DriveUploadEngine.cpp
    capture/CaptureHash.cpp
    capture/CaptureClock.cpp
    capture/ClockAnchor.cpp
    capture/SleepEvidence.cpp
    capture/SleepProbe.cpp
    capture/DayShortlist.cpp
    capture/CaptureSession.cpp
    capture/RecentTakesModel.cpp
    capture/LibraryAccessGate.cpp
    capture/CaptureTakePark.cpp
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
    capture/DayBinder.cpp
    capture/QtLocationSource.cpp
    capture/blockhash.c
)
set_source_files_properties(capture/blockhash.c PROPERTIES LANGUAGE C)
target_include_directories(TripPlannerCaptureCore PUBLIC ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerCaptureCore PUBLIC
    TripPlannerMedia TripPlannerPlatform TripPlannerDeviceStore TripPlannerTripCore
    TripPlannerSpeech TripPlannerKit Qt6::Core Qt6::Gui Qt6::Qml)
if(WIN32)
    target_link_libraries(TripPlannerCaptureCore PUBLIC mincore)
endif()
if(ANDROID)
    find_package(Qt6 6.11 REQUIRED COMPONENTS CorePrivate)
    target_link_libraries(TripPlannerCaptureCore PUBLIC Qt6::CorePrivate)
endif()
tp_forbid_network(TripPlannerCaptureCore)

# QML singletons that register in TripPlanner.Skin stay on this target.
# The module URI does not move.
qt_add_library(TripPlannerSkin STATIC
    SkinController.cpp
    AppMode.cpp
    SkinPreferences.cpp
    ui/Formats.cpp
    SkinCategoryMap.cpp
    SkinOverrideStore.cpp
    SettingsModel.cpp
    DestinationModel.cpp
    LayoutService.cpp
    ActionRegistry.cpp
    CurrencyConverterService.cpp
    FrameViewModel.cpp
    ui/NavigationState.cpp
    TripGateViewModel.cpp
    AboutViewModel.cpp
    IActiveTrip.cpp
    capture/CaptureController.cpp
    capture/ScanSession.cpp
    platform/PlatformCapabilities.cpp
    platform/WinFolderDialog.cpp
)
target_include_directories(TripPlannerSkin PUBLIC ${TP_CLIENT_INCLUDES}
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
target_link_libraries(TripPlannerSkin PUBLIC
    TripPlannerCaptureCore TripPlannerScreeningCore TripPlannerSyncChannel
    Qt6::Core Qt6::Gui Qt6::Qml)
tp_forbid_network(TripPlannerSkin)

add_library(TripPlannerClient INTERFACE)
target_include_directories(TripPlannerClient INTERFACE ${TP_CLIENT_INCLUDES})
target_link_libraries(TripPlannerClient INTERFACE
    TripPlannerMedia TripPlannerPlatform TripPlannerDeviceStore TripPlannerTripCore
    TripPlannerSyncChannel TripPlannerCaptureCore TripPlannerVisionCore
    TripPlannerScreeningCore TripPlannerSkin
    TripPlannerKit TripPlannerSpeech Qt6::Core Qt6::Gui Qt6::Qml)
if(WIN32)
    target_link_libraries(TripPlannerClient INTERFACE mincore)
endif()
if(ANDROID)
    target_link_libraries(TripPlannerClient INTERFACE Qt6::CorePrivate)
endif()
tp_forbid_network(TripPlannerClient)


set(TP_SCREEN_PANELS "${CMAKE_SOURCE_DIR}/kit/data/screen_panels/packs/2026.09.1.json")
set_source_files_properties(${TP_SCREEN_PANELS}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/screen_panels/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "screenpanels"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_SCREEN_PANELS})

set(TP_PORT_CLIMATE "${CMAKE_SOURCE_DIR}/kit/data/port_climate/packs/2026.09.1.json")
set_source_files_properties(${TP_PORT_CLIMATE}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/port_climate/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "portclimate"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_PORT_CLIMATE})

set(TP_CURRENCY_RATES "${CMAKE_SOURCE_DIR}/kit/data/currency_rates/packs/2026.09.1.json")
set_source_files_properties(${TP_CURRENCY_RATES}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/currency_rates/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "currencyrates"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_CURRENCY_RATES})

set(TP_CASH_DEFAULTS "${CMAKE_SOURCE_DIR}/kit/data/cash_defaults/packs/2026.08.1.json")
set_source_files_properties(${TP_CASH_DEFAULTS}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/cash_defaults/packs/2026.08.1.json")
qt_add_resources(TripPlannerSkin "cashdefaults"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_CASH_DEFAULTS})

set(TP_VOCABULARY_PACK "${CMAKE_SOURCE_DIR}/kit/data/vocabulary/packs/2026.09.1.json")
set_source_files_properties(${TP_VOCABULARY_PACK}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/vocabulary/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "vocabularypack"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_VOCABULARY_PACK})

set(TP_ENTRY_RULES "${CMAKE_SOURCE_DIR}/kit/data/entry_rules/packs/2026.09.1.json")
set_source_files_properties(${TP_ENTRY_RULES}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/entry_rules/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "entryrules"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_ENTRY_RULES})

set(TP_PORT_COORDINATES "${CMAKE_SOURCE_DIR}/kit/data/port_coordinates/packs/2026.09.1.json")
set_source_files_properties(${TP_PORT_COORDINATES}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/port_coordinates/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "portcoordinates"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_PORT_COORDINATES})

set(TP_PORT_PHRASES "${CMAKE_SOURCE_DIR}/kit/data/port_phrases/packs/2026.09.1.json")
set_source_files_properties(${TP_PORT_PHRASES}
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/port_phrases/packs/2026.09.1.json")
qt_add_resources(TripPlannerSkin "portphrases"
    PREFIX "/qt/qml/TripPlanner"
    FILES ${TP_PORT_PHRASES})

qt_add_library(TripPlannerPorts STATIC
    PortsViewModel.cpp
    PortEmergencyViewModel.cpp
)
target_include_directories(TripPlannerPorts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerPorts PUBLIC
    TripPlannerClient
    TripPlannerKit
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerPorts)

qt_add_library(TripPlannerPlan STATIC
    PlanViewModel.cpp
    SegmentEditor.cpp
)
target_include_directories(TripPlannerPlan PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerPlan PUBLIC
    TripPlannerClient
    TripPlannerKit
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerPlan)

qt_add_library(TripPlannerMoney STATIC
    money/MoneyViewModel.cpp
)
target_include_directories(TripPlannerMoney PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/money)
target_link_libraries(TripPlannerMoney PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml)
tp_forbid_network(TripPlannerMoney)

qt_add_library(TripPlannerPrepare STATIC
    prepare/EntryRulesEvaluator.cpp
    prepare/PrepareViewModel.cpp
    prepare/LuggageBalanceCalculator.cpp
    prepare/PortClimateAdvisoryService.cpp
)
target_include_directories(TripPlannerPrepare PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/prepare)
target_link_libraries(TripPlannerPrepare PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerPrepare)

qt_add_library(TripPlannerPack STATIC
    PackViewModel.cpp
    PackRowsBuilder.cpp
)
target_include_directories(TripPlannerPack PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/pack
    ${CMAKE_CURRENT_SOURCE_DIR}/prepare)
target_link_libraries(TripPlannerPack PUBLIC
    TripPlannerClient
    TripPlannerPrepare
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerPack)

qt_add_library(TripPlannerMemories STATIC
    memories/MemoriesViewModel.cpp
    memories/BannerPolicy.cpp
    memories/VoyageStatsService.cpp
    memories/MemoriesListVM.cpp
    memories/MemoryDetailVM.cpp
    memories/MemoryOverlayState.cpp
    memories/PeopleVM.cpp
    memories/ReviewTrayVM.cpp
    memories/VoyageStatsVM.cpp
    memories/MemoriesBackupVM.cpp
    memories/ShareGate.cpp
    memories/MemoriesCopy.cpp
)
target_include_directories(TripPlannerMemories PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/memories)
target_link_libraries(TripPlannerMemories PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerMemories)

qt_add_library(TripPlannerScreening STATIC
    screening/ScreeningViewModel.cpp
)
target_include_directories(TripPlannerScreening PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/screening)
target_link_libraries(TripPlannerScreening PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerScreening)

find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(TripPlannerSkin
    URI TripPlanner.Skin
    VERSION 1.0
    DEPENDENCIES
        QtQuick
    QML_FILES
        qml/Theme.qml
        qml/JournalGrain.qml
        qml/SettingsScreen.qml
        qml/CaptureScreen.qml
        qml/capture/ImportSheet.qml
)

# The route drawing on a flight card. Its own module so a visible card does
# not also register the sheets below.
qt_add_library(TripPlannerRouteMap STATIC)
target_link_libraries(TripPlannerRouteMap PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerRouteMap)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/features/travel/qml/FlightRouteMap.qml
    PROPERTIES QT_RESOURCE_ALIAS "qml/travel/FlightRouteMap.qml")
qt_add_qml_module(TripPlannerRouteMap
    URI TripPlanner.RouteMap
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
        QtQuick.Layouts
        TripPlanner.Skin
    QML_FILES
        ${CMAKE_SOURCE_DIR}/features/travel/qml/FlightRouteMap.qml
)

# Sheets the first frame never shows. Importing them from Skin made every
# cold open register their compiled documents before Today existed.
qt_add_library(TripPlannerOverlays STATIC)
target_link_libraries(TripPlannerOverlays PUBLIC
    TripPlannerClient
    TripPlannerRouteMap
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerOverlays)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/features/onboarding/qml/OnboardingOverlay.qml
    PROPERTIES QT_RESOURCE_ALIAS "qml/onboarding/OnboardingOverlay.qml")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/features/update/qml/UpdateDialog.qml
    PROPERTIES QT_RESOURCE_ALIAS "qml/update/UpdateDialog.qml")
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemSheet.qml
    PROPERTIES QT_RESOURCE_ALIAS "qml/travel/TravelItemSheet.qml")
qt_add_qml_module(TripPlannerOverlays
    URI TripPlanner.Overlays
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Controls
        QtQuick.Layouts
        TripPlanner.Skin
        TripPlanner.RouteMap
    QML_FILES
        ${CMAKE_SOURCE_DIR}/features/onboarding/qml/OnboardingOverlay.qml
        ${CMAKE_SOURCE_DIR}/features/update/qml/UpdateDialog.qml
        ${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemSheet.qml
        qml/trip/TripEmptyPlate.qml
        qml/trip/TripSelectSheet.qml
        qml/trip/TripCreateSheet.qml
        qml/trip/AboutSheet.qml
        qml/conflict/ContestedFieldSheet.qml
)

qt_add_qml_module(TripPlannerPorts
    URI TripPlanner.Ports
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
    QML_FILES
        qml/PortsScreen.qml
        qml/ports/PortEmergencySheet.qml
)

qt_add_qml_module(TripPlannerPlan
    URI TripPlanner.Plan
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
        TripPlanner.Ports
    QML_FILES
        qml/PlanScreen.qml
        qml/PortsTab.qml
)

qt_add_qml_module(TripPlannerMoney
    URI TripPlanner.Money
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
    QML_FILES
        qml/money/MoneyScreen.qml
        qml/money/MoneyTab.qml
        qml/money/CashEnvelopeCard.qml
        qml/money/GlyphChip.qml
        qml/money/ExchangeRateCard.qml
        qml/money/TipCalculatorCard.qml
        qml/money/ExpenseLedgerCard.qml
)

qt_add_qml_module(TripPlannerPrepare
    URI TripPlanner.Prepare
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
)

qt_add_qml_module(TripPlannerPack
    URI TripPlanner.Pack
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
        TripPlanner.Prepare
    QML_FILES
        qml/PackScreen.qml
        qml/prepare/PrepareScreen.qml
        qml/prepare/RequirementList.qml
        qml/prepare/LuggagePanel.qml
        qml/prepare/WhySheet.qml
        qml/prepare/PackTab.qml
)

qt_add_qml_module(TripPlannerMemories
    URI TripPlanner.Memories
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
)

# CameraView is the only Skin document that imports QtMultimedia. Keeping it
# in Skin made every cold open load FFmpeg before the first frame. This
# module is loaded when the viewfinder opens.
qt_add_library(TripPlannerCaptureUi STATIC)
target_link_libraries(TripPlannerCaptureUi PUBLIC
    TripPlannerClient
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerCaptureUi)
set_source_files_properties(qml/capture/CameraView.qml
    PROPERTIES QT_RESOURCE_ALIAS CameraView.qml)
qt_add_qml_module(TripPlannerCaptureUi
    URI TripPlanner.Capture
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtQuick.Shapes
        QtMultimedia
        TripPlanner.Skin
    QML_FILES
        qml/capture/CameraView.qml
)

# MemoriesListRegion imports QtMultimedia for playback. The Memories singleton
# stays on the shell; this document loads with the Memories tab.
qt_add_library(TripPlannerMemoriesUi STATIC)
target_link_libraries(TripPlannerMemoriesUi PUBLIC
    TripPlannerMemories
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerMemoriesUi)
set_source_files_properties(qml/MemoriesScreen.qml
    PROPERTIES QT_RESOURCE_ALIAS MemoriesScreen.qml)
set_source_files_properties(qml/MemoriesListRegion.qml
    PROPERTIES QT_RESOURCE_ALIAS MemoriesListRegion.qml)
set_source_files_properties(qml/MemoriesDetailRegion.qml
    PROPERTIES QT_RESOURCE_ALIAS MemoriesDetailRegion.qml)
set_source_files_properties(qml/MemoriesPeopleRegion.qml
    PROPERTIES QT_RESOURCE_ALIAS MemoriesPeopleRegion.qml)
set_source_files_properties(qml/MemoryDetail.qml
    PROPERTIES QT_RESOURCE_ALIAS MemoryDetail.qml)
set_source_files_properties(qml/memories/VoyageStatsCard.qml
    PROPERTIES QT_RESOURCE_ALIAS VoyageStatsCard.qml)
qt_add_qml_module(TripPlannerMemoriesUi
    URI TripPlanner.MemoriesUi
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        QtMultimedia
        TripPlanner.Skin
        TripPlanner.Memories
    QML_FILES
        qml/MemoriesScreen.qml
        qml/MemoriesListRegion.qml
        qml/MemoriesDetailRegion.qml
        qml/MemoriesPeopleRegion.qml
        qml/MemoryDetail.qml
        qml/memories/VoyageStatsCard.qml
)

qt_add_qml_module(TripPlannerScreening
    URI TripPlanner.Screening
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
    QML_FILES
        qml/ScreeningScreen.qml
        qml/ScreeningHost.qml
)

qt_add_library(TripPlannerInTown STATIC
    intown/InTownViewModel.cpp
    intown/InTownInterviewVM.cpp
    intown/InTownShortlistVM.cpp
    intown/InTownPack.cpp
    intown/InTownInterviewSession.cpp
    intown/TasteProfileService.cpp
    intown/InTownVoteService.cpp
)
target_include_directories(TripPlannerInTown PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/intown)
target_link_libraries(TripPlannerInTown PUBLIC
    TripPlannerClient
    TripPlannerKit
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
tp_forbid_network(TripPlannerInTown)

# The interview pack has to travel with this library. TripPlannerCore used to
# own the file, so a QML test that links InTown and not Core loaded an empty
# pack and the interview never started.
set(TP_INTOWN_PACK "${CMAKE_SOURCE_DIR}/kit/data/intown/packs/2026.08.1.json")
set_source_files_properties("${TP_INTOWN_PACK}"
    PROPERTIES QT_RESOURCE_ALIAS "kit/data/intown/packs/2026.08.1.json")
qt_add_resources(TripPlannerInTown "intownpack"
    PREFIX "/qt/qml/TripPlanner"
    FILES "${TP_INTOWN_PACK}")

qt_add_qml_module(TripPlannerInTown
    URI TripPlanner.InTown
    VERSION 1.0
    DEPENDENCIES
        QtQuick
        TripPlanner.Skin
    QML_FILES
        qml/InTownScreen.qml
)

add_subdirectory(capture-qt)
add_subdirectory(vision-onnx)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()

