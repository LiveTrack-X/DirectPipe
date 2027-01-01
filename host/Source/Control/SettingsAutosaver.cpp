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
 * @file SettingsAutosaver.cpp
 * @brief Dirty-flag auto-save implementation
 */

#include "SettingsAutosaver.h"
#include "StartupRecovery.h"
#include "../UI/PresetManager.h"
#include "../Util/AtomicFileIO.h"
#include "Log.h"

namespace directpipe {
namespace {
bool presetJSONDeclaresOutputMuted(const juce::String& json)
{
    auto parsed = juce::JSON::parse(json);
    if (auto* root = parsed.getDynamicObject())
        return root->hasProperty("outputMuted");
    return false;
}

// A damaged current file can still contain a newer mute than its valid backup.
// Never copy effects, device names or an unmute request out of the damaged file.
juce::String preserveLocalMutes(const juce::String& backup, const juce::File& primary)
{
    const auto local = juce::JSON::parse(primary.loadFileAsString());
    auto result = juce::JSON::parse(backup);
    auto* root = result.getDynamicObject();
    if (!root) return {};
    const bool unknown = !local.isObject() || !PresetManager::hasValidSafetyFlags(*local.getDynamicObject());
    for (const auto* key : { "inputMuted", "outputMuted" })
        if (unknown || static_cast<bool>(local[key])) root->setProperty(key, true);
    if (local["muted"].isBool() && static_cast<bool>(local["muted"]))
        root->setProperty("muted", true);
    if (unknown || (local.hasProperty("ipcEnabled") && !static_cast<bool>(local["ipcEnabled"])))
        root->setProperty("ipcEnabled", false);
    const auto& outputs = local["outputs"];
    if (unknown || (outputs.hasProperty("monitorEnabled") && !static_cast<bool>(outputs["monitorEnabled"])))
        if (auto* out = root->getProperty("outputs").getDynamicObject())
            out->setProperty("monitorEnabled", false);
    return juce::JSON::toString(result, true);
}

juce::Array<juce::var> channelMaskToIndexArray(
    const juce::BigInteger& mask)
{
    juce::Array<juce::var> result;
    for (int bit = mask.findNextSetBit(0);
         bit >= 0;
         bit = mask.findNextSetBit(bit + 1)) {
        result.add(bit);
    }
    return result;
}

juce::String exportNonPluginSettings(PresetManager& presetMgr,
                                     AudioEngine& engine)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    root->setProperty("sampleRate", engine.getDesiredSampleRate());
    root->setProperty("bufferSize", engine.getDesiredBufferSize());
    root->setProperty(
        "inputGain", static_cast<double>(engine.getInputGain()));
    root->setProperty("muted", engine.isMuted());
    root->setProperty("inputMuted", engine.isInputMuted());
    root->setProperty("deviceType", engine.getDesiredDeviceType());
    root->setProperty("inputDevice", engine.getDesiredInputDevice());
    root->setProperty("outputDevice", engine.getDesiredOutputDevice());
    root->setProperty("outputNone", engine.isOutputNone());

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    engine.getDeviceManager().getAudioDeviceSetup(setup);
    root->setProperty(
        "inputChannelMask", channelMaskToIndexArray(setup.inputChannels));
    root->setProperty(
        "outputChannelMask", channelMaskToIndexArray(setup.outputChannels));

    auto& router = engine.getOutputRouter();
    auto outputs = std::make_unique<juce::DynamicObject>();
    outputs->setProperty(
        "monitorVolume",
        static_cast<double>(
            router.getVolume(OutputRouter::Output::Monitor)));
    outputs->setProperty(
        "outputVolume",
        static_cast<double>(
            router.getVolume(OutputRouter::Output::Main)));
    outputs->setProperty(
        "monitorEnabled",
        router.isEnabled(OutputRouter::Output::Monitor));
    outputs->setProperty("monitorDevice", engine.getMonitorDeviceName());
    outputs->setProperty(
        "monitorBufferSize", engine.getMonitorBufferSize());
    root->setProperty("outputs", juce::var(outputs.release()));

