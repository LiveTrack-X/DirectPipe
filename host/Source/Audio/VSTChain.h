// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack
//
// This file is part of DirectPipe.
//
// DirectPipe is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// DirectPipe is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with DirectPipe. If not, see <https://www.gnu.org/licenses/>.

/**
 * @file VSTChain.h
 * @brief VST plugin chain management
 *
 * Manages loading, ordering, and processing of VST2/VST3 plugins
 * in a serial chain. Uses JUCE's AudioProcessorGraph internally.
 */
#pragma once

#include <JuceHeader.h>
#include "../Util/StrongIndex.h"
#include "../ActionResult.h"
#include "BuiltinFilter.h"
#include "BuiltinNoiseRemoval.h"
#include "BuiltinNoiseRemovalDSP.h"
#include "BuiltinAutoGain.h"
#include <vector>
#include <memory>
#include <functional>
#include <thread>

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
class VSTChainTest_DelayedRemovalIgnoresNewGraphReusingOldNodeId_Test;
#endif

namespace directpipe {
namespace plugin_scan { class Library; }

/**
 * @brief Per-plugin latency information.
 */
struct PluginLatencyInfo {
    int latencySamples = 0;
    float latencyMs = 0.0f;
};

/** Immutable plugin metadata copied while holding the chain lock. */
struct PluginStatusSnapshot {
    juce::String name;
    bool bypassed = false;
    bool loaded = false;
    int parameterCount = 0;
    int latencySamples = 0;
    bool builtin = false;
    juce::String processingStatus;
    bool processingActive = false;
};

/**
 * @brief Information about a loaded plugin in the chain.
 *
 * ## Ownership Model
 *
 * PluginSlot does NOT own its processor. The AudioProcessorGraph owns all
 * processor instances (via graph_->addNode(std::move(processor))). PluginSlot
 * holds only raw, non-owning pointers for access.
 *
 * ## VST vs Built-in: Two Pointer Paths
 *
 * For VST plugins:
 *   - instance != nullptr    (points to the AudioPluginInstance)
 *   - builtinProcessor == nullptr
 *   - type == Type::VST
 *
 * For built-in entries, including the two private VST3 bundles:
 *   - instance == nullptr
 *   - builtinProcessor != nullptr (native processor or bundled AudioPluginInstance)
 *   - type is the stable built-in identifier, independent of machine paths
 *
 * IMPORTANT: Always use getProcessor() for generic access. Never assume
 * instance is non-null without checking type first.
 */
struct PluginSlot {
    /// Type discriminator: VST for external plugins loaded from DLL/dylib/so,
    /// other values for processors provided by the host.
    /// NOTE: The serialization layer (PresetManager) uses these type values to
    /// distinguish between "load a VST from disk" and "create a built-in processor."
    enum class Type { VST, BuiltinFilter, BuiltinNoiseRemoval, BuiltinAutoGain, BuiltinNoiseRemovalDSP,
                      BuiltinLiveTrackRNNoise, BuiltinDpwim, AutoLiveTrackRNNoise };

    static const char* typeId(Type type) noexcept;
    static Type typeFromId(const juce::String& id) noexcept;

    juce::String name;
    juce::String path;           ///< fileOrIdentifier (may be shared for shell plugins)
    juce::PluginDescription desc; ///< Full description for accurate re-loading
    bool bypassed = false;
    juce::AudioProcessorGraph::NodeID nodeId;
    uint64_t instanceId = newInstanceId(); ///< Runtime identity retained on reorder, never serialized.

    /// Non-owning pointer to the VST plugin instance. NULL for built-in processors.
    /// The AudioProcessorGraph owns the actual instance via its Node.
    juce::AudioPluginInstance* instance = nullptr;

    Type type = Type::VST;

