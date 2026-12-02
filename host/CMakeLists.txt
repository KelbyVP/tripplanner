set(TP_SOURCES
    AssetChannel.cpp
    DayArtworkCoordinator.cpp
    HeroSourceResolver.cpp
    AssetChannelCore.cpp
    ArtworkChannel.cpp
    CaptionChannel.cpp
    AssetChannelGroup.cpp
    AssetChannelIdentity.cpp
    AssetChannelOccasion.cpp
    AssetChannelPack.cpp
    AssetAuthenticator.cpp
    AssetLoginPool.cpp
    AssetDescriptor.cpp
    ArtworkCacheWriter.cpp
    ArtworkEnsure.cpp
    ArtworkJobQueue.cpp
    SubjectKeys.cpp
    DayIdentityDescriptor.cpp
    OccasionMapper.cpp
    OccasionDescriptor.cpp
    CheckinDescriptor.cpp
    PackingDescriptor.cpp
    MemoriesDescriptor.cpp
    AssetChannelMemories.cpp
    AssetReplyRouter.cpp
    ArtworkPipelineLog.cpp
    DayTripRepository.cpp
    SyncPushChannel.cpp
    SyncPullChannel.cpp
    DeviceRegisterChannel.cpp
    InviteCode.cpp
    OnboardingService.cpp
    ${CMAKE_SOURCE_DIR}/features/onboarding/OnboardingViewModel.cpp
    ChannelIdentityPolicy.cpp
)
qt_add_library(TripPlannerHost STATIC ${TP_SOURCES})
target_include_directories(TripPlannerHost PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/features/onboarding)
target_link_libraries(TripPlannerHost PUBLIC TripPlannerClient TripPlannerKit Qt6::Core Qt6::Gui Qt6::Qml)
tp_forbid_network(TripPlannerHost)

set(TP_NETWORK_SOURCES
    ServerSession.cpp
    SyncWiring.cpp
    QNetworkArtworkTransport.cpp
    DriveHttp.cpp
    DriveTokenVault.cpp
    DriveReadWorker.cpp
    DriveUploadTransport.cpp
    DriveOAuth.cpp
    AndroidDriveAuthorizer.cpp
    DesktopDriveConsent.cpp
    DriveConsentSignIn.cpp
    BlockedQmlNetwork.cpp
    ${CMAKE_SOURCE_DIR}/features/travel/TravelItemViewModel.cpp
    ${CMAKE_SOURCE_DIR}/features/travel/TravelItemForm.cpp
    ${CMAKE_SOURCE_DIR}/features/travel/TravelItemEditor.cpp
    ${CMAKE_SOURCE_DIR}/features/travel/TravelItemShareFormatter.cpp
    ${CMAKE_SOURCE_DIR}/features/travel/TravelRoutePins.cpp
    TravelItemStore.cpp
    TravelItemsRemote.cpp
    QNetworkHttpGet.cpp
    UpdateFeed.cpp
    UpdateDownloader.cpp
    UpdateService.cpp
    AndroidPackageInstaller.cpp
    UpdateApplier.cpp
    ${CMAKE_SOURCE_DIR}/features/update/UpdateViewModel.cpp
    OnboardingProduction.cpp
)
qt_add_library(TripPlannerNetwork STATIC ${TP_NETWORK_SOURCES})
target_include_directories(TripPlannerNetwork PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/features/travel
    ${CMAKE_SOURCE_DIR}/features/update)
target_link_libraries(TripPlannerNetwork PUBLIC TripPlannerHost Qt6::Network)
target_compile_definitions(TripPlannerNetwork PRIVATE TP_APP_VERSION="${PROJECT_VERSION}")
if(ANDROID)
    # DriveConsentSignIn reads the consent redirect back through the existing
    # QtActivity, whose new-intent listeners Qt keeps behind CorePrivate - the
    # same private seam QtLocationSource already reaches for its permissions.
    find_package(Qt6 6.11 REQUIRED COMPONENTS CorePrivate)
    target_link_libraries(TripPlannerNetwork PUBLIC Qt6::CorePrivate)
endif()

foreach(_tp_target TripPlannerHost TripPlannerNetwork)
    get_target_property(_tp_libs ${_tp_target} LINK_LIBRARIES)
    if(NOT _tp_libs)
        get_target_property(_tp_libs ${_tp_target} INTERFACE_LINK_LIBRARIES)
    endif()
    foreach(_lib IN LISTS _tp_libs)
        if(_lib MATCHES "Http|WebSockets|RemoteObjects")
            message(FATAL_ERROR "Brief 06b forbids ${_lib}")
        endif()
        if((_tp_target STREQUAL "TripPlannerHost") AND _lib MATCHES "(Qt6|Qt)::Network")
            message(FATAL_ERROR "${_tp_target} must not link ${_lib} directly")
        endif()
    endforeach()
endforeach()

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()
