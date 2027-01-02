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
 * @file VSTChain.cpp
 * @brief VST plugin chain implementation
 */

#include "VSTChain.h"
#include "BundledVst3.h"
#include "AutoLiveTrack.h"
#include "PluginLoadHelper.h"
#include "PluginDiscovery.h"
#include "FullPluginScan.h"
#include "PresetPluginResolution.h"
#include "../Control/Log.h"

#if JUCE_WINDOWS
 #include <objbase.h>   // CoInitializeEx / CoUninitialize (VST3 COM requirement)
#endif

namespace directpipe {

uint64_t PluginSlot::newInstanceId() noexcept
{
    static std::atomic<uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

namespace {
    juce::String dumpPluginParams(const juce::AudioProcessor* proc, int maxParams = 50) {
        if (!proc) return "(null)";
        try {
            auto& params = proc->getParameters();
            juce::String s;
            int count = juce::jmin(params.size(), maxParams);
            for (int p = 0; p < count; ++p) {
                if (p > 0) s += ", ";
                s += params[p]->getName(32) + "=" + juce::String(params[p]->getValue(), 4);
            }
            if (params.size() > maxParams)
                s += " ... (" + juce::String(params.size()) + " total)";
            return s;
        } catch (...) {
            return "(error reading params)";
        }
    }

    juce::String buildChainOrderStr(const std::vector<PluginSlot>& chain) {
        if (chain.empty()) return "(empty)";
        juce::String s;
        for (size_t i = 0; i < chain.size(); ++i) {
            if (i > 0) s += " -> ";
            s += "[" + juce::String(i) + "] " + chain[i].name;
            s += "(bypass=" + juce::String(chain[i].bypassed ? "Y" : "N");
            try {
                if (auto* proc = chain[i].getProcessor())
                    s += ", params=" + juce::String(proc->getParameters().size());
            } catch (...) {
                s += ", params=ERR";
            }
            s += ")";
        }
        return s;
    }
} // anonymous namespace

// ─── Plugin Editor Window ───────────────────────────────────────
// Custom DocumentWindow that properly handles the close button.

class PluginEditorWindow : public juce::DocumentWindow {
public:
    PluginEditorWindow(const juce::String& name)
        : DocumentWindow(name, juce::Colours::darkgrey,
                         DocumentWindow::closeButton | DocumentWindow::minimiseButton)
    {
        setUsingNativeTitleBar(true);
    }

    void closeButtonPressed() override
    {
        setVisible(false);
        if (onClosed) onClosed();
    }

    std::function<void()> onClosed;
};

VSTChain::VSTChain() : knownPlugins_(std::make_shared<plugin_scan::Library>())
{
    // Register standard plugin formats (VST2, VST3)
    formatManager_.addDefaultFormats();

    // Create the audio processor graph
    graph_ = std::make_unique<juce::AudioProcessorGraph>();
}

VSTChain::~VSTChain()
{
    alive_->store(false);

    // Wait for any async loading to finish before destroying
    if (loadThread_ && loadThread_->joinable())
        loadThread_->join();

    {
        const ScopedProcessingSuspension suspension(*this);
        const juce::ScopedLock chainLock(chainLock_);
        for (auto& slot : chain_)
            removeProcessorListener(slot.getProcessor());
    }

    releaseResources();
    editorWindows_.clear();
    chain_.clear();
    graph_.reset();
}

void VSTChain::prepareToPlay(double sampleRate, int blockSize)
{
    int pluginCount = 0;
    {
        // Device lifecycle and message-thread graph mutations share this
        // boundary. The RT render path deliberately does not acquire it.
        const ScopedProcessingSuspension suspension(*this);

        prepared_.store(false, std::memory_order_release);
        currentSampleRate_ = sampleRate;
        currentBlockSize_ = blockSize;

        graph_->setPlayConfigDetails(2, 2, sampleRate, blockSize);
        graph_->prepareToPlay(sampleRate, blockSize);

        {
            const juce::ScopedLock chainLock(chainLock_);

            // Remove old I/O nodes to prevent accumulation on repeated prepare calls.
            if (inputNodeId_.uid != 0)
                graph_->removeNode(inputNodeId_);
            if (outputNodeId_.uid != 0)
                graph_->removeNode(outputNodeId_);

            auto inputNode = graph_->addNode(
                std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor>(
                    juce::AudioProcessorGraph::AudioGraphIOProcessor::audioInputNode));
            auto outputNode = graph_->addNode(
                std::make_unique<juce::AudioProcessorGraph::AudioGraphIOProcessor>(
                    juce::AudioProcessorGraph::AudioGraphIOProcessor::audioOutputNode));

            if (inputNode && outputNode) {
                inputNodeId_ = inputNode->nodeID;
                outputNodeId_ = outputNode->nodeID;
            }

            rebuildGraph();
            pluginCount = static_cast<int>(chain_.size());
        }

        emptyMidi_.ensureSize(256);
        emptyMidi_.clear();
        prepared_.store(true, std::memory_order_release);
    }

    juce::Logger::writeToLog("[VST] Prepare: " + juce::String(sampleRate) + "Hz, " + juce::String(blockSize) + " samples, " + juce::String(pluginCount) + " plugins");
}

void VSTChain::releaseResources()
{
    const ScopedProcessingSuspension suspension(*this);
    prepared_.store(false, std::memory_order_release);
    graph_->releaseResources();
}

void VSTChain::suspendProcessing(bool suspend)
{
    const juce::ScopedLock controlLock(graphControlLock_);
    manuallySuspended_ = suspend;
    if (suspend)
        closeProcessingAdmissionAndDrain();
    else if (scopedSuspensionDepth_ == 0)
        openProcessingAdmission();
}

VSTChain::ScopedProcessingSuspension::ScopedProcessingSuspension(VSTChain& chain, bool suspend)
    : chain_(chain), controlLock_(chain.graphControlLock_), suspended_(suspend)
{
    if (suspended_) {
        // Only the outer scope that closes admission owns these silenced frames.
        // Device reconfiguration on another thread has no active preset scope.
        if (chain_.scopedSuspensionDepth_ == 0 && !chain_.manuallySuspended_) {
            measurement_ = ScopedPresetGapMeasurement::active_;
            while (measurement_ && &measurement_->chain_ != &chain_)
                measurement_ = measurement_->previous_;
            if (measurement_) {
                initialFrames_ = chain_.silencedFrameCount();
                sampleRate_ = chain_.currentSampleRate_;
            }
        }
        ++chain_.scopedSuspensionDepth_;
        chain_.closeProcessingAdmissionAndDrain();
    }
}

VSTChain::ScopedProcessingSuspension::~ScopedProcessingSuspension()
{
    if (suspended_ && --chain_.scopedSuspensionDepth_ == 0 && !chain_.manuallySuspended_)
        chain_.openProcessingAdmission();
    if (measurement_) {
        const auto endFrames = chain_.silencedFrameCount();
        measurement_->addInterval(endFrames - initialFrames_, sampleRate_);
    }
}

void VSTChain::openProcessingAdmission()
{
    admissionAndFrames_.fetch_or(kAdmissionOpen, std::memory_order_seq_cst);
}

void VSTChain::closeProcessingAdmissionAndDrain()
{
    admissionAndFrames_.fetch_and(~kAdmissionOpen, std::memory_order_seq_cst);
    // Only the non-RT control/lifecycle thread waits. The plug-in currently
    // rendering must finish before its state/resources can be changed safely.
    while (processingInFlight_.load(std::memory_order_seq_cst) != 0)
        std::this_thread::yield();
}

uint64_t VSTChain::silencedFrameCount() const noexcept
{
    return admissionAndFrames_.load(std::memory_order_relaxed) >> 1;
}

bool VSTChain::rejectBlockIfAdmissionClosed(int frames) noexcept
{
    auto state = admissionAndFrames_.load(std::memory_order_seq_cst);
    if ((state & kAdmissionOpen) != 0)
        return false;
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    if (beforeSilenceCommitForTest_)
        beforeSilenceCommitForTest_();
#endif
    // Commit the entire block while the gate is still closed. If reopening wins,
    // continue normal admission; no audio will be silenced on that observation.
    const auto increment = static_cast<uint64_t>(frames) << 1;
    while ((state & kAdmissionOpen) == 0) {
        if (admissionAndFrames_.compare_exchange_weak(state, state + increment, std::memory_order_seq_cst))
            return true;
    }
    return false;
}

thread_local VSTChain::ScopedPresetGapMeasurement* VSTChain::ScopedPresetGapMeasurement::active_ = nullptr;

VSTChain::ScopedPresetGapMeasurement::ScopedPresetGapMeasurement(VSTChain& chain, const char* path)
    : chain_(chain), path_(path), previous_(active_)
{
    active_ = this;
}

void VSTChain::ScopedPresetGapMeasurement::addInterval(uint64_t frames, double rate)
{
    frames_ += frames;
    if (rate > 0.0) {
        durationMs_ += 1000.0 * static_cast<double>(frames) / rate;
        if (sampleRate_ > 0.0 && sampleRate_ != rate)
            multipleRates_ = true;
        sampleRate_ = rate;
    } else if (frames > 0) {
        durationKnown_ = false;
    }
}

VSTChain::ScopedPresetGapMeasurement::~ScopedPresetGapMeasurement()
{
    active_ = previous_;
    auto message = juce::String(path_) + ": " + juce::String(frames_) + " silenced frames";
    if (durationKnown_) {
        message += " (" + juce::String(durationMs_, 3) + " ms";
        if (sampleRate_ > 0.0 && !multipleRates_)
            message += " at " + juce::String(sampleRate_, 0) + " Hz";
        message += ")";
    }
    Log::info("PRESET", message);
}

void VSTChain::processBlock(juce::AudioBuffer<float>& buffer, int numSamples)
{
    // JUCE's root graph suspension flag does not guard a direct processBlock
    // call. Use our admission handshake; never wait on a control-side lock.

    // RT thread only — must NOT be called from the message thread
    jassert(!juce::MessageManager::getInstanceWithoutCreating()
            || !juce::MessageManager::getInstance()->isThisTheMessageThread());

    if (numSamples <= 0 || numSamples > buffer.getNumSamples()) return;
    if (rejectBlockIfAdmissionClosed(numSamples)) {
        buffer.clear(0, numSamples);
        return;
    }
    processingInFlight_.fetch_add(1, std::memory_order_seq_cst);
    if (rejectBlockIfAdmissionClosed(numSamples) || !prepared_.load(std::memory_order_acquire)) {
        processingInFlight_.fetch_sub(1, std::memory_order_seq_cst);
        buffer.clear(0, numSamples);
        return;
    }

#if JUCE_WINDOWS
    // AudioEngine catches plug-in SEH faults outside this function. Ordinary
    // C++ RAII is not unwound for those faults under /EHsc, so use __finally
    // here and keep destructible locals in processAdmittedBlock instead.
    __try {
        processAdmittedBlock(buffer, numSamples);
    } __finally {
        processingInFlight_.fetch_sub(1, std::memory_order_seq_cst);
    }
#else
    struct RenderLease {
        std::atomic<unsigned>& count;
        ~RenderLease() { count.fetch_sub(1, std::memory_order_seq_cst); }
    } lease{processingInFlight_};
    processAdmittedBlock(buffer, numSamples);
#endif
}

void VSTChain::processAdmittedBlock(juce::AudioBuffer<float>& buffer, int numSamples)
{
    // Use a lightweight sub-buffer view instead of mutating the buffer size.
    // This avoids setSize overhead (channel pointer recalculation) on every callback.
    if (numSamples < buffer.getNumSamples()) {
        juce::AudioBuffer<float> subBuffer(buffer.getArrayOfWritePointers(),
                                            buffer.getNumChannels(), numSamples);
        graph_->processBlock(subBuffer, emptyMidi_);
    } else {
        graph_->processBlock(buffer, emptyMidi_);
    }

    // Clear immediately after processing to prevent MIDI output accumulation
    // (avoids heap growth if plugins write MIDI into the buffer)
    emptyMidi_.clear();
}

const juce::KnownPluginList& VSTChain::getKnownPlugins() const
{
    return *knownPlugins_;
}

void VSTChain::scanForPlugins(const juce::StringArray& directoriesToScan)
{
    juce::FileSearchPath searchPath;
    for (const auto& dir : directoriesToScan) {
        searchPath.add(juce::File(dir));
    }

    for (int i = 0; i < formatManager_.getNumFormats(); ++i) {
        auto* format = formatManager_.getFormat(i);
        juce::PluginDirectoryScanner scanner(
            *knownPlugins_, *format, searchPath,
            true,   // recursive
            juce::File()  // dead-mans-pedal file
        );

        juce::String pluginName;
        while (scanner.scanNextFile(true, pluginName)) {
            // Scanning in progress
        }
    }
    ++knownPlugins_->revision;
    knownPlugins_->sendChangeMessage();
}

int VSTChain::addPlugin(const juce::PluginDescription& desc)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    // Prevent adding plugins while async chain replacement is in progress
    if (asyncLoading_.load() || loadWorkerActive_.load()) {
        juce::Logger::writeToLog("[VST] Blocked addPlugin during async chain load: " + desc.name);
        return -1;
    }

    // Load the plugin directly from the description (preferred for scanned plugins)
    juce::String error;
    auto instance = loadPlugin(desc, error);
    if (!instance) {
        juce::Logger::writeToLog("[VST] Failed to load: " + desc.name + " - " + error);
        if (onPluginLoadFailed) onPluginLoadFailed(desc.name, error);
        return -1;
    }

    // Stop admission before node mutation; nested rebuilds keep this scope's
    // suspension until the complete chain and its connections are ready.
    int resultIdx;
    juce::String auditOrder;
    {
        const ScopedProcessingSuspension suspension(*this);
        auto node = graph_->addNode(std::move(instance));
        if (!node) {
            juce::Logger::writeToLog("[VST] Failed to add to graph: " + desc.name);
            if (onPluginLoadFailed) onPluginLoadFailed(desc.name, "Failed to add to audio graph");
            return -1;
        }

        // Create plugin slot
        PluginSlot slot;
        slot.name = desc.name;
        slot.path = desc.fileOrIdentifier;
        slot.desc = desc;
        slot.nodeId = node->nodeID;
        slot.instance = dynamic_cast<juce::AudioPluginInstance*>(node->getProcessor());

        {
            const juce::ScopedLock sl(chainLock_);
            chain_.push_back(slot);
            addProcessorListener(chain_.back().getProcessor());
            rebuildGraph();
            resultIdx = static_cast<int>(chain_.size()) - 1;
            if (Log::isAuditMode())
                auditOrder = buildChainOrderStr(chain_);
        }
    }

    juce::Logger::writeToLog("[VST] Loaded: \"" + desc.name + "\" (" + desc.pluginFormatName + ") at index " + juce::String(resultIdx) + " - " + juce::String(desc.numInputChannels) + "in/" + juce::String(desc.numOutputChannels) + "out");
    if (auditOrder.isNotEmpty())
        Log::audit("VST", auditOrder);
    if (onChainChanged) onChainChanged();

    return resultIdx;
}

int VSTChain::addPlugin(const juce::String& pluginPath)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    // Prevent adding plugins while async chain replacement is in progress
    if (asyncLoading_.load() || loadWorkerActive_.load()) {
        juce::Logger::writeToLog("[VST] Blocked addPlugin during async chain load: " + pluginPath);
        return -1;
    }