    /// Non-owning pointer to the built-in processor. NULL for VST plugins.
    /// The AudioProcessorGraph owns the actual instance via its Node.
    /// IMPORTANT: This pointer is obtained BEFORE addNode(std::move(processor)),
    /// which transfers ownership. The raw pointer remains valid as long as the
    /// node exists in the graph.
    juce::AudioProcessor* builtinProcessor = nullptr;

    /// Unified accessor -- returns whichever processor is active (built-in or VST).
    /// Use this instead of directly accessing instance or builtinProcessor.
    juce::AudioProcessor* getProcessor() const {
        if (type != Type::VST && builtinProcessor)
            return builtinProcessor;
        return instance;
    }
private:
    static uint64_t newInstanceId() noexcept;
};

/**
 * @brief VST plugin chain processor.
 *
 * Manages a serial chain of VST plugins:
 * Input → Plugin1 → Plugin2 → ... → PluginN → Output
 *
 * Processing runs inline in the host callback; each active processor's reported
 * algorithmic latency contributes to graph PDC. There is no extra worker queue.
 */
class VSTChain : private juce::AudioProcessorListener {
public:
    VSTChain();
    ~VSTChain();

    /**
     * @brief Prepare the chain for playback.
     * @param sampleRate Audio sample rate.
     * @param blockSize Maximum expected block size.
     */
    void prepareToPlay(double sampleRate, int blockSize);

    /**
     * @brief Release resources when playback stops.
     */
    void releaseResources();

    /**
     * @brief Process an audio buffer through the VST chain.
     *
     * This is called from the real-time audio thread.
     * DirectPipe's admission gate uses atomics, never either control lock or a
     * blocking wait. Suspended/unprepared calls clear the requested region.
     * JUCE and third-party processors run inside the admitted callback; their
     * implementation is not made allocation-free or fault-isolated by this gate.
     *
     * @param buffer Audio buffer to process in-place.
     * @param numSamples Number of samples to process.
     */
    void processBlock(juce::AudioBuffer<float>& buffer, int numSamples);  // [RT thread — no chainLock_]

    /**
     * @brief Scan the supplied directories synchronously in this process.
     * The scanner UI uses child processes for discovery.
     * @param directoriesToScan List of directories to scan for VSTs.
     */
    void scanForPlugins(const juce::StringArray& directoriesToScan);

    /**
     * @brief Add a plugin to the end of the chain.
     * @param pluginPath Full path to the VST plugin file.
     * @return Index of the added plugin, or -1 on failure.
     */
    int addPlugin(const juce::String& pluginPath);  // [Message thread — holds chainLock_]

    /**
     * @brief Add a plugin from a full PluginDescription (preferred).
     * @param desc Plugin description from scanner.
     * @return Index of the added plugin, or -1 on failure.
     */
    int addPlugin(const juce::PluginDescription& desc);  // [Message thread — holds chainLock_]

    /**
     * @brief Add a built-in processor to the chain.
     * @param type The built-in processor type (must not be VST).
     * @param insertIndex Position to insert at (-1 = append to end).
     * @return ActionResult ok/fail.
     */
    [[nodiscard]] ActionResult addBuiltinProcessor(PluginSlot::Type type, int insertIndex = -1);  // [Message thread — holds chainLock_]

    /** Build a new Auto graph before changing the live chain. */
    [[nodiscard]] ActionResult replaceWithAutoProcessors();

    /**
     * @brief Add missing Auto processors, respecting either saved RNNoise type.
     *
     * Inserts at the front of the chain. Skips types that are already present.
     * @return ActionResult ok/fail.
     */
    [[nodiscard]] ActionResult addAutoProcessors();  // [Message thread — holds chainLock_]

    /**
     * @brief Remove a plugin from the chain.
     * @param index Position in the chain.
     * @return true if removed successfully.
     */
    bool removePlugin(int index);  // [Message thread — holds chainLock_]

    /**
     * @brief Move a plugin to a new position in the chain.
     * @param from Current position (PluginIndex for type safety).
     * @param to Desired position (PluginIndex for type safety).
     * @return true if moved successfully.
     */
    bool movePlugin(PluginIndex from, PluginIndex to);  // [Message thread — holds chainLock_]

