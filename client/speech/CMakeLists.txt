# speech produces text. It never produces a media file.
qt_add_library(TripPlannerSpeech STATIC
    ISpeechController.h
    SpeechController.h
    SpeechController.cpp
    NullSpeechBackend.h
    NullSpeechBackend.cpp)
target_include_directories(TripPlannerSpeech PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(TripPlannerSpeech PUBLIC Qt6::Core)
tp_forbid_network(TripPlannerSpeech)