    // Find the plugin description from known plugins or load directly
    juce::PluginDescription desc;
    bool found = false;

    // Search in known plugins first
    for (const auto& d : knownPlugins_->getTypes()) {
        if (d.fileOrIdentifier == pluginPath) {
            desc = d;
            found = true;
            break;
        }
    }

    if (!found) {
        // Try to scan the specific file
        juce::OwnedArray<juce::PluginDescription> descriptions;
        for (int i = 0; i < formatManager_.getNumFormats(); ++i) {
            formatManager_.getFormat(i)->findAllTypesForFile(descriptions, pluginPath);
        }

        if (descriptions.isEmpty()) {
            juce::Logger::writeToLog("[VST] Plugin not found: " + pluginPath);
            if (onPluginLoadFailed) onPluginLoadFailed(pluginPath, "Plugin file not found");
            return -1;
        }
        desc = *descriptions[0];
    }

    // Load the plugin
    juce::String error;
    auto instance = loadPlugin(desc, error);
    if (!instance) {
        juce::Logger::writeToLog("[VST] Failed to load: " + desc.name + " - " + error);
        if (onPluginLoadFailed) onPluginLoadFailed(desc.name, error);
        return -1;
    }

    int resultIdx;
    juce::String auditOrder;
    {
        const ScopedProcessingSuspension suspension(*this);
        auto node = graph_->addNode(std::move(instance));
        if (!node) {
            juce::Logger::writeToLog("[VST] Failed to add to graph: " + desc.name);
            if (onPluginLoadFailed) onPluginLoadFailed(desc.name, "Failed to add to audio graph");
            return -1;
        }

        // Create plugin slot
        PluginSlot slot;
        slot.name = desc.name;
        slot.path = pluginPath;
        slot.desc = desc;
        slot.nodeId = node->nodeID;
        slot.instance = dynamic_cast<juce::AudioPluginInstance*>(node->getProcessor());

        {
            const juce::ScopedLock sl(chainLock_);
            chain_.push_back(slot);
            addProcessorListener(chain_.back().getProcessor());
            rebuildGraph();
            resultIdx = static_cast<int>(chain_.size()) - 1;
            if (Log::isAuditMode())
                auditOrder = buildChainOrderStr(chain_);
        }
    }