    /**
     * @brief Toggle bypass for a plugin.
     * @param index Position in the chain.
     * @param bypassed true to bypass.
     */
    void setPluginBypassed(int index, bool bypassed);

    /**
     * @brief Toggle bypass state (read under lock, then call setPluginBypassed).
     * @param index Position in the chain.
     */
    void togglePluginBypassed(int index);

    /**
     * @brief Check if a plugin is bypassed (safe single-lock read).
     */
    bool isPluginBypassed(int index) const;

    /**
     * @brief Get the number of plugins in the chain.
     */
    int getPluginCount() const;

    /** Get per-plugin latency info. [Message thread — acquires chainLock_] */
    std::vector<PluginLatencyInfo> getPluginLatencies() const;

    /** Copy HTTP/UI-safe plugin metadata under one chain lock. */
    std::vector<PluginStatusSnapshot> getPluginStatusSnapshot() const;

    /** Get total chain PDC from AudioProcessorGraph. [Message thread — acquires chainLock_] */
    int getTotalChainPDC() const;

    /**
     * @brief Rebuild graph latency after a loaded processor reports a change.
     *
     * The processor callback only sets a lock-free flag because plug-ins may
     * report latency from the audio thread. This method consumes that flag on
     * the message thread before status values are read.
     *
     * @return true when the graph render sequence was rebuilt, false when the
     *         notification was stale or did not change active-chain latency.
     */
    bool refreshPendingPluginLatency();

    /**
     * @brief Get plugin slot info at the given index.
     */
    const PluginSlot* getPluginSlot(int index) const;

    /** @brief Get parameter count for a plugin. */
    int getPluginParameterCount(int pluginIndex) const;

    /** @brief Get parameter name. */
    juce::String getPluginParameterName(int pluginIndex, int paramIndex) const;

    /** @brief Set a plugin parameter value (0.0-1.0 normalized). */
    void setPluginParameter(int pluginIndex, int paramIndex, float value);

    /** @brief Get a plugin parameter value (0.0-1.0 normalized). */
    float getPluginParameter(int pluginIndex, int paramIndex) const;

    /** @brief Get a plugin parameter default value (0.0-1.0 normalized). */
    float getPluginParameterDefault(int pluginIndex, int paramIndex) const;

    /**
     * @brief Get the list of known (scanned) plugin descriptions.
     */
    const juce::KnownPluginList& getKnownPlugins() const;
    std::shared_ptr<plugin_scan::Library> getPluginLibrary() const { return knownPlugins_; }

    /**
     * @brief Get the format manager (for scanner access).
     */
    juce::AudioPluginFormatManager& getFormatManager() { return formatManager_; }

    /**
     * @brief Open the native editor window for a plugin.
     *
     * Uses two lock scopes with NodeID re-lookup to prevent TOCTOU issues
     * if the chain is modified between validation and window storage.
     *
     * @param index Plugin chain index.
     * @param parentComponent Parent component for the editor window.
     */
    void openPluginEditor(int index, juce::Component* parentComponent);

    /**
     * @brief Close the editor window for a plugin.
     * @param index Plugin chain index.
     */
    void closePluginEditor(int index);

    /**
     * @brief Request for async plugin loading.
     */
    struct PluginLoadRequest {
        juce::PluginDescription desc;
        juce::String name, path;
        bool bypassed = false;
        juce::MemoryBlock stateData;
        bool hasState = false;
        PluginSlot::Type builtinType = PluginSlot::Type::VST;  ///< Built-in IDs never rely on a preset's VST path.
        // Only for an unindexed path-only preset. The worker fills this before
        // posting completion so post-swap validation uses the exact class ID.
        std::shared_ptr<juce::PluginDescription> pendingDescription;
    };

    struct RecoveryPlan {
        juce::StringArray problems;
        std::vector<VSTChain::PluginLoadRequest> available;
    };

