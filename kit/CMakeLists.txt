qt_add_library(TripPlannerKit STATIC
    TimeDomain.cpp
    SlackLadder.cpp
    SyncChip.cpp
    SkinCatalogue.cpp
    SemanticPalette.cpp
    DayIdentityProject.cpp
    AshoreWindow.cpp
    DestinationCatalogue.cpp
    LayoutCatalogue.cpp
    ActionCatalogue.cpp
    FrameChrome.cpp
)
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

target_include_directories(TripPlannerKit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerKit PUBLIC
    Qt6::Core Qt6::Gui TripPlannerCoreKernel TripPlannerStore)
tp_forbid_network(TripPlannerKit)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()
