# The published v1.0.0 Linux module needs GLIBC_2.43. Build the exact
# upstream VST3 target in its own tree on DirectPipe's 24.04 baseline.
# Keep upstream's dependency patches separate from the host's JUCE copy.
function(directpipe_build_livetrack_linux input)
    set(root "${dp_lt_root}")
    set(project "${dp_lt_project}")
    set(revision "${dp_lt_revision}")
    set(juce_revision "${dp_lt_juce_revision}")
    set(source_hash "${dp_lt_source_hash}")
    directpipe_extract_source("${root}" "JUCE-${juce_revision}.tar.gz"
        "https://codeload.github.com/juce-framework/JUCE/tar.gz/${juce_revision}"
        efaeeed2ca988d3ade7b21dd01dca5c79fd9a2fb5884ea6140b31a7a87e61053)
    set(src "${root}/${project}")
    set(out "${root}/build")
    set(juce "${root}/JUCE-${juce_revision}")
    set(rnn "${root}/rnnoise-0.2")
    file(MAKE_DIRECTORY "${root}" "${input}")
    # FETCHCONTENT_SOURCE_DIR overrides skip upstream's PATCH_COMMANDs.
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${juce}" -P "${src}/cmake/JuceFstPatch.cmake"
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
    message(STATUS "Building original LiveTrack-RNNoise v1.0.0 Linux VST3 from ${revision}")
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
        "LiveTrack-RNNoise v1.0.0 (unmodified source, Linux x64 rebuild)\nhttps://github.com/LiveTrack-X/LiveTrack-RNNoise/tree/${revision}\nhttps://codeload.github.com/LiveTrack-X/LiveTrack-RNNoise/tar.gz/${revision}\nSource SHA-256: ${source_hash}\nVST3 SHA-256: ${module_hash}\n")
    message(STATUS "Verified original LiveTrack-RNNoise v1.0.0 Linux source ${source_hash} VST3 ${module_hash}")
    set(digest "${module_hash}" PARENT_SCOPE)
endfunction()