    juce::Logger::writeToLog("[VST] Loaded: \"" + desc.name + "\" (" + desc.pluginFormatName + ") at index " + juce::String(resultIdx) + " - " + juce::String(desc.numInputChannels) + "in/" + juce::String(desc.numOutputChannels) + "out");
    if (auditOrder.isNotEmpty())
        Log::audit("VST", auditOrder);
    if (onChainChanged) onChainChanged();

    return resultIdx;
}

// ─── Built-in Processor Support ─────────────────────────────────
//
// Auto uses the native processors. The two bundled VST3s use the original
// plug-in factories and editors, with stable preset IDs like the native ones.

namespace {
constexpr std::pair<PluginSlot::Type, const char*> builtinIds[] = {
    {PluginSlot::Type::BuiltinFilter, "builtin_filter"},
    {PluginSlot::Type::BuiltinNoiseRemoval, "builtin_noise_removal"},
    {PluginSlot::Type::BuiltinAutoGain, "builtin_auto_gain"},
    {PluginSlot::Type::BuiltinNoiseRemovalDSP, "builtin_noise_removal_dsp"},
    {PluginSlot::Type::BuiltinLiveTrackRNNoise, "builtin_livetrack_rnnoise"},
    {PluginSlot::Type::AutoLiveTrackRNNoise, "auto_livetrack_rnnoise"},
    {PluginSlot::Type::BuiltinDpwim, "builtin_dpwim"},
};
}

const char* PluginSlot::typeId(Type type) noexcept
{
    for (const auto& item : builtinIds)
        if (item.first == type) return item.second;
    return "vst";
}

PluginSlot::Type PluginSlot::typeFromId(const juce::String& id) noexcept
{
    for (const auto& item : builtinIds)
        if (id == item.second) return item.first;
    return Type::VST;
}

std::unique_ptr<juce::AudioPluginInstance> VSTChain::loadBundledPlugin(
    PluginSlot::Type type, juce::PluginDescription& desc, juce::String& error)
{
    try {
        const auto resolved = bundled::resolve(type, desc);
        if (resolved.failed()) {
            error = resolved.getErrorMessage();
            return {};
        }
        return loadPlugin(desc, error);
    } catch (...) {
        error = "Could not open the bundled VST3.";
        return {};
    }
}

ActionResult VSTChain::addBuiltinProcessor(PluginSlot::Type type, int insertIndex)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    if (type == PluginSlot::Type::VST)
        return ActionResult::fail("Use addPlugin() for VST plugins");

    // Prevent adding while async chain replacement is in progress
    if (asyncLoading_.load())
        return ActionResult::fail("Chain loading in progress");

    // Create the processor
    std::unique_ptr<juce::AudioProcessor> processor;
    juce::String name;

    switch (type) {
        case PluginSlot::Type::BuiltinFilter:
            processor = std::make_unique<BuiltinFilter>();
            name = "Filter";
            break;
        case PluginSlot::Type::BuiltinNoiseRemoval:
            processor = std::make_unique<BuiltinNoiseRemoval>();
            name = "Noise Removal";
            break;
        case PluginSlot::Type::AutoLiveTrackRNNoise:
            processor = createAutoLiveTrack();
            name = processor->getName();
            break;
        case PluginSlot::Type::BuiltinLiveTrackRNNoise:
        case PluginSlot::Type::BuiltinDpwim: {
            juce::PluginDescription desc;
            juce::String error;
            processor = loadBundledPlugin(type, desc, error);
            if (!processor) return ActionResult::fail(error);
            name = bundled::name(type);
            break;
        }
        case PluginSlot::Type::BuiltinNoiseRemovalDSP: {
            // A fresh Add starts working immediately. Preset restoration still
            // uses its stored mode, including legacy Learn selections.
            auto dsp = std::make_unique<BuiltinNoiseRemovalDSP>();
            dsp->setMode(BuiltinNoiseRemovalDSP::Mode::Realtime);
            processor = std::move(dsp);
            name = "NoiseRemover (DSP)";
            break;
        }
        case PluginSlot::Type::BuiltinAutoGain:
            processor = std::make_unique<BuiltinAutoGain>();
            name = "Auto Gain";
            break;
        default:
            return ActionResult::fail("Invalid built-in processor type");
    }

    // IMPORTANT: setPlayConfigDetails(2, 2, ...) must be called BEFORE addNode().
    // AudioProcessorGraph::addNode() reads the processor's channel configuration
    // to set up internal routing. Without this call, the processor reports 0 channels
    // and the graph won't create audio connections to/from it.
    // The (2, 2) means stereo in, stereo out -- matching the host's bus layout.
    int resultIdx;
    juce::String auditOrder;
    const juce::ScopedLock controlLock(graphControlLock_);
    processor->setPlayConfigDetails(2, 2, currentSampleRate_, currentBlockSize_);
    processor->prepareToPlay(currentSampleRate_, currentBlockSize_);
    if (type == PluginSlot::Type::AutoLiveTrackRNNoise && !autoLiveTrackReady(*processor))
        return ActionResult::fail("Cannot prepare the LiveTrack RNNoise V1 engine.");
    {
        const ScopedProcessingSuspension suspension(*this);

        // Add to graph (mirrors addPlugin flow: addNode → create slot → rebuildGraph).
        //
        // IMPORTANT: Save raw pointer BEFORE std::move transfers ownership to the graph.
        // After addNode(std::move(processor)), the unique_ptr is empty and we can no
        // longer access the processor through it. The raw pointer remains valid because
        // the graph keeps the processor alive as part of its Node.
        auto* rawPtr = processor.get();
        auto node = graph_->addNode(std::move(processor));
        if (!node)
            return ActionResult::fail("Failed to add built-in processor to graph");

        // Create plugin slot
        PluginSlot slot;
        slot.name = name;
        slot.type = type;
        slot.nodeId = node->nodeID;
        slot.instance = nullptr;
        slot.builtinProcessor = rawPtr;

        {
            const juce::ScopedLock sl(chainLock_);

            // Insert at the requested position, or append
            if (insertIndex >= 0 && insertIndex <= static_cast<int>(chain_.size())) {
                chain_.insert(chain_.begin() + insertIndex, slot);
                resultIdx = insertIndex;
            } else {
                chain_.push_back(slot);
                resultIdx = static_cast<int>(chain_.size()) - 1;
            }
            addProcessorListener(chain_[static_cast<size_t>(resultIdx)].getProcessor());

            // Keep metadata and graph connections in the same control transaction.
            // RT does not read chain_; the outer suspension already excludes
            // rendering while nodes and connections are changed.
            rebuildGraph();

            if (Log::isAuditMode())
                auditOrder = buildChainOrderStr(chain_);
        }
    }

    juce::Logger::writeToLog("[VST] Built-in loaded: \"" + name + "\" at index " + juce::String(resultIdx));
    if (auditOrder.isNotEmpty())
        Log::audit("VST", auditOrder);
    if (onChainChanged) onChainChanged();

    return ActionResult::ok();
}

namespace {
PluginSlot::Type autoDenoiser()
{
    return PluginSlot::Type::AutoLiveTrackRNNoise;
}
}

