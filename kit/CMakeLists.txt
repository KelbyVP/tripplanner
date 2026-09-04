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
# Vendored from kvp-shared/core-kernel (TDD 01 Phase 5 step 5.0). TripPlanner
# vendors instead of adding the sibling checkout to the build, because
# .github/workflows/ci.yml is a bare `actions/checkout@v4` and the product gate
# has to stay green without a sibling beside it - the same reason
# kit/vendor/comfy-client.cjs is a copy. host/tools/sync-core-kernel.mjs is the
# drift gate; edit the source of truth, never these files.
qt_add_library(TripPlannerCoreKernel STATIC
    vendor/core-kernel/src/deviceid.cpp
)
target_include_directories(TripPlannerCoreKernel PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/core-kernel)
target_link_libraries(TripPlannerCoreKernel PUBLIC Qt6::Core)
tp_forbid_network(TripPlannerCoreKernel)

target_include_directories(TripPlannerKit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(TripPlannerKit PUBLIC Qt6::Core Qt6::Gui TripPlannerCoreKernel)
tp_forbid_network(TripPlannerKit)

if(TP_BUILD_TESTS)
    add_subdirectory(tests)
endif()
