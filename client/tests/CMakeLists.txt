set(TP_CLIENT_FAKES
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

tp_add_cpp_test(tst_fixture_trip tst_fixture_trip.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_port_agent_directory tst_port_agent_directory.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_port_phrasebook tst_port_phrasebook.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_port_emergency_vm tst_port_emergency_vm.cpp
    LIBRARIES TripPlannerPorts)
tp_add_cpp_test(tst_fixture_shapes tst_fixture_shapes.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_trip_repository tst_trip_repository.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_device_store tst_device_store.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_sqlite_store tst_sqlite_store.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_file_key_value_store tst_file_key_value_store.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_base_defaults tst_base_defaults.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_day_identity_cache tst_day_identity_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_currency_converter tst_currency_converter.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_ship_clock_horizon tst_ship_clock_horizon.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_leave_by_cache tst_leave_by_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_leave_by_notifier tst_leave_by_notifier.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_artwork_cache tst_artwork_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_skin_controller tst_skin_controller.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_last_date_store tst_last_date_store.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_skin_category_map tst_skin_category_map.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_destination_model tst_destination_model.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_layout_service tst_layout_service.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_device_identity tst_device_identity.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_platform_capabilities tst_platform_capabilities.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_notification_permission tst_notification_permission.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_action_registry tst_action_registry.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_frame_view_model tst_frame_view_model.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_trip_gate tst_trip_gate.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_scoped_catalog_migration tst_scoped_catalog_migration.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_plan_segments tst_plan_segments.cpp
    LIBRARIES TripPlannerPlan TripPlannerClient)
tp_add_cpp_test(tst_capture_index tst_capture_index.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_index_import tst_capture_index_import.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_sync_queue_wiring tst_sync_queue_wiring.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_write_queue tst_write_queue.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_navigation_state tst_navigation_state.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_settings_store tst_settings_store.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_contested_sheet tst_contested_sheet.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_clock tst_capture_clock.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_clock_anchor tst_clock_anchor.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_sleep_probe tst_sleep_probe.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_shortlist tst_day_shortlist.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_shortlist_rungs tst_day_shortlist_rungs.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_shortlist_evidence tst_day_shortlist_evidence.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_shortlist_failclosed tst_day_shortlist_failclosed.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_controller tst_capture_controller.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_qt_location_source tst_qt_location_source.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_session tst_capture_session.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_scan_session tst_scan_session.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_voice tst_capture_voice.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_photo tst_capture_photo.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_video tst_capture_video.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_storage tst_capture_storage.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_drive_backup tst_drive_backup.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_drive_offer tst_drive_offer.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_face_signature tst_face_signature.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_face_index tst_face_index.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_yunet_decode tst_yunet_decode.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_face_backend tst_face_backend.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_speech_controller tst_speech_controller.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_transcript tst_capture_transcript.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_media_import tst_media_import.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_photo_picker tst_photo_picker.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_library_scan tst_library_scan.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_duplicate_group tst_duplicate_group.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_media_instant tst_media_instant.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_binder tst_day_binder.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_eye_state tst_eye_state.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screening_service tst_screening_service.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screen_verdict_row tst_screen_verdict_row.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screen_tier0 tst_screen_tier0.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_video_sampler tst_video_sampler.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screen_prompts tst_screen_prompts.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
# The production screening backend, executed rather than read as text.
#
# OnnxScreenBackend.cpp stays out of TripPlannerClient - adding it there would
# hand every ctest binary in this tree an ONNX Runtime dependency, which is why
# the two face backends are app-target sources too. It is compiled into THIS
# target only, with neither TP_HAS_ORT nor TP_HAS_SCREEN_MODEL defined, which
# is the arm a clean clone and the desktop app both ship. OrtSession.cpp comes
# with it because that is where ortLoadModelBytes lives.
#
# It stays coverage-EXCLUDED in tools/verify-ui.ps1 all the same: the tensor run
# it wraps has no runtime to execute here, so a coverage number over this file
# would be a number about the half that cannot fail.
tp_add_cpp_test(tst_screen_backend tst_screen_backend.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
target_sources(tst_screen_backend PRIVATE
    "${CMAKE_SOURCE_DIR}/client/vision-onnx/OnnxScreenBackend.cpp"
    "${CMAKE_SOURCE_DIR}/client/vision-onnx/OrtSession.cpp"
    "${CMAKE_SOURCE_DIR}/client/vision-onnx/OrtRuntime.cpp")

set(_tp_ort_test_res "${CMAKE_CURRENT_BINARY_DIR}/ort_test_resources")
file(WRITE "${_tp_ort_test_res}/models/ocec.onnx" "WEIGHTS_OCEC")
file(WRITE "${_tp_ort_test_res}/models/sface.onnx" "WEIGHTS_SFACE")
file(WRITE "${_tp_ort_test_res}/models/yunet.onnx" "WEIGHTS_YUNET")
file(WRITE "${_tp_ort_test_res}/models/my_yunet.onnx" "WEIGHTS_DECOY_MY_YUNET")
file(WRITE "${_tp_ort_test_res}/models/clip_vision_int8.onnx" "WEIGHTS_CLIP")
file(WRITE "${_tp_ort_test_res}/models/screen_prompts.json" "{\"prompts_version\":\"test\"}")
file(WRITE "${_tp_ort_test_res}/models/shared.onnx" "WEIGHTS_MODELS_SHARED")
file(WRITE "${_tp_ort_test_res}/alt/shared.onnx" "WEIGHTS_ALT_SHARED")
tp_add_cpp_test(tst_ort_session tst_ort_session.cpp
    LIBRARIES TripPlannerClient)
target_sources(tst_ort_session PRIVATE
    "${CMAKE_SOURCE_DIR}/client/vision-onnx/OrtSession.cpp")
qt_add_resources(tst_ort_session tp_ort_session_models
    PREFIX "/tp_ort_test"
    BASE "${_tp_ort_test_res}"
    FILES
        "${_tp_ort_test_res}/models/ocec.onnx"
        "${_tp_ort_test_res}/models/sface.onnx"
        "${_tp_ort_test_res}/models/yunet.onnx"
        "${_tp_ort_test_res}/models/my_yunet.onnx"
        "${_tp_ort_test_res}/models/clip_vision_int8.onnx"
        "${_tp_ort_test_res}/models/screen_prompts.json"
        "${_tp_ort_test_res}/models/shared.onnx"
        "${_tp_ort_test_res}/alt/shared.onnx")

find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)
tp_add_cpp_test(tst_capture_take_park tst_capture_take_park.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_qt_capture_sources tst_qt_capture_sources.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
target_sources(tst_qt_capture_sources PRIVATE
    "${CMAKE_SOURCE_DIR}/client/capture-qt/QtMediaSource.cpp"
    "${CMAKE_SOURCE_DIR}/client/capture-qt/QtScreenMedia.cpp"
    "${CMAKE_SOURCE_DIR}/client/capture-qt/JpegExif.cpp")
target_link_libraries(tst_qt_capture_sources PRIVATE Qt6::Multimedia)
if(ANDROID)
    find_package(Qt6 6.11 REQUIRED COMPONENTS CorePrivate)
    target_link_libraries(tst_qt_capture_sources PRIVATE Qt6::CorePrivate)
endif()

tp_add_cpp_test(tst_ports_view_model tst_ports_view_model.cpp
    LIBRARIES TripPlannerPorts
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_money_view_model tst_money_view_model.cpp
    LIBRARIES TripPlannerMoney
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_money_budget_settle tst_money_budget_settle.cpp
    LIBRARIES TripPlannerMoney
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_pack_view_model tst_pack_view_model.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_luggage_balance tst_luggage_balance.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_port_climate_advisory tst_port_climate_advisory.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_pack_chrome tst_pack_chrome.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_memories_view_model tst_memories_view_model.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_memories_chrome tst_memories_chrome.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_memories_review tst_memories_review.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_memories_person_search tst_memories_person_search.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screening_gallery tst_screening_gallery.cpp
    LIBRARIES TripPlannerScreening
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_screening_chrome tst_screening_chrome.cpp
    LIBRARIES TripPlannerScreening
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_banner_policy tst_banner_policy.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_review_tray tst_review_tray.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_voyage_stats tst_voyage_stats.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_memories_albums_export tst_memories_albums_export.cpp
    LIBRARIES TripPlannerMemories
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_cpp_test(tst_plan_view_model tst_plan_view_model.cpp
    LIBRARIES TripPlannerPlan
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_plan_modules tst_plan_modules.cpp
    LIBRARIES TripPlannerPlan TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_qml_test(tst_qml_client
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    LIBRARIES TripPlannerSkinplugin TripPlannerPrepareplugin TripPlannerPlanplugin TripPlannerPortsplugin TripPlannerPackplugin TripPlannerMoneyplugin TripPlannerMemoriesplugin TripPlannerMemoriesUiplugin TripPlannerCaptureUiplugin TripPlannerScreeningplugin TripPlannerOverlaysplugin TripPlannerRouteMapplugin TripPlannerInTownplugin)
tp_add_cpp_test(tst_prepare_view_model tst_prepare_view_model.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_prepare_modules tst_prepare_modules.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_cpp_test(tst_intown_chrome tst_intown_chrome.cpp
    LIBRARIES TripPlannerInTown TripPlannerKit
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_cpp_test(tst_taste_profile tst_taste_profile.cpp
    LIBRARIES TripPlannerInTown TripPlannerKit
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_cpp_test(tst_intown_vote tst_intown_vote.cpp
    LIBRARIES TripPlannerInTown TripPlannerKit
    INCLUDES ${TP_CLIENT_FAKES})

tp_add_cpp_test(tst_intown_interview tst_intown_interview.cpp
    LIBRARIES TripPlannerInTown TripPlannerKit
    INCLUDES ${TP_CLIENT_FAKES})



tp_add_cpp_test(tst_sqlite_kv_store tst_sqlite_kv_store.cpp
    LIBRARIES TripPlannerClient)