    // A failed preparation never commits a subset. The UI may offer a separate retry.
    std::function<void(RecoveryPlan)> onPartialPreparation;

    /** Stage a synchronous preset load before replacing the current graph. */
    bool replaceChainSync(std::vector<PluginLoadRequest> requests, RecoveryPlan* recovery = nullptr);

    /**
     * @brief Prepare an entire replacement chain asynchronously, then commit it.
     *
     * Constructs external plug-ins through the background loader while the
     * current chain remains live (macOS creation dispatches to the message
     * thread). Built-ins and state restoration run during the message-thread
     * swap, with rendering drained and new callbacks silenced. Preparation or
     * staging failure keeps the old chain; commit time depends on the plug-ins.
     * @param requests Plugins to load.
     * @param onComplete Called on the message thread with the transaction result.
     */
    // [Message → BG → callAsync → Message, alive_ guard + asyncGeneration_ counter]
    void replaceChainAsync(std::vector<PluginLoadRequest> requests,
                           std::function<void(bool)> onComplete,
                           std::function<void()> preWork = nullptr);

    /**
     * @brief A pre-loaded plugin instance ready for graph insertion.
     */
    struct PreloadedPlugin {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        PluginLoadRequest request;
    };

    /**
     * @brief Prepare a complete replacement chain without changing the live graph.
     *
     * The background loader constructs external plug-ins on Windows and Linux.
     * On macOS it dispatches construction to the message thread. Bundled
     * VST3s are checked and instantiated on the message thread before the
     * callback. Only native built-ins are constructed during the graph swap.
     */
    void prepareChainAsync(
        std::vector<PluginLoadRequest> requests,
        std::function<void(std::vector<PreloadedPlugin>, bool)> onPrepared,
        std::function<void()> preWork = nullptr);

    /**
     * @brief Replace the entire chain with pre-loaded instances (synchronous).
     *
     * Must be called on the message thread. Used with PluginPreloadCache
     * to skip external DLL construction. Old chain continues processing until
     * staging begins. Staging, state restoration and commit hold suspension;
     * new callbacks emit silence for a duration determined by those operations.
     * @param preloaded Pre-created VST instances and/or built-in requests.
     * @param onComplete Called after swap is complete.
     */
    bool replaceChainWithPreloaded(std::vector<PreloadedPlugin> preloaded,
                                   std::function<void()> onComplete,
                                   const char* transition = "preloaded graph swap");

    /**
     * @brief Invalidate a pending async replacement without waiting for its
     *        plug-in construction thread.
     *
     * The completed background result is discarded by generation. External
     * VST additions remain blocked until that worker has stopped using the
     * format manager.
     */
    void cancelPendingAsyncLoad();

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    uint32_t getAsyncGenerationForTest() const
    {
        return asyncGeneration_.load(std::memory_order_acquire);
    }

    bool isAsyncGenerationCurrentForTest(uint32_t generation) const
    {
        return isAsyncGenerationCurrent(generation);
    }

    bool isLoadWorkerActiveForTest() const
    {
        return loadWorkerActive_.load(std::memory_order_acquire) > 0;
    }

    void waitForAsyncWorkerForTest();
    // An isolated host copy can run the held scanner fixture. Never launch
    // the test executable itself when a host target is unavailable.
   #if defined(DIRECTPIPE_TEST_HOST_PATH)
    juce::File presetScannerForTest{DIRECTPIPE_TEST_HOST_PATH};
   #else
    juce::File presetScannerForTest;
   #endif
    friend class ::VSTChainTest_DelayedRemovalIgnoresNewGraphReusingOldNodeId_Test;
    bool isProcessingAdmittedForTest() const { return (admissionAndFrames_.load() & kAdmissionOpen) != 0; }
    void setBeforeSilenceCommitForTest(std::function<void()> hook) { beforeSilenceCommitForTest_ = std::move(hook); }
    unsigned getProcessingInFlightForTest() const { return processingInFlight_.load(); }
#endif

