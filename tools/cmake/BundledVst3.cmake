# The unmodified plug-ins travel with the host, including EXE-only updates.
# Windows and macOS use pinned release ZIPs. Linux builds the same upstream
# VST3 from pinned sources for compatibility with the host glibc baseline.
set(DIRECTPIPE_PLUGIN_ARCHIVE_DIR "" CACHE PATH "Directory containing pinned LiveTrack release ZIPs or Linux source archives")
set(dp_bundle_dir "${CMAKE_CURRENT_BINARY_DIR}/bundled-vst3")
file(MAKE_DIRECTORY "${dp_bundle_dir}")
include("${CMAKE_CURRENT_LIST_DIR}/LiveTrackAuto.cmake")
set(dp_payloads "")
set(dp_manifest "// Generated from pinned upstream VST3 releases.\n#pragma once\n")
set(dp_features "")

function(directpipe_extract_vst3 input project version filename digest)
    if(DIRECTPIPE_PLUGIN_ARCHIVE_DIR)
        set(archive "${DIRECTPIPE_PLUGIN_ARCHIVE_DIR}/${filename}")
    else()
        set(archive "${dp_bundle_dir}/${filename}")
        file(DOWNLOAD "https://github.com/LiveTrack-X/${project}/releases/download/v${version}/${filename}"
             "${archive}" TLS_VERIFY ON EXPECTED_HASH "SHA256=${digest}"
             TIMEOUT 300 INACTIVITY_TIMEOUT 60)
    endif()
    if(NOT EXISTS "${archive}")
        message(FATAL_ERROR "Missing original plug-in archive ${filename}")
    endif()
    file(SHA256 "${archive}" actual)
    if(NOT actual STREQUAL digest)
        message(FATAL_ERROR "SHA-256 mismatch for ${filename}")
    endif()
    message(STATUS "Verified original ${project} v${version} VST3 archive ${digest}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${archive}")

    # Never ship the standalone application, AU, VST2 or an unrelated binary.
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${input}" PATTERNS ${ARGN})
    file(WRITE "${input}/SOURCE.txt"
         "${project} v${version} (original VST3)\nhttps://github.com/LiveTrack-X/${project}/tree/v${version}\nhttps://github.com/LiveTrack-X/${project}/archive/refs/tags/v${version}.zip\nOriginal archive: ${filename}\nSHA-256: ${digest}\n")
endfunction()

function(directpipe_bundle_vst3 id project version filename digest bundle binary)
    set(input "${dp_bundle_dir}/${id}")
    set(payload "${dp_bundle_dir}/${id}.zip")
    set(files "LICENSE" "THIRD_PARTY_NOTICES.md" "${bundle}/Contents/Resources/moduleinfo.json"
              "${bundle}/Contents/${binary}")
    if(APPLE)
        list(APPEND files "${bundle}/Contents/Info.plist" "${bundle}/Contents/PkgInfo"
                          "${bundle}/Contents/_CodeSignature/CodeResources")
    endif()
    if(id STREQUAL "livetrack" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        directpipe_build_livetrack_linux("${input}")
    elseif(id STREQUAL "livetrack")
        list(REMOVE_ITEM files "LICENSE" "THIRD_PARTY_NOTICES.md")
        if(APPLE)
            list(APPEND files "LICENSES.txt")
        else()
            list(APPEND files "${bundle}/Contents/Resources/LICENSES.txt")
        endif()
        set(entries "${files}")
        list(TRANSFORM entries PREPEND "VST3/")
        directpipe_extract_vst3("${input}" "${project}" "${version}" "${filename}" "${digest}" ${entries})
        configure_file("${input}/SOURCE.txt" "${input}/VST3/SOURCE.txt" COPYONLY)
        set(input "${input}/VST3")
    else()
        directpipe_extract_vst3("${input}" "${project}" "${version}" "${filename}" "${digest}" ${files})
    endif()
    list(APPEND files "SOURCE.txt")
    string(APPEND dp_manifest "constexpr Member ${id}Members[] = {\n")
    foreach(name IN LISTS files)
        file(SHA256 "${input}/${name}" hash)
        file(SIZE "${input}/${name}" size)
        string(APPEND dp_manifest "    { \"${name}\", \"${hash}\", ${size} },\n")
    endforeach()
    string(SUBSTRING "${digest}" 0 12 key)
    string(APPEND dp_manifest "};\nconst Payload ${id}Payload { \"${bundle}\", \"${id}-${version}-${key}\", \"${version}\", ${id}Members, std::size(${id}Members), PluginData::${id}_zip, PluginData::${id}_zipSize };\n")
    # Keep the original bytes for the entire VST3 directory, including macOS signatures.
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${payload}" --format=zip -- ${files}
                    WORKING_DIRECTORY "${input}" COMMAND_ERROR_IS_FATAL ANY)
    set(dp_manifest "${dp_manifest}" PARENT_SCOPE)
    list(APPEND dp_payloads "${payload}")
    set(dp_payloads "${dp_payloads}" PARENT_SCOPE)
    string(TOUPPER "${id}" macro)
    list(APPEND dp_features "DIRECTPIPE_BUNDLE_${macro}=1")
    set(dp_features "${dp_features}" PARENT_SCOPE)