    root->setProperty("channelMode", engine.getChannelMode());
    root->setProperty("monoInputEnabled", engine.isMonoInputEnabled());
    root->setProperty("ipcEnabled", engine.isIpcEnabled());
    root->setProperty(
        "outputMuted", engine.isOutputManuallyMuted());
    root->setProperty("auditMode", Log::isAuditMode());

    auto limiter = std::make_unique<juce::DynamicObject>();
    limiter->setProperty(
        "enabled", engine.getSafetyLimiter().isEnabled());
    limiter->setProperty(
        "ceiling_dB",
        static_cast<double>(
            engine.getSafetyLimiter().getCeilingdB()));
    limiter->setProperty(
        "headroom_enabled", engine.isSafetyHeadroomEnabled());
    limiter->setProperty(
        "headroom_dB",
        static_cast<double>(engine.getSafetyHeadroomdB()));
    root->setProperty(
        "safetyLimiter", juce::var(limiter.release()));

    if (presetMgr.onExportAppSettings)
        presetMgr.onExportAppSettings(*root);

    return juce::JSON::toString(juce::var(root.release()), true);
}

bool isValidNonPluginSettings(const juce::String& json)
{
    const auto parsed = juce::JSON::parse(json);
    auto* root = parsed.getDynamicObject();
    return root != nullptr
        && PresetManager::isPresetJSONStructurallyValid(json)
        && !root->hasProperty("plugins");
}

juce::String mergeNonPluginSettings(const juce::String& baseJSON,
                                    const juce::String& overlayJSON)
{
    auto merged = juce::JSON::parse(baseJSON);
    auto overlay = juce::JSON::parse(overlayJSON);
    auto* mergedRoot = merged.getDynamicObject();
    auto* overlayRoot = overlay.getDynamicObject();
    if (!mergedRoot || !overlayRoot || overlayRoot->hasProperty("plugins"))
        return {};

    const auto& properties = overlayRoot->getProperties();
    for (int i = 0; i < properties.size(); ++i) {
        const auto name = properties.getName(i);
        // Slot identity belongs to the preserved chain, even for old sidecars.
        if (name != juce::Identifier("plugins") && name != juce::Identifier("activeSlot"))
            mergedRoot->setProperty(name, properties.getValueAt(i));
    }
    return juce::JSON::toString(merged, true);
}

bool clearShutdownRecoveryFamily(const juce::File& recoveryFile)
{
    const juce::File files[] {
        recoveryFile,
        recoveryFile.getSiblingFile(
            recoveryFile.getFileName() + ".bak"),
        recoveryFile.withFileExtension(
            recoveryFile.getFileExtension() + ".backup"),
        recoveryFile.getSiblingFile(
            recoveryFile.getFileName() + ".tmp")
    };

    bool allDeleted = true;
    for (const auto& file : files) {
        if (file.existsAsFile() && !file.deleteFile()) {
            allDeleted = false;
            juce::Logger::writeToLog(
                "[PRESET] Could not remove shutdown recovery file: "
                + file.getFileName());
        }
    }
    return allDeleted;
}

juce::String loadShutdownRecoverySettings(
    const juce::File& recoveryFile)
{
    // Read-only until the complete settings and chain have committed.
    for (const auto* suffix : { "", ".bak", ".backup" }) {
        const auto file = recoveryFile.getSiblingFile(recoveryFile.getFileName() + suffix);
        if (!file.existsAsFile()) continue;
        const auto json = file.loadFileAsString();
        if (isValidNonPluginSettings(json)) return json;
        juce::Logger::writeToLog("[PRESET] Ignoring invalid shutdown recovery file " + file.getFileName());
    }
    return {};
}
} // namespace

SettingsAutosaver::SettingsAutosaver(PresetManager& presetMgr, AudioEngine& engine,
                                     std::atomic<bool>& loadingSlot,
                                     std::atomic<bool>& partialLoad)
    : presetMgr_(presetMgr),
      engine_(engine),
      loadingSlot_(loadingSlot),
      partialLoad_(partialLoad)
{
}

SettingsAutosaver::~SettingsAutosaver()
{
    alive_->store(false);
}

juce::File SettingsAutosaver::getShutdownRecoveryFile()
{
    const auto settingsFile = PresetManager::getAutoSaveFile();
    return settingsFile.getSiblingFile(
        "settings.shutdown-recovery.json");
}

