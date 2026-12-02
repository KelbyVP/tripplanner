# ONNX Runtime discovery. One block, every platform, answered before anything
# decides what to ship - because what this build can RUN decides what it may
# CARRY, and the two questions used to be asked in the wrong order.
#
# TP_HAS_ORT was set inside the Android deployment branch alone. Windows is one of this
# project's two shipping platforms, so on the desktop the image encoder, YuNet,
# SFace and OCEC were all compiled out - while the screen-model block below,
# which asks only whether a file exists, embedded 89 MB of weights into
# TripPlannerApp.exe that nothing in the binary could read. The app then said
# "this build carries no screening model" while carrying it.
#
# The Windows runtime comes from the same place the weights do: a pinned
# sha256, fetched by app/tools/fetch-models.ps1, never in the tree. It lands in
# a machine cache rather than app/assets/models because it is a build
# dependency, not an asset. TP_ORT_WIN_ROOT overrides the cache for a machine
# that already has a copy.
set(TP_HAS_ORT_RUNTIME OFF)
set(TP_ORT_INCLUDE_DIR "")
set(TP_ORT_IMPORT_LIB "")
set(TP_ORT_SHARED_LIB "")
# Spelled by system name rather than with the short platform variables, and
# the short spellings are kept out of these comments too. app/tests/
# tst_android_cmake.cpp locates the packaging if(ANDROID) by
# QT_ANDROID_PACKAGE_NAME (an earlier if(ANDROID) may omit CLIP from the phone
# APK). Discovery still uses this long spelling so a comment or this block
# cannot be mistaken for the packaging neighbour of if(WIN32).
if(CMAKE_SYSTEM_NAME STREQUAL "Android")
    # Headers only. The device links nothing: libonnxruntime.so is dlopen'd at
    # run time, which is what ORT_API_MANUAL_INIT below is the contract for.
    if(DEFINED TP_ORT_INCLUDE AND EXISTS "${TP_ORT_INCLUDE}/onnxruntime_cxx_api.h")
        set(TP_ORT_INCLUDE_DIR "${TP_ORT_INCLUDE}")
    endif()
    if(NOT TP_ORT_INCLUDE_DIR)
        set(_tp_ort_cache "$ENV{LOCALAPPDATA}/TripPlanner/ort-cache")
        if(EXISTS "${_tp_ort_cache}")
            file(GLOB_RECURSE _tp_ort_hxx "${_tp_ort_cache}/*.h")
            foreach(_h IN LISTS _tp_ort_hxx)
                get_filename_component(_tp_ort_name "${_h}" NAME)
                if(_tp_ort_name STREQUAL "onnxruntime_cxx_api.h")
                    get_filename_component(TP_ORT_INCLUDE_DIR "${_h}" DIRECTORY)
                    break()
                endif()
            endforeach()
        endif()
    endif()
    if(NOT TP_ORT_INCLUDE_DIR)
        set(_tp_gradle_ort
            "$ENV{USERPROFILE}/.gradle/caches/modules-2/files-2.1/com.microsoft.onnxruntime/onnxruntime-android")
        file(GLOB_RECURSE _tp_aars "${_tp_gradle_ort}/*.aar")
        set(_tp_aar "")
        foreach(_cand IN LISTS _tp_aars)
            if(_cand MATCHES "${TP_ONNXRUNTIME_VERSION}")
                set(_tp_aar "${_cand}")
                break()
            endif()
        endforeach()
        if(NOT _tp_aar)
            message(FATAL_ERROR "ONNX Runtime headers missing for pin ${TP_ONNXRUNTIME_VERSION}")
        endif()
        set(_tp_ort_extract "${CMAKE_BINARY_DIR}/ort-aar-prefab")
        file(MAKE_DIRECTORY "${_tp_ort_extract}")
        file(ARCHIVE_EXTRACT INPUT "${_tp_aar}" DESTINATION "${_tp_ort_extract}")
        if(EXISTS "${_tp_ort_extract}/headers/onnxruntime_cxx_api.h")
            set(TP_ORT_INCLUDE_DIR "${_tp_ort_extract}/headers")
        else()
            file(GLOB_RECURSE _tp_ort_hxx2 "${_tp_ort_extract}/*.h")
            foreach(_h IN LISTS _tp_ort_hxx2)
                get_filename_component(_tp_ort_name2 "${_h}" NAME)
                if(_tp_ort_name2 STREQUAL "onnxruntime_cxx_api.h")
                    get_filename_component(TP_ORT_INCLUDE_DIR "${_h}" DIRECTORY)
                    break()
                endif()
            endforeach()
        endif()
    endif()
    if(NOT TP_ORT_INCLUDE_DIR)
        message(FATAL_ERROR "ONNX Runtime headers missing for pin ${TP_ONNXRUNTIME_VERSION}")
    endif()
    set(TP_HAS_ORT_RUNTIME ON)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(_tp_ort_win "$ENV{LOCALAPPDATA}/TripPlanner/ort-cache/win-x64-${TP_ONNXRUNTIME_VERSION}")
    if(DEFINED TP_ORT_WIN_ROOT)
        set(_tp_ort_win "${TP_ORT_WIN_ROOT}")
    endif()
    # All three, or none. Headers with no import library is a link error at the
    # end of a long build; an import library with no DLL is an app that will not
    # start, which is worse than one that holds every item back.
    if(EXISTS "${_tp_ort_win}/include/onnxruntime_cxx_api.h"
       AND EXISTS "${_tp_ort_win}/lib/onnxruntime.lib"
       AND EXISTS "${_tp_ort_win}/lib/onnxruntime.dll")
        set(TP_ORT_INCLUDE_DIR "${_tp_ort_win}/include")
        set(TP_ORT_IMPORT_LIB "${_tp_ort_win}/lib/onnxruntime.lib")
        set(TP_ORT_SHARED_LIB "${_tp_ort_win}/lib/onnxruntime.dll")
        set(TP_HAS_ORT_RUNTIME ON)
    else()
        message(STATUS
            "No ONNX Runtime for Windows under ${_tp_ort_win}: screening, face "
            "matching and the eye stage are all compiled out, every item is held "
            "back and share stays unavailable, which is a shipped state. To enable "
            "them, run app/tools/fetch-models.ps1 and then configure again - the "
            "runtime is only looked for at configure time, so building again is "
            "not enough.")
    endif()