endfunction()

set(dp_x64 FALSE)
if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|X86_64)$")
    set(dp_x64 TRUE)
endif()
if(WIN32 AND dp_x64 AND NOT CMAKE_GENERATOR_PLATFORM MATCHES "[Aa][Rr][Mm]")
    directpipe_bundle_vst3(livetrack LiveTrack-RNNoise 1.0.0
        LiveTrackRNNoise-v1.0.0-windows.zip 1088d2bbbf4774c72f37d87cf6bf30e122bfc389183a362bfa6d1a7e33af12ff
        "LiveTrack RNNoise.vst3" "x86_64-win/LiveTrack RNNoise.vst3")
    directpipe_bundle_vst3(dpwim DPWIM 0.3.5
        DPWIM-v0.3.5-Windows-x64-VST3.zip cb5fed600f30de0d23baf32fe388b8bd37e403af2bc1c31a7f2ba841bb1691f4
        "DirectPipe Windows Input Mixer.vst3" "x86_64-win/DirectPipe Windows Input Mixer.vst3")
elseif(APPLE AND ("arm64" IN_LIST CMAKE_OSX_ARCHITECTURES OR
                  (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")))
    directpipe_bundle_vst3(livetrack LiveTrack-RNNoise 1.0.0
        LiveTrackRNNoise-v1.0.0-macos.zip 1629e34c8ea81aff8599fb6727ac2556876789099548e68a8f6be2c43331e972
        "LiveTrack RNNoise.vst3" "MacOS/LiveTrack RNNoise")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND dp_x64)
    include("${CMAKE_CURRENT_LIST_DIR}/LiveTrackLinux.cmake")
    directpipe_bundle_vst3(livetrack LiveTrack-RNNoise 1.0.0 "" ""
        "LiveTrack RNNoise.vst3" "x86_64-linux/LiveTrack RNNoise.so")
endif()

add_library(DirectPipePlugins INTERFACE)
if(dp_payloads)
    file(CONFIGURE OUTPUT "${dp_bundle_dir}/BundledVst3Manifest.h" CONTENT "${dp_manifest}" @ONLY)
    juce_add_binary_data(DirectPipePluginData HEADER_NAME PluginData.h NAMESPACE PluginData SOURCES ${dp_payloads})
    target_link_libraries(DirectPipePlugins INTERFACE DirectPipePluginData)
    target_include_directories(DirectPipePlugins INTERFACE "${dp_bundle_dir}")
    target_compile_definitions(DirectPipePlugins INTERFACE ${dp_features})
endif()