bool SettingsAutosaver::deleteShutdownRecoveryFiles()
{
    const auto file = getShutdownRecoveryFile();
    const bool cleared = clearShutdownRecoveryFamily(file);
    const auto marker = file.getSiblingFile("settings.restored.sha256");
    const bool markerCleared = !marker.existsAsFile() || marker.deleteFile();
    return clearShutdownRecoveryFamily(file.getSiblingFile("settings.last-good.dppreset")) && markerCleared && cleared;
}

void SettingsAutosaver::markDirty()
{
    dirty_ = true;
    cooldown_ = 30;  // reset debounce: save after ~1 second of inactivity
    if (waitingForCompletePluginChain_)
        missingChainRetryTicks_ = kMissingChainInitialRetryTicks;
}

void SettingsAutosaver::tick()
{
    if (presetMgr_.isStartupProtected() || !dirty_ || cooldown_ <= 0) return;

    // Once a later load completes, do not leave pending settings behind the
    // longer missing-chain backoff.
    if (waitingForCompletePluginChain_ && !partialLoad_.load()) {
        waitingForCompletePluginChain_ = false;
        missingCompletePluginChainLogged_ = false;
        missingChainRetryTicks_ = kMissingChainInitialRetryTicks;
        cooldown_ = 1;
    }

    if (--cooldown_ == 0) {
        // A stopped, unprepared graph can remain idle indefinitely when no
        // device is available. Persist controls without replacing the last
        // complete plug-in chain, but retain dirty state for a later full save.
        auto* currentDevice = engine_.getDeviceManager().getCurrentAudioDevice();
        const bool audioPlaying = engine_.isRunning()
            && currentDevice != nullptr && currentDevice->isPlaying();
        if (!audioPlaying && !loadingSlot_.load()
            && !engine_.getVSTChain().isLoading()
            && !engine_.getVSTChain().isStable()) {
            const bool saved = persistNonPluginSettings("Idle audio");
            cooldown_ = saved ? kMissingChainInitialRetryTicks : 10;
            deferCount_ = 0;
            return;
        }

        // Defer save if chain is in transitional state (async loading or not yet prepared)
        if (loadingSlot_.load() || !engine_.getVSTChain().isStable()) {
            if (++deferCount_ >= kMaxDeferCount) {
                // The chain is still transitional, so forcing saveNow() would
                // immediately be rejected by the same stability guard. Keep
                // the dirty flag pending until a later stable tick instead of
                // silently discarding the user's changes.
                juce::Logger::writeToLog("[PRESET] Autosave still deferred after "
                    + juce::String(kMaxDeferCount) + " attempts; keeping changes pending");
                deferCount_ = 0;
                cooldown_ = 10;
            } else {
                cooldown_ = 10;  // retry in ~300ms
            }
        } else {
            deferCount_ = 0;
            if (saveNow()) {
                dirty_ = false;
            } else if (lastSaveDeferredForMissingChain_) {
                // Keep probing so a recovered primary/backup chain is picked
                // up without another UI edit, but back off to a bounded 30s.
                cooldown_ = missingChainRetryTicks_;
                missingChainRetryTicks_ = juce::jmin(
                    missingChainRetryTicks_ * 2,
                    kMissingChainMaxRetryTicks);
            } else {
                // A transient filesystem failure must not acknowledge the
                // pending change. Retry without requiring another UI edit.
                cooldown_ = 10;
                juce::Logger::writeToLog(
                    "[PRESET] Autosave failed; keeping changes pending");
            }
        }
    }
}

