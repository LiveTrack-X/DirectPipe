function(directpipe_extract_source root file url digest)
    if(DIRECTPIPE_PLUGIN_ARCHIVE_DIR)
        set(archive "${DIRECTPIPE_PLUGIN_ARCHIVE_DIR}/${file}")
    else()
        set(archive "${root}/${file}")
        file(DOWNLOAD "${url}" "${archive}" TLS_VERIFY ON EXPECTED_HASH "SHA256=${digest}"
             TIMEOUT 300 INACTIVITY_TIMEOUT 60)
    endif()
    file(SHA256 "${archive}" actual)
    if(NOT actual STREQUAL digest)
        message(FATAL_ERROR "Source checksum failed for ${file}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${archive}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${root}")
endfunction()

# The manual Linux VST3 and native Auto use the same verified inputs.
set(dp_lt_revision 68c51bc25ae721b31b9d1f5d7ba940a34c6af29d)
set(dp_lt_juce_revision 4f43011b96eb0636104cb3e433894cda98243626)
set(dp_lt_project "LiveTrack-RNNoise-${dp_lt_revision}")
set(dp_lt_source_hash f66e37b4685b1d90da3ec9fd859d11b6bf8a2cd2ed5344f272788126686e7c23)
set(dp_lt_root "${dp_bundle_dir}/v1.0.0")
file(MAKE_DIRECTORY "${dp_lt_root}")
directpipe_extract_source("${dp_lt_root}" "${dp_lt_project}.tar.gz"
    "https://codeload.github.com/LiveTrack-X/LiveTrack-RNNoise/tar.gz/${dp_lt_revision}" "${dp_lt_source_hash}")
directpipe_extract_source("${dp_lt_root}" rnnoise-0.2.tar.gz
    "https://github.com/xiph/rnnoise/releases/download/v0.2/rnnoise-0.2.tar.gz"
    90fce4b00b9ff24c08dbfe31b82ffd43bae383d85c5535676d28b0a2b11c0d37)

set(dp_lt_src "${dp_lt_root}/${dp_lt_project}")
set(dp_lt_rnn "${dp_lt_root}/rnnoise-0.2")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${dp_lt_rnn}" -P "${dp_lt_src}/cmake/RnnoiseGainFloorPatch.cmake"
                COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${dp_lt_src}/models/livetrack_rnnoise_model.bin" dp_lt_model_hash)
if(NOT dp_lt_model_hash STREQUAL "9d47341704189318a191c23890e5dbc9dc955cc45c09894ebcc08203f2e9b51a")
    message(FATAL_ERROR "Missing or incorrect LiveTrack V1 model")
endif()

# Reuse the pinned release's complete CPU dispatch, model generation and
# compiler flags. Keep its separate JUCE build and plug-in targets out of Auto.
file(READ "${dp_lt_src}/CMakeLists.txt" dp_lt_upstream)
string(FIND "${dp_lt_upstream}" "option(LIVETRACK_RNNOISE_AVX" dp_lt_start)
string(FIND "${dp_lt_upstream}" "set(LIVETRACK_RNNOISE_FORMATS" dp_lt_end)
if(dp_lt_start LESS 0 OR dp_lt_end LESS_EQUAL dp_lt_start)
    message(FATAL_ERROR "Review the LiveTrack engine build recipe")
endif()
math(EXPR dp_lt_length "${dp_lt_end} - ${dp_lt_start}")
string(SUBSTRING "${dp_lt_upstream}" ${dp_lt_start} ${dp_lt_length} dp_lt_engine)
string(REPLACE "(rnnoise" "(dp_v1_rnn" dp_lt_engine "${dp_lt_engine}")
set(dp_lt_native "${dp_lt_root}/native")
file(COPY "${dp_lt_src}/cmake" "${dp_lt_src}/Source" "${dp_lt_src}/models" DESTINATION "${dp_lt_native}")
file(CONFIGURE OUTPUT "${dp_lt_native}/CMakeLists.txt" CONTENT "${dp_lt_engine}" @ONLY)
set(rnnoise_SOURCE_DIR "${dp_lt_rnn}")
add_subdirectory("${dp_lt_native}" "${dp_lt_root}/auto")
# Keep both RNNoise ABIs private. V1's patched model layout is incompatible
# with the old Noise Removal target, including its internal C functions.
set(dp_lt_v1_defs "")
foreach(symbol IN ITEMS
        rnnoise_create rnnoise_destroy rnnoise_get_size rnnoise_get_frame_size rnnoise_init
        rnnoise_model_free rnnoise_model_from_buffer rnnoise_model_from_file rnnoise_model_from_filename
        rnnoise_process_frame rnnoise_arrays init_rnnoise compute_rnn eband20ms
        rnn_autocorr rnn_biquad rnn_compute_activation_c rnn_compute_conv2d_c rnn_compute_frame_features
        rnn_compute_generic_conv1d rnn_compute_generic_dense rnn_compute_generic_gru rnn_compute_glu
        rnn_compute_linear_c rnn_conv2d_init rnn_dct_table rnn_fft_alloc rnn_fft_alloc_arch_c
        rnn_fft_alloc_twiddles rnn_fft_c rnn_fft_free rnn_fft_free_arch_c rnn_fft_impl rnn_frame_analysis
        rnn_half_window rnn_ifft_c rnn_kfft rnn_linear_init rnn_lpc rnn_parse_weights rnn_pitch_downsample
        rnn_pitch_filter rnn_pitch_search rnn_pitch_xcorr rnn_remove_doubling)
    list(APPEND dp_lt_v1_defs "${symbol}=dp_v1_${symbol}")
endforeach()
target_compile_definitions(dp_v1_rnn PRIVATE ${dp_lt_v1_defs})
# Never leak the patched rnnoise.h to legacy processors.
set_property(TARGET dp_v1_rnn PROPERTY INTERFACE_INCLUDE_DIRECTORIES "")

function(directpipe_add_auto_v1 target)
    set(files "${dp_lt_native}/Source/PluginProcessor.cpp" "${dp_lt_native}/Source/DenoiseEngine.cpp"
              "${dp_lt_native}/Source/PluginEditor.cpp" "${CMAKE_SOURCE_DIR}/host/Source/Audio/AutoLiveTrack.cpp")
    target_sources(${target} PRIVATE ${files})
    add_dependencies(${target} livetrack_model_header)
    target_link_libraries(${target} PRIVATE dp_v1_rnn)
    set_source_files_properties(${files} PROPERTIES
        INCLUDE_DIRECTORIES "${dp_lt_rnn}/include;${dp_lt_native}/Source;${dp_lt_root}/auto/generated"
        COMPILE_DEFINITIONS "${dp_lt_v1_defs};JucePlugin_Name=\"LiveTrack RNNoise\";JucePlugin_VersionString=\"1.0.0\";createPluginFilter=dpCreateLiveTrackProcessor")
    if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" AND NOT MSVC)
        set_property(SOURCE "${dp_lt_native}/Source/PluginProcessor.cpp" APPEND PROPERTY COMPILE_OPTIONS "-ffp-contract=off")
    endif()
endfunction()