ActionResult VSTChain::replaceWithAutoProcessors()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    using Type = PluginSlot::Type;
    std::vector<PluginLoadRequest> defaults(3);
    defaults[0].builtinType = Type::BuiltinFilter;
    defaults[0].name = "Filter";
    defaults[1].builtinType = autoDenoiser();
    defaults[1].name = "LiveTrack RNNoise";
    defaults[2].builtinType = Type::BuiltinAutoGain;
    defaults[2].name = "Auto Gain";
    RecoveryPlan recovery;
    if (replaceChainSync(std::move(defaults), &recovery))
        return ActionResult::ok();
    return ActionResult::fail(recovery.problems.isEmpty()
        ? juce::String("Could not prepare Auto processors.") : recovery.problems[0]);
}

ActionResult VSTChain::addAutoProcessors()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    // The action fallback augments a live chain. Avoid stacking denoisers.
    bool hasFilter = false, hasNR = false, hasAGC = false;
    {
        const juce::ScopedLock sl(chainLock_);
        for (const auto& slot : chain_) {
            if (slot.type == PluginSlot::Type::BuiltinFilter)      hasFilter = true;
            if (slot.type == PluginSlot::Type::BuiltinNoiseRemoval
                || slot.type == PluginSlot::Type::AutoLiveTrackRNNoise
                || slot.type == PluginSlot::Type::BuiltinLiveTrackRNNoise) hasNR = true;
            if (slot.type == PluginSlot::Type::BuiltinAutoGain)     hasAGC = true;
        }
    }

    // Prepare the denoiser first so a failed load adds nothing.
    int insertPos = 0;
    if (!hasNR) {
        auto r = addBuiltinProcessor(autoDenoiser(), 0);
        if (!r) return r;
        ++insertPos;
    }
    if (!hasFilter) {
        auto r = addBuiltinProcessor(PluginSlot::Type::BuiltinFilter, 0);
        if (!r) return r;
        ++insertPos;
    }
    if (!hasAGC) {
        auto r = addBuiltinProcessor(PluginSlot::Type::BuiltinAutoGain, insertPos);
        if (!r) return r;
    }

    return ActionResult::ok();
}

bool VSTChain::removePlugin(int index)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    // Close editor window BEFORE acquiring chainLock_ to avoid
    // GUI destruction under lock (plugin editors may trigger JUCE callbacks)
    closePluginEditor(index);

    juce::String logMsg;
    juce::String auditOrder;
    int newCount = 0;
    {
        const ScopedProcessingSuspension suspension(*this);
        const juce::ScopedLock sl(chainLock_);

        if (index < 0 || index >= static_cast<int>(chain_.size()))
            return false;

        // Erase editor window slot (already reset by closePluginEditor above)
        if (static_cast<size_t>(index) < editorWindows_.size()) {
            editorWindows_.erase(editorWindows_.begin() + index);
        }

        juce::String removedName = chain_[static_cast<size_t>(index)].name;
        int oldCount = static_cast<int>(chain_.size());
        auto& slot = chain_[static_cast<size_t>(index)];
        removeProcessorListener(slot.getProcessor());
        graph_->removeNode(slot.nodeId);
        chain_.erase(chain_.begin() + index);
        rebuildGraph();
        newCount = static_cast<int>(chain_.size());
        logMsg = "[VST] Removed: \"" + removedName + "\" at index " + juce::String(index) + " (" + juce::String(oldCount) + " -> " + juce::String(newCount) + " plugins)";
        if (Log::isAuditMode())
            auditOrder = buildChainOrderStr(chain_);
    }

    juce::Logger::writeToLog(logMsg);
    if (auditOrder.isNotEmpty())
        Log::audit("VST", auditOrder);
    // Notify outside of lock to avoid deadlock if listener acquires locks
    if (onChainChanged) onChainChanged();
    return true;
}

bool VSTChain::movePlugin(PluginIndex from, PluginIndex to)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    int fromIndex = from.value;
    int toIndex = to.value;

    juce::String logMsg;
    juce::String auditOrder;
    const juce::ScopedLock controlLock(graphControlLock_);
    {
        const juce::ScopedLock sl(chainLock_);

        if (fromIndex < 0 || fromIndex >= static_cast<int>(chain_.size()) ||
            toIndex < 0 || toIndex >= static_cast<int>(chain_.size()) ||
            fromIndex == toIndex)
            return false;

        auto slot = chain_[static_cast<size_t>(fromIndex)];
        juce::String movedName = slot.name;
        chain_.erase(chain_.begin() + fromIndex);
        chain_.insert(chain_.begin() + toIndex, slot);

        // Ensure editor windows vector is large enough, then move to match
        if (editorWindows_.size() < chain_.size())
            editorWindows_.resize(chain_.size());
        if (static_cast<size_t>(fromIndex) < editorWindows_.size()) {
            auto win = std::move(editorWindows_[static_cast<size_t>(fromIndex)]);
            editorWindows_.erase(editorWindows_.begin() + fromIndex);
            editorWindows_.insert(editorWindows_.begin() + toIndex, std::move(win));
        }

        rebuildGraph();
        logMsg = "[VST] Moved: \"" + movedName + "\" from index " + juce::String(fromIndex) + " to " + juce::String(toIndex);
        if (Log::isAuditMode())
            auditOrder = buildChainOrderStr(chain_);
    }

    juce::Logger::writeToLog(logMsg);
    if (auditOrder.isNotEmpty())
        Log::audit("VST", auditOrder);
    if (onChainChanged) onChainChanged();
    return true;
}

void VSTChain::togglePluginBypassed(int index)
{
    bool current;
    {
        const juce::ScopedLock sl(chainLock_);
        if (index < 0 || index >= static_cast<int>(chain_.size()))
            return;
        current = chain_[static_cast<size_t>(index)].bypassed;
    }
    setPluginBypassed(index, !current);
}

bool VSTChain::isPluginBypassed(int index) const
{
    const juce::ScopedLock sl(chainLock_);
    if (index < 0 || index >= static_cast<int>(chain_.size()))
        return false;
    return chain_[static_cast<size_t>(index)].bypassed;
}

void VSTChain::setPluginBypassed(int index, bool bypassed)
{
    juce::String logMsg;
    const juce::ScopedLock controlLock(graphControlLock_);
    {
        const juce::ScopedLock sl(chainLock_);

        if (index < 0 || index >= static_cast<int>(chain_.size()))
            return;

        // Skip if no change (avoids unnecessary saves and callbacks)
        if (chain_[static_cast<size_t>(index)].bypassed == bypassed)
            return;

        chain_[static_cast<size_t>(index)].bypassed = bypassed;
        logMsg = "[VST] Bypass: \"" + chain_[static_cast<size_t>(index)].name + "\" [" + juce::String(index) + "] = " + (bypassed ? "true" : "false");

        // Sync node + plugin bypass state. replaceChainWithPreloaded sets
        // node->setBypassed(true) for cached plugins (but does NOT call
        // setValueNotifyingHost — only the graph-level bypass is set).
        // Without clearing these here, un-bypassing leaves the plugin's internal
        // bypass active (e.g., Clear, RNNoise with getBypassParameter()).
        if (auto* node = graph_->getNodeForId(chain_[static_cast<size_t>(index)].nodeId)) {
            node->setBypassed(bypassed);
            if (auto* bp = node->getProcessor()->getBypassParameter())
                bp->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
        }

        // Rebuild graph connections: bypassed plugins are disconnected from the
        // signal chain (audio routes around them). This is more reliable than
        // JUCE's node->setBypassed() which doesn't work for plugins that have
        // their own bypass parameter (VST2 canDo("bypass"), VST3 bypass param).
        // No nodes are added/removed: retain the existing unsuspended connection
        // handoff. Abrupt bypass can still change the waveform or cut plug-in tails.
        rebuildGraph(/*suspend=*/false);
    }

    juce::Logger::writeToLog(logMsg);
    // Notify outside of lock scope (deadlock prevention, consistent with removePlugin/movePlugin)
    if (onChainChanged) onChainChanged();
}

int VSTChain::getPluginCount() const
{
    const juce::ScopedLock sl(chainLock_);
    return static_cast<int>(chain_.size());
}