bool SettingsAutosaver::saveNow()
{
    if (presetMgr_.isStartupProtected()) return true;
    // A recovery preview has no destination slot or startup preset.
    if (presetMgr_.isTemporaryChain()) return true;
    lastSaveDeferredForMissingChain_ = false;

    // Skip saving during an async chain transition or before the graph is
    // prepared. A completed partial load is handled separately below.
    if (loadingSlot_.load() || !engine_.getVSTChain().isStable())
        return false;

    auto file = PresetManager::getAutoSaveFile();
    if (partialLoad_.load()) {
        const auto preservedJSON =
            PresetManager::loadPresetJSONWithBackupFallback(file, true);
        auto preserved = juce::JSON::parse(preservedJSON);
        auto current = juce::JSON::parse(presetMgr_.exportToJSON(true));
        auto* preservedRoot = preserved.getDynamicObject();
        auto* currentRoot = current.getDynamicObject();
        auto* preservedPlugins = preservedRoot
            ? preservedRoot->getProperty("plugins").getArray()
            : nullptr;
        if (!preservedRoot || !preservedPlugins) {
            waitingForCompletePluginChain_ = true;
            lastSaveDeferredForMissingChain_ = true;
            if (!missingCompletePluginChainLogged_) {
                juce::Logger::writeToLog(
                    "[PRESET] Partial-load settings save deferred: complete persisted plugin chain unavailable");
                missingCompletePluginChainLogged_ = true;
            }
            return false;
        }

        waitingForCompletePluginChain_ = false;
        missingCompletePluginChainLogged_ = false;
        missingChainRetryTicks_ = kMissingChainInitialRetryTicks;
        if (!currentRoot) {
            juce::Logger::writeToLog(
                "[PRESET] Partial-load settings save failed: current settings export is invalid");
            return false;
        }

        currentRoot->setProperty("plugins", preservedRoot->getProperty("plugins"));
        currentRoot->setProperty("activeSlot", preserved.getProperty("activeSlot", -1));
        const bool settingsSaved =
            atomicWriteFile(file, juce::JSON::toString(current));
        if (!settingsSaved) {
            juce::Logger::writeToLog(
                "[PRESET] Partial-load settings save failed; preserved plugin chain remains authoritative");
        } else {
            clearShutdownRecoveryFamily(getShutdownRecoveryFile());
        }
        return settingsSaved;
    }

    waitingForCompletePluginChain_ = false;
    missingCompletePluginChainLogged_ = false;
    missingChainRetryTicks_ = kMissingChainInitialRetryTicks;

    // Save current slot's chain state (captures plugin internal state)
    int currentSlot = presetMgr_.getActiveSlot();
    bool slotSaved = true;
    if (currentSlot >= 0)
        slotSaved = presetMgr_.saveSlot(currentSlot);

    const bool settingsSaved = presetMgr_.savePreset(file);
    if (settingsSaved)
        clearShutdownRecoveryFamily(getShutdownRecoveryFile());
    return slotSaved && settingsSaved;
}

bool SettingsAutosaver::flushForShutdown()
{
    // A slot completion or in-flight retry must not even rotate the original sidecar.
    if (presetMgr_.isStartupProtected()) return true;
    // An async import already applied its device settings, but its chain may
    // still be the previous graph. Preserve the last committed snapshot.
    if (engine_.isRestoringSettings()) {
        // Only persist local requests for more silence. Never copy a staged
        // slot, device, gain or graph into the last committed snapshot.
        const bool panic = engine_.isMuted();
        const bool inputMute = engine_.isInputMuted();
        if (!panic && !inputMute) return true;
        const auto file = getShutdownRecoveryFile();
        auto overlay = juce::JSON::parse(loadShutdownRecoverySettings(file));
        if (!overlay.isObject()) {
            overlay = juce::var(new juce::DynamicObject());
            overlay.getDynamicObject()->setProperty("version", 4);
        }
        auto& values = *overlay.getDynamicObject();
        if (panic) values.setProperty("muted", true);
        if (inputMute) values.setProperty("inputMuted", true);
        return atomicWriteFile(file, juce::JSON::toString(overlay, true));
    }
    if (saveNow()) {
        dirty_ = false;
        return true;
    }

    const bool saved = persistNonPluginSettings("Shutdown");
    if (saved)
        dirty_ = false;
    return saved;
}

