# qmlcachegen names its output from the QML file's path relative to the
# directory that registers the module. A path that leaves that directory
# contains "..", and ninja will not mkdir the result. These modules list
# files that live under features/ and client/. The repository root is the
# directory that contains all of them. The resource alias is the qrc path
# the QML already loads, so the URL does not change.

function(tp_alias_qml_from_here abs_path alias)
    file(RELATIVE_PATH _tp_rel "${CMAKE_CURRENT_SOURCE_DIR}" "${abs_path}")
    if(_tp_rel MATCHES "\\.\\.")
        message(FATAL_ERROR
            "qmlcachegen output for ${abs_path} would contain '..' (${_tp_rel}) when registered from ${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    set_source_files_properties("${abs_path}" PROPERTIES QT_RESOURCE_ALIAS "${alias}")
endfunction()

function(tp_register_client_qml_modules)
    # The library and the module are created in this call. The root
    # CMakeLists makes the call, so both share that source directory.
    # A library created under client/ and a module registered here puts
    # the cache .cpp on a cross-directory tooling target, and ninja
    # reports a dependency cycle through that target.

    qt_add_library(TripPlannerRouteMap STATIC)
    target_link_libraries(TripPlannerRouteMap PUBLIC
        TripPlannerClient
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
    tp_forbid_network(TripPlannerRouteMap)

    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/features/travel/qml/FlightRouteMap.qml"
        "qml/travel/FlightRouteMap.qml")
    qt_add_qml_module(TripPlannerRouteMap
        URI TripPlanner.RouteMap
        VERSION 1.0
        DEPENDENCIES
            QtQuick
            QtQuick.Controls
            QtQuick.Layouts
            TripPlanner.Skin
        QML_FILES
            "${CMAKE_SOURCE_DIR}/features/travel/qml/FlightRouteMap.qml"
    )

    qt_add_library(TripPlannerOverlays STATIC)
    target_link_libraries(TripPlannerOverlays PUBLIC
        TripPlannerClient
        TripPlannerRouteMap
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
    tp_forbid_network(TripPlannerOverlays)

    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/features/onboarding/qml/OnboardingOverlay.qml"
        "qml/onboarding/OnboardingOverlay.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/features/update/qml/UpdateDialog.qml"
        "qml/update/UpdateDialog.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemSheet.qml"
        "qml/travel/TravelItemSheet.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/client/qml/trip/TripEmptyPlate.qml"
        "qml/trip/TripEmptyPlate.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/client/qml/trip/TripSelectSheet.qml"
        "qml/trip/TripSelectSheet.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/client/qml/trip/TripCreateSheet.qml"
        "qml/trip/TripCreateSheet.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/client/qml/trip/AboutSheet.qml"
        "qml/trip/AboutSheet.qml")
    tp_alias_qml_from_here(
        "${CMAKE_SOURCE_DIR}/client/qml/conflict/ContestedFieldSheet.qml"
        "qml/conflict/ContestedFieldSheet.qml")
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
            "${CMAKE_SOURCE_DIR}/features/onboarding/qml/OnboardingOverlay.qml"
            "${CMAKE_SOURCE_DIR}/features/update/qml/UpdateDialog.qml"
            "${CMAKE_SOURCE_DIR}/features/travel/qml/TravelItemSheet.qml"
            "${CMAKE_SOURCE_DIR}/client/qml/trip/TripEmptyPlate.qml"
            "${CMAKE_SOURCE_DIR}/client/qml/trip/TripSelectSheet.qml"
            "${CMAKE_SOURCE_DIR}/client/qml/trip/TripCreateSheet.qml"
            "${CMAKE_SOURCE_DIR}/client/qml/trip/AboutSheet.qml"
            "${CMAKE_SOURCE_DIR}/client/qml/conflict/ContestedFieldSheet.qml"
    )
endfunction()
