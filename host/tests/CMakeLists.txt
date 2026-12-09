set(TP_HOST_FAKES
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

tp_add_cpp_test(tst_caption_channel tst_caption_channel.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_day_identity_descriptor tst_day_identity_descriptor.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_asset_channel_token tst_asset_channel_token.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_asset_login_pool tst_asset_login_pool.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_day_trip_repository tst_day_trip_repository.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_group_channel tst_group_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_packing_channel tst_packing_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_sync_push_channel tst_sync_push_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_sync_pull_channel tst_sync_pull_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_memories_channel tst_memories_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_device_register tst_device_register.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_onboarding_vm tst_onboarding_vm.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_onboarding_production tst_onboarding_production.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml)
tp_add_cpp_test(tst_occasion_mapper tst_occasion_mapper.cpp
    LIBRARIES TripPlannerHost)
tp_add_cpp_test(tst_occasion_descriptor tst_occasion_descriptor.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_occasion_repository tst_occasion_repository.cpp
    RESOURCES
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_artwork_transport tst_artwork_transport.cpp
    LIBRARIES TripPlannerHost
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_drive_transport tst_drive_transport.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network)
tp_add_cpp_test(tst_subject_keys tst_subject_keys.cpp
    LIBRARIES TripPlannerHost)
tp_add_cpp_test(tst_artwork_pipeline_log tst_artwork_pipeline_log.cpp
    LIBRARIES TripPlannerHost)
tp_add_cpp_test(tst_link_boundary tst_link_boundary.cpp
    LIBRARIES TripPlannerHost)

tp_add_cpp_test(tst_artwork_channel tst_artwork_channel.cpp
    RESOURCES
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})

tp_add_cpp_test(tst_travel_item_store tst_travel_item_store.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_travel_route_pins tst_travel_route_pins.cpp
    LIBRARIES TripPlannerNetwork)
tp_add_cpp_test(tst_travel_item_form tst_travel_item_form.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
tp_add_cpp_test(tst_travel_items_remote tst_travel_items_remote.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
# ServerSession.cpp calls PlanViewModel::defaultSegmentStore. That symbol
# lives in TripPlannerPlan. tst_session_attach reaches it through
# TripPlannerCore, which links TripPlannerPlan. This test links the network
# library directly, so it has to name TripPlannerPlan itself.
tp_add_cpp_test(tst_catalog_remote tst_catalog_remote.cpp
    LIBRARIES TripPlannerNetwork TripPlannerPlan Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})

tp_add_cpp_test(tst_update_service tst_update_service.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})

tp_add_cpp_test(tst_update_applier tst_update_applier.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})

tp_add_cpp_test(tst_update_view_model tst_update_view_model.cpp
    LIBRARIES TripPlannerNetwork Qt6::Network Qt6::Qml
    INCLUDES ${TP_HOST_FAKES})