bool SettingsAutosaver::persistNonPluginSettings(const juce::String& context)
{
    if (presetMgr_.isTemporaryChain() || presetMgr_.isStartupProtected()) return true;
    const auto nonPluginJSON =
        exportNonPluginSettings(presetMgr_, engine_);
    if (!isValidNonPluginSettings(nonPluginJSON)) {
        juce::Logger::writeToLog(
            "[PRESET] " + context + " settings flush failed: current non-plugin settings are invalid");
        return false;
    }

    const auto settingsFile = PresetManager::getAutoSaveFile();
    const auto completePresetJSON =
        PresetManager::loadPresetJSONWithBackupFallback(
            settingsFile, true);
    if (completePresetJSON.isNotEmpty()) {
        const auto merged = mergeNonPluginSettings(
            completePresetJSON, nonPluginJSON);
        if (merged.isNotEmpty()
            && atomicWriteFile(settingsFile, merged)) {
            clearShutdownRecoveryFamily(
                getShutdownRecoveryFile());
            juce::Logger::writeToLog(
                "[PRESET] " + context + " settings merged with preserved complete plugin chain");
            return true;
        }

        juce::Logger::writeToLog(
            "[PRESET] " + context + " merge could not update the full preset; falling back to recovery sidecar");
    }

    const auto recoveryFile = getShutdownRecoveryFile();
    if (!atomicWriteFile(recoveryFile, nonPluginJSON)) {
        juce::Logger::writeToLog(
            "[PRESET] " + context + " settings flush failed: recovery sidecar could not be written");
        return false;
    }

    juce::Logger::writeToLog(
        "[PRESET] " + context + " settings saved to recovery sidecar; plugin chain files were left unchanged");
    return true;
}

SettingsAutosaver::StartupState SettingsAutosaver::startupState(bool isolatedRecovery) const
{
    const auto& chain = engine_.getVSTChain();
    if (presetMgr_.isStartupProtected() || loadingSlot_.load() || partialLoad_.load() || chain.isLoading())
        return StartupState::incomplete;

    if (isolatedRecovery) {
        if (!engine_.isOutputManuallyMuted() || engine_.isIpcEnabled() || engine_.isMonitorEnabled()
            || presetMgr_.isTemporaryChain() || presetMgr_.getActiveSlot() != -1 || chain.getPluginCount() != 0)
            return StartupState::incomplete;
        if (!chain.isStable() && engine_.getDeviceManager().getCurrentAudioDevice() == nullptr)
            return StartupState::recoveryOffline;
    }
    return chain.isStable() ? StartupState::ready : StartupState::incomplete;
}

void SettingsAutosaver::protectStartupOutputs()
{
    presetMgr_.setActiveSlot(-1);
    engine_.setInputMuted(true);
    engine_.setOutputMuted(true);
    engine_.getOutputRouter().setEnabled(OutputRouter::Output::Monitor, false);
    engine_.setMonitorEnabled(false);
    engine_.setIpcEnabled(false);
}

juce::Result SettingsAutosaver::saveRecoveryCopy()
{
    if (!presetMgr_.isStartupProtected())
        return juce::Result::fail("Startup recovery is no longer active.");
    return StartupRecovery::copyOriginals(recoveryCopy_);
}