std::vector<PluginLatencyInfo> VSTChain::getPluginLatencies() const
{
    const juce::ScopedLock controlLock(graphControlLock_);
    const juce::ScopedLock sl(chainLock_);
    std::vector<PluginLatencyInfo> result;
    result.reserve(chain_.size());

    // Get sample rate from graph if available
    double sr = graph_ ? graph_->getSampleRate() : 48000.0;

    for (const auto& slot : chain_) {
        PluginLatencyInfo info;
        if (auto* proc = slot.getProcessor()) {
            info.latencySamples = proc->getLatencySamples();
            if (sr > 0.0)
                info.latencyMs = static_cast<float>(info.latencySamples) / static_cast<float>(sr) * 1000.0f;
        }
        result.push_back(info);
    }
    return result;
}

std::vector<PluginStatusSnapshot> VSTChain::getPluginStatusSnapshot() const
{
    const juce::ScopedLock sl(chainLock_);
    std::vector<PluginStatusSnapshot> result;
    result.reserve(chain_.size());

    for (const auto& slot : chain_) {
        PluginStatusSnapshot snapshot;
        snapshot.name = slot.name;
        snapshot.bypassed = slot.bypassed;
        snapshot.builtin = slot.type != PluginSlot::Type::VST;
        if (auto* processor = slot.getProcessor()) {
            snapshot.loaded = true;
            snapshot.parameterCount = processor->getParameters().size();
            snapshot.latencySamples = processor->getLatencySamples();
            if (auto* noise = dynamic_cast<BuiltinNoiseRemoval*>(processor)) {
                snapshot.processingStatus = slot.bypassed ? juce::String("Bypassed") : noise->getStatusText();
                snapshot.processingActive = !slot.bypassed && noise->isActive();
            }
            if (auto* noise = dynamic_cast<BuiltinNoiseRemovalDSP*>(processor)) {
                snapshot.processingStatus = slot.bypassed ? juce::String("Bypassed") : noise->getStatusText();
                snapshot.processingActive = !slot.bypassed && noise->isActive();
            }
        }
        result.push_back(std::move(snapshot));
    }

    return result;
}

int VSTChain::getTotalChainPDC() const
{
    const juce::ScopedLock controlLock(graphControlLock_);
    const juce::ScopedLock sl(chainLock_);
    if (graph_ != nullptr)
        return graph_->getLatencySamples();
    return 0;
}

void VSTChain::audioProcessorChanged(
    juce::AudioProcessor*,
    const juce::AudioProcessorListener::ChangeDetails& details)
{
    if (details.latencyChanged)
        latencyRebuildPending_.store(true, std::memory_order_release);
}

bool VSTChain::refreshPendingPluginLatency()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    if (!latencyRebuildPending_.exchange(false, std::memory_order_acq_rel))
        return false;

    const juce::ScopedLock controlLock(graphControlLock_);
    const juce::ScopedLock chainLock(chainLock_);
    if (!prepared_.load(std::memory_order_acquire) || graph_ == nullptr)
        return false;

    // updateHostDisplay() defaults to latencyChanged=true, even when a plug-in
    // only changed unrelated host-visible state. Avoid repeatedly rebuilding
    // the render sequence unless the active serial path's reported PDC changed.
    if (getActiveReportedLatencySamplesLocked() == graph_->getLatencySamples())
        return false;

    graph_->rebuild();
    return true;
}

void VSTChain::addProcessorListener(juce::AudioProcessor* processor)
{
    if (processor != nullptr)
        processor->addListener(this);
}

void VSTChain::removeProcessorListener(juce::AudioProcessor* processor)
{
    if (processor != nullptr)
        processor->removeListener(this);
}

int VSTChain::getActiveReportedLatencySamplesLocked() const
{
    int totalSamples = 0;
    for (const auto& slot : chain_) {
        if (slot.bypassed)
            continue;
        if (const auto* processor = slot.getProcessor())
            totalSamples += processor->getLatencySamples();
    }
    return totalSamples;
}

const PluginSlot* VSTChain::getPluginSlot(int index) const
{
    const juce::ScopedLock sl(chainLock_);
    if (index < 0 || index >= static_cast<int>(chain_.size()))
        return nullptr;
    return &chain_[static_cast<size_t>(index)];
}

int VSTChain::getPluginParameterCount(int pluginIndex) const
{
    const juce::ScopedLock sl(chainLock_);
    if (pluginIndex < 0 || pluginIndex >= static_cast<int>(chain_.size()))
        return 0;
    auto* proc = chain_[static_cast<size_t>(pluginIndex)].getProcessor();
    if (!proc) return 0;
    return proc->getParameters().size();
}

juce::String VSTChain::getPluginParameterName(int pluginIndex, int paramIndex) const
{
    const juce::ScopedLock sl(chainLock_);
    if (pluginIndex < 0 || pluginIndex >= static_cast<int>(chain_.size()))
        return {};
    auto* proc = chain_[static_cast<size_t>(pluginIndex)].getProcessor();
    if (!proc) return {};
    auto& params = proc->getParameters();
    if (paramIndex < 0 || paramIndex >= params.size()) return {};
    return params[paramIndex]->getName(64);
}

void VSTChain::setPluginParameter(int pluginIndex, int paramIndex, float value)
{
    const juce::ScopedLock sl(chainLock_);
    if (pluginIndex < 0 || pluginIndex >= static_cast<int>(chain_.size()))
        return;
    auto* proc = chain_[static_cast<size_t>(pluginIndex)].getProcessor();
    if (!proc) return;
    auto& params = proc->getParameters();
    if (paramIndex < 0 || paramIndex >= params.size()) return;
    params[paramIndex]->setValue(value);
}

float VSTChain::getPluginParameter(int pluginIndex, int paramIndex) const
{
    const juce::ScopedLock sl(chainLock_);
    if (pluginIndex < 0 || pluginIndex >= static_cast<int>(chain_.size()))
        return 0.0f;
    auto* proc = chain_[static_cast<size_t>(pluginIndex)].getProcessor();
    if (!proc) return 0.0f;
    auto& params = proc->getParameters();
    if (paramIndex < 0 || paramIndex >= params.size()) return 0.0f;
    return params[paramIndex]->getValue();
}

float VSTChain::getPluginParameterDefault(int pluginIndex, int paramIndex) const
{
    const juce::ScopedLock sl(chainLock_);
    if (pluginIndex < 0 || pluginIndex >= static_cast<int>(chain_.size()))
        return 0.0f;
    auto* proc = chain_[static_cast<size_t>(pluginIndex)].getProcessor();
    if (!proc) return 0.0f;
    auto& params = proc->getParameters();
    if (paramIndex < 0 || paramIndex >= params.size()) return 0.0f;
    return params[paramIndex]->getDefaultValue();
}

void VSTChain::openPluginEditor(int index, juce::Component* /*parentComponent*/)
{
    juce::AudioProcessor* processorForEditor = nullptr;
    juce::String pluginName;
    juce::AudioProcessorGraph::NodeID capturedNodeId{};

    // First lock scope: validate index, check existing window, extract plugin data
    {
        const juce::ScopedLock sl(chainLock_);
        if (index < 0 || index >= static_cast<int>(chain_.size()))
            return;

        // Ensure the editor windows vector is large enough
        if (static_cast<size_t>(index) >= editorWindows_.size())
            editorWindows_.resize(static_cast<size_t>(index) + 1);

        // If window already exists, just show it
        if (editorWindows_[static_cast<size_t>(index)]) {
            editorWindows_[static_cast<size_t>(index)]->setVisible(true);
            editorWindows_[static_cast<size_t>(index)]->toFront(true);
            return;
        }

        auto& slot = chain_[static_cast<size_t>(index)];
        processorForEditor = slot.getProcessor();
        if (!processorForEditor) return;

        pluginName = slot.name;
        capturedNodeId = slot.nodeId;
    }
    // Lock released — safe to create GUI without risk of deadlock from plugin callbacks

    auto* editor = processorForEditor->createEditorIfNeeded();
    if (!editor) return;

    auto window = std::make_unique<PluginEditorWindow>(pluginName);
    // On X11 JUCE recreates the native window to change always-on-top.
    // Set all window flags before attaching a VST3's native child view.
    window->setResizable(false, false);
    window->setAlwaysOnTop(true);
    window->setContentOwned(editor, true);
    window->centreWithSize(editor->getWidth(), editor->getHeight());
    window->setVisible(true);
    juce::Logger::writeToLog("[VST] Editor opened: \"" + pluginName + "\" [" + juce::String(index) + "]");
    if (Log::isAuditMode())
        Log::audit("VST", "Editor params [" + juce::String(index) + "] \"" + pluginName + "\": " + dumpPluginParams(processorForEditor));
    auto aliveFlag = alive_;
    window->onClosed = [this, aliveFlag] {
        if (!aliveFlag->load()) return;
        if (onEditorClosed) onEditorClosed();
    };

    // Second lock scope: store the window in editorWindows_
    // Use capturedNodeId to re-find the correct position — index may have shifted
    // if removePlugin ran between the two lock scopes (TOCTOU prevention).
    {
        const juce::ScopedLock sl(chainLock_);
        int validIndex = -1;
        for (size_t i = 0; i < chain_.size(); ++i) {
            if (chain_[i].nodeId == capturedNodeId) {
                validIndex = static_cast<int>(i);
                break;
            }
        }
        if (validIndex >= 0) {
            if (editorWindows_.size() <= static_cast<size_t>(validIndex))
                editorWindows_.resize(static_cast<size_t>(validIndex) + 1);
            editorWindows_[static_cast<size_t>(validIndex)] = std::move(window);
        }
        // else: plugin was removed during editor creation — window destructs here
    }
}

