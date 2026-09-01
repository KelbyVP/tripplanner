set(TP_CLIENT_FAKES
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/fake")

tp_add_cpp_test(tst_fixture_trip tst_fixture_trip.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_trip_repository tst_trip_repository.cpp
    RESOURCES
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_day_identity_cache tst_day_identity_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_leave_by_cache tst_leave_by_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_leave_by_notifier tst_leave_by_notifier.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_artwork_cache tst_artwork_cache.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_skin_controller tst_skin_controller.cpp
    LIBRARIES TripPlannerClient)
tp_add_cpp_test(tst_capture_index tst_capture_index.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_capture_clock tst_capture_clock.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_clock_anchor tst_clock_anchor.cpp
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
tp_add_cpp_test(tst_face_signature tst_face_signature.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_face_index tst_face_index.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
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

find_package(Qt6 6.11 REQUIRED COMPONENTS Multimedia)
tp_add_cpp_test(tst_qt_capture_sources tst_qt_capture_sources.cpp
    LIBRARIES TripPlannerClient
    INCLUDES ${TP_CLIENT_FAKES})
target_sources(tst_qt_capture_sources PRIVATE
    "${CMAKE_SOURCE_DIR}/client/capture/QtMediaSource.cpp")
target_link_libraries(tst_qt_capture_sources PRIVATE Qt6::Multimedia)

tp_add_cpp_test(tst_ports_view_model tst_ports_view_model.cpp
    LIBRARIES TripPlannerPorts
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_pack_view_model tst_pack_view_model.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_cpp_test(tst_pack_chrome tst_pack_chrome.cpp
    LIBRARIES TripPlannerPack
    INCLUDES ${TP_CLIENT_FAKES})
tp_add_qml_test(tst_qml_client
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml"
    LIBRARIES TripPlannerClientplugin TripPlannerPortsplugin TripPlannerPackplugin)