endif()

# Brief 19 PR 2. The screening model, and the one condition under which this
# build may claim to have one.
#
# The prompt table is committed and always ships: without it the backend has
# nothing to refuse with, and its refusal is the shipped behaviour. The weights
# are 89 MB, gitignored, and fetched by app/tools/fetch-models.ps1 under a
# pinned sha256, so a clean clone has the table and no model.
#
# TP_HAS_SCREEN_MODEL is defined only when the file is present AND the table's
# own model_sha256 is the hash of that exact file. Present-and-wrong is the
# dangerous state, not the absent one: a stale download beside a fresh table
# would produce scores, and scores from the wrong weights look exactly like
# scores from the right ones. Refusing the pair is `ready() == false`, which
# holds every item back, which is the same as having no model at all.
set(TP_SCREEN_PROMPTS "${CMAKE_SOURCE_DIR}/app/assets/models/screen_prompts.json")
set(TP_SCREEN_MODEL "${CMAKE_SOURCE_DIR}/app/assets/models/clip_vision_int8.onnx")
set(TP_SCREEN_RESOURCES "assets/models/screen_prompts.json")
#
# EXISTS is answered once, here, when the build system is generated. Fetching
# the weights afterwards and building again therefore changes nothing at all,
# because nothing re-runs this block - so the absent case says so out loud
# rather than staying silent, which is how a developer who did everything right
# ends up staring at a share control that will not turn on.
set(TP_HAS_SCREEN_MODEL OFF)
if(NOT TP_HAS_ORT_RUNTIME)
    # A build that cannot run the weights does not carry them. This condition is
    # the reason discovery happens above rather than beside the target: an 89 MB
    # resource nothing in the binary can read is 89 MB of nothing, and it made
    # the refusal sentence a lie.
    message(STATUS
        "No screening model: this build has no ONNX Runtime, so the weights are "
        "not embedded even if they are on disk.")
elseif(NOT EXISTS "${TP_SCREEN_MODEL}")
    message(STATUS
        "No screening model: app/assets/models/clip_vision_int8.onnx is absent. "
        "Every item is held back and share stays unavailable, which is a shipped "
        "state. To enable it, run app/tools/fetch-models.ps1 and then configure again "
        "- the model is only looked for at configure time, so building again is not enough.")
endif()
if(TP_HAS_ORT_RUNTIME AND EXISTS "${TP_SCREEN_MODEL}" AND EXISTS "${TP_SCREEN_PROMPTS}")
    file(SHA256 "${TP_SCREEN_MODEL}" _tp_screen_model_sha)
    file(READ "${TP_SCREEN_PROMPTS}" _tp_screen_prompts_json)
    string(JSON _tp_screen_pin ERROR_VARIABLE _tp_screen_json_error
        GET "${_tp_screen_prompts_json}" "model_sha256")
    if(_tp_screen_json_error)
        message(WARNING "screen_prompts.json names no model_sha256; screening stays unavailable")
    elseif(_tp_screen_pin STREQUAL _tp_screen_model_sha)
        set(TP_HAS_SCREEN_MODEL ON)
        list(APPEND TP_SCREEN_RESOURCES "assets/models/clip_vision_int8.onnx")
    else()
        message(WARNING
            "clip_vision_int8.onnx does not match screen_prompts.json's model_sha256; "
            "screening stays unavailable. Re-run app/tools/fetch-models.ps1.")
    endif()
endif()

# Android phone updates download the whole APK. clip_vision_int8.onnx is ~89 MB
# and made 0.6.7-0.6.9 sit at ~148 MiB. Trip use (Today / Leave-by / Capture /
# Memories) keeps yunet/sface/ocec; screening share stays fail-closed until a
# later OTA model path. Desktop builds may still embed the weights.
if(ANDROID)
    if(TP_HAS_SCREEN_MODEL)
        message(STATUS
            "Android package: omitting clip_vision_int8.onnx (~89 MB). "
            "ScreeningService stays not-ready; share stays fail-closed.")
    endif()
    set(TP_HAS_SCREEN_MODEL OFF)
    set(TP_SCREEN_RESOURCES "assets/models/screen_prompts.json")
endif()