void VSTChain::closePluginEditor(int index)
{
    juce::String auditMsg;
    {
        const juce::ScopedLock sl(chainLock_);
        if (index >= 0 && static_cast<size_t>(index) < editorWindows_.size()) {
            if (editorWindows_[static_cast<size_t>(index)]) {
                if (Log::isAuditMode() && index < static_cast<int>(chain_.size()))
                    auditMsg = "Editor closed [" + juce::String(index) + "] \"" + chain_[static_cast<size_t>(index)].name + "\"";
                editorWindows_[static_cast<size_t>(index)].reset();
            }
        }
    }
    if (auditMsg.isNotEmpty())
        Log::audit("VST", auditMsg);
}

// ─── rebuildGraph: 그래프 연결 재구성 ─────────────────────────
// suspend=true: 노드 추가/제거 시 (오디오 갭 발생 가능)
// suspend=false: 바이패스 연결 변경 시 (명시적 무음 gate 없음; 파형 연속성 보장 아님)
// 바이패스된 플러그인은 연결 그래프에서 건너뜀
// WARNING: getConnections() 복사 후 제거 루프 실행 (이터레이터 안전)
// ──────────────────────────────────────────────────────────────
void VSTChain::rebuildGraph(bool suspend)
{
    using UK = juce::AudioProcessorGraph::UpdateKind;

    // Structural mutations own suspension before touching nodes; this nested
    // scope cannot resume an outer state restore. Connection-only bypass uses
    // JUCE's render-sequence handoff and deliberately leaves admission unchanged.
    const ScopedProcessingSuspension suspension(*this, suspend);

    // Guard: I/O nodes must exist (created in prepareToPlay)
    if (inputNodeId_.uid == 0 || outputNodeId_.uid == 0) {
        return;
    }

    // Remove all existing connections (async — defer render sequence rebuild).
    // Copy first: removeConnection may modify the internal array, invalidating
    // the range-based for iterator. Explicit copy avoids undefined behavior.
    {
        auto conns = graph_->getConnections();
        for (const auto& conn : conns)
            graph_->removeConnection(conn, UK::async);
    }

    // Route the main program bus only. A mono output fans out at each stereo
    // boundary, so a later stereo effect receives both inputs and can still
    // generate stereo. Mono inputs retain the existing channel-0 selection;
    // connecting both source channels would sum dual-mono at twice the gain.
    const auto connectMainBuses = [&](juce::AudioProcessorGraph::NodeID source,
                                      int sourceChannels,
                                      juce::AudioProcessorGraph::NodeID destination,
                                      int destinationChannels) {
        if (sourceChannels <= 0)
            return;
        for (int channel = 0; channel < juce::jmin(2, destinationChannels); ++channel) {
            const int sourceChannel = sourceChannels == 1 ? 0 : channel;
            if (!graph_->addConnection({{source, sourceChannel}, {destination, channel}}, UK::async)) {
                juce::Logger::writeToLog(
                    "WRN [VST] Connection FAILED: node " + juce::String(source.uid)
                    + " ch" + juce::String(sourceChannel) + " -> node "
                    + juce::String(destination.uid) + " ch" + juce::String(channel));
            }
        }
    };

    // Build serial chain: Input -> Plugin[0] -> ... -> Plugin[N-1] -> Output
    // Bypassed plugins are skipped in the connection graph (audio routes around them).
    // This is more reliable than JUCE's node->setBypassed() which doesn't work for
    // VST2/VST3 plugins that report their own bypass parameter (getBypassParameter()).
    // Defer every connection edit and explicitly rebuild once at the end.
    auto prevNodeId = inputNodeId_;
    int prevOutputChannels = 2;
    for (size_t i = 0; i < chain_.size(); ++i) {
        auto& slot = chain_[i];
        if (slot.bypassed) continue;  // skip bypassed plugins in connection graph
        const auto* processor = slot.getProcessor();
        const int inputChannels = processor != nullptr ? processor->getMainBusNumInputChannels() : 0;
        connectMainBuses(prevNodeId, prevOutputChannels, slot.nodeId, inputChannels);
        prevNodeId = slot.nodeId;
        prevOutputChannels = processor != nullptr ? processor->getMainBusNumOutputChannels() : 0;
    }

    connectMainBuses(prevNodeId, prevOutputChannels, outputNodeId_, 2);
    // A missing channel (including a zero-output processor) must not prevent
    // the render sequence from committing the complete connection transaction.
    graph_->rebuild();
}

std::unique_ptr<juce::AudioPluginInstance> VSTChain::loadPlugin(
    const juce::PluginDescription& desc, juce::String& error)
{
    double sampleRate = 48000.0;
    int blockSize = 128;
    {
        const juce::ScopedLock controlLock(graphControlLock_);
        sampleRate = currentSampleRate_;
        blockSize = currentBlockSize_;
    }

    try {
        return formatManager_.createPluginInstance(
            desc, sampleRate, blockSize, error);
    }
    catch (const std::exception& e) {
        error = "Plugin threw exception: " + juce::String(e.what());
        return nullptr;
    }
    catch (...) {
        error = "Plugin crashed during initialization (unknown exception)";
        return nullptr;
    }
}

// ─── replaceChainAsync: Background Plugin Loading ───────────────────────
// Pattern: Keep-Old-Until-Ready
//   1. 현재 체인은 계속 오디오 처리 (끊김 없음)
//   2. BG 스레드에서 새 플러그인 로드 (DLL 로딩은 느림)
//   3. callAsync로 Message 스레드에서 그래프 교체 (alive_ 가드)
//   4. asyncGeneration_ 카운터로 오래된 로드 폐기 (새 요청이 이전 요청을 대체)
// WARNING: Windows에서 COM STA 초기화 필수 (VST3 플러그인 팩토리)
// WARNING: formatMgr 참조 캡처 — 호출자의 수명이 보장되어야 함
// ────────────────────────────────────────────────────────────────────────
bool VSTChain::replaceChainSync(std::vector<PluginLoadRequest> requests, RecoveryPlan* recovery)
{
    if (asyncLoading_.load() || loadWorkerActive_.load()) return false;
    std::vector<PreloadedPlugin> prepared;
    prepared.reserve(requests.size());
    for (auto& request : requests) {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        if (request.builtinType == PluginSlot::Type::VST || bundled::isBundled(request.builtinType)) {
            juce::String error;
            instance = bundled::isBundled(request.builtinType)
                ? loadBundledPlugin(request.builtinType, request.desc, error)
                : loadPlugin(request.desc, error);
            if (!instance) {
                juce::Logger::writeToLog("[PRESET] Could not load " + request.name + ": " + error);
                if (recovery) {
                    recovery->problems.add(request.name.substring(0, 120) + " - " + error.substring(0, 160));
                    // Previously prepared requests were moved. Retain their order and state.
                    for (auto& entry : prepared)
                        recovery->available.push_back(std::move(entry.request));
                    for (size_t i = prepared.size() + 1; i < requests.size(); ++i)
                        recovery->available.push_back(std::move(requests[i]));
                } else if (onPluginLoadFailed) {
                    onPluginLoadFailed(request.name, error);
                }
                return false;
            }
        }
        prepared.push_back({std::move(instance), std::move(request)});
    }
    return replaceChainWithPreloaded(std::move(prepared), nullptr, "synchronous graph rebuild");
}

