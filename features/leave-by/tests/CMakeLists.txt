set(TP_LEAVEBY_FAKES
    "${CMAKE_SOURCE_DIR}/client/tests"
    "${CMAKE_SOURCE_DIR}/client/tests/fake")

tp_add_cpp_test(tst_leave_by_view_model tst_leave_by_view_model.cpp
    RESOURCES
    LIBRARIES TripPlannerLeaveBy
    INCLUDES ${TP_LEAVEBY_FAKES})
tp_add_cpp_test(tst_leave_by_walk_pack tst_leave_by_walk_pack.cpp
    RESOURCES
    LIBRARIES TripPlannerLeaveBy)
tp_add_cpp_test(tst_leave_by_engine tst_leave_by_engine.cpp
    LIBRARIES TripPlannerLeaveBy)
tp_add_cpp_test(tst_group_line tst_group_line.cpp
    LIBRARIES TripPlannerLeaveBy)
tp_add_cpp_test(tst_look_lock_plates tst_look_lock_plates.cpp
    RESOURCES
    LIBRARIES TripPlannerLeaveBy
    INCLUDES ${TP_LEAVEBY_FAKES})

tp_add_cpp_test(tst_route_metrics tst_route_metrics.cpp
    LIBRARIES TripPlannerLeaveBy)
