cmake_minimum_required(VERSION 3.22)

# Apple target defaults must precede project(), which initializes these cache
# entries. Preserve explicit caller/toolchain overrides instead of forcing them.
if(CMAKE_HOST_APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")
endif()

project(DirectPipe VERSION 4.5.7 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MSVC: treat source/execution as UTF-8 to avoid C4819 warnings
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Platform info
if(NOT WIN32)
    message(STATUS "Non-Windows build: some features (ASIO, WASAPI Exclusive) are Windows-only.")
endif()

# Options
option(DIRECTPIPE_BUILD_TESTS "Build unit tests" ON)
option(DIRECTPIPE_BUILD_HOST "Build JUCE host application" ON)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ─── JUCE (via FetchContent) ───
include(FetchContent)
include("${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake/DirectPipeJuceEndpointIdentity.cmake")
set(DIRECTPIPE_JUCE_PATCH_SCRIPT
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake/DirectPipeJuceEndpointIdentity.cmake")

option(DIRECTPIPE_BUILD_RECEIVER "Build Receiver plugin" ON)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 7.0.12
    GIT_SHALLOW TRUE
    PATCH_COMMAND "${CMAKE_COMMAND}"
        "-DDIRECTPIPE_JUCE_SOURCE_DIR=<SOURCE_DIR>"
        -P "${DIRECTPIPE_JUCE_PATCH_SCRIPT}"
)

# Fetch JUCE if building host or receiver
if(DIRECTPIPE_BUILD_HOST OR DIRECTPIPE_BUILD_RECEIVER)
    # A source override or an existing populated checkout can bypass download
    # patch steps. Patch it before JUCE configures/builds its nested juceaide.
    FetchContent_GetProperties(JUCE SOURCE_DIR directpipe_existing_juce)
    if(FETCHCONTENT_SOURCE_DIR_JUCE)
        set(directpipe_existing_juce "${FETCHCONTENT_SOURCE_DIR_JUCE}")
    elseif(NOT directpipe_existing_juce AND EXISTS "${FETCHCONTENT_BASE_DIR}/juce-src/CMakeLists.txt")
        set(directpipe_existing_juce "${FETCHCONTENT_BASE_DIR}/juce-src")
    endif()
    if(directpipe_existing_juce AND EXISTS "${directpipe_existing_juce}/CMakeLists.txt")
        directpipe_patch_juce_endpoint_identity("${directpipe_existing_juce}")
    endif()
    FetchContent_MakeAvailable(JUCE)
    FetchContent_GetProperties(JUCE SOURCE_DIR DIRECTPIPE_JUCE_SOURCE_DIR)
    directpipe_patch_juce_endpoint_identity("${DIRECTPIPE_JUCE_SOURCE_DIR}")

    # RNNoise (BSD-3-Clause) with the LiveTrack RNNoise V1 model.
    set(livetrack_weights "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/livetrack-rnnoise/livetrack_rnnoise_model.bin")
    set(livetrack_embed "${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake/EmbedLiveTrackRNNoise.cmake")
    set(livetrack_data "${CMAKE_CURRENT_BINARY_DIR}/rnnoise-model/LiveTrackRNNoise.inc")
    add_custom_command(
        OUTPUT "${livetrack_data}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${livetrack_weights}" "-DOUTPUT=${livetrack_data}" -P "${livetrack_embed}"
        DEPENDS "${livetrack_weights}" "${livetrack_embed}"
        COMMENT "Checking and embedding LiveTrack RNNoise V1"
        VERBATIM
    )
    add_library(rnnoise STATIC
        thirdparty/rnnoise/src/denoise.c
        thirdparty/rnnoise/src/celt_lpc.c
        thirdparty/rnnoise/src/kiss_fft.c
        thirdparty/rnnoise/src/nnet.c
        thirdparty/rnnoise/src/nnet_default.c
        thirdparty/rnnoise/src/pitch.c
        thirdparty/rnnoise/src/rnn.c
        thirdparty/livetrack-rnnoise/model.c
        "${livetrack_data}"
        thirdparty/rnnoise/src/rnnoise_tables.c
        thirdparty/rnnoise/src/parse_lpcnet_weights.c
    )
    target_include_directories(rnnoise PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/rnnoise-model")
    # x86-specific RNNoise optimizations — skip on ARM (macOS M-series, Linux aarch64)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i686|x86")
        target_sources(rnnoise PRIVATE
            thirdparty/rnnoise/src/x86/x86cpu.c
            thirdparty/rnnoise/src/x86/x86_dnn_map.c
        )
    endif()
    target_include_directories(rnnoise PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rnnoise/include
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rnnoise/src
    )
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i686|x86")
        target_include_directories(rnnoise PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/rnnoise/src/x86
        )
    endif()
    if(MSVC)
        target_compile_options(rnnoise PRIVATE /W0)
        # MSVC x64 guarantees SSE2 but does not set the macro used by vec.h.
        if(MSVC_C_ARCHITECTURE_ID STREQUAL "x64")
            target_compile_definitions(rnnoise PRIVATE __SSE2__=1)
        endif()
    else()
        target_compile_options(rnnoise PRIVATE -w)
    endif()

    # VST2 SDK (interface headers for VST2 plugin hosting + Receiver VST2 format)
    set(VST2_SDK_PATH "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/VST2_SDK")
    if(EXISTS "${VST2_SDK_PATH}/pluginterfaces/vst2.x/aeffect.h")
        juce_set_vst2_sdk_path("${VST2_SDK_PATH}")
        set(DIRECTPIPE_HAS_VST2 ON)
        message(STATUS "VST2 SDK found at ${VST2_SDK_PATH}")
    else()
        set(DIRECTPIPE_HAS_VST2 OFF)
        message(STATUS "VST2 SDK not found — VST2 format disabled")
    endif()
endif()

function(directpipe_add_juce_rc_refresh target_name)
    if(NOT WIN32 OR NOT TARGET "${target_name}_rc_lib")
        return()
    endif()

    get_target_property(juce_generated_sources "${target_name}" JUCE_GENERATED_SOURCES_DIRECTORY)
    get_target_property(juce_info_file "${target_name}" JUCE_INFO_FILE)
    if(NOT juce_generated_sources OR NOT juce_info_file)
        return()
    endif()

    set(juce_rc_file "${juce_generated_sources}/${target_name}_resources.rc")
    set(refresh_target "${target_name}_refresh_rc")
    add_custom_target("${refresh_target}"
        COMMAND "${CMAKE_COMMAND}"
            "-DINFO_FILE=${juce_info_file}"
            "-DRC_FILE=${juce_rc_file}"
            "-DJUCEAIDE=$<TARGET_FILE:juce::juceaide>"
            -P "${CMAKE_SOURCE_DIR}/tools/cmake/RefreshJuceRc.cmake"
        COMMENT "Checking ${target_name} Windows resource version"
        VERBATIM)
    add_dependencies("${target_name}_rc_lib" "${refresh_target}")
endfunction()

# ─── Google Test (for testing) ───
if(DIRECTPIPE_BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        GIT_SHALLOW TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    enable_testing()
    if(DIRECTPIPE_BUILD_HOST OR DIRECTPIPE_BUILD_RECEIVER)
        add_test(NAME JuceEndpointIdentityGuard COMMAND "${CMAKE_COMMAND}"
            "-DJUCE_SOURCE_DIR=${DIRECTPIPE_JUCE_SOURCE_DIR}"
            "-DTEST_WORK_DIR=${CMAKE_BINARY_DIR}/juce-endpoint-guard-test"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/cmake/TestJuceEndpointIdentity.cmake")
    endif()
endif()

# ─── Sub-projects ───

# Core library
add_subdirectory(core)

# JUCE Host application
if(DIRECTPIPE_BUILD_HOST)
    add_subdirectory(host)
endif()

# Receiver plugin (VST2/VST3/AU)
if(DIRECTPIPE_BUILD_RECEIVER)
    add_subdirectory(plugins/receiver)
endif()

# Tests
if(DIRECTPIPE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