ActionResult SettingsAutosaver::loadUserPresetAsync(const juce::File& file, std::function<void()> onStarted,
                                                     std::function<void(bool)> onComplete, bool skipInvalidMicHold)
{
    if (loadingSlot_.exchange(true))
        return ActionResult::fail("Another preset load is already in progress.");
    const auto reject = [this](const juce::String& message) {
        loadingSlot_ = false;
        return ActionResult::fail(message);
    };
    const bool retry = presetMgr_.isStartupProtected();
    if (skipInvalidMicHold && (!retry || file != PresetManager::getAutoSaveFile()))
        return reject("Only the original startup file can be opened without microphone level hold.");
    if (presetMgr_.isTemporaryChain() && !retry)
        return reject("Save the temporary chain separately if needed, then select a working slot.");
    if ((partialLoad_.load() && !retry) || !engine_.getVSTChain().isStable())
        return reject("Wait for the audio device and plug-in chain to be ready, then retry.");

    // Read once and never repair the sender's file. A regular preset is a
    // preview, not authority to attach autosave to another user's slot.
    auto json = retry ? file.loadFileAsString()
                      : PresetManager::loadPresetJSONWithBackupFallback(
                            file, true, PresetManager::BackupPolicy::readOnly);
    if (skipInvalidMicHold) json = StartupRecovery::withoutInvalidMicHold(json);
    auto candidate = juce::JSON::parse(json);
    auto* root = candidate.getDynamicObject();
    if (!root || !(retry ? StartupRecovery::isCompleteSetup(json)
                         : PresetManager::isChainJSONStructurallyValid(json)))
        return reject(retry ? "Select a complete preset with devices and effects. Autosave is still paused."
                            : "Select a valid preset with a plug-in chain.");
    root->setProperty("activeSlot", -1);
    std::function<bool()> beforeCommit;
    if (retry) {
        if (const auto copy = saveRecoveryCopy(); copy.failed())
            return reject(copy.getErrorMessage() + " Autosave is still paused.");
        root->setProperty("inputMuted", true);
        root->setProperty("outputMuted", true);
        root->setProperty("ipcEnabled", false);
        if (auto* outputs = root->getProperty("outputs").getDynamicObject())
            outputs->setProperty("monitorEnabled", false);
        retryMute_.emplace(engine_);
        // Loading effects successfully on a fallback device is not a complete restore.
        beforeCommit = [this, candidate] {
            const auto setup = engine_.getDeviceManager().getAudioDeviceSetup();
            const auto type = candidate["deviceType"].toString();
            const auto in = candidate["inputDevice"].toString();
            const auto out = candidate["outputDevice"].toString();
            const bool noOutput = static_cast<bool>(candidate["outputNone"]) || out == "None";
            auto* device = engine_.getDeviceManager().getCurrentAudioDevice();
            if ((type.isNotEmpty() && type != engine_.getCurrentDeviceType())
                || (in.isNotEmpty() && in != setup.inputDeviceName)
                || (!noOutput && out.isNotEmpty() && out != setup.outputDeviceName)
                || ((in.isNotEmpty() || (!noOutput && out.isNotEmpty())) && !device)) {
                juce::Logger::writeToLog("[PRESET] Recovery stopped. Saved audio devices are unavailable.");
                return false;
            }
            if (in.isNotEmpty() && static_cast<bool>(candidate["monoInputEnabled"])) {
                const auto active = device->getActiveInputChannels();
                const int requested = static_cast<int>(candidate["inputChannelMask"][0]);
                if (!engine_.isMonoInputEnabled() || active.countNumberOfSetBits() != 1 || !active[requested]) {
                    juce::Logger::writeToLog("[PRESET] Recovery stopped. The selected mono input is unavailable.");
                    return false;
                }
            }
            return true;
        };
    }

    if (onStarted) onStarted();
    auto finish = [this, alive = alive_, retry, onComplete = std::move(onComplete)](bool loaded) {
        if (!alive->load()) return;
        if (retry) {
            protectStartupOutputs();
            presetMgr_.startupProtected_ = !loaded;
            retryMute_.reset();
        }
        if (onRestorePanicMute) onRestorePanicMute();
        partialLoad_ = !loaded && retry;
        loadingSlot_ = false;
        if (loaded) markDirty();
        if (onComplete) onComplete(loaded);
    };
    presetMgr_.importFromJSONTransactionalAsync(
        juce::JSON::toString(candidate), std::move(beforeCommit), nullptr, std::move(finish));
    return ActionResult::ok();
}

