set(TP_TODAY_FAKES
    "${CMAKE_SOURCE_DIR}/client/tests"
    "${CMAKE_SOURCE_DIR}/client/tests/fake"
    "${CMAKE_SOURCE_DIR}/host/tests"
    "${CMAKE_SOURCE_DIR}/host/tests/fake")

tp_add_cpp_test(tst_today_view_model tst_today_view_model.cpp
    RESOURCES
    LIBRARIES TripPlannerToday TripPlannerNetwork
    INCLUDES ${TP_TODAY_FAKES})
tp_add_cpp_test(tst_hero_chrome tst_hero_chrome.cpp
    RESOURCES
    LIBRARIES TripPlannerToday
    INCLUDES ${TP_TODAY_FAKES})
tp_add_cpp_test(tst_ashore_window tst_ashore_window.cpp
    LIBRARIES TripPlannerToday)
tp_add_cpp_test(tst_occasion_filter tst_occasion_filter.cpp
    LIBRARIES TripPlannerToday)
tp_add_cpp_test(tst_day_events tst_day_events.cpp
    LIBRARIES TripPlannerToday
    INCLUDES ${TP_TODAY_FAKES})

tp_add_qml_test(tst_qml_today
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    RESOURCES
    LIBRARIES TripPlannerTodayplugin TripPlannerClientplugin TripPlannerPortsplugin TripPlannerRouteMapplugin)