void VSTChain::replaceChainAsync(std::vector<PluginLoadRequest> requests,
                                  std::function<void(bool)> onComplete,
                                  std::function<void()> preWork)
{
    juce::Logger::writeToLog("[VST] Async chain load started: "
        + juce::String(requests.size()) + " plugins");

    prepareChainAsync(
        std::move(requests),
        [this, onComplete = std::move(onComplete)](
            std::vector<PreloadedPlugin> prepared, bool ready) mutable {
            if (!ready) {
                juce::Logger::writeToLog(
                    "[VST] Async chain load aborted: preparation failed");
                if (onComplete)
                    onComplete(false);
                return;
            }

            const bool swapped =
                replaceChainWithPreloaded(std::move(prepared), nullptr, "background-prepared graph swap");
            juce::Logger::writeToLog(swapped
                ? "[VST] Async chain load complete"
                : "[VST] Async chain load aborted: staged swap failed");
            if (onComplete)
                onComplete(swapped);
        },
        std::move(preWork));
}

bool VSTChain::isAsyncGenerationCurrent(uint32_t generation) const noexcept
{
    return asyncGeneration_.load(std::memory_order_acquire) == generation;
}

void VSTChain::cancelPendingAsyncLoad()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    // Do not join here: reset/clear must not block the message thread on a slow
    // third-party constructor. The worker owns its result until its queued
    // callback observes the new generation and discards it.
    asyncGeneration_.fetch_add(1, std::memory_order_acq_rel);
    asyncLoading_.store(false, std::memory_order_release);
}

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
void VSTChain::waitForAsyncWorkerForTest()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (loadThread_ && loadThread_->joinable())
        loadThread_->join();
}
#endif

void VSTChain::prepareChainAsync(
    std::vector<PluginLoadRequest> requests,
    std::function<void(std::vector<PreloadedPlugin>, bool)> onPrepared,
    std::function<void()> preWork)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    std::unique_ptr<std::thread> previousLoadThread;
    if (loadThread_ && loadThread_->joinable())
        previousLoadThread = std::move(loadThread_);
    else
        loadThread_.reset();

    asyncLoading_.store(true, std::memory_order_release);
    loadWorkerActive_.fetch_add(1, std::memory_order_acq_rel);
    const uint32_t generation = asyncGeneration_.fetch_add(1, std::memory_order_acq_rel) + 1;

    double sr = 48000.0;
    int bs = 128;
    {
        const juce::ScopedLock controlLock(graphControlLock_);
        sr = currentSampleRate_;
        bs = currentBlockSize_;
    }

    struct PrepareResult {
        std::vector<PreloadedPlugin> entries;
        std::vector<std::pair<juce::String, juce::String>> failures;
        size_t expectedCount = 0;
    };

    auto result = std::make_shared<PrepareResult>();
    result->expectedCount = requests.size();
    result->entries.reserve(requests.size());
    auto aliveFlag = alive_;

    loadThread_ = std::make_unique<std::thread>(
        [this, requests = std::move(requests), onPrepared = std::move(onPrepared),
         preWork = std::move(preWork), previousLoadThread = std::move(previousLoadThread),
         sr, bs, result, aliveFlag, generation]() mutable
    {
        if (previousLoadThread && previousLoadThread->joinable())
            previousLoadThread->join();

        if (!aliveFlag->load(std::memory_order_acquire) || !isAsyncGenerationCurrent(generation)) {
            loadWorkerActive_.fetch_sub(1, std::memory_order_acq_rel);
            return;
        }

#if JUCE_WINDOWS
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        struct ComScope { ~ComScope() { CoUninitialize(); } } comGuard;
#endif

        try {
            if (preWork)
                preWork();

            for (auto& request : requests) {
                if (request.builtinType != PluginSlot::Type::VST) {
                    result->entries.push_back({nullptr, std::move(request)});
                    continue;
                }

                if (request.pendingDescription) {
                   #if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
                    const auto scanner = presetScannerForTest;
                   #else
                    const auto scanner = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
                   #endif
                    // The destructor marks the chain dead before joining this
                    // worker. Reap its scanner immediately on shutdown as well.
                    const auto cancelled = [&] {
                        return !aliveFlag->load(std::memory_order_acquire) || !isAsyncGenerationCurrent(generation);
                    };
                    const auto probe = plugin_scan::probePresetFile(
                        scanner, request.path, request.name, request.desc, cancelled);
                    if (cancelled()) break;
                    if (probe.failed()) {
                        result->failures.push_back({request.name, probe.getErrorMessage()});
                        continue;
                    }
                    *request.pendingDescription = request.desc;
                    request.name = request.desc.name;
                }

                juce::String error;
                auto instance = createPluginOnCorrectThread(
                    formatManager_, request.desc, sr, bs, error, aliveFlag);
                if (instance) {
                    result->entries.push_back({std::move(instance), std::move(request)});
                } else {
                    result->failures.push_back({request.name, error});
                }
            }
        }
        catch (const std::exception& error) {
            result->failures.push_back({
                "Chain preparation", "Exception: " + juce::String(error.what())});
        }
        catch (...) {
            result->failures.push_back({
                "Chain preparation", "Unknown exception"});
        }

        loadWorkerActive_.fetch_sub(1, std::memory_order_acq_rel);

        juce::MessageManager::callAsync(
            [this, result, onPrepared = std::move(onPrepared), aliveFlag, generation]() mutable
        {
            if (!aliveFlag->load(std::memory_order_acquire))
                return;
            if (!isAsyncGenerationCurrent(generation))
                return;

            // Keep VST3 discovery on the message thread and outside the
            // graph transaction. A failed bundle follows the same recovery
            // path as a missing external plug-in, leaving the live chain intact.
            for (auto it = result->entries.begin(); it != result->entries.end();) {
                auto& request = it->request;
                if (bundled::isBundled(request.builtinType)) {
                    juce::String error;
                    it->instance = loadBundledPlugin(request.builtinType, request.desc, error);
                    if (!it->instance) {
                        result->failures.push_back({bundled::name(request.builtinType), error});
                        it = result->entries.erase(it);
                        continue;
                    }
                }
                ++it;
            }
            if (!isAsyncGenerationCurrent(generation)) return;
            asyncLoading_.store(false, std::memory_order_release);
            const bool complete = result->failures.empty()
                && result->entries.size() == result->expectedCount;

            for (const auto& [name, error] : result->failures) {
                // Keep asynchronous loader failures in the log as well as the
                // transient notification. Never include serialized plug-in state.
                Log::warn("VST", "Plug-in preparation failed: "
                    + name.replaceCharacters("\r\n", "  ").substring(0, 120)
                    + " - " + error.replaceCharacters("\r\n", "  ").substring(0, 480)
                    + "; check the plug-in installation, format and architecture.");
                if (onPluginLoadFailed)
                    onPluginLoadFailed(name, error);
            }

            if (!complete && onPartialPreparation && !result->failures.empty()) {
                RecoveryPlan plan;
                for (const auto& [name, error] : result->failures) {
                    plan.problems.add(name.replaceCharacters("\r\n", "  ").substring(0, 120)
                        + " - " + (error.isEmpty() ? juce::String("initialisation failed")
                                                    : error.replaceCharacters("\r\n", "  ").substring(0, 160)));
                }
                // An unexpected exception may have stopped the loop before all
                // requests were tried. Never silently omit those untested entries.
                if (result->entries.size() + result->failures.size() == result->expectedCount)
                    for (auto& entry : result->entries)
                        plan.available.push_back(std::move(entry.request));
                onPartialPreparation(std::move(plan));
            }

            if (onPrepared) {
                if (complete)
                    onPrepared(std::move(result->entries), true);
                else
                    onPrepared({}, false);
            }
        });
    });
}