void SettingsAutosaver::loadFromFile()
{
    const AudioEngine::ScopedSettingsMute silence(engine_);
    if (!engine_.isOutputNone())
        engine_.setOutputMuted(true);

    auto file = PresetManager::getAutoSaveFile();
    // Resolve the whole atomic-write family before deciding that settings are
    // absent. A crash can legitimately leave only settings.dppreset.bak, and
    // a locked/corrupt primary must not hide explicit safety fields in backup.
    juce::File source;
    auto recoveredPresetJSON = PresetManager::loadPresetJSONWithBackupFallback(
        file, true, PresetManager::BackupPolicy::readOnly, &source);
    const bool complete = recoveredPresetJSON.isNotEmpty();
    const bool fromBackup = complete && source != file;
    if (recoveredPresetJSON.isEmpty()) {
        // Some old device-only startup files predate both slot and output
        // mute persistence. Never prefer them over a complete chain copy.
        const auto legacy = PresetManager::loadPresetJSONWithBackupFallback(
            file, false, PresetManager::BackupPolicy::readOnly);
        const auto parsed = juce::JSON::parse(legacy);
        if (parsed.hasProperty("deviceType") && parsed.hasProperty("sampleRate")
            && parsed.hasProperty("bufferSize") && !parsed.hasProperty("activeSlot")
            && !parsed.hasProperty("outputMuted") && !parsed.hasProperty("plugins"))
            recoveredPresetJSON = legacy;
    }
    // A restore marker from an earlier build covers the startup chain, not its
    // historical slot. Leave that slot untouched even on the next autosave.
    const auto restored = file.getSiblingFile("settings.restored.sha256");
    const bool detached = restored.existsAsFile() && source.existsAsFile()
        && restored.loadFileAsString().trim().equalsIgnoreCase(juce::SHA256(source).toHexString());
    const auto recoveryFile = getShutdownRecoveryFile();
    const auto pendingNonPluginJSON =
        loadShutdownRecoverySettings(recoveryFile);
    recoveryCopy_ = juce::File{};
    const auto good = file.getSiblingFile("settings.last-good.dppreset");
    const bool invalidFamily = recoveredPresetJSON.isEmpty()
        && (file.exists() || file.getSiblingFile(file.getFileName() + ".bak").exists()
            || file.getSiblingFile(file.getFileName() + ".backup").exists()
            || good.exists() || good.getSiblingFile(good.getFileName() + ".bak").exists()
            || good.getSiblingFile(good.getFileName() + ".backup").exists());
    if (pendingNonPluginJSON.isNotEmpty()) {
        const auto mergedJSON = recoveredPresetJSON.isNotEmpty()
            ? mergeNonPluginSettings(recoveredPresetJSON, pendingNonPluginJSON)
            : pendingNonPluginJSON;
        if (mergedJSON.isNotEmpty()) recoveredPresetJSON = mergedJSON;
    }

    if (fromBackup && file.existsAsFile())
        recoveredPresetJSON = preserveLocalMutes(recoveredPresetJSON, file);
    if (recoveredPresetJSON.isNotEmpty()) {
        loadingSlot_ = true;
        PresetManager::RecoveryPlan recovery;
        // Apply precisely the validated content, including any shutdown overlay.
        // Input mute is a local privacy preference. Never take it from a
        // portable preset or from a settings/full backup being imported.
        const auto localInputMute = juce::JSON::parse(recoveredPresetJSON)["inputMuted"];
        if (localInputMute.isBool())
            engine_.setInputMuted(static_cast<bool>(localInputMute));
        bool loaded = presetMgr_.importFromJSON(recoveredPresetJSON, &recovery) && !invalidFamily;
        if (detached) {
            presetMgr_.setActiveSlot(-1);
            juce::Logger::writeToLog("[PRESET] Restored settings are independent of the saved slots");
        }
        const int activeSlot = presetMgr_.getActiveSlot();
        // Only a successful empty import may inherit a slot. A failed nonempty
        // chain must never be silently replaced with a different working slot.
        if (loaded && activeSlot >= 0 && presetMgr_.isSlotOccupied(activeSlot)
            && engine_.getVSTChain().getPluginCount() == 0) {
            juce::var slotPlugins;
            loaded = presetMgr_.loadSlot(activeSlot, &recovery, &slotPlugins);
            if (loaded && slotPlugins.isArray()) {
                // Recovery detaches the slot. Keep its actual chain in the last-good
                // snapshot without changing the original settings or slot on disk.
                auto snapshot = juce::JSON::parse(recoveredPresetJSON);
                if (auto* root = snapshot.getDynamicObject()) {
                    root->setProperty("plugins", slotPlugins);
                    recoveredPresetJSON = juce::JSON::toString(snapshot);
                }
            }
        }
        // Never repair an unreadable primary or consume a shutdown overlay
        // while the plug-in load can still fail. Save damaged originals first.
        if (loaded && fromBackup) {
            if (const auto copy = StartupRecovery::copyOriginals(recoveryCopy_); copy.failed()) {
                juce::Logger::writeToLog("[PRESET] " + copy.getErrorMessage());
                loaded = false;
            }
        }
        if (loaded && (fromBackup || detached)) {
            // The old file's slot number does not identify its current contents.
            // Persist the actual loaded chain independently, including if the
            // app exits just after repair and before its next autosave.
            presetMgr_.setActiveSlot(-1);
            auto snapshot = juce::JSON::parse(recoveredPresetJSON);
            snapshot.getDynamicObject()->setProperty("activeSlot", -1);
            recoveredPresetJSON = juce::JSON::toString(snapshot, true);
        }
        if (loaded && complete && (fromBackup || pendingNonPluginJSON.isNotEmpty())) {
            if (atomicWriteFile(file, recoveredPresetJSON, PresetManager::isChainJSONStructurallyValid)) {
                if (pendingNonPluginJSON.isNotEmpty()) clearShutdownRecoveryFamily(recoveryFile);
                juce::Logger::writeToLog("[PRESET] Recovered startup settings after loading the complete chain");
            } else {
                juce::Logger::writeToLog("[PRESET] Could not repair startup settings. Recovery files retained.");
                if (fromBackup) loaded = false;
            }
        }
        partialLoad_ = presetMgr_.startupProtected_ = !loaded;
        loadingSlot_ = false;
        if (!loaded) {
            protectStartupOutputs();
            juce::Logger::writeToLog("[PRESET] Startup restore incomplete. Output muted; settings and slots protected.");
        } else {
            if (!presetJSONDeclaresOutputMuted(recoveredPresetJSON) && !engine_.isOutputNone())
                engine_.setOutputMuted(false);
            if (PresetManager::isChainJSONStructurallyValid(recoveredPresetJSON)
                && good.loadFileAsString() != recoveredPresetJSON
                && !atomicWriteFile(good, recoveredPresetJSON))
                juce::Logger::writeToLog("[PRESET] Could not store the last loaded settings snapshot");
        }

        // Restore panic mute lockout (monitor/IPC disabled while muted)
        if (onRestorePanicMute) onRestorePanicMute();

        if (onPostLoad) onPostLoad();
        if (onFlushLogs) onFlushLogs();

        // Pre-load other slots in background for instant switching.
        // Deferred via callAsync to ensure audio device is fully started
        // before preload thread uses formatManager.
        // Window is shown AFTER preload completes (prevents "frozen UI" appearance).
        auto showWindowCb = onShowWindow;
        auto* pm = &presetMgr_;
        auto aliveFlag = alive_;
        juce::MessageManager::callAsync([pm, showWindowCb, aliveFlag, loaded,
                                         recovery = std::move(recovery)]() mutable {
            if (!aliveFlag->load()) return;
            if (!loaded) {
                if (showWindowCb) showWindowCb();
                if (aliveFlag->load() && pm->onRecoveryAvailable)
                    pm->onRecoveryAvailable(std::move(recovery));
                return;
            }
            pm->triggerPreload([showWindowCb, aliveFlag]() {
                if (aliveFlag->load() && showWindowCb) showWindowCb();
            });
        });
        return;  // window will be shown by preload callback
    }

    // This path is also used after Factory Reset. The caller may already have
    // claimed the loading flag, so every no-settings exit must release it.
    partialLoad_ = presetMgr_.startupProtected_ = invalidFamily;
    loadingSlot_ = false;
    if (invalidFamily) {
        protectStartupOutputs();
        juce::Logger::writeToLog("[PRESET] No valid startup settings copy. Files protected.");
        if (onPostLoad) onPostLoad();
    } else {
        // No startup preset does not mean a new profile. The empty live
        // chain would delete an occupied slot and its backups on autosave.
        presetMgr_.refreshSlotOccupancy();
        const bool hasSlotA = presetMgr_.isSlotOccupied(0);
        presetMgr_.setActiveSlot(hasSlotA ? -1 : 0);
        if (hasSlotA)
            juce::Logger::writeToLog("[PRESET] Startup settings absent. Preserving slot A without selecting it.");
        if (!engine_.isOutputNone())
            engine_.setOutputMuted(false);
    }

    // An unreadable settings family is not a first launch.
    auto showWindowCb = onShowWindow;
    auto aliveFlag = alive_;
    auto* pm = &presetMgr_;
    juce::MessageManager::callAsync([showWindowCb, aliveFlag, invalidFamily, pm]() {
        if (aliveFlag->load() && showWindowCb) showWindowCb();
        if (aliveFlag->load() && invalidFamily && pm->isStartupProtected() && pm->onRecoveryAvailable)
            pm->onRecoveryAvailable({});
    });
}

} // namespace directpipe
