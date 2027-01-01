# The published v0.0.1 Linux module needs GLIBC_2.43. Build the exact
# upstream VST3 target in its own tree on DirectPipe's 24.04 baseline.
# Keep upstream's dependency patches separate from the host's JUCE copy.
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

function(directpipe_build_livetrack_linux input)
    set(root "${dp_bundle_dir}/linux-v0.0.1")
    set(revision e6b703f8916a936ec6cf65c76cf5a336f5fce3d7)
    set(juce_revision 4f43011b96eb0636104cb3e433894cda98243626)
    set(project "LiveTrack-RNNoise-${revision}")
    set(source_hash 7264a04f0ca868c2ab91033df3bfbefde060f178702e73106896a2ad27ec3338)
    set(src "${root}/${project}")
    set(out "${root}/build")
    set(juce "${root}/JUCE-${juce_revision}")
    set(rnn "${root}/rnnoise-0.2")
    file(MAKE_DIRECTORY "${root}" "${input}")
    directpipe_extract_source("${root}" "${project}.tar.gz"
        "https://codeload.github.com/LiveTrack-X/LiveTrack-RNNoise/tar.gz/${revision}" "${source_hash}")
    directpipe_extract_source("${root}" "JUCE-${juce_revision}.tar.gz"
        "https://codeload.github.com/juce-framework/JUCE/tar.gz/${juce_revision}"
        efaeeed2ca988d3ade7b21dd01dca5c79fd9a2fb5884ea6140b31a7a87e61053)
    directpipe_extract_source("${root}" rnnoise-0.2.tar.gz
        "https://github.com/xiph/rnnoise/releases/download/v0.2/rnnoise-0.2.tar.gz"
        90fce4b00b9ff24c08dbfe31b82ffd43bae383d85c5535676d28b0a2b11c0d37)
    # FETCHCONTENT_SOURCE_DIR overrides skip upstream's PATCH_COMMANDs.
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${juce}" -P "${src}/cmake/JuceFstPatch.cmake"
                    COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${rnn}" -P "${src}/cmake/RnnoiseGainFloorPatch.cmake"
                    COMMAND_ERROR_IS_FATAL ANY)
    set(args "")
    foreach(option CMAKE_C_COMPILER CMAKE_CXX_COMPILER CMAKE_MAKE_PROGRAM CMAKE_TOOLCHAIN_FILE
                   CURL_LIBRARY CURL_INCLUDE_DIR)
        if(${option})
            list(APPEND args "-D${option}=${${option}}")
        endif()
    endforeach()
    # Build only the VST3 with the full upstream model and original editor.
    # Require the same libcurl support that the official Linux plug-in has.
    set(jobs "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}")
    if(NOT jobs MATCHES "^[1-9][0-9]*$")
        set(jobs 2)
    endif()
    message(STATUS "Building original LiveTrack-RNNoise v0.0.1 Linux VST3 from ${revision}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "CMAKE_BUILD_PARALLEL_LEVEL=${jobs}"
        "${CMAKE_COMMAND}" -S "${src}" -B "${out}" -G "${CMAKE_GENERATOR}" ${args}
        -DCMAKE_BUILD_TYPE=Release -DCURL_NO_CURL_CMAKE=ON -DCMAKE_REQUIRE_FIND_PACKAGE_CURL=ON
        "-DFETCHCONTENT_SOURCE_DIR_JUCE=${juce}" "-DFETCHCONTENT_SOURCE_DIR_RNNOISE=${rnn}"
        -DLIVETRACK_RNNOISE_BUILD_STANDALONE=OFF -DLIVETRACK_RNNOISE_BUILD_TESTS=OFF
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${out}" --config Release
        --target LiveTrackRNNoise_VST3 --parallel "${jobs}" COMMAND_ERROR_IS_FATAL ANY)
    set(bundle "LiveTrack RNNoise.vst3")
    set(module "${bundle}/Contents/x86_64-linux/LiveTrack RNNoise.so")
    set(vst3 "${out}/LiveTrackRNNoise_artefacts/Release/VST3")
    foreach(file "${module}" "${bundle}/Contents/Resources/moduleinfo.json")
        configure_file("${vst3}/${file}" "${input}/${file}" COPYONLY)
    endforeach()
    foreach(file LICENSE THIRD_PARTY_NOTICES.md)
        configure_file("${src}/${file}" "${input}/${file}" COPYONLY)
    endforeach()
    file(SHA256 "${vst3}/${module}" built_hash)
    file(SHA256 "${input}/${module}" module_hash)
    if(NOT module_hash STREQUAL built_hash)
        message(FATAL_ERROR "Stale Linux LiveTrack VST3 in the packaging directory")
    endif()
    file(WRITE "${input}/SOURCE.txt"
        "LiveTrack-RNNoise v0.0.1 (unmodified source, Linux x64 rebuild)\nhttps://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/${revision}\nhttps://codeload.github.com/LiveTrack-X/LiveTrack-RNNoise/tar.gz/${revision}\nSource SHA-256: ${source_hash}\nVST3 SHA-256: ${module_hash}\n")
    message(STATUS "Verified original LiveTrack-RNNoise v0.0.1 Linux source ${source_hash} VST3 ${module_hash}")
    set(digest "${module_hash}" PARENT_SCOPE)
endfunction()
