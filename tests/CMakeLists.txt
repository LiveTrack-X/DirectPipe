# DirectPipe Tests

include(GoogleTest)

# Exercise the same header-only DSP core used by the built-in on every CI OS.
# Keep the allocation-guard executable separate from JUCE/GTest allocations.
add_executable(directpipe-stft-tests ../experiments/low_latency_nr/tests.cpp)
if(MSVC)
    target_compile_options(directpipe-stft-tests PRIVATE /W4 /utf-8 /fp:precise)
else()
    target_compile_options(directpipe-stft-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME StreamingStftNativeCore COMMAND directpipe-stft-tests)

# ─── Core IPC Tests (no JUCE dependency) ────────────────────────
add_executable(directpipe-tests
    test_ring_buffer.cpp
    test_shared_memory.cpp
    test_latency.cpp
    test_ipc_integration.cpp
    test_receiver_simulation.cpp
    test_cross_process_ipc.cpp
    test_fanout.cpp
)

target_link_libraries(directpipe-tests PRIVATE
    directpipe-core
    GTest::gtest
    GTest::gtest_main
)

if(WIN32)
    target_link_libraries(directpipe-tests PRIVATE kernel32)
endif()

gtest_discover_tests(directpipe-tests)

# Actual Receiver callback coverage, using isolated in-memory test connections.
if(DIRECTPIPE_BUILD_RECEIVER)
    juce_add_console_app(directpipe-receiver-tests PRODUCT_NAME "DirectPipeReceiverTests")
    target_sources(directpipe-receiver-tests PRIVATE
        test_receiver_processor.cpp
        ${CMAKE_SOURCE_DIR}/plugins/receiver/Source/PluginProcessor.cpp
        ${CMAKE_SOURCE_DIR}/plugins/receiver/Source/PluginEditor.cpp
    )
    juce_generate_juce_header(directpipe-receiver-tests)
    target_compile_definitions(directpipe-receiver-tests PRIVATE
        DIRECTPIPE_ENABLE_TEST_ACCESS=1
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        JucePlugin_VersionString="${PROJECT_VERSION}"
    )
    target_link_libraries(directpipe-receiver-tests PRIVATE
        directpipe-core GTest::gtest GTest::gtest_main
        juce::juce_audio_utils juce::juce_recommended_config_flags
    )
    if(WIN32)
        target_link_libraries(directpipe-receiver-tests PRIVATE kernel32 ole32 uuid)
    endif()
    gtest_discover_tests(directpipe-receiver-tests)
endif()

# ─── Cross-process IPC test child process ─────────────────────
add_executable(ipc-test-child ipc_test_child.cpp)

add_executable(fanout-test-child fanout_test_child.cpp)
target_link_libraries(fanout-test-child PRIVATE directpipe-core)
add_dependencies(directpipe-tests fanout-test-child)

target_link_libraries(ipc-test-child PRIVATE directpipe-core)

if(WIN32)
    target_link_libraries(ipc-test-child PRIVATE kernel32)
endif()

