# DirectPipe extensions to JUCE 7.0.12. See JuceEndpointIdentity.md for provenance.
# Validate every input before writing any file; fail closed on upstream changes.
function(directpipe_patch_juce_endpoint_identity source_dir)
    set(files
        modules/juce_audio_devices/audio_io/juce_AudioIODevice.h
        modules/juce_audio_devices/native/juce_WASAPI_windows.cpp
        extras/Build/juceaide/CMakeLists.txt
        modules/juce_gui_extra/native/juce_SystemTrayIcon_windows.cpp)
    set(original_hashes
        1234da3bd93fda2ba2b4da86df3ad96dc36a6ae976f46fc5d45dd4b66591c475
        e4c9ac34dbe02b4fe62faa9b85b4f26ecf4d1b2a4017b5d1863d637058e3ec91
        70a92317dd9b5bb283f0d1ba0e3c7f603ccd97da322ee69d9c473ad03b690912
        9c7532e5e80e39ba68f41ba11c71a3b558b3ceedcf2c71e363730503b73d0f11)
    set(patched_hashes
        3cf640e690127954ca94888f472b11aa133e839bfd86900310153ed526fd6926
        54f1b30deaf0e3fcfc74c1bb7bda39480f900d148cbc56e1b6d3b9fc623c225d
        5c9549ea2698b671551498af72e50b4772ac21bccf9183e7feb56879d2a2d495
        7f8b93f917e7d8057197d908675cfaf5b3474207a24ab107b8d0200415e53338)
    set(anchor3 [=[    void notify (DWORD message) noexcept    { Shell_NotifyIcon (message, &iconData); }]=])
    set(replacement3 [=[    void notify (DWORD message) noexcept
    {
        constexpr DWORD guidFlag = 0x20; // NIF_GUID is hidden by JUCE 7's _WIN32_IE setting.
        // DirectPipe opts in before setIconImage. Default JUCE users keep
        // their original registration. Explorer restart also uses NIM_ADD.
        if (message == NIM_ADD)
        {
            const auto id = owner.getProperties()["directpipeTrayGuid"].toString();
            if (id.length() == 32)
            {
                const Uuid guid (id);
                static_assert (sizeof (iconData.guidItem) == 16);
                std::memcpy (&iconData.guidItem, guid.getRawData(), sizeof (iconData.guidItem));
            }
        }

        if (! IsEqualGUID (iconData.guidItem, GUID_NULL))
            iconData.uFlags |= guidFlag;

        if (! Shell_NotifyIcon (message, &iconData) && message == NIM_ADD && (iconData.uFlags & guidFlag) != 0)
        {
            // Keep controls accessible if this shell rejects GUID registration.
            iconData.guidItem = {};
            iconData.uFlags &= ~guidFlag;
            Shell_NotifyIcon (message, &iconData);
        }
    }]=])
    set(anchor0 "    virtual int getXRunCount() const noexcept;")
    set(addition0 "\n\n    /** DirectPipe host extension: exact opened Windows capture endpoint ID.\n        Returns empty when unsupported; this query never changes device state. */\n    virtual String getWindowsInputEndpointId() const { return {}; }")
    set(anchor1 "    int getXRunCount() const noexcept override              { return inputDevice != nullptr ? inputDevice->xruns : -1; }")
    set(addition1 "\n    String getWindowsInputEndpointId() const override      { return inputDevice != nullptr ? inputDeviceId : String{}; }")
    # Upgrade populated 4.5.6 build trees only from the exact endpoint-only patch.
    set(endpoint_only_hash e288000e2f6d0a22f02d73b65064940d4376c045c7618e4c48db5297caf54673)
    # A shared-mode closest match can be plain WAVEFORMATEX (cbSize == 0).
    # Only read SubFormat on the extensible path. Both converters use this test.
    set(old_format [=[const bool isFloat = format->Format.wFormatTag == WAVE_FORMAT_EXTENSIBLE && format->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;]=])
    set(new_format [=[const bool isFloat = format->Format.wBitsPerSample == 32
                                  && (format->Format.wFormatTag == WAVE_FORMAT_IEEE_FLOAT
                                      || (format->Format.wFormatTag == WAVE_FORMAT_EXTENSIBLE
                                          && format->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT));]=])
    set(anchor2 [=[    # Looks like we're bootstrapping, reinvoke CMake]=])
    # Official JUCE 5023fc6 + f95a5d4: preserve the configured macOS minimum
    # for the host helper, while not passing an iOS cross-compilation target.
    set(addition2 [=[    set(PASSTHROUGH_ARGS "")

    if(CMAKE_OSX_DEPLOYMENT_TARGET AND NOT CMAKE_CROSSCOMPILING)
        list(APPEND PASSTHROUGH_ARGS "-DCMAKE_OSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()

]=])
    set(install_prefix_line [=[            "-DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}"]=])
    set(passthrough_line [=[            ${PASSTHROUGH_ARGS}]=])
    foreach(index RANGE 0 3)
        list(GET files ${index} relative)
        set(path "${source_dir}/${relative}")
        if(NOT EXISTS "${path}")
            message(FATAL_ERROR "Missing pinned JUCE 7.0.12 source: ${path}")
        endif()
        file(READ "${path}" content)
        string(REPLACE "\r\n" "\n" content "${content}")
        string(SHA256 actual "${content}")
        list(GET original_hashes ${index} original)
        list(GET patched_hashes ${index} patched)
        set(write${index} FALSE)
        if(actual STREQUAL original OR (index EQUAL 1 AND actual STREQUAL endpoint_only_hash))
            if(index EQUAL 2)
                string(REPLACE "${anchor2}" "${addition2}${anchor2}" content "${content}")
                string(REPLACE "${install_prefix_line}" "${install_prefix_line}\n${passthrough_line}" content "${content}")
            elseif(index EQUAL 3)
                string(REPLACE "${anchor3}" "${replacement3}" content "${content}")
            elseif(actual STREQUAL original)
                string(REPLACE "${anchor${index}}" "${anchor${index}}${addition${index}}" content "${content}")
            endif()
            if(index EQUAL 1)
                string(REPLACE "${old_format}" "${new_format}" content "${content}")
            endif()
            string(SHA256 actual "${content}")
            if(NOT actual STREQUAL patched)
                message(FATAL_ERROR "JUCE extension did not match expected patch: ${relative}")
            endif()
            set(write${index} TRUE)
        elseif(NOT actual STREQUAL patched)
            message(FATAL_ERROR "Unknown JUCE source (${relative}, SHA256 ${actual}). Review the guarded extensions before updating the JUCE 7.0.12 pin; no files were changed.")
        endif()
        set(content${index} "${content}")
    endforeach()
    foreach(index RANGE 0 3)
        if(write${index})
            list(GET files ${index} relative)
            file(WRITE "${source_dir}/${relative}" "${content${index}}")
        endif()
    endforeach()
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
    if(NOT DEFINED DIRECTPIPE_JUCE_SOURCE_DIR)
        message(FATAL_ERROR "DIRECTPIPE_JUCE_SOURCE_DIR is required")
    endif()
    directpipe_patch_juce_endpoint_identity("${DIRECTPIPE_JUCE_SOURCE_DIR}")
endif()