    /** @brief True while async chain loading is in progress. */
    bool isLoading() const { return asyncLoading_.load(); }

    /** @brief True when chain is fully prepared and not in the middle of an async load.
     *  Used by SettingsAutosaver as an additional guard beyond loadingSlot_. */
    bool isStable() const { return prepared_.load(std::memory_order_relaxed) && !asyncLoading_.load(std::memory_order_relaxed); }

    /**
     * Non-RT only. Idempotent manual suspension: true closes RT admission and
     * drains any callback already processing; false resumes unless a scoped
     * mutation still owns suspension. Prefer ScopedProcessingSuspension for
     * state changes so exceptions cannot leave processing suspended.
     */
    void suspendProcessing(bool suspend);

    class ScopedProcessingSuspension;

    /** Logs frames silenced by this preset's own synchronous graph suspensions. */
    class ScopedPresetGapMeasurement {
    public:
        ScopedPresetGapMeasurement(VSTChain& chain, const char* path);
        ~ScopedPresetGapMeasurement();
    private:
        VSTChain& chain_;
        const char* path_;
        static thread_local ScopedPresetGapMeasurement* active_;
        ScopedPresetGapMeasurement* previous_;
        uint64_t frames_ = 0;
        double durationMs_ = 0.0;
        double sampleRate_ = 0.0;
        bool multipleRates_ = false;
        bool durationKnown_ = true;
        void addInterval(uint64_t frames, double rate);
        friend class ScopedProcessingSuspension;
        JUCE_DECLARE_NON_COPYABLE(ScopedPresetGapMeasurement)
    };

    /** Holds graphControlLock_ before any chainLock_ acquisition. With suspend=true,
        drains rendering and owns a nestable suspension until scope exit. The
        control-side drain can wait indefinitely for a plug-in that never returns. */
    class ScopedProcessingSuspension {
    public:
        explicit ScopedProcessingSuspension(VSTChain& chain, bool suspend = true);
        ~ScopedProcessingSuspension();
    private:
        VSTChain& chain_;
        const juce::ScopedLock controlLock_;
        const bool suspended_;
        ScopedPresetGapMeasurement* measurement_ = nullptr;
        uint64_t initialFrames_ = 0;
        double sampleRate_ = 0.0;
        JUCE_DECLARE_NON_COPYABLE(ScopedProcessingSuspension)
    };

    // Callback when the chain changes (for UI update)
    std::function<void()> onChainChanged;

    // Callback when a plugin editor window is closed (for state save)
    std::function<void()> onEditorClosed;

    // Callback when a plugin fails to load (name, error message)
    std::function<void(const juce::String&, const juce::String&)> onPluginLoadFailed;

private:
    void openProcessingAdmission();
    void closeProcessingAdmissionAndDrain(); // graphControlLock_ held; non-RT only
    bool rejectBlockIfAdmissionClosed(int frames) noexcept;
    uint64_t silencedFrameCount() const noexcept;
    void processAdmittedBlock(juce::AudioBuffer<float>& buffer, int numSamples);
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(
        juce::AudioProcessor*,
        const juce::AudioProcessorListener::ChangeDetails& details) override;

    void addProcessorListener(juce::AudioProcessor* processor);
    void removeProcessorListener(juce::AudioProcessor* processor);
    int getActiveReportedLatencySamplesLocked() const;

    /**
     * @brief Rebuild the audio graph connections after chain modification.
     * Routes main buses only, duplicating a mono output into stereo inputs
     * without collapsing stereo generated by downstream processors.
     * @param suspend If true, suspend/resume processing around rebuild
     *        (needed when nodes are added/removed). If false, only connections
     *        change through JUCE's render-sequence handoff without explicitly
     *        closing admission; this is not a click-free or tail-preserving switch.
     */
    void rebuildGraph(bool suspend = true);

