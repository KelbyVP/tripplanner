qt_add_library(TripPlannerKitDomain STATIC
    TimeDomain.cpp
    SlackLadder.cpp
    SyncChip.cpp
    ChannelState.cpp
    CheckinVerb.cpp
    DayIdentityProject.cpp
    DayIdentityRecord.cpp
    AshoreWindow.cpp
    DestinationCatalogue.cpp
    LayoutCatalogue.cpp
    ActionCatalogue.cpp
    FrameChrome.cpp
    InTownFit.cpp
    GroupFeed.cpp
    PackReader.cpp
    DayCursor.cpp
    HeroResolve.cpp
)
target_include_directories(TripPlannerKitDomain PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerKitDomain PUBLIC Qt6::Core)
tp_forbid_network(TripPlannerKitDomain)

qt_add_library(TripPlannerKitUi STATIC
    SkinCatalogue.cpp
    SemanticPalette.cpp
)
target_link_libraries(TripPlannerKitUi PUBLIC Qt6::Gui TripPlannerKitDomain)
tp_forbid_network(TripPlannerKitUi)

# Vendored from kvp-shared (TDD 01 Phase 5 steps 5.0 and 5.1). TripPlanner
# vendors instead of adding the sibling checkout to the build, because
# .github/workflows/ci.yml is a bare `actions/checkout@v4` and the product gate
# has to stay green without a sibling beside it - the same reason
# kit/vendor/comfy-client.cjs is a copy. host/tools/sync-vendored.mjs is the
# drift gate for every vendored library; edit the source of truth, never these
# files. Their coverage belongs to the kvp-shared gate, and verify-ui.ps1
# excludes kit/vendor from the floor for that reason.
qt_add_library(TripPlannerCoreKernel STATIC
    vendor/core-kernel/src/deviceid.cpp
    vendor/core-kernel/src/atomicfile.cpp
    vendor/core-kernel/src/singleflight.cpp
)
target_include_directories(TripPlannerCoreKernel PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/core-kernel)
target_link_libraries(TripPlannerCoreKernel PUBLIC Qt6::Core)
tp_forbid_network(TripPlannerCoreKernel)

qt_add_library(TripPlannerStore STATIC
    vendor/store/src/schema.cpp
    vendor/store/src/recordstore.cpp
)
target_include_directories(TripPlannerStore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/store)
target_link_libraries(TripPlannerStore PUBLIC Qt6::Core TripPlannerCoreKernel)
tp_forbid_network(TripPlannerStore)

qt_add_library(TripPlannerAuth STATIC
    vendor/auth/src/secretstore.cpp
    vendor/auth/src/session.cpp
    vendor/auth/src/oauth2.cpp
)
target_include_directories(TripPlannerAuth PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/auth)
target_link_libraries(TripPlannerAuth PUBLIC Qt6::Core TripPlannerCoreKernel TripPlannerStore)
# No exception: kvp_auth performs no request. It holds a token some flow already
# obtained and answers whether it is still worth sending, which is why the OAuth
# half of it is pure string work over bytes a caller hands in.
tp_forbid_network(TripPlannerAuth)

qt_add_library(TripPlannerSync STATIC
    vendor/sync/src/conflictpolicy.cpp
    vendor/sync/src/registry.cpp
    vendor/sync/src/queue.cpp
)
target_include_directories(TripPlannerSync PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/sync)
target_link_libraries(TripPlannerSync PUBLIC Qt6::Core TripPlannerCoreKernel TripPlannerStore)
# The queue knows no transport: an envelope is built here and handed to whatever
# reaches a server. That is what lets the whole of conflict pass 1 be tested
# without a socket, and why this target forbids the network like the rest.
tp_forbid_network(TripPlannerSync)

# Umbrella so existing link lines keep one name. Domain does not re-export the
# vendored targets; those stay on this interface.
qt_add_library(TripPlannerKit INTERFACE)
target_link_libraries(TripPlannerKit INTERFACE
    TripPlannerKitDomain
    TripPlannerKitUi
    Qt6::Core
    Qt6::Gui
    TripPlannerCoreKernel
    TripPlannerStore
    TripPlannerAuth
    TripPlannerSync)
tp_forbid_network(TripPlannerKit)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()