# ─── Host Tests (requires JUCE) ────────────────────────────────
if(DIRECTPIPE_BUILD_HOST)
    juce_add_console_app(directpipe-host-tests
        PRODUCT_NAME "DirectPipeHostTests"
    )

    target_sources(directpipe-host-tests PRIVATE
        # Existing tests
        test_websocket_protocol.cpp
        test_action_dispatcher.cpp
        test_action_result.cpp
        test_control_mapping.cpp
        test_global_hotkeys.cpp
        test_notification_queue.cpp
        # Slice 1: Settings Persistence
        test_preset_manager.cpp
        test_settings_exporter.cpp
        test_settings_autosaver.cpp
        # Slice 2: Audio Engine
        test_output_router.cpp
        test_audio_engine.cpp
        test_audio_settings.cpp
        test_audio_recorder.cpp
        test_monitor_output.cpp
        # Slice 3: Control Handlers
        test_midi_handler.cpp
        test_action_handler.cpp
        # Slice 5: Safety Guard (legacy SafetyLimiter class/API names)
        test_safety_limiter.cpp
        # Slice 6: Built-in Processors
        test_builtin_processors.cpp
        test_builtin_noise_removal.cpp
        test_builtin_noise_removal_dsp.cpp
        test_dsp_noise_spectrum_view.cpp
        test_plugin_scanner.cpp
        test_builtin_auto_gain.cpp
        # Slice 7: VSTChain
        test_vst_chain.cpp
        # Slice 4: Platform
        test_platform.cpp
        test_shared_mem_fanout.cpp
        test_endpoint_change_watcher.cpp
        test_windows_mic_level_keeper.cpp
        test_update_script.cpp
        test_update_startup.cpp
        test_receiver_update.cpp
        # Host source files needed by tests
        ${CMAKE_SOURCE_DIR}/host/Source/Control/ActionDispatcher.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/StateBroadcaster.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/ControlMapping.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/SettingsAutosaver.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/StartupRecovery.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/ActionHandler.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/MidiHandler.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/HotkeyHandler.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/ControlManager.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/WebSocketServer.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/HttpApiServer.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Control/Log.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/PresetManager.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/StartupRecoveryPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/HotkeyTab.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/SettingsExporter.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/LogPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/AudioSettings.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/PresetSlotBar.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/PluginChainEditor.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/PluginScanner.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/PluginDiscovery.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/FullPluginScan.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/LegacyDpwim.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/BundledVst3.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/AudioEngine.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/VSTChain.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/OutputRouter.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/MonitorOutput.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/LatencyMonitor.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/AudioRecorder.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/SafetyLimiter.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/BuiltinFilter.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/BuiltinAutoGain.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/BuiltinNoiseRemoval.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/BuiltinNoiseRemovalDSP.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Audio/PluginPreloadCache.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Platform/EndpointChangeWatcher.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Platform/WindowsMicLevelKeeper.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Platform/WindowsMicLevelBackend_windows.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/UpdateChecker.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/UpdateScript.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/UpdateStartupSupport.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/ReceiverUpdateSupport.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/FilterEditPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/NoiseRemovalEditPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/DirectPipeLookAndFeel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/DspNoiseRemovalEditPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/DspNoiseSpectrumView.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/UI/AGCEditPanel.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/IPC/SharedMemWriter.cpp
    )

    # Platform-specific sources
    if(WIN32)
        # Exercise the actual negotiated-format branch used by both WASAPI converters.
        file(READ "${DIRECTPIPE_JUCE_SOURCE_DIR}/modules/juce_audio_devices/native/juce_WASAPI_windows.cpp" wasapi)
        string(REGEX MATCH "const bool isFloat = [^;]+;" wasapi_classifier "${wasapi}")
        if(NOT wasapi_classifier)
            message(FATAL_ERROR "Cannot find the pinned WASAPI sample format classifier")
        endif()
        configure_file(test_wasapi_sample_format.cpp.in test_wasapi_sample_format.cpp @ONLY)
        target_sources(directpipe-host-tests PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}/test_wasapi_sample_format.cpp"
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Windows/DesktopIcon.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Windows/WindowsAutoStart.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Windows/WindowsProcessPriority.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Windows/WindowsMultiInstanceLock.cpp
        )
    elseif(APPLE)
        target_sources(directpipe-host-tests PRIVATE
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/macOS/MacAutoStart.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/macOS/MacProcessPriority.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/macOS/MacMultiInstanceLock.cpp
        )
    else()
        target_sources(directpipe-host-tests PRIVATE
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Linux/LinuxAutoStart.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Linux/LinuxProcessPriority.cpp
            ${CMAKE_SOURCE_DIR}/host/Source/Platform/Linux/LinuxMultiInstanceLock.cpp
        )
    endif()

    juce_generate_juce_header(directpipe-host-tests)
    directpipe_add_auto_v1(directpipe-host-tests)

    target_include_directories(directpipe-host-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/host/Source
    )

    target_compile_definitions(directpipe-host-tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=$<BOOL:${DIRECTPIPE_HAS_VST2}>
        JUCE_DISPLAY_SPLASH_SCREEN=0
        DIRECTPIPE_ENABLE_TEST_ACCESS=1
    )

    target_link_libraries(directpipe-host-tests PRIVATE
        DirectPipePlugins
        directpipe-core
        rnnoise
        GTest::gtest
        GTest::gtest_main
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_cryptography
        juce::juce_data_structures
        juce::juce_events
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
    )

    if(WIN32)
        target_link_libraries(directpipe-host-tests PRIVATE kernel32 ole32 uuid Rstrtmgr Version Advapi32)
        if(DIRECTPIPE_HAS_VST2)
            # Never expose this fixture as an installed or directly scannable plugin.
            add_library(directpipe-scan-fixture MODULE full_scan_fixture.cpp)
            set_target_properties(directpipe-scan-fixture PROPERTIES PREFIX "" SUFFIX ".dp-scan-fixture")
            target_include_directories(directpipe-scan-fixture PRIVATE "${VST2_SDK_PATH}")
            add_dependencies(directpipe-host-tests DirectPipe directpipe-scan-fixture)
            target_sources(directpipe-host-tests PRIVATE test_full_plugin_scan.cpp)
            target_compile_definitions(directpipe-host-tests PRIVATE
                DIRECTPIPE_SCAN_FIXTURE_PATH="$<TARGET_FILE:directpipe-scan-fixture>"
                DIRECTPIPE_TEST_HOST_PATH="$<TARGET_FILE:DirectPipe>")
        endif()
        if(TARGET DirectPipeReceiver_VST AND TARGET DirectPipeReceiver_VST3)
            add_dependencies(directpipe-host-tests DirectPipeReceiver_VST DirectPipeReceiver_VST3)
            target_compile_definitions(directpipe-host-tests PRIVATE
                DIRECTPIPE_TEST_RECEIVER_VST2_PATH="$<TARGET_FILE:DirectPipeReceiver_VST>"
                DIRECTPIPE_TEST_RECEIVER_VST3_PATH="$<TARGET_FILE:DirectPipeReceiver_VST3>"
            )
        endif()
    endif()

    # A cold Windows runner can exceed CMake's five-second limit while listing
    # this JUCE executable's tests. Keep the per-test CTest timeout unchanged.
    gtest_discover_tests(directpipe-host-tests DISCOVERY_TIMEOUT 30)

    # Focused endpoint-notification tests remain buildable even when unrelated
    # host sources are temporarily under active development.
    juce_add_console_app(directpipe-endpoint-watcher-tests
        PRODUCT_NAME "DirectPipeEndpointWatcherTests"
    )

    target_sources(directpipe-endpoint-watcher-tests PRIVATE
        test_endpoint_change_watcher.cpp
        ${CMAKE_SOURCE_DIR}/host/Source/Platform/EndpointChangeWatcher.cpp
    )

    juce_generate_juce_header(directpipe-endpoint-watcher-tests)

    target_include_directories(directpipe-endpoint-watcher-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/host/Source
    )

    target_compile_definitions(directpipe-endpoint-watcher-tests PRIVATE
        DIRECTPIPE_ENABLE_TEST_ACCESS=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
    )

    target_link_libraries(directpipe-endpoint-watcher-tests PRIVATE
        GTest::gtest
        GTest::gtest_main
        juce::juce_core
        juce::juce_events
        juce::juce_recommended_config_flags
    )

    if(WIN32)
        target_link_libraries(directpipe-endpoint-watcher-tests PRIVATE ole32 uuid)
    endif()

    gtest_discover_tests(directpipe-endpoint-watcher-tests
        TEST_PREFIX "EndpointWatcher."
    )
endif()

# Consoleless, audio-free executable used only by actual updater startup tests.
if(WIN32 AND TARGET directpipe-host-tests)
    configure_file(update_startup_probe.rc.in ${CMAKE_CURRENT_BINARY_DIR}/update_startup_probe.rc @ONLY)
    add_executable(directpipe-update-startup-probe WIN32
        update_startup_probe.cpp ${CMAKE_CURRENT_BINARY_DIR}/update_startup_probe.rc)
    target_link_libraries(directpipe-update-startup-probe PRIVATE shell32)
    target_compile_definitions(directpipe-update-startup-probe PRIVATE UNICODE _UNICODE NOMINMAX)
    add_dependencies(directpipe-host-tests directpipe-update-startup-probe)
    target_compile_definitions(directpipe-host-tests PRIVATE
        DIRECTPIPE_TEST_STARTUP_PROBE_PATH="$<TARGET_FILE:directpipe-update-startup-probe>")
endif()