    /**
     * @brief Load a VST plugin from a description.
     */
    std::unique_ptr<juce::AudioPluginInstance> loadBundledPlugin(
        PluginSlot::Type type, juce::PluginDescription& desc, juce::String& error);
    std::unique_ptr<juce::AudioPluginInstance> loadPlugin(
        const juce::PluginDescription& desc, juce::String& error);

    // ═══════════════════════════════════════════════════════════════════
    // Thread Ownership — 변경 시 Audio/README.md "Thread Model" 테이블도 업데이트할 것
    // ═══════════════════════════════════════════════════════════════════

    juce::AudioPluginFormatManager formatManager_;       // [Message / serialized BG loader; creation follows platform rules]
    std::shared_ptr<plugin_scan::Library> knownPlugins_; // [Message thread only]
    std::unique_ptr<juce::AudioProcessorGraph> graph_;   // [RT: processBlock; non-RT: guarded graph/lifecycle changes]

    // I/O nodes in the graph
    juce::AudioProcessorGraph::NodeID inputNodeId_;      // [Protected by chainLock_]
    juce::AudioProcessorGraph::NodeID outputNodeId_;     // [Protected by chainLock_]

    // ─── Protected by chainLock_ ───
    std::vector<PluginSlot> chain_;                      // [Protected by chainLock_]
    std::vector<std::unique_ptr<juce::DocumentWindow>> editorWindows_;  // [Protected by chainLock_]

    double currentSampleRate_ = 48000.0;                 // [Protected by graphControlLock_]
    int currentBlockSize_ = 128;                         // [Protected by graphControlLock_]
    std::atomic<bool> prepared_{false};                   // [Non-RT control/lifecycle write, RT read]
    // SC admission handshake: a control mutation closes admission, then waits
    // outside RT for admitted callbacks. RT never waits or takes either lock.
    static constexpr uint64_t kAdmissionOpen = 1;
    static_assert(std::atomic<uint64_t>::is_always_lock_free, "Audio admission requires lock-free 64-bit atomics");
    std::atomic<uint64_t> admissionAndFrames_{kAdmissionOpen}; // Low bit: admission. Upper bits: silenced frames.
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    std::function<void()> beforeSilenceCommitForTest_;
#endif
    std::atomic<unsigned> processingInFlight_{0};         // [RT write, Control read]
    unsigned scopedSuspensionDepth_ = 0;                 // [graphControlLock_]
    bool manuallySuspended_ = false;                     // [graphControlLock_]

    juce::MidiBuffer emptyMidi_;                         // [RT; non-RT prepare under suspension] Reserved then cleared per callback

    std::atomic<bool> chainDirty_{false};                // Legacy unused flag; not the admission or swap mechanism
    std::atomic<bool> latencyRebuildPending_{false};     // [Plugin callback write, Message consume]

    // Serializes every non-RT AudioProcessorGraph lifecycle/structural mutation.
    // Lock order is graphControlLock_ -> chainLock_. processBlock() takes neither.
    mutable juce::CriticalSection graphControlLock_;

    // [Protected: chain_, editorWindows_, graph nodes. NEVER in processBlock. NEVER writeToLog inside.]
    // CriticalSection is retained for existing control paths that may compose helpers.
    // The RT path never takes this lock. Revisit the lock type only with measured
    // contention and an explicit audit of call composition and lock ordering.
    mutable juce::CriticalSection chainLock_;

    // ─── Async loading state ───
    std::atomic<bool> asyncLoading_{false};               // [Message write/read; shared loading status]
    std::atomic<int> loadWorkerActive_{0};                // [BG/Message] active format-manager workers
    std::unique_ptr<std::thread> loadThread_;             // [Message thread only]
    std::atomic<uint32_t> asyncGeneration_{0};            // [Message write, BG read] Incremented per replaceChainAsync call

    bool isAsyncGenerationCurrent(uint32_t generation) const noexcept;

    // [callAsync lifetime guard — shared_ptr captured by value in lambda, checked before accessing this]
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VSTChain)
};

} // namespace directpipe