bool VSTChain::replaceChainWithPreloaded(std::vector<PreloadedPlugin> preloaded,
                                          std::function<void()> onComplete, const char* transition)
{
    auto startMs = juce::Time::getMillisecondCounter();

    // A direct cache swap must not wait on a third-party constructor from the
    // message thread. The caller can fall back to prepareChainAsync(), which
    // transfers that join to its background worker.
    if (loadThread_ && loadThread_->joinable()) {
        if (loadWorkerActive_.load(std::memory_order_acquire) > 0) {
            juce::Logger::writeToLog(
                "[VST] Staged swap deferred while an earlier loader is active");
            return false;
        }
        loadThread_->join();
    }

    // A replaced VST2 binary may instantiate even with the old ID. Query it
    // before suspending the live graph or applying state to the staged instances.
    for (const auto& entry : preloaded) {
        const auto& expected = entry.request.desc;
        if (!entry.instance || expected.pluginFormatName.isEmpty()) continue;
        try {
            const auto actual = entry.instance->getPluginDescription();
            const bool identified = expected.uniqueId != 0 || expected.deprecatedUid != 0;
            if (expected.pluginFormatName == actual.pluginFormatName
                && (identified ? preset_plugin::sameClass(expected, actual) : expected.name == actual.name))
                continue;
        } catch (...) {
            // A third-party processor may throw while reporting its description.
        }
        juce::Logger::writeToLog("ERR [VST] Loaded plugin class differs from preset: " + entry.request.name);
        return false;
    }

    // Invalidate any stale callAsync from previous replaceChainAsync
    asyncGeneration_.fetch_add(1);

    juce::String logMsg;
    juce::String auditChainOrder;
    juce::StringArray auditParams;
    bool swapOk = false;
    {
        const ScopedPresetGapMeasurement gap(*this, transition);
        const ScopedProcessingSuspension suspension(*this);
        const juce::ScopedLock sl(chainLock_);

        std::vector<PluginSlot> newChain;
        newChain.reserve(preloaded.size());
        std::vector<juce::AudioProcessorGraph::NodeID> stagedNodeIds;
        stagedNodeIds.reserve(preloaded.size());
        bool failed = false;

        // Add pre-loaded nodes (async — single rebuild at end)
        try {
            for (auto& entry : preloaded) {
                PluginSlot slot;
                slot.bypassed = entry.request.bypassed;

                if (entry.request.builtinType != PluginSlot::Type::VST) {
                    std::unique_ptr<juce::AudioProcessor> processor;
                    switch (entry.request.builtinType) {
                        case PluginSlot::Type::BuiltinFilter:
                            processor = std::make_unique<BuiltinFilter>();
                            slot.name = "Filter";
                            break;
                        case PluginSlot::Type::BuiltinNoiseRemoval:
                            processor = std::make_unique<BuiltinNoiseRemoval>();
                            slot.name = "Noise Removal";
                            break;
                        case PluginSlot::Type::AutoLiveTrackRNNoise:
                            processor = createAutoLiveTrack();
                            slot.name = processor->getName();
                            break;
                        case PluginSlot::Type::BuiltinLiveTrackRNNoise:
                        case PluginSlot::Type::BuiltinDpwim:
                            processor = std::move(entry.instance);
                            slot.name = bundled::name(entry.request.builtinType);
                            failed = processor == nullptr;
                            break;
                        case PluginSlot::Type::BuiltinNoiseRemovalDSP:
                            processor = std::make_unique<BuiltinNoiseRemovalDSP>();
                            slot.name = "NoiseRemover (DSP)";
                            break;
                        case PluginSlot::Type::BuiltinAutoGain:
                            processor = std::make_unique<BuiltinAutoGain>();
                            slot.name = "Auto Gain";
                            break;
                        default:
                            failed = true;
                            break;
                    }
                    if (failed)
                        break;

                    processor->setPlayConfigDetails(2, 2, currentSampleRate_, currentBlockSize_);
                    processor->prepareToPlay(currentSampleRate_, currentBlockSize_);
                    if (entry.request.builtinType == PluginSlot::Type::AutoLiveTrackRNNoise
                        && !autoLiveTrackReady(*processor)) {
                        juce::Logger::writeToLog("ERR [Auto] Cannot prepare LiveTrack RNNoise V1.");
                        failed = true;
                        break;
                    }
                    auto* rawProcessor = processor.get();
                    auto node = graph_->addNode(std::move(processor), {}, juce::AudioProcessorGraph::UpdateKind::async);
                    if (!node) {
                        juce::Logger::writeToLog("ERR [VST] Failed to stage built-in node: " + slot.name);
                        failed = true;
                        break;
                    }
                    stagedNodeIds.push_back(node->nodeID);

                    slot.type = entry.request.builtinType;
                    slot.nodeId = node->nodeID;
                    slot.builtinProcessor = rawProcessor;
                    if (slot.bypassed)
                        node->setBypassed(true);
                    if (entry.request.hasState)
                        rawProcessor->setStateInformation(entry.request.stateData.getData(),
                                                          static_cast<int>(entry.request.stateData.getSize()));
                    newChain.push_back(slot);
                    continue;
                }

                if (!entry.instance) {
                    juce::Logger::writeToLog("ERR [VST] Cached node missing instance: " + entry.request.name);
                    failed = true;
                    break;
                }

                auto node =
                    graph_->addNode(std::move(entry.instance), {}, juce::AudioProcessorGraph::UpdateKind::async);
                if (!node) {
                    juce::Logger::writeToLog("ERR [VST] Failed to add cached node to graph: " + entry.request.name);
                    failed = true;
                    break;
                }
                stagedNodeIds.push_back(node->nodeID);

                slot.name = entry.request.name;
                slot.path = entry.request.path;
                slot.desc = entry.request.desc;
                slot.nodeId = node->nodeID;
                slot.instance = dynamic_cast<juce::AudioPluginInstance*>(node->getProcessor());
                slot.bypassed = entry.request.bypassed;
                if (!slot.instance) {
                    juce::Logger::writeToLog("ERR [VST] Staged node is not an AudioPluginInstance: " +
                                             entry.request.name);
                    failed = true;
                    break;
                }

                if (slot.bypassed)
                    node->setBypassed(true);

                if (entry.request.hasState)
                    slot.instance->setStateInformation(entry.request.stateData.getData(),
                                                       static_cast<int>(entry.request.stateData.getSize()));

                newChain.push_back(slot);
            }
        } catch (const std::exception& error) {
            juce::Logger::writeToLog("ERR [VST] Staged chain construction threw: " + juce::String(error.what()));
            failed = true;
        } catch (...) {
            juce::Logger::writeToLog("ERR [VST] Staged chain construction threw an unknown exception");
            failed = true;
        }

        if (failed) {
            for (auto nodeId : stagedNodeIds)
                graph_->removeNode(nodeId, juce::AudioProcessorGraph::UpdateKind::async);
            asyncLoading_.store(false);
            juce::Logger::writeToLog("ERR [VST] Cached chain swap aborted; keeping existing chain");
            return false;
        }

        editorWindows_.clear();
        for (auto& slot : chain_) {
            removeProcessorListener(slot.getProcessor());
            graph_->removeNode(slot.nodeId,
                juce::AudioProcessorGraph::UpdateKind::async);
        }
        chain_ = std::move(newChain);
        for (auto& slot : chain_)
            addProcessorListener(slot.getProcessor());

        rebuildGraph();  // one rebuild, with the outer suspension still held
        auto elapsed = juce::Time::getMillisecondCounter() - startMs;
        logMsg = "INF [VST] Cached chain swap: " + juce::String(chain_.size())
            + " plugins (" + juce::String(elapsed) + "ms)";
        if (Log::isAuditMode()) {
            auditChainOrder = buildChainOrderStr(chain_);
            for (size_t i = 0; i < chain_.size(); ++i)
                auditParams.add("[" + juce::String(i) + "] " + chain_[i].name + ": " + dumpPluginParams(chain_[i].getProcessor()));
        }
        swapOk = true;
    }

    juce::Logger::writeToLog(logMsg);
    if (auditChainOrder.isNotEmpty()) {
        Log::audit("VST", auditChainOrder);
        for (auto& p : auditParams)
            Log::audit("VST", "  " + p);
    }
    asyncLoading_.store(false);

    if (onChainChanged) onChainChanged();
    if (onComplete) onComplete();
    return swapOk;
}

} // namespace directpipe
