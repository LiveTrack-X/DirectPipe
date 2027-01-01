// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025-2026 LiveTrack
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
 * @file PresetManager.cpp
 * @brief Preset management implementation
 */

#include "PresetManager.h"
#include "../Audio/PresetPluginResolution.h"
#include "../Platform/WindowsMicLevelKeeper.h"
#include "../Control/ControlMapping.h"
#include "../Control/Log.h"
#include "../Util/AtomicFileIO.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace directpipe {
namespace {
juce::Array<juce::var> bigIntToIndexArray(const juce::BigInteger& mask)
{
    juce::Array<juce::var> out;
    for (int i = mask.findNextSetBit(0); i >= 0; i = mask.findNextSetBit(i + 1))
        out.add(i);
    return out;
}

juce::BigInteger readMaskWithValidation(const juce::var& value, int maxChannels)
{
    juce::BigInteger mask;
    if (auto* arr = value.getArray()) {
        // ASIO masks may be non-contiguous; persist exact indices.
        for (const auto& v : *arr) {
            if (!v.isInt() && !v.isInt64())
                continue;
            const auto idx = static_cast<juce::int64>(v);
            if (idx >= 0 && idx < maxChannels)
                mask.setBit(static_cast<int>(idx));
        }
    }
    return mask;
}

void applySafeDefaultMask(juce::BigInteger& mask, int maxChannels)
{
    // Invalid/empty saved mask falls back to a safe first up-to-2 channels.
    if (mask.isZero()) {
        for (int i = 0; i < juce::jmin(2, maxChannels); ++i)
            mask.setBit(i);
    }
}

void migrateLegacyMonoChannelMask(juce::BigInteger& mask, int maxChannels)
{
    if (mask.countNumberOfSetBits() != 1)
        return;

    const int selectedChannel = mask.findNextSetBit(0);
    if (maxChannels == 1 && selectedChannel == 0)
        return;

    const int pairStart = (selectedChannel / 2) * 2;
    const int partnerChannel = pairStart + 1;
    if (maxChannels > 1 && partnerChannel >= maxChannels) {
        // A legacy singleton on an odd multichannel tail is not a usable
        // two-channel selection. Fall back to the first complete pair.
        mask.clear();
        mask.setBit(0);
        mask.setBit(1);
        return;
    }

    // When channel names are temporarily unavailable, prefer the requested
    // pair. If this is actually a one-channel device, applyAudioDeviceSetup()
    // rejects it and the existing driver-default fallback opens the native
    // mono layout.
    mask.setBit(pairStart);
    mask.setBit(partnerChannel);
}

int fallbackChannelCount(int reportedCount, const juce::BigInteger& currentMask)
{
    if (reportedCount > 0)
        return reportedCount;
    const int fromMask = currentMask.findNextSetBit(0) >= 0 ? (currentMask.getHighestBit() + 1) : 0;
    // Some drivers briefly report 0 channel names; prefer stereo-safe fallback.
    return juce::jmax(2, fromMask);
}

juce::File backupFileFor(const juce::File& file)
{
    return file.getSiblingFile(file.getFileName() + ".bak");
}

juce::File legacyBackupFileFor(const juce::File& file)
{
    return file.withFileExtension(file.getFileExtension() + ".backup");
}

juce::File tempFileFor(const juce::File& file)
{
    return file.getSiblingFile(file.getFileName() + ".tmp");
}

bool fileFamilyExists(const juce::File& file)
{
    return file.existsAsFile()
        || backupFileFor(file).existsAsFile()
        || legacyBackupFileFor(file).existsAsFile();
}

bool deleteFileIfPresent(const juce::File& file)
{
    if (!file.existsAsFile()) return true;
    return file.deleteFile();
}

bool deleteFileFamily(const juce::File& file)
{
    bool ok = true;
    ok = deleteFileIfPresent(file) && ok;
    ok = deleteFileIfPresent(backupFileFor(file)) && ok;
    ok = deleteFileIfPresent(legacyBackupFileFor(file)) && ok;
    ok = deleteFileIfPresent(tempFileFor(file)) && ok;
    return ok;
}

juce::File getLegacyNumericSlotFile(int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= PresetManager::kNumSlots || slotIndex == 5)
        return {};

    auto dir = ControlMappingStore::getConfigDirectory().getChildFile("Slots");
    return dir.getChildFile("slot_" + juce::String(static_cast<int>(PresetManager::slotLabel(slotIndex))) + ".dppreset");
}

bool slotFileFamilyExists(int slotIndex)
{
    return fileFamilyExists(PresetManager::getSlotFile(slotIndex, PresetManager::BackupPolicy::readOnly));
}

void deleteSlotBackupFiles(int slotIndex)
{
    auto file = PresetManager::getSlotFile(slotIndex);
    deleteFileIfPresent(backupFileFor(file));
    deleteFileIfPresent(legacyBackupFileFor(file));
    deleteFileIfPresent(tempFileFor(file));

    auto legacyFile = getLegacyNumericSlotFile(slotIndex);
    if (legacyFile != juce::File())
        deleteFileFamily(legacyFile);
}

bool deleteSlotFileFamily(int slotIndex)
{
    bool ok = deleteFileFamily(PresetManager::getSlotFile(slotIndex));

    auto legacyFile = getLegacyNumericSlotFile(slotIndex);
    if (legacyFile != juce::File())
        ok = deleteFileFamily(legacyFile) && ok;

    return ok;
}

struct FileSnapshot {
    juce::File file;
    bool existed = false;
    juce::MemoryBlock data;
};

std::vector<juce::File> getSlotFileFamily(int slotIndex)
{
    std::vector<juce::File> files;
    const auto appendFamily = [&files](const juce::File& file) {
        if (file == juce::File()) return;
        files.push_back(file);
        files.push_back(backupFileFor(file));
        files.push_back(legacyBackupFileFor(file));
        files.push_back(tempFileFor(file));
    };

    appendFamily(PresetManager::getSlotFile(slotIndex));
    appendFamily(getLegacyNumericSlotFile(slotIndex));
    return files;
}

bool captureSlotFileFamily(int slotIndex, std::vector<FileSnapshot>& snapshots)
{
    snapshots.clear();
    for (const auto& file : getSlotFileFamily(slotIndex)) {
        FileSnapshot snapshot;
        snapshot.file = file;
        snapshot.existed = file.existsAsFile();
        if (file.exists() && !snapshot.existed)
            return false;
        if (snapshot.existed && !file.loadFileAsData(snapshot.data))
            return false;
        snapshots.push_back(std::move(snapshot));
    }
    return true;
}

bool restoreSlotFileFamily(const std::vector<FileSnapshot>& snapshots)
{
    bool ok = true;
    for (const auto& snapshot : snapshots) {
        if (!snapshot.existed) {
            if (snapshot.file.exists() && !snapshot.file.deleteFile())
                ok = false;
            continue;
        }

        auto parent = snapshot.file.getParentDirectory();
        if (!parent.exists() && !parent.createDirectory()) {
            ok = false;
            continue;
        }
        const bool restored = snapshot.data.getSize() == 0
            ? snapshot.file.replaceWithText({})
            : snapshot.file.replaceWithData(snapshot.data.getData(), snapshot.data.getSize());
        if (!restored)
            ok = false;
    }
    return ok;
}

juce::String withoutPluginChain(const juce::String& json)
{
    auto parsed = juce::JSON::parse(json);
    auto* root = parsed.getDynamicObject();
    if (!root)
        return {};

    root->removeProperty("plugins");
    // Publish a new panic request only after a successful graph commit.
    root->removeProperty("muted");
    return juce::JSON::toString(parsed, false);
}
} // namespace

PresetManager::PresetManager(AudioEngine& engine)
    : engine_(engine)
{
    refreshSlotOccupancyCache();
    loadSlotNames();
}

juce::String PresetManager::formatSlotForLog(int slotIndex)
{
    if (slotIndex < 0)
        return "none";
    if (slotIndex == 5)
        return "Auto(5)";
    if (slotIndex >= 0 && slotIndex < 5)
        return juce::String::charToString(slotLabel(slotIndex)) + "(" + juce::String(slotIndex) + ")";
    return "invalid(" + juce::String(slotIndex) + ")";
}

void PresetManager::setActiveSlotInternal(int slotIndex, const char* reason)
{
    const int previous = activeSlot_;
    activeSlot_ = slotIndex;
    temporaryChain_ = false;

    if (previous != activeSlot_) {
        juce::String message = "[PRESET] Active slot changed: "
            + formatSlotForLog(previous) + " -> " + formatSlotForLog(activeSlot_);
        if (reason != nullptr && reason[0] != '\0')
            message += " (" + juce::String(reason) + ")";
        juce::Logger::writeToLog(message);
    }
}

void PresetManager::setActiveSlot(int slotIndex)
{
    setActiveSlotInternal(slotIndex, "setActiveSlot");
}

bool PresetManager::savePreset(const juce::File& file)
{
    if (startupProtected_) {
        const auto config = getAutoSaveFile().getParentDirectory();
        if (file.getParentDirectory() == config || file.isAChildOf(config.getChildFile("Slots"))
            || file.isAChildOf(config.getChildFile("Recovery Copies")))
            return false;
    }
    auto json = exportToJSON(file == getAutoSaveFile());
    if (json.isEmpty()) return false;

    if (!atomicWriteFile(file, json)) {
        juce::Logger::writeToLog("[PRESET] Failed to save: " + file.getFullPathName());
        return false;
    }

    juce::Logger::writeToLog("[PRESET] Saved: " + file.getFileName()
        + " (size=" + juce::String(json.getNumBytesAsUTF8()) + ")");
    return true;
}

bool PresetManager::loadPreset(const juce::File& file)
{
    auto json = loadPresetJSONWithBackupFallback(file);
    if (json.isEmpty()) {
        juce::Logger::writeToLog("[PRESET] No readable, valid preset: " + file.getFileName());
        return false;
    }

    bool ok = importFromJSON(json);
    if (ok)
        juce::Logger::writeToLog("[PRESET] Loaded: " + file.getFileName());
    else
        juce::Logger::writeToLog("[PRESET] Could not apply preset settings or plug-in chain: " + file.getFileName());
    return ok;
}

juce::File PresetManager::getPresetsDirectory()
{
    auto presetsDir = ControlMappingStore::getConfigDirectory().getChildFile("Presets");
    presetsDir.createDirectory();
    return presetsDir;
}

juce::File PresetManager::getAutoSaveFile()
{
    auto dir = ControlMappingStore::getConfigDirectory();
    dir.createDirectory();
    return dir.getChildFile("settings.dppreset");
}

juce::Array<juce::File> PresetManager::getAvailablePresets()
{
    auto dir = getPresetsDirectory();
    return dir.findChildFiles(juce::File::findFiles, false,
                              juce::String("*") + kPresetExtension);
}

juce::String PresetManager::exportToJSON(bool includeLocalState)
{
    auto root = std::make_unique<juce::DynamicObject>();

    root->setProperty("version", 4);
    root->setProperty("activeSlot", activeSlot_);

    // Audio settings (use desired values to survive driver fallback)
    root->setProperty("sampleRate", engine_.getDesiredSampleRate());
    root->setProperty("bufferSize", engine_.getDesiredBufferSize());
    root->setProperty("inputGain", static_cast<double>(engine_.getInputGain()));
    root->setProperty("muted", engine_.isMuted());
    if (includeLocalState)
        root->setProperty("inputMuted", engine_.isInputMuted());

    // Device type (ASIO / Windows Audio)
    const auto desiredType = engine_.getDesiredDeviceType();
    root->setProperty("deviceType", desiredType);

    // Input/output device names (use desired values to survive fallback state)
    const auto desiredInput = engine_.getDesiredInputDevice();
    const auto desiredOutput = engine_.getDesiredOutputDevice();
    root->setProperty("inputDevice", desiredInput);
    root->setProperty("outputDevice", desiredOutput);
    root->setProperty("outputNone", engine_.isOutputNone());
    {
        // Device names and channels must describe the same endpoint even if
        // settings are saved while a temporary fallback is in use.
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        engine_.getDeviceManager().getAudioDeviceSetup(setup);
        const auto pendingInput = engine_.getPendingInputChannels();
        const auto pendingOutput = engine_.getPendingOutputChannels();
        const bool activeType = desiredType == engine_.getCurrentDeviceType();
        // Keep a legacy mask absent if no selection was saved for the target.
        if (!pendingInput.isZero())
            root->setProperty("inputChannelMask", bigIntToIndexArray(pendingInput));
        else if (activeType && (desiredInput.isEmpty() || desiredInput == setup.inputDeviceName))
            root->setProperty("inputChannelMask", bigIntToIndexArray(setup.inputChannels));
        if (!pendingOutput.isZero())
            root->setProperty("outputChannelMask", bigIntToIndexArray(pendingOutput));
        else if (activeType && (desiredOutput.isEmpty() || desiredOutput == setup.outputDeviceName))
            root->setProperty("outputChannelMask", bigIntToIndexArray(setup.outputChannels));
    }

    // VST Chain
    juce::Array<juce::var> plugins;
    auto& chain = engine_.getVSTChain();
    for (int i = 0; i < chain.getPluginCount(); ++i) {
        if (auto* slot = chain.getPluginSlot(i)) {
            auto plugin = std::make_unique<juce::DynamicObject>();
            plugin->setProperty("name", slot->name);
            plugin->setProperty("bypassed", slot->bypassed);

            // Type field for built-in vs VST
            switch (slot->type) {
                case PluginSlot::Type::BuiltinFilter:       plugin->setProperty("type", "builtin_filter"); break;
                case PluginSlot::Type::BuiltinNoiseRemoval: plugin->setProperty("type", "builtin_noise_removal"); break;
                case PluginSlot::Type::BuiltinNoiseRemovalDSP: plugin->setProperty("type", "builtin_noise_removal_dsp"); break;
                case PluginSlot::Type::BuiltinAutoGain:     plugin->setProperty("type", "builtin_auto_gain"); break;
                default:                                    plugin->setProperty("type", "vst"); break;
            }

            if (slot->type == PluginSlot::Type::VST) {
                plugin->setProperty("path", slot->path);
                // Store full PluginDescription as XML for accurate re-loading
                if (auto xml = slot->desc.createXml())
                    plugin->setProperty("descXml", xml->toString());
            }

            // Store processor state (parameters, settings) -- works for both VST and built-in
            if (auto* proc = slot->getProcessor()) {
                juce::MemoryBlock stateData;
                proc->getStateInformation(stateData);
                if (stateData.getSize() > 0)
                    plugin->setProperty("state", stateData.toBase64Encoding());
            }
            plugins.add(juce::var(plugin.release()));
        }
    }
    root->setProperty("plugins", plugins);

    // Output settings (monitor + main output volume)
    auto& router = engine_.getOutputRouter();
    auto outputs = std::make_unique<juce::DynamicObject>();
    outputs->setProperty("monitorVolume",
        static_cast<double>(router.getVolume(OutputRouter::Output::Monitor)));
    outputs->setProperty("outputVolume",
        static_cast<double>(router.getVolume(OutputRouter::Output::Main)));
    outputs->setProperty("monitorEnabled",
        router.isEnabled(OutputRouter::Output::Monitor));
    outputs->setProperty("monitorDevice",
        engine_.getMonitorDeviceName());
    outputs->setProperty("monitorBufferSize",
        engine_.getMonitorBufferSize());
    root->setProperty("outputs", juce::var(outputs.release()));

    // Channel mode (1=mono, 2=stereo)
    root->setProperty("channelMode", engine_.getChannelMode());
    root->setProperty("monoInputEnabled",
        engine_.getPendingMonoInput().value_or(engine_.isMonoInputEnabled()));

    // IPC output
    root->setProperty("ipcEnabled", engine_.isIpcEnabled());

    // Output mute state (don't persist auto-mute from device loss)
    root->setProperty("outputMuted", engine_.isOutputManuallyMuted());

    // Audit mode
    root->setProperty("auditMode", Log::isAuditMode());

    // Safety Guard state (legacy "safetyLimiter" key for compatibility)
    auto limiterObj = new juce::DynamicObject();
    auto& limiter = engine_.getSafetyLimiter();
    limiterObj->setProperty("enabled", limiter.isEnabled());
    limiterObj->setProperty("ceiling_dB", static_cast<double>(limiter.getCeilingdB()));
    limiterObj->setProperty("headroom_enabled", engine_.isSafetyHeadroomEnabled());
    limiterObj->setProperty("headroom_dB", static_cast<double>(engine_.getSafetyHeadroomdB()));
    root->setProperty("safetyLimiter", juce::var(limiterObj));

    if (onExportAppSettings)
        onExportAppSettings(*root);

    return juce::JSON::toString(juce::var(root.release()), true);
}

bool PresetManager::hasValidSafetyFlags(const juce::DynamicObject& root)
{
    for (const auto* key : { "inputMuted", "outputMuted", "muted", "ipcEnabled", "outputNone" })
        if (root.hasProperty(key) && !root.getProperty(key).isBool())
            return false;
    const auto& outputs = root.getProperty("outputs");
    return !root.hasProperty("outputs") || (outputs.isObject()
        && (!outputs.hasProperty("monitorEnabled") || outputs["monitorEnabled"].isBool()));
}

bool PresetManager::isStructurallyValidPresetRoot(juce::DynamicObject* root)
{
    if (!root)
        return false;

    const int version = static_cast<int>(root->getProperty("version"));
    if (version < 1)
        return false;

    if (!hasValidSafetyFlags(*root)) {
        juce::Logger::writeToLog("[PRESET] Invalid mute or routing flag");
        return false;
    }

    if (root->hasProperty("monoInputEnabled")
        && !root->getProperty("monoInputEnabled").isBool()) {
        juce::Logger::writeToLog("[PRESET] Invalid mono input capture flag");
        return false;
    }

    if (root->hasProperty("windowsMicLevelHold")) {
        WindowsMicLevelKeeper::Preferences preferences;
        juce::String error;
        if (!WindowsMicLevelKeeper::parsePreferences(
                root->getProperty("windowsMicLevelHold"), preferences, error)) {
            juce::Logger::writeToLog("[PRESET] Invalid Windows microphone level preferences: " + error);
            return false;
        }
    }

    if (!root->hasProperty("plugins"))
        return true;

    auto* pluginsArray = root->getProperty("plugins").getArray();
    if (!pluginsArray) {
        juce::Logger::writeToLog("[PRESET] Plugin chain import failed: plugins is not an array");
        return false;
    }

    const auto targets = parseTargetPlugins(pluginsArray);
    if (targets.size() != static_cast<size_t>(pluginsArray->size())) {
        juce::Logger::writeToLog("[PRESET] Plugin chain import failed: malformed plugin entry");
        return false;
    }

    return true;
}

bool PresetManager::isPresetJSONStructurallyValid(const juce::String& json)
{
    const auto parsed = juce::JSON::parse(json);
    return parsed.isObject()
        && isStructurallyValidPresetRoot(parsed.getDynamicObject());
}

bool PresetManager::isChainJSONStructurallyValid(const juce::String& json)
{
    const auto parsed = juce::JSON::parse(json);
    auto* root = parsed.getDynamicObject();
    return root != nullptr
        && root->hasProperty("plugins")
        && isStructurallyValidPresetRoot(root);
}

juce::String PresetManager::loadPresetJSONWithBackupFallback(
    const juce::File& file, bool requirePluginChain, BackupPolicy policy, juce::File* source)
{
    if (source) *source = juce::File{};
    const auto isValid = [requirePluginChain](const juce::String& content) {
        return requirePluginChain
            ? isChainJSONStructurallyValid(content)
            : isPresetJSONStructurallyValid(content);
    };

    const auto tryLoad = [&isValid, source](const juce::File& candidate) {
        if (!candidate.existsAsFile())
            return juce::String{};
        const auto content = candidate.loadFileAsString();
        if (!isValid(content)) return juce::String{};
        if (source) *source = candidate;
        return content;
    };

    if (auto content = tryLoad(file); content.isNotEmpty())
        return content;

    if (file.existsAsFile())
        juce::Logger::writeToLog("[PRESET] Structurally invalid preset: " + file.getFileName());

    const auto restore = [&file, &tryLoad, policy](const juce::File& backup,
                                                   const juce::String& label) {
        auto content = tryLoad(backup);
        if (content.isEmpty() || policy == BackupPolicy::readOnly)
            return content;

        if (!backup.copyFileTo(file)) {
            juce::Logger::writeToLog("[PRESET] Could not restore " + label
                + " to primary: " + backup.getFileName());
        } else {
            juce::Logger::writeToLog("[PRESET] Restored structurally valid " + label
                + ": " + backup.getFileName());
        }

        // The backup content is still usable even when repairing the primary
        // path fails (for example, when a corrupt primary is read-only/locked).
        return content;
    };

    auto backup = file.getSiblingFile(file.getFileName() + ".bak");
    if (auto content = restore(backup, "backup"); content.isNotEmpty())
        return content;

    auto legacyBackup = file.withFileExtension(file.getFileExtension() + ".backup");
    return restore(legacyBackup, "legacy backup");
}

void PresetManager::commitImportedPanic(PendingPanic pending)
{
    if (pending.requested)
        engine_.setMuted(true);
    if (engine_.isMuted() && pending.keepManualOutputMute)
        engine_.setOutputMuted(true);
}

bool PresetManager::importFromJSON(const juce::String& json, VSTChain::RecoveryPlan* recovery,
                                   PendingPanic* deferPanic)
{
    if (deferPanic) *deferPanic = {};
    auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject()) return false;

    auto* root = parsed.getDynamicObject();
    if (!isStructurallyValidPresetRoot(root)) return false;

    // During startup, the initial output block is a safety guard, not a
    // previous user setting. Restore the saved manual state in that case.
    const PendingPanic panic{static_cast<bool>(root->getProperty("muted")),
                             !recovery && engine_.isOutputManuallyMuted()};
    bool ok = true;
    juce::StringArray restoreWarnings;
    auto reportRestoreFailure = [&restoreWarnings](const juce::String& message) {
        juce::Logger::writeToLog("[PRESET] " + message);
        restoreWarnings.add(message);
    };

    juce::String restoredDeviceType;
    juce::String restoredInputDevice;
    juce::String restoredOutputDevice;
    juce::String restoredAsioDevice;
    bool restoreDevicesAsAsio = false;
    bool outputNone = false;

    // Capture is an explicit 4.5 opt-in, independent of the old Mono fold-down.
    // Loading an older settings file restores legacy policy even if the current
    // session opted in. Chain-only imports use their separate path unchanged.
    const bool chainOnlyImport = root->getProperty("type").toString() == "chain";
    const bool restoresMonoInput = chainOnlyImport
        ? engine_.isMonoInputEnabled()
        : root->hasProperty("monoInputEnabled")
            && static_cast<bool>(root->getProperty("monoInputEnabled"));

    // Restore active slot (clamp to valid range: -1 to kNumSlots-1, i.e. -1 to 5)
    if (root->hasProperty("activeSlot")) {
        int slot = static_cast<int>(root->getProperty("activeSlot"));
        setActiveSlotInternal(juce::jlimit(-1, kNumSlots - 1, slot), "importFromJSON activeSlot");
    }

    // Pre-set SR/BS before device type switch so the new driver opens with
    // the correct values from the start (avoids e.g. ASIO 256->128 bounce).
    {
        double sr = root->hasProperty("sampleRate") ? (double)root->getProperty("sampleRate") : 0;
        int bs = root->hasProperty("bufferSize") ? (int)root->getProperty("bufferSize") : 0;
        if (sr > 0 || bs > 0)
            engine_.presetAudioParams(sr, bs);
    }

    // Restore device type first (affects which devices are available).
    // For ASIO, provide saved device name to avoid opening the wrong device.
    // Skip if the saved device type doesn't exist on this platform (cross-platform safety).
    if (root->hasProperty("deviceType")) {
        juce::String deviceType = root->getProperty("deviceType").toString();
        if (deviceType.isNotEmpty()) {
            auto availableTypes = engine_.getAvailableDeviceTypes();
            if (availableTypes.contains(deviceType)) {
                restoredDeviceType = deviceType;
                juce::String preferredDev;
                if (deviceType.containsIgnoreCase("ASIO")) {
                    restoreDevicesAsAsio = true;
                    const juce::String savedInput = root->hasProperty("inputDevice")
                        ? root->getProperty("inputDevice").toString()
                        : juce::String{};
                    const juce::String savedOutput = root->hasProperty("outputDevice")
                        ? root->getProperty("outputDevice").toString()
                        : juce::String{};
                    restoredAsioDevice = selectAsioRestoreDevice(savedInput, savedOutput);
                    preferredDev = restoredAsioDevice;
                    if (savedInput.isNotEmpty() && savedOutput.isNotEmpty() && savedInput != savedOutput) {
                        juce::Logger::writeToLog("[PRESET] ASIO input/output mismatch in preset; using '"
                            + restoredAsioDevice + "' for both devices");
                    }
                }
                auto result = engine_.setAudioDeviceType(deviceType, preferredDev);
                if (!result)
                    reportRestoreFailure("Device type restore failed: " + result.message);
            } else {
                reportRestoreFailure("Unavailable device type was not restored: " + deviceType);
            }
        }
    }

    // Adopt the active ASIO driver's buffer size only after matching the
    // restored device. Preserve the requested rate across a mismatch. Other
    // drivers receive the saved rate and buffer as requests and can reject
    // or adjust them. Do not apply ASIO settings to a fallback endpoint.
    auto restoredAsioDeviceIsActive = [this, &restoredAsioDevice]() {
        if (!engine_.getCurrentDeviceType().containsIgnoreCase("ASIO"))
            return false;
        juce::AudioDeviceManager::AudioDeviceSetup setup;
        engine_.getDeviceManager().getAudioDeviceSetup(setup);
        return isAsioRestoreDeviceActive(restoredAsioDevice, setup);
    };

    // Snapshot the active driver's policy after the switch. A pending preset
    // must never change the capture policy saved for the previous driver.
    const bool previousMonoInput = engine_.isMonoInputEnabled();
    const bool typeMatches = restoredDeviceType.isEmpty()
        || restoredDeviceType == engine_.getCurrentDeviceType();
    const bool isAsio = engine_.getCurrentDeviceType().containsIgnoreCase("ASIO");
    restoreDevicesAsAsio = restoreDevicesAsAsio || (typeMatches && isAsio);
    if (typeMatches && isAsio && restoredAsioDeviceIsActive()) {
        engine_.syncDesiredFromDevice();
    } else if (typeMatches && !restoreDevicesAsAsio) {
        if (root->hasProperty("sampleRate")) {
            auto result = engine_.setSampleRate(root->getProperty("sampleRate"));
            if (!result)
                reportRestoreFailure("Sample-rate restore failed: " + result.message);
        }
        if (root->hasProperty("bufferSize")) {
            auto result = engine_.setBufferSize(root->getProperty("bufferSize"));
            if (!result)
                reportRestoreFailure("Buffer-size restore failed: " + result.message);
        }
    } else {
        juce::Logger::writeToLog("[PRESET] Delaying SR/BS restore until saved driver and device are active");
    }
    if (root->hasProperty("inputGain")) {
        engine_.setInputGain(static_cast<float>((double)root->getProperty("inputGain")));
    }

    // Restore output "None" mode before device targets.
    if (root->hasProperty("outputNone"))
        outputNone = static_cast<bool>(root->getProperty("outputNone"));
    engine_.setOutputNone(outputNone);

    // Restore devices (use engine methods for intentionalChange_ guard + desiredDevice tracking).
    // ASIO exposes one duplex driver; do not replay saved input/output as independent devices.
    if (restoreDevicesAsAsio) {
        if (restoredAsioDevice.isEmpty()) {
            const juce::String savedInput = root->hasProperty("inputDevice")
                ? root->getProperty("inputDevice").toString()
                : juce::String{};
            const juce::String savedOutput = root->hasProperty("outputDevice")
                ? root->getProperty("outputDevice").toString()
                : juce::String{};
            restoredAsioDevice = selectAsioRestoreDevice(savedInput, savedOutput);
            if (savedInput.isNotEmpty() && savedOutput.isNotEmpty() && savedInput != savedOutput) {
                juce::Logger::writeToLog("[PRESET] ASIO input/output mismatch in preset; using '"
                    + restoredAsioDevice + "' for both devices");
            }
        }

        restoredInputDevice = restoredAsioDevice;
        restoredOutputDevice = outputNone ? juce::String{} : restoredAsioDevice;

        if (typeMatches && isAsio && restoredAsioDevice.isNotEmpty() && !restoredAsioDeviceIsActive()) {
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            engine_.getDeviceManager().getAudioDeviceSetup(setup);
            if (setup.inputDeviceName != restoredAsioDevice || setup.outputDeviceName != restoredAsioDevice) {
                auto result = engine_.setAsioDevice(restoredAsioDevice);
                if (!result)
                    reportRestoreFailure("ASIO device restore failed: " + result.message);
            }
        }
    } else {
        if (root->hasProperty("inputDevice")) {
            restoredInputDevice = root->getProperty("inputDevice").toString();
            if (typeMatches && restoredInputDevice.isNotEmpty()) {
                auto result = engine_.setInputDevice(restoredInputDevice);
                if (!result)
                    reportRestoreFailure("Input device restore failed: " + result.message);
            }
        }

        if (!outputNone && root->hasProperty("outputDevice")) {
            restoredOutputDevice = root->getProperty("outputDevice").toString();
            if (typeMatches && restoredOutputDevice.isNotEmpty() && restoredOutputDevice != "None") {
                auto result = engine_.setOutputDevice(restoredOutputDevice);
                if (!result)
                    reportRestoreFailure("Output device restore failed: " + result.message);
            }
        }
    }

    const bool restoresMonoChannelMode = root->hasProperty("channelMode")
        && juce::jlimit(1, 2, static_cast<int>(
            root->getProperty("channelMode"))) == 1;
    // A missing device may have a different layout from the live fallback.
    // Validate against the target only when it is actually open. Defer the
    // two directions independently for drivers with separate endpoints.
    auto& dm = engine_.getDeviceManager();
    auto setup = dm.getAudioDeviceSetup();
    const bool driverReady = typeMatches && (!restoreDevicesAsAsio || restoredAsioDeviceIsActive());
    const bool deferInput = !driverReady || (restoredInputDevice.isNotEmpty()
        && (!dm.getCurrentAudioDevice() || setup.inputDeviceName != restoredInputDevice));
    const bool deferOutput = !driverReady || (restoredOutputDevice.isNotEmpty()
        && restoredOutputDevice != "None"
        && (!dm.getCurrentAudioDevice() || setup.outputDeviceName != restoredOutputDevice));
    juce::BigInteger pendingInput, pendingOutput;
    bool monoRestoreFailed = false;
    if (root->hasProperty("inputChannelMask") || root->hasProperty("outputChannelMask")) {
        int inChCount = 0;
        int outChCount = 0;
        if (auto* dev = dm.getCurrentAudioDevice()) {
            inChCount = dev->getInputChannelNames().size();
            outChCount = dev->getOutputChannelNames().size();
        }
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
        if (channelMaskRestoreOverrideEnabledForTest_) {
            inChCount = reportedInputChannelsForTest_;
            outChCount = reportedOutputChannelsForTest_;
            setup.inputChannels = currentInputChannelsForTest_;
            setup.outputChannels = currentOutputChannelsForTest_;
        }
#endif
        const int reportedInChCount = inChCount;
        const int reportedOutChCount = outChCount;
        inChCount = fallbackChannelCount(inChCount, setup.inputChannels);
        outChCount = fallbackChannelCount(outChCount, setup.outputChannels);
        const int inputMaskValidationLimit = !deferInput && reportedInChCount > 0
            ? reportedInChCount
            : kUnknownChannelLayoutValidationLimit;
        const int outputMaskValidationLimit = !deferOutput && reportedOutChCount > 0
            ? reportedOutChCount
            : kUnknownChannelLayoutValidationLimit;

        bool applyInput = false;
        bool applyOutput = false;
        // Settings saved before the first device opens can carry an empty
        // array and a valid capture mode. There is no physical route to apply.
        const auto hasChannelRequest = [root](const char* key, const juce::String& target) {
            if (!root->hasProperty(key))
                return false;
            const auto& mask = root->getProperty(key);
            return target.isNotEmpty() || !mask.isArray() || mask.size() != 0;
        };
        if (hasChannelRequest("inputChannelMask", restoredInputDevice)) {
            const auto saved = root->getProperty("inputChannelMask");
            auto inMask = readMaskWithValidation(saved, inputMaskValidationLimit);
            if (restoresMonoInput && (saved.size() != 1 || inMask.countNumberOfSetBits() != 1)) {
                monoRestoreFailed = true;
                reportRestoreFailure("Saved mono input channel is invalid or unavailable. Check Input Ch.");
            } else if (deferInput) {
                if (restoresMonoChannelMode && !restoresMonoInput && inMask.getHighestBit() > 0)
                    migrateLegacyMonoChannelMask(inMask, 0);
                pendingInput = inMask;
            } else {
                applySafeDefaultMask(inMask, inChCount);
                if (restoresMonoChannelMode && !restoresMonoInput)
                    migrateLegacyMonoChannelMask(inMask, reportedInChCount);
                setup.useDefaultInputChannels = false;
                setup.inputChannels = inMask;
                applyInput = true;
            }
        }
        if (hasChannelRequest("outputChannelMask", restoredOutputDevice)) {
            auto outMask = readMaskWithValidation(
                root->getProperty("outputChannelMask"),
                outputMaskValidationLimit);
            if (deferOutput) {
                if (restoresMonoChannelMode && outMask.getHighestBit() > 0)
                    migrateLegacyMonoChannelMask(outMask, 0);
                pendingOutput = outMask;
            } else {
                applySafeDefaultMask(outMask, outChCount);
                if (restoresMonoChannelMode)
                    migrateLegacyMonoChannelMask(outMask, reportedOutChCount);
                setup.useDefaultOutputChannels = false;
                setup.outputChannels = outMask;
                applyOutput = true;
            }
        }

        // An output-only restore must not silently change a working input.
        const bool requireExactInput = applyInput ? restoresMonoInput : !setup.inputChannels.isZero();
        const auto applySetup = [this, requireExactInput](
            const juce::AudioDeviceManager::AudioDeviceSetup& candidate,
            const juce::String& context) -> ActionResult {
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
            if (applyChannelMaskSetupForTest_)
                return applyChannelMaskSetupForTest_(candidate, context);
#endif
            return engine_.applyAudioDeviceSetup(candidate, context, requireExactInput);
        };

        if (applyInput || applyOutput) {
            if (applyInput && restoresMonoInput)
                engine_.setMonoInputEnabled(true);
            const auto maskResult = applySetup(setup, "Channel mask restore");
            if (!maskResult) {
                reportRestoreFailure(maskResult.message);
                if (applyInput && restoresMonoInput) {
                    // A driver default can select a different physical mic.
                    monoRestoreFailed = true;
                } else {
                    auto defaultSetup = setup;
                    if (applyInput) {
                        defaultSetup.useDefaultInputChannels = true;
                        defaultSetup.inputChannels.clear();
                    }
                    if (applyOutput) {
                        defaultSetup.useDefaultOutputChannels = true;
                        defaultSetup.outputChannels.clear();
                    }
                    const auto defaultResult = applySetup(
                        defaultSetup, "Channel mask default fallback");
                    if (!defaultResult)
                        reportRestoreFailure(defaultResult.message);
                }
            }
        }
    }

    if (!chainOnlyImport) {
        bool commitCapturePolicy = !deferInput && !monoRestoreFailed;
        if (!commitCapturePolicy) {
            engine_.setMonoInputEnabled(previousMonoInput);
            if (deferInput && previousMonoInput != restoresMonoInput)
                reportRestoreFailure("Input capture restore delayed until the saved device is active. Previous capture policy retained.");
        } else if (previousMonoInput && !restoresMonoInput) {
            if (auto* device = engine_.getDeviceManager().getCurrentAudioDevice()) {
                const auto active = device->getActiveInputChannels();
                const int activeCount = active.countNumberOfSetBits();
                const bool nativeMono = device->getInputChannelNames().size() == 1
                    && activeCount == 1;
                if (activeCount == 1 && !nativeMono) {
                    // Old files without a mask must also leave a valid legacy
                    // pair. Preserve already-valid noncontiguous selections.
                    const auto result = engine_.setInputCaptureMode(
                        false, active.findNextSetBit(0));
                    if (!result) {
                        commitCapturePolicy = false;
                        reportRestoreFailure("Input capture restore failed: " + result.message
                            + "; previous mono capture remains enabled");
                    }
                } else if (activeCount == 0) {
                    juce::AudioDeviceManager::AudioDeviceSetup actual;
                    engine_.getDeviceManager().getAudioDeviceSetup(actual);
                    if (actual.inputDeviceName.isNotEmpty()) {
                        commitCapturePolicy = false;
                        reportRestoreFailure("Input capture restore failed: no active input channels; previous capture policy retained");
                    }
                }
            }
        }
        if (commitCapturePolicy)
            engine_.setMonoInputEnabled(restoresMonoInput);
    }

    // VST Chain load plugins (with fast-path for identical chain)
    if (root->hasProperty("plugins")) {
        auto* pluginsArray = root->getProperty("plugins").getArray();
        if (pluginsArray) {
            // Build a JSON string of just the chain portion and delegate
            auto chainRoot = std::make_unique<juce::DynamicObject>();
            chainRoot->setProperty("plugins", root->getProperty("plugins"));
            auto chainJson = juce::JSON::toString(juce::var(chainRoot.release()), false);
            if (!importChainFromJSON(chainJson, recovery)) {
                ok = false;
                juce::Logger::writeToLog("[PRESET] Plugin chain import incomplete");
            }
        } else {
            ok = false;
            juce::Logger::writeToLog("[PRESET] Plugin chain import failed: plugins is not an array");
        }
    }

    // Output settings (monitor + main output volume)
    if (root->hasProperty("outputs")) {
        auto* outputs = root->getProperty("outputs").getDynamicObject();
        if (outputs) {
            auto& router = engine_.getOutputRouter();

            if (outputs->hasProperty("monitorVolume"))
                router.setVolume(OutputRouter::Output::Monitor,
                                 static_cast<float>((double)outputs->getProperty("monitorVolume")));
            if (outputs->hasProperty("outputVolume"))
                router.setVolume(OutputRouter::Output::Main,
                                 static_cast<float>((double)outputs->getProperty("outputVolume")));
            if (outputs->hasProperty("monitorEnabled")) {
                bool monEnabled = (!recovery || ok) && static_cast<bool>(outputs->getProperty("monitorEnabled"));
                router.setEnabled(OutputRouter::Output::Monitor, monEnabled);
                engine_.setMonitorEnabled(monEnabled);
            }

            if (outputs->hasProperty("monitorBufferSize")) {
                int bs = static_cast<int>(outputs->getProperty("monitorBufferSize"));
                if (bs > 0) {
                    auto result = engine_.setMonitorBufferSize(bs);
                    if (!result)
                        reportRestoreFailure("Monitor buffer restore failed: " + result.message);
                }
            }

            if (outputs->hasProperty("monitorDevice")) {
                juce::String monDevice = outputs->getProperty("monitorDevice").toString();
                if (monDevice.isNotEmpty()) {
                    auto result = engine_.setMonitorDevice(monDevice);
                    if (!result)
                        reportRestoreFailure("Monitor device restore failed: " + result.message);
                }
            }
        }
    }

    // Channel mode (1=mono, 2=stereo)
    if (root->hasProperty("channelMode"))
        engine_.setChannelMode(static_cast<int>(root->getProperty("channelMode")));

    // IPC output
    if (root->hasProperty("ipcEnabled"))
        engine_.setIpcEnabled((!recovery || ok) && static_cast<bool>(root->getProperty("ipcEnabled")));

    // Output mute state
    if (root->hasProperty("outputMuted"))
        engine_.setOutputMuted((recovery && !ok) || static_cast<bool>(root->getProperty("outputMuted")));

    engine_.rememberRestoredDeviceTargets(
        restoredDeviceType,
        restoredInputDevice,
        (outputNone || restoredOutputDevice == "None") ? juce::String{} : restoredOutputDevice,
        pendingInput, pendingOutput,
        deferInput && !monoRestoreFailed && !chainOnlyImport
            ? std::optional<bool>(restoresMonoInput) : std::nullopt);

    // Audit mode
    if (root->hasProperty("auditMode"))
        Log::setAuditMode(static_cast<bool>(root->getProperty("auditMode")));

    // Safety Guard state (legacy "safetyLimiter" key; missing key = defaults)
    // Legacy presets may omit Safety Volume fields, so reset those defaults
    // before applying optional values.
    engine_.setSafetyHeadroomEnabled(true);
    engine_.setSafetyHeadroomdB(-0.3f);
    if (auto* limiterObj = root->getProperty("safetyLimiter").getDynamicObject()) {
        auto& limiter = engine_.getSafetyLimiter();
        if (limiterObj->hasProperty("enabled"))
            limiter.setEnabled(static_cast<bool>(limiterObj->getProperty("enabled")));
        if (limiterObj->hasProperty("ceiling_dB"))
            limiter.setCeiling(static_cast<float>(static_cast<double>(limiterObj->getProperty("ceiling_dB"))));
        if (limiterObj->hasProperty("headroom_enabled"))
            engine_.setSafetyHeadroomEnabled(static_cast<bool>(limiterObj->getProperty("headroom_enabled")));
        if (limiterObj->hasProperty("headroom_dB"))
            engine_.setSafetyHeadroomdB(static_cast<float>(static_cast<double>(limiterObj->getProperty("headroom_dB"))));
    }

    if (onImportAppSettings && !onImportAppSettings(*root)) {
        ok = false;
        reportRestoreFailure("Application settings restore failed");
    }

    auto readyResult = engine_.ensureAudioDeviceReady();
    if (!readyResult)
        reportRestoreFailure("Audio device restore refresh failed: " + readyResult.message);

    if (!restoreWarnings.isEmpty() && onImportWarning)
        onImportWarning("Some settings could not be restored: "
                        + restoreWarnings.joinIntoString("; "));

    if (ok && deferPanic)
        *deferPanic = panic;
    else if (ok || recovery)
        commitImportedPanic(panic);
    return ok;
}

void PresetManager::importFromJSONTransactionalAsync(
    const juce::String& json,
    std::function<bool()> beforeChainCommit,
    std::function<bool()> rollbackExternalState,
    std::function<void(bool)> onComplete)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    const auto parsed = juce::JSON::parse(json);
    auto* root = parsed.getDynamicObject();
    if (transactionMute_ || !root || !isStructurallyValidPresetRoot(root)) {
        if (onComplete)
            onComplete(false);
        return;
    }

    const bool hasPluginChain = root->hasProperty("plugins");
    std::vector<TargetPlugin> targets;
    if (hasPluginChain) {
        auto* plugins = root->getProperty("plugins").getArray();
        targets = parseTargetPlugins(plugins);
        if (!plugins || targets.size() != static_cast<size_t>(plugins->size())
            || !resolveForLoad(targets)) {
            if (onComplete)
                onComplete(false);
            return;
        }
    }

    const auto previousJson = exportToJSON();
    const auto previousSettings = withoutPluginChain(previousJson);
    const auto targetSettings = withoutPluginChain(json);
    if (previousSettings.isEmpty() || targetSettings.isEmpty()) {
        if (onComplete)
            onComplete(false);
        return;
    }

    const auto restorePreviousSettings =
        [this, previousSettings, previousJson]() {
            const bool settingsRestored = importFromJSON(previousSettings);
            const bool chainStateRestored = importChainFromJSON(previousJson);
            if (settingsRestored && chainStateRestored)
                return true;
            juce::Logger::writeToLog(
                "[PRESET] Transaction rollback could not restore all settings/state");
            return false;
    };

    transactionMute_.emplace(engine_);
    const PendingPanic panic{static_cast<bool>(root->getProperty("muted")),
                             engine_.isOutputManuallyMuted()};
    auto finish = [this, panic, complete = std::move(onComplete)](bool ok) {
        if (ok)
            commitImportedPanic(panic);
        suppressPreload_.store(false, std::memory_order_release);
        triggerPreload();
        transactionMute_.reset();
        if (complete) complete(ok);
    };
    suppressPreload_.store(true, std::memory_order_release);
    preloadCache_.requestCancel();

    if (!importFromJSON(targetSettings)) {
        restorePreviousSettings();
        finish(false);
        return;
    }

    if (!hasPluginChain) {
        const bool externalCommitted = !beforeChainCommit
            || beforeChainCommit();
        if (!externalCommitted) {
            if (rollbackExternalState && !rollbackExternalState())
                juce::Logger::writeToLog(
                    "[PRESET] External-state rollback incomplete after commit failure");
            restorePreviousSettings();
        }
        finish(externalCommitted);
        return;
    }

    auto validationTargets = targets;
    auto requests = buildLoadRequests(std::move(targets));
    auto aliveFlag = alive_;
    engine_.getVSTChain().prepareChainAsync(
        std::move(requests),
        [this, validationTargets = std::move(validationTargets),
         beforeChainCommit = std::move(beforeChainCommit),
         rollbackExternalState = std::move(rollbackExternalState),
         restorePreviousSettings,
         finish = std::move(finish), aliveFlag](
             std::vector<VSTChain::PreloadedPlugin> prepared, bool ready) mutable {
            if (!aliveFlag->load(std::memory_order_acquire))
                return;

            if (!ready) {
                restorePreviousSettings();
                finish(false);
                return;
            }

            const bool externalCommitted = !beforeChainCommit
                || beforeChainCommit();
            if (!externalCommitted) {
                if (rollbackExternalState && !rollbackExternalState())
                    juce::Logger::writeToLog(
                        "[PRESET] External-state rollback incomplete after commit failure");
                restorePreviousSettings();
                finish(false);
                return;
            }

            auto& chain = engine_.getVSTChain();
            const bool swapped = chain.replaceChainWithPreloaded(
                std::move(prepared), nullptr, "transactional preset swap");
            const bool exactMatch = swapped && loadedChainMatchesTargets(
                validationTargets, chain, "transactional preset load");
            if (!exactMatch) {
                if (rollbackExternalState && !rollbackExternalState())
                    juce::Logger::writeToLog(
                        "[PRESET] External-state rollback incomplete after graph-swap failure");
                restorePreviousSettings();
                finish(false);
                return;
            }

            finish(true);
        },
        preloadCache_.makeJoinTask());
}

void PresetManager::loadPresetAsync(const juce::File& file,
                                    std::function<void(bool)> onComplete)
{
    const auto json = loadPresetJSONWithBackupFallback(file);
    if (json.isEmpty()) {
        if (onComplete)
            onComplete(false);
        return;
    }

    const auto fileName = file.getFileName();
    importFromJSONTransactionalAsync(
        json, nullptr, nullptr,
        [fileName, onComplete = std::move(onComplete)](bool ok) mutable {
            juce::Logger::writeToLog(ok
                ? "[PRESET] Loaded: " + fileName
                : "[PRESET] Transactional load failed: " + fileName);
            if (onComplete)
                onComplete(ok);
        });
}

bool PresetManager::isPresetFileStructurallyValid(const juce::File& file)
{
    return loadPresetJSONWithBackupFallback(file).isNotEmpty();
}

// Shared chain helpers

juce::String PresetManager::selectAsioRestoreDevice(const juce::String& inputDevice,
                                                    const juce::String& outputDevice)
{
    return inputDevice.isNotEmpty() ? inputDevice : outputDevice;
}

bool PresetManager::isAsioRestoreDeviceActive(
    const juce::String& restoredAsioDevice,
    const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    if (restoredAsioDevice.isEmpty())
        return true;

    return setup.inputDeviceName == restoredAsioDevice
        && setup.outputDeviceName == restoredAsioDevice;
}

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
juce::String PresetManager::selectAsioRestoreDeviceForTest(const juce::String& inputDevice,
                                                           const juce::String& outputDevice)
{
    return selectAsioRestoreDevice(inputDevice, outputDevice);
}

bool PresetManager::isAsioRestoreDeviceActiveForTest(
    const juce::String& restoredAsioDevice,
    const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    return isAsioRestoreDeviceActive(restoredAsioDevice, setup);
}

juce::BigInteger PresetManager::migrateLegacyMonoChannelMaskForTest(
    juce::BigInteger mask, int maxChannels)
{
    migrateLegacyMonoChannelMask(mask, maxChannels);
    return mask;
}

void PresetManager::configureChannelMaskRestoreForTest(
    int reportedInputChannels,
    int reportedOutputChannels,
    const juce::BigInteger& currentInputChannels,
    const juce::BigInteger& currentOutputChannels,
    std::function<ActionResult(
        const juce::AudioDeviceManager::AudioDeviceSetup&,
        const juce::String&)> applySetup)
{
    channelMaskRestoreOverrideEnabledForTest_ = true;
    reportedInputChannelsForTest_ = reportedInputChannels;
    reportedOutputChannelsForTest_ = reportedOutputChannels;
    currentInputChannelsForTest_ = currentInputChannels;
    currentOutputChannelsForTest_ = currentOutputChannels;
    applyChannelMaskSetupForTest_ = applySetup;
}
#endif

std::vector<PresetManager::TargetPlugin> PresetManager::parseTargetPlugins(
    const juce::Array<juce::var>* pluginsArray)
{
    std::vector<TargetPlugin> targets;
    if (!pluginsArray) return targets;

    for (auto& pluginVar : *pluginsArray) {
        if (auto* plugin = pluginVar.getDynamicObject()) {
            TargetPlugin t;
            t.name = plugin->getProperty("name").toString();
            t.path = plugin->getProperty("path").toString();
            t.bypassed = static_cast<bool>(plugin->getProperty("bypassed"));

            // Parse type field (backward compat: missing type = VST)
            auto typeStr = plugin->hasProperty("type")
                ? plugin->getProperty("type").toString()
                : juce::String("vst");
            if (typeStr == "builtin_filter")
                t.type = PluginSlot::Type::BuiltinFilter;
            else if (typeStr == "builtin_noise_removal")
                t.type = PluginSlot::Type::BuiltinNoiseRemoval;
            else if (typeStr == "builtin_noise_removal_dsp")
                t.type = PluginSlot::Type::BuiltinNoiseRemovalDSP;
            else if (typeStr == "builtin_auto_gain")
                t.type = PluginSlot::Type::BuiltinAutoGain;
            else
                t.type = PluginSlot::Type::VST;

            if (plugin->hasProperty("descXml")) {
                auto xmlStr = plugin->getProperty("descXml").toString();
                if (auto xml = juce::XmlDocument::parse(xmlStr))
                    t.hasDesc = t.desc.loadFromXml(*xml);
            }

            // A VST entry needs a stable load target. Treat empty objects and
            // entries with neither a valid description nor a path as malformed
            // so callers can reject the preset before applying audio/slot state.
            if (t.type == PluginSlot::Type::VST
                && !t.hasDesc
                && t.path.trim().isEmpty()) {
                continue;
            }

            if (plugin->hasProperty("state")) {
                auto stateStr = plugin->getProperty("state").toString();
                if (stateStr.isNotEmpty()) {
                    t.hasState = t.stateData.fromBase64Encoding(stateStr);
                    // MemoryBlock's legacy decoder is intentionally lenient.
                    // Require the canonical roundtrip so a parseable-but-
                    // corrupted state cannot suppress a valid preset backup.
                    if (!t.hasState || t.stateData.toBase64Encoding() != stateStr) {
                        juce::Logger::writeToLog(
                            "[PRESET] Plugin chain import failed: invalid plugin state encoding");
                        continue;
                    }
                }
            }
            targets.push_back(std::move(t));
        }
    }
    return targets;
}

bool PresetManager::resolveForLoad(std::vector<TargetPlugin>& targets)
{
    auto& chain = engine_.getVSTChain();
    if (!onRecoveryAvailable)
        return resolveTargets(targets, chain);

    RecoveryPlan plan;
    if (resolveTargets(targets, chain, false, &plan.problems))
        return true;

    plan.available = buildLoadRequests(std::move(targets));
    onRecoveryAvailable(std::move(plan));
    return false;
}

void PresetManager::loadTemporaryChain(RecoveryPlan plan, std::function<void(bool)> onComplete)
{
    auto& chain = engine_.getVSTChain();
    if (plan.available.empty() || plan.problems.isEmpty() || !chain.isStable()) {
        if (onComplete) onComplete(false);
        return;
    }

    suppressPreload_ = true;
    preloadCache_.requestCancel();
    chain.replaceChainAsync(std::move(plan.available),
        [this, alive = alive_, onComplete = std::move(onComplete)](bool swapped) {
            if (!alive->load()) return;
            if (swapped) {
                setActiveSlotInternal(-1, "temporary recovery");
                temporaryChain_ = true;
            }
            suppressPreload_ = false;
            if (onComplete) onComplete(swapped);
        },
        preloadCache_.makeJoinTask());
}

bool PresetManager::resolveTargets(std::vector<TargetPlugin>& targets, VSTChain& chain,
                                   bool synchronous, juce::StringArray* problems)
{
    if (std::none_of(targets.begin(), targets.end(), [](const TargetPlugin& target) {
            return target.type == PluginSlot::Type::VST;
        })) return true;
    auto known = chain.getKnownPlugins().getTypes();
    // A file opened by browsing may already be running without a scanner record.
    for (int i = 0; i < chain.getPluginCount(); ++i)
        if (const auto* slot = chain.getPluginSlot(i); slot && slot->type == PluginSlot::Type::VST)
            known.add(slot->desc);

    std::vector<size_t> unavailable;
    for (size_t index = 0; index < targets.size(); ++index) {
        auto& target = targets[index];
        if (target.type != PluginSlot::Type::VST) continue;
        auto resolved = preset_plugin::resolve(target.hasDesc ? &target.desc : nullptr, target.path, target.name, known);
        // A legacy path alone cannot identify a relocated plugin. Only inspect
        // an existing original that has no conflicting index or crash record.
        const auto atOriginal = [&](const juce::String& path) {
            return preset_plugin::sameLocation(target.path, path);
        };
        const auto& blocked = chain.getKnownPlugins().getBlacklistedFiles();
        if (!resolved && !target.hasDesc && juce::File::isAbsolutePath(target.path)
            && juce::File(target.path).exists()
            && std::none_of(blocked.begin(), blocked.end(), atOriginal)
            && std::none_of(known.begin(), known.end(), [&](const auto& type) { return atOriginal(type.fileOrIdentifier); })) {
            if (!synchronous) {
                target.pendingDescription = std::make_shared<juce::PluginDescription>();
                continue;
            }
            juce::OwnedArray<juce::PluginDescription> found;
            try {
                for (auto* format : chain.getFormatManager().getFormats())
                    if (format->fileMightContainThisPluginType(target.path))
                        format->findAllTypesForFile(found, target.path);
            } catch (...) {
                juce::Logger::writeToLog("[PRESET] Failed to inspect " + target.path);
                if (!problems) return false;
                problems->add(target.name.substring(0, 120) + " - plug-in inspection failed");
                unavailable.push_back(index);
                continue;
            }
            for (const auto* type : found) {
                if (target.name.isNotEmpty() && target.name != type->name) continue;
                if (resolved && !preset_plugin::sameDescription(*resolved, *type)) {
                    resolved.reset();
                    break;
                }
                resolved = *type;
            }
        }
        if (!resolved) {
            const auto error = "Cannot identify the saved plugin at " + target.path + ". Scan its installed location and retry.";
            juce::Logger::writeToLog("[PRESET] " + target.name + ": " + error);
            if (!problems) {
                if (chain.onPluginLoadFailed) chain.onPluginLoadFailed(target.name, error);
                return false;
            }
            const bool missing = juce::File::isAbsolutePath(target.path)
                && !juce::File(target.path).exists();
            const auto label = target.name.isEmpty() ? target.path : target.name;
            problems->add(label.replaceCharacters("\r\n", "  ").substring(0, 120)
                + (missing ? " - file missing" : " - no unique plug-in match"));
            unavailable.push_back(index);
            continue;
        }
        target.desc = *resolved;
        target.hasDesc = true;
        target.path = resolved->fileOrIdentifier;
        target.name = resolved->name;
    }
    for (auto i = unavailable.rbegin(); i != unavailable.rend(); ++i)
        targets.erase(targets.begin() + static_cast<std::ptrdiff_t>(*i));
    return unavailable.empty();
}

std::vector<VSTChain::PluginLoadRequest> PresetManager::buildLoadRequests(
    std::vector<TargetPlugin> targets)
{
    std::vector<VSTChain::PluginLoadRequest> requests;
    requests.reserve(targets.size());

    for (auto& target : targets) {
        VSTChain::PluginLoadRequest request;
        request.desc = target.desc;
        request.name = target.name;
        request.path = target.path;
        request.bypassed = target.bypassed;
        request.stateData = std::move(target.stateData);
        request.hasState = target.hasState;
        request.builtinType = target.type;
        request.pendingDescription = std::move(target.pendingDescription);

        requests.push_back(std::move(request));
    }

    return requests;
}

std::vector<PresetManager::TargetPlugin> PresetManager::parseSlotFile(int slotIndex)
{
    auto file = getSlotFile(slotIndex, BackupPolicy::readOnly);
    auto json = loadPresetJSONWithBackupFallback(file, true, BackupPolicy::readOnly);
    if (json.isEmpty()) return {};
    auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject()) return {};
    auto* root = parsed.getDynamicObject();
    if (!root || !root->hasProperty("plugins")) return {};
    return parseTargetPlugins(root->getProperty("plugins").getArray());
}

bool PresetManager::isSameChain(const std::vector<TargetPlugin>& targets, VSTChain& chain)
{
    if (static_cast<int>(targets.size()) != chain.getPluginCount())
        return false;

    for (int i = 0; i < static_cast<int>(targets.size()); ++i) {
        auto* slot = chain.getPluginSlot(i);
        auto& t = targets[static_cast<size_t>(i)];
        if (!slot) return false;

        // Type must match
        if (slot->type != t.type) return false;

        // Built-in processors: same type = same chain entry
        if (t.type != PluginSlot::Type::VST)
            continue;

        // Pending entries cannot take the fast path. After the worker returns,
        // compare its confirmed class just as strictly as a saved descriptor.
        const auto* desc = t.hasDesc ? &t.desc : t.pendingDescription.get();
        if (!desc || desc->pluginFormatName.isEmpty() || !preset_plugin::sameDescription(*desc, slot->desc))
            return false;
    }
    return true;
}

bool PresetManager::loadedChainMatchesTargets(const std::vector<TargetPlugin>& targets,
                                              VSTChain& chain,
                                              const char* context)
{
    if (isSameChain(targets, chain))
        return true;

    juce::String details = "expected=" + juce::String(static_cast<int>(targets.size()))
        + " actual=" + juce::String(chain.getPluginCount());
    juce::Logger::writeToLog("[PRESET] Partial chain import in "
        + juce::String(context ? context : "unknown") + ": " + details);
    return false;
}

bool PresetManager::cachedSlotMatchesTargets(const PluginPreloadCache::CachedSlot& cached,
                                             const std::vector<TargetPlugin>& targets)
{
    if (targets.size() != cached.entries.size())
        return false;

    for (size_t i = 0; i < targets.size(); ++i) {
        const auto& target = targets[i];
        const auto& entry = cached.entries[i];

        if (target.type != PluginSlot::Type::VST)
            return false;

        if (target.name != entry.name || target.path != entry.path)
            return false;

        if (!target.hasDesc || !preset_plugin::sameDescription(target.desc, entry.desc))
            return false;
    }

    return true;
}

std::vector<VSTChain::PreloadedPlugin> PresetManager::buildPreloadedPluginsFromCache(
    PluginPreloadCache::CachedSlot& cached,
    std::vector<TargetPlugin>& freshTargets)
{
    std::vector<VSTChain::PreloadedPlugin> preloaded;
    preloaded.reserve(cached.entries.size());

    for (size_t i = 0; i < cached.entries.size(); ++i) {
        auto& ce = cached.entries[i];

        VSTChain::PreloadedPlugin pp;
        pp.instance = std::move(ce.instance);
        pp.request.desc = ce.desc;
        pp.request.name = ce.name;
        pp.request.path = ce.path;
        pp.request.bypassed = ce.bypassed;
        pp.request.stateData = std::move(ce.stateData);
        pp.request.hasState = ce.hasState && pp.request.stateData.getSize() > 0;

        // cachedSlotMatchesTargets() validates exact order before this helper is
        // used. Consume fresh state by instance index so duplicate plugin names
        // do not all steal the first matching target's moved-out state block.
        if (i < freshTargets.size()) {
            auto& ft = freshTargets[i];
            if (ft.type == PluginSlot::Type::VST &&
                ft.name == ce.name &&
                ft.path == ce.path) {
                if (ft.hasDesc)
                    pp.request.desc = ft.desc;
                pp.request.bypassed = ft.bypassed;
                pp.request.stateData = ft.stateData;
                pp.request.hasState = ft.hasState && pp.request.stateData.getSize() > 0;
            }
        }

        preloaded.push_back(std::move(pp));
    }

    return preloaded;
}

void PresetManager::applyFastPath(const std::vector<TargetPlugin>& targets, VSTChain& chain)
{
    const VSTChain::ScopedPresetGapMeasurement gap(chain, "same-chain state restore");
    // Close DirectPipe's RT admission and drain rendering before state restore.
    // Callbacks still run but emit silence; nested bypass rebuilds cannot resume
    // them until this whole restore scope exits, including C++ exception unwinding.
    const VSTChain::ScopedProcessingSuspension suspension(chain);

    for (int i = 0; i < static_cast<int>(targets.size()); ++i) {
        auto& t = targets[static_cast<size_t>(i)];
        chain.setPluginBypassed(i, t.bypassed);
        if (t.hasState) {
            if (auto* slot = chain.getPluginSlot(i)) {
                // Use getProcessor() to handle both built-in and VST processors
                if (auto* proc = slot->getProcessor())
                    proc->setStateInformation(
                        t.stateData.getData(), static_cast<int>(t.stateData.getSize()));
            }
        }
    }

}

// Chain-only export/import

juce::String PresetManager::exportChainToJSON()
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("version", 4);
    root->setProperty("type", "chain");

    juce::Array<juce::var> plugins;
    auto& chain = engine_.getVSTChain();
    for (int i = 0; i < chain.getPluginCount(); ++i) {
        if (auto* slot = chain.getPluginSlot(i)) {
            auto plugin = std::make_unique<juce::DynamicObject>();
            plugin->setProperty("name", slot->name);
            plugin->setProperty("bypassed", slot->bypassed);

            // Type field for built-in vs VST
            switch (slot->type) {
                case PluginSlot::Type::BuiltinFilter:       plugin->setProperty("type", "builtin_filter"); break;
                case PluginSlot::Type::BuiltinNoiseRemoval: plugin->setProperty("type", "builtin_noise_removal"); break;
                case PluginSlot::Type::BuiltinNoiseRemovalDSP: plugin->setProperty("type", "builtin_noise_removal_dsp"); break;
                case PluginSlot::Type::BuiltinAutoGain:     plugin->setProperty("type", "builtin_auto_gain"); break;
                default:                                    plugin->setProperty("type", "vst"); break;
            }

            if (slot->type == PluginSlot::Type::VST) {
                // VST plugins: save path and description XML
                plugin->setProperty("path", slot->path);
                if (auto xml = slot->desc.createXml())
                    plugin->setProperty("descXml", xml->toString());
            }

            // State: use getProcessor() which returns the active processor (built-in or VST)
            if (auto* proc = slot->getProcessor()) {
                juce::MemoryBlock stateData;
                proc->getStateInformation(stateData);
                if (stateData.getSize() > 0)
                    plugin->setProperty("state", stateData.toBase64Encoding());
            }
            plugins.add(juce::var(plugin.release()));
        }
    }
    root->setProperty("plugins", plugins);

    return juce::JSON::toString(juce::var(root.release()), true);
}

bool PresetManager::importChainFromJSON(const juce::String& json, VSTChain::RecoveryPlan* recovery)
{
    auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject()) return false;

    auto* root = parsed.getDynamicObject();
    if (!root || !root->hasProperty("plugins")) return false;

    auto* pluginsArray = root->getProperty("plugins").getArray();
    if (!pluginsArray) return false;

    auto& chain = engine_.getVSTChain();
    auto targets = parseTargetPlugins(pluginsArray);
    if (targets.size() != static_cast<size_t>(pluginsArray->size())) {
        juce::Logger::writeToLog("[PRESET] Plugin chain import failed: malformed plugin entry");
        return false;
    }

    if (!resolveTargets(targets, chain, true, recovery ? &recovery->problems : nullptr)) {
        if (recovery && !recovery->problems.isEmpty())
            recovery->available = buildLoadRequests(std::move(targets));
        return false;
    }

    if (isSameChain(targets, chain)) {
        applyFastPath(targets, chain);
    } else if (!chain.replaceChainSync(buildLoadRequests(targets), recovery)) {
        return false;
    }

    if (!loadedChainMatchesTargets(targets, chain, "importChainFromJSON"))
        return false;

    // Bypass state validation force-sync runtime state to match saved state
    // (addresses v3.10.1 bypass corruption bug)
    for (size_t i = 0; i < targets.size() && static_cast<int>(i) < chain.getPluginCount(); ++i) {
        if (auto* slot = chain.getPluginSlot(static_cast<int>(i))) {
            if (slot->bypassed != targets[i].bypassed) {
                juce::Logger::writeToLog("[PRESET] Bypass mismatch on plugin "
                    + juce::String(static_cast<int>(i)) + " (" + targets[i].name
                    + "): saved=" + juce::String(targets[i].bypassed ? "true" : "false")
                    + ", actual=" + juce::String(slot->bypassed ? "true" : "false")
                    + " - forcing sync");
                chain.setPluginBypassed(static_cast<int>(i), targets[i].bypassed);
            }
        }
    }

    return true;
}

// Quick Preset Slots

juce::File PresetManager::getSlotFile(int slotIndex, BackupPolicy policy)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return {};
    auto dir = ControlMappingStore::getConfigDirectory().getChildFile("Slots");
    if (policy == BackupPolicy::repairPrimary) dir.createDirectory();

    // Auto slot (index 5) uses a special filename
    if (slotIndex == 5) {
        return dir.getChildFile("slot_Auto.dppreset");
    }

    auto newFile = dir.getChildFile("slot_" + juce::String::charToString(slotLabel(slotIndex)) + ".dppreset");

    // Migrate the complete legacy numeric family
    // (slot_65.dppreset[.bak|.backup] -> slot_A.dppreset). A previous atomic
    // write can legitimately leave only a backup after a crash, so checking
    // just the legacy primary would make an occupied slot impossible to load
    // or include in a full backup.
    if (!fileFamilyExists(newFile)) {
        const auto oldFile = getLegacyNumericSlotFile(slotIndex);
        if (policy == BackupPolicy::readOnly)
            return oldFile != juce::File{} && fileFamilyExists(oldFile) ? oldFile : newFile;
        auto legacyJson = loadPresetJSONWithBackupFallback(oldFile, true);
        if (legacyJson.isNotEmpty()) {
            if (atomicWriteFile(newFile, legacyJson)) {
                if (!deleteFileFamily(oldFile)) {
                    juce::Logger::writeToLog("[PRESET] Migrated legacy slot but could not remove every old file: "
                        + oldFile.getFileName());
                }
            } else {
                juce::Logger::writeToLog("[PRESET] Failed to migrate legacy slot family: "
                    + oldFile.getFileName());
            }
        }
    }

    return newFile;
}

bool PresetManager::saveSlot(int slotIndex)
{
    if (startupProtected_) return false;
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;

    // Saving an empty live graph is not a request to erase a user's slot
    // or its last good copies. Only explicit slot deletion clears the family.
    if (engine_.getVSTChain().getPluginCount() == 0) {
        if (activeSlot_ == slotIndex && slotFileFamilyExists(slotIndex))
            setActiveSlotInternal(-1, "preserve occupied slot on empty graph");
        return true;
    }

    auto file = getSlotFile(slotIndex);
    auto json = exportChainToJSON();
    if (json.isEmpty()) return false;

    // Inject slot name into JSON
    auto slotName = slotNames_[static_cast<size_t>(slotIndex)];
    {
        auto parsed = juce::JSON::parse(json);
        if (auto* obj = parsed.getDynamicObject()) {
            obj->setProperty("name", slotName);  // empty string clears the name
            json = juce::JSON::toString(juce::var(obj), true);
        }
    }

    // Stage the new slot and keep the previous file as a recovery copy.
    // If the final move fails, atomicWriteFile attempts to restore the backup.
    bool ok = atomicWriteFile(file, json);
    if (ok) {
        setActiveSlotInternal(slotIndex, "saveSlot");
        // Invalidate cache only if chain STRUCTURE changed (names/paths/order).
        // Parameter-only changes (bypass, state) don't need invalidation because
        // loadSlotAsync re-reads fresh state from the file at load time.
        // This avoids clearing the cache on every auto-save or bypass toggle.
        {
            auto& chain = engine_.getVSTChain();
            int count = chain.getPluginCount();
            std::vector<std::pair<juce::String, juce::String>> structure;
            structure.reserve(static_cast<size_t>(count));
            for (int i = 0; i < count; ++i) {
                if (auto* slot = chain.getPluginSlot(i))
                    structure.push_back({slot->name, slot->path});
            }
            auto* device = engine_.getDeviceManager().getCurrentAudioDevice();
            double sr = device ? device->getCurrentSampleRate() : 0;
            int bs = device ? device->getCurrentBufferSizeSamples() : 0;
            if (!preloadCache_.isCachedWithStructure(slotIndex, sr, bs, structure))
                preloadCache_.invalidateSlot(slotIndex);
        }
        slotOccupiedCache_[static_cast<size_t>(slotIndex)] = true;
        juce::String bypassStr;
        auto& chain = engine_.getVSTChain();
        for (int i = 0; i < chain.getPluginCount(); ++i) {
            if (auto* slot = chain.getPluginSlot(i))
                bypassStr += (slot->bypassed ? "T" : "F") + juce::String(i < chain.getPluginCount() - 1 ? "," : "");
        }
        juce::Logger::writeToLog("[PRESET] Saved slot "
            + juce::String::charToString(slotLabel(slotIndex))
            + ": " + juce::String(chain.getPluginCount()) + " plugins"
            + ", bypass=[" + bypassStr + "]"
            + ", size=" + juce::String(json.getNumBytesAsUTF8()) + "bytes");
    }
    return ok;
}

bool PresetManager::loadSlot(int slotIndex, VSTChain::RecoveryPlan* recovery,
                             juce::var* loadedPlugins)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;
    juce::Logger::writeToLog("[PRESET] Loading slot " + juce::String::charToString(slotLabel(slotIndex)));

    const auto policy = startupProtected_ || recovery ? BackupPolicy::readOnly : BackupPolicy::repairPrimary;
    auto json = loadPresetJSONWithBackupFallback(getSlotFile(slotIndex, policy), true, policy);
    if (json.isEmpty()) return false;

    bool ok = importChainFromJSON(json, recovery);
    if (ok) {
        setActiveSlotInternal(slotIndex, "loadSlot");
        // Reuse the imported JSON so a subsequent disk change cannot alter the snapshot.
        auto parsed = juce::JSON::parse(json);
        if (auto* root = parsed.getDynamicObject()) {
            if (loadedPlugins != nullptr)
                *loadedPlugins = root->getProperty("plugins");
            if (root->hasProperty("name"))
                slotNames_[static_cast<size_t>(slotIndex)] = root->getProperty("name").toString();
            else
                slotNames_[static_cast<size_t>(slotIndex)] = juce::String();
        }
        juce::String bypassStr;
        auto& chain = engine_.getVSTChain();
        for (int i = 0; i < chain.getPluginCount(); ++i) {
            if (auto* slot = chain.getPluginSlot(i))
                bypassStr += (slot->bypassed ? "T" : "F") + juce::String(i < chain.getPluginCount() - 1 ? "," : "");
        }
        juce::Logger::writeToLog("[PRESET] Loaded slot "
            + juce::String::charToString(slotLabel(slotIndex))
            + ": " + juce::String(chain.getPluginCount()) + " plugins"
            + ", bypass=[" + bypassStr + "]");
    }
    return ok;
}

void PresetManager::loadSlotAsync(int slotIndex, std::function<void(bool)> onComplete)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) {
        if (onComplete) onComplete(false);
        return;
    }

    Log::audit("PRESET", "loadSlotAsync called: slot=" + juce::String(slotIndex)
        + " activeSlot=" + juce::String(activeSlot_));

    const auto policy = startupProtected_ ? BackupPolicy::readOnly : BackupPolicy::repairPrimary;
    auto json = loadPresetJSONWithBackupFallback(getSlotFile(slotIndex, policy), true, policy);
    if (json.isEmpty()) {
        if (onComplete) onComplete(false);
        return;
    }

    auto parsed = juce::JSON::parse(json);
    if (!parsed.isObject()) {
        if (onComplete) onComplete(false);
        return;
    }

    auto* root = parsed.getDynamicObject();
    if (!root || !root->hasProperty("plugins")) {
        if (onComplete) onComplete(false);
        return;
    }

    auto* pluginsArray = root->getProperty("plugins").getArray();
    if (!pluginsArray) {
        if (onComplete) onComplete(false);
        return;
    }

    auto& chain = engine_.getVSTChain();
    auto targets = parseTargetPlugins(pluginsArray);
    if (targets.size() != static_cast<size_t>(pluginsArray->size())) {
        juce::Logger::writeToLog("[PRESET] Async slot load rejected malformed plugin entry");
        if (onComplete) onComplete(false);
        return;
    }

    if (!resolveForLoad(targets)) {
        if (onComplete) onComplete(false);
        return;
    }

    const juce::String targetSlotName = root->hasProperty("name")
        ? root->getProperty("name").toString()
        : juce::String{};

    // Same structure: synchronous state restore; duration depends on the plug-ins.
    if (isSameChain(targets, chain)) {
        applyFastPath(targets, chain);
        juce::Logger::writeToLog("[PRESET] Slot " + juce::String::charToString(slotLabel(slotIndex)) + ": fast path (" + juce::String(targets.size()) + " plugins)");
        setActiveSlotInternal(slotIndex, "loadSlotAsync fast path");
        slotNames_[static_cast<size_t>(slotIndex)] = targetSlotName;
        if (onComplete) onComplete(true);
        // Defer preload to avoid blocking message thread
        auto alivePreload = alive_;
        juce::MessageManager::callAsync([this, alivePreload]() {
            if (!alivePreload->load()) return;
            if (suppressPreload_.load()) return;  // async load in progress, skip
            triggerPreload();
        });
        return;
    }

    // Cache path: skip DLL construction, then suspend for staging/state/commit.
    // Cache hits do not promise a fixed switching time or uninterrupted audio.
    // Take a compatible slot under the cache lock while the worker may still be running.
    // Validate it against the current file before applying the latest parameter state.
    {
        auto* device = engine_.getDeviceManager().getCurrentAudioDevice();
        double sr = device ? device->getCurrentSampleRate() : 48000.0;
        int bs = device ? device->getCurrentBufferSizeSamples() : 128;
        Log::audit("PRESET", "Cache check: slot=" + juce::String(slotIndex)
            + " sr=" + juce::String(static_cast<int>(sr)) + " bs=" + juce::String(bs));
        auto cached = preloadCache_.take(slotIndex, sr, bs);
        // Re-read fresh state from file (for both validation and state refresh)
        std::vector<TargetPlugin> freshTargets;
        if (cached) {
            Log::audit("PRESET", "Cache hit: " + juce::String(static_cast<int>(cached->entries.size()))
                + " entries, cacheSR=" + juce::String(static_cast<int>(cached->sampleRate))
                + " cacheBS=" + juce::String(cached->blockSize));

            freshTargets = parseSlotFile(slotIndex);

            // Structural mismatch: cache has different plugins than file.
            // This happens when plugins were added/removed/moved after the cache
            // was populated. Discard stale cache and fall through to slow path.
            if (!resolveTargets(freshTargets, chain) || !cachedSlotMatchesTargets(*cached, freshTargets)) {
                Log::audit("PRESET", "Cache stale: cached=" + juce::String(static_cast<int>(cached->entries.size()))
                    + " file=" + juce::String(static_cast<int>(freshTargets.size()))
                    + " - discarding cache, using slow path");
                cached.reset();  // destroy stale instances (we're on message thread, safe)
                // Fall through to slow/async path below
            }
        }
        if (cached) {
            // Request preload stop (non-blocking) thread will finish current plugin then exit
            preloadCache_.requestCancel();

            auto preloaded = buildPreloadedPluginsFromCache(*cached, freshTargets);

            const int preparedCount = static_cast<int>(preloaded.size());
            juce::Logger::writeToLog("[PRESET] Slot " + juce::String::charToString(slotLabel(slotIndex))
                + ": cache hit (" + juce::String(preparedCount) + " plugins)");

            const bool swapped = chain.replaceChainWithPreloaded(
                std::move(preloaded), nullptr);
            if (!swapped) {
                Log::audit("PRESET", "Cache swap failed for slot " + juce::String(slotIndex)
                    + " - using async load path");
                cached.reset();
            } else {
                const bool exactMatch = loadedChainMatchesTargets(
                    freshTargets, chain, "loadSlotAsync cache");
                if (exactMatch) {
                    setActiveSlotInternal(slotIndex, "loadSlotAsync cache");
                    slotNames_[static_cast<size_t>(slotIndex)] = targetSlotName;
                }
                if (onComplete)
                    onComplete(exactMatch);
                // Defer preload restart triggerPreload is non-blocking (old thread
                // joined on new preload thread, not message thread).
                auto alivePreload = alive_;
                juce::MessageManager::callAsync([this, alivePreload]() {
                    if (!alivePreload->load()) return;
                    if (suppressPreload_.load()) return;  // async load in progress, skip
                    triggerPreload();
                });
                return;
            }
        }
    }

    // Cache miss. Prepare the replacement while the current chain stays live.
    Log::audit("PRESET", "Cache miss for slot " + juce::String(slotIndex) + " - using async load path");
    // Suppress deferred triggerPreloads from earlier cache-hit switches.
    // Without this, those deferred callAsyncs start new preload threads
    // that block the load worker's preload join.
    suppressPreload_ = true;
    // Signal cancellation now. The loader handles the bounded wait for the
    // previous preload in its preWork callback.
    preloadCache_.requestCancel();

    auto validationTargets = targets;
    auto requests = buildLoadRequests(std::move(targets));

    // External plug-ins are created on the loader thread except on macOS, where creation uses the message thread.
    juce::Logger::writeToLog("[PRESET] Slot " + juce::String::charToString(slotLabel(slotIndex))
        + ": full reload (" + juce::String(requests.size()) + " plugins)");

    const int slot = slotIndex;
    auto aliveFlag = alive_;
    chain.replaceChainAsync(std::move(requests),
        [this, slot, targetSlotName,
         validationTargets = std::move(validationTargets),
         onComplete, aliveFlag](bool swapped) mutable {
            if (!aliveFlag->load()) return;
            const bool exactMatch = swapped && loadedChainMatchesTargets(
                validationTargets, engine_.getVSTChain(), "loadSlotAsync async");
            if (exactMatch) {
                setActiveSlotInternal(slot, "loadSlotAsync async");
                slotNames_[static_cast<size_t>(slot)] = targetSlotName;
            }
            suppressPreload_ = false;  // allow deferred triggerPreloads again
            if (onComplete) onComplete(exactMatch);
            triggerPreload();
        },
        // preWork: cancel + join preload thread on background thread (avoids blocking message thread)
        preloadCache_.makeJoinTask());
}

bool PresetManager::copySlot(int fromSlot, int toSlot)
{
    if (startupProtected_) return false;
    if (fromSlot < 0 || fromSlot >= kNumSlots) return false;
    if (toSlot < 0 || toSlot >= kNumSlots) return false;
    if (fromSlot == toSlot) return false;

    auto srcFile = getSlotFile(fromSlot);
    auto dstFile = getSlotFile(toSlot);
    const bool sourceFamilyExists = slotFileFamilyExists(fromSlot);
    auto srcJson = loadPresetJSONWithBackupFallback(srcFile, true);

    // Empty source clear destination
    if (srcJson.isEmpty()) {
        // Existing-but-unreadable is corruption, not an intentionally empty
        // slot. Never destroy a valid destination in that case.
        if (sourceFamilyExists) {
            juce::Logger::writeToLog("[PRESET] Refusing to copy unreadable slot "
                + juce::String::charToString(slotLabel(fromSlot)));
            return false;
        }

        if (!deleteSlotFileFamily(toSlot)) {
            juce::Logger::writeToLog("[PRESET] Failed to clear destination slot "
                + juce::String::charToString(slotLabel(toSlot)));
            return false;
        }
        preloadCache_.invalidateSlot(toSlot);
        slotOccupiedCache_[static_cast<size_t>(toSlot)] = false;
        slotNames_[static_cast<size_t>(toSlot)] = {};
        juce::Logger::writeToLog("[PRESET] Copied empty slot "
            + juce::String::charToString(slotLabel(fromSlot)) + " -> " + juce::String::charToString(slotLabel(toSlot)) + " (cleared)");
        return true;
    }

    bool ok = atomicWriteFile(dstFile, srcJson);
    if (ok) {
        // Remove stale backup of destination (it no longer matches the copied data)
        deleteSlotBackupFiles(toSlot);
        preloadCache_.invalidateSlot(toSlot);
        slotOccupiedCache_[static_cast<size_t>(toSlot)] = true;
        slotNames_[static_cast<size_t>(toSlot)] = slotNames_[static_cast<size_t>(fromSlot)];
        juce::Logger::writeToLog("[PRESET] Copied slot "
            + juce::String::charToString(slotLabel(fromSlot)) + " -> " + juce::String::charToString(slotLabel(toSlot)));
    }
    return ok;
}

bool PresetManager::deleteSlot(int slotIndex)
{
    if (startupProtected_) return false;
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;
    if (!slotFileFamilyExists(slotIndex)) return false;

    bool ok = deleteSlotFileFamily(slotIndex);
    if (ok) {
        // If we deleted the active slot, clear activeSlot
        if (activeSlot_ == slotIndex)
            setActiveSlotInternal(-1, "deleteSlot");
        preloadCache_.invalidateSlot(slotIndex);
        slotOccupiedCache_[static_cast<size_t>(slotIndex)] = false;
        slotNames_[static_cast<size_t>(slotIndex)] = {};
        juce::Logger::writeToLog("[PRESET] Deleted slot " + juce::String::charToString(slotLabel(slotIndex)));
    }
    return ok;
}

bool PresetManager::isSlotOccupied(int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;
    return slotOccupiedCache_[static_cast<size_t>(slotIndex)];
}

bool PresetManager::querySlotOccupied(int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;
    return slotFileFamilyExists(slotIndex);
}

void PresetManager::refreshSlotOccupancyCache()
{
    for (int i = 0; i < kNumSlots; ++i)
        slotOccupiedCache_[static_cast<size_t>(i)] = querySlotOccupied(i);
}

void PresetManager::triggerPreload(std::function<void()> onComplete)
{
    auto& chain = engine_.getVSTChain();
    double sr = 48000.0;  // will be overridden from chain
    int bs = 128;

    // Get current SR/BS from the engine's audio device
    auto* device = engine_.getDeviceManager().getCurrentAudioDevice();
    if (device) {
        sr = device->getCurrentSampleRate();
        bs = device->getCurrentBufferSizeSamples();
    }

    preloadCache_.preloadAllSlots(
        activeSlot_, sr, bs,
        chain.getFormatManager(),
        chain.getKnownPlugins(),
        [](int slotIndex) -> juce::String {
            return loadPresetJSONWithBackupFallback(getSlotFile(slotIndex, BackupPolicy::readOnly),
                                                    true, BackupPolicy::readOnly);
        },
        std::move(onComplete));
}

void PresetManager::invalidatePreloadCache()
{
    preloadCache_.invalidateAll();
}

void PresetManager::clearPreloadCache()
{
    suppressPreload_ = false;
    preloadCache_.clearAll();
}

void PresetManager::clearRuntimeSlotState()
{
    setActiveSlotInternal(-1, "clearRuntimeSlotState");
    slotOccupiedCache_.fill(false);
    for (auto& name : slotNames_)
        name = {};
    clearPreloadCache();
}

// Slot Names

juce::String PresetManager::getSlotName(int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return {};
    return slotNames_[static_cast<size_t>(slotIndex)];
}

bool PresetManager::setSlotName(int slotIndex, const juce::String& name)
{
    if (startupProtected_) return false;
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;
    if (slotIndex == 5) return false;  // Auto slot (index 5) name is fixed - not renameable
    const auto trimmedName = name.trim();

    // Persist name to slot file (re-save if file exists)
    auto file = getSlotFile(slotIndex);
    if (fileFamilyExists(file)) {
        auto json = loadPresetJSONWithBackupFallback(file, true);
        if (json.isEmpty())
            return false;
        auto parsed = juce::JSON::parse(json);
        if (auto* obj = parsed.getDynamicObject()) {
            if (trimmedName.isEmpty())
                obj->removeProperty("name");
            else
                obj->setProperty("name", trimmedName);
            if (!atomicWriteFile(file, juce::JSON::toString(juce::var(obj), true))) {
                Log::warn("PRESET", "Failed to save slot name");
                return false;
            }
        } else {
            return false;
        }
    }
    slotNames_[static_cast<size_t>(slotIndex)] = trimmedName;
    juce::Logger::writeToLog("[PRESET] Renamed slot " + juce::String::charToString(slotLabel(slotIndex))
        + " -> \"" + trimmedName + "\"");
    return true;
}

juce::String PresetManager::getSlotDisplayName(int slotIndex) const
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) return {};
    // Auto slot (index 5) always displays as "Auto"
    if (slotIndex == 5) return "Auto";
    auto label = juce::String::charToString(slotLabel(slotIndex));
    auto name = slotNames_[static_cast<size_t>(slotIndex)];
    if (name.isEmpty()) return label;
    // Truncate to ~8 chars for button fit
    if (name.length() > 8)
        name = name.substring(0, 8) + "..";
    return label + "|" + name;
}

void PresetManager::loadSlotNames()
{
    for (auto& name : slotNames_)
        name = {};

    for (int i = 0; i < kNumSlots; ++i) {
        auto file = getSlotFile(i, BackupPolicy::readOnly);
        if (!fileFamilyExists(file))
            continue;
        auto json = loadPresetJSONWithBackupFallback(file, true, BackupPolicy::readOnly);
        if (json.isEmpty()) continue;
        auto parsed = juce::JSON::parse(json);
        if (auto* root = parsed.getDynamicObject()) {
            if (root->hasProperty("name"))
                slotNames_[static_cast<size_t>(i)] = root->getProperty("name").toString();
        }
    }
}

// Slot Export/Import

bool PresetManager::exportSlot(int slotIndex)
{
    if (startupProtected_) return false;
    if (slotIndex < 0 || slotIndex >= kNumSlots) return false;

    // If this is the active slot, save current state first
    if (activeSlot_ == slotIndex && !saveSlot(slotIndex)) {
        Log::warn("PRESET", "Slot export aborted because the active slot could not be saved");
        return false;
    }

    auto srcFile = getSlotFile(slotIndex);
    auto srcJson = loadPresetJSONWithBackupFallback(srcFile, true);
    if (srcJson.isEmpty()) return false;

    auto defaultName = "slot_" + juce::String::charToString(slotLabel(slotIndex));
    auto name = getSlotName(slotIndex);
    if (name.isNotEmpty())
        defaultName = name;

    auto chooser = std::make_shared<juce::FileChooser>(
        "Export Slot " + juce::String::charToString(slotLabel(slotIndex)),
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile(defaultName + ".dpchain"),
        "*.dpchain");

    chooser->launchAsync(juce::FileBrowserComponent::saveMode
                         | juce::FileBrowserComponent::canSelectFiles,
                         [srcJson, slotIndex, chooser](const juce::FileChooser& fc) {
        auto dest = fc.getResult();
        if (dest == juce::File()) return;
        if (!dest.hasFileExtension(".dpchain"))
            dest = dest.withFileExtension(".dpchain");
        if (!atomicWriteFile(dest, srcJson)) {
            juce::Logger::writeToLog("[PRESET] Failed to export slot "
                + juce::String::charToString(PresetManager::slotLabel(slotIndex))
                + " to " + dest.getFileName());
            juce::AlertWindow::showMessageBoxAsync(
                juce::MessageBoxIconType::WarningIcon,
                "Export Failed",
                "DirectPipe could not write the slot export file.");
            return;
        }
        juce::Logger::writeToLog("[PRESET] Exported slot "
            + juce::String::charToString(PresetManager::slotLabel(slotIndex))
            + " to " + dest.getFileName());
    });
    return true;
}

void PresetManager::importSlot(int slotIndex, std::function<void(bool)> onComplete)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots) {
        if (onComplete) onComplete(false);
        return;
    }

    auto chooser = std::make_shared<juce::FileChooser>(
        "Import to Slot " + juce::String::charToString(slotLabel(slotIndex)),
        juce::File::getSpecialLocation(juce::File::userDesktopDirectory),
        "*.dpchain;*.dppreset");

    auto aliveFlag = alive_;
    chooser->launchAsync(juce::FileBrowserComponent::openMode
                         | juce::FileBrowserComponent::canSelectFiles,
                         [this, slotIndex, aliveFlag, onComplete, chooser](const juce::FileChooser& fc) {
        if (!aliveFlag->load()) return;
        auto srcFile = fc.getResult();
        if (srcFile == juce::File() || !srcFile.existsAsFile()) {
            if (onComplete) onComplete(false);
            return;
        }
        if (activeSlot_ == slotIndex) {
            importSlotFromFileAsync(slotIndex, srcFile, onComplete);
            return;
        }

        const bool imported = importSlotFromFile(slotIndex, srcFile);
        if (onComplete)
            onComplete(imported);
    });
}

bool PresetManager::importSlotFromFile(int slotIndex, const juce::File& srcFile)
{
    if (startupProtected_) return false;
    if (slotIndex < 0 || slotIndex >= kNumSlots || !srcFile.existsAsFile())
        return false;

    // Active destinations require the asynchronous prepare/commit/swap path.
    // Refuse the synchronous API instead of falling back to destructive reload.
    if (activeSlot_ == slotIndex) {
        Log::warn("PRESET", "Synchronous active-slot import was rejected");
        return false;
    }

    const auto json = srcFile.loadFileAsString();
    if (!isChainJSONStructurallyValid(json))
        return false;
    const auto parsed = juce::JSON::parse(json);
    const auto* root = parsed.getDynamicObject();

    auto dstFile = getSlotFile(slotIndex);
    if (!atomicWriteFile(dstFile, json, isChainJSONStructurallyValid))
        return false;

    preloadCache_.invalidateSlot(slotIndex);

    // Keep the previous readable copy for recovery.
    slotOccupiedCache_[static_cast<size_t>(slotIndex)] = true;
    if (root->hasProperty("name"))
        slotNames_[static_cast<size_t>(slotIndex)] = root->getProperty("name").toString();
    else
        slotNames_[static_cast<size_t>(slotIndex)] = {};

    juce::Logger::writeToLog("[PRESET] Imported slot "
        + juce::String::charToString(slotLabel(slotIndex))
        + " from " + srcFile.getFileName());
    return true;
}

void PresetManager::importSlotFromFileAsync(
    int slotIndex, const juce::File& srcFile, std::function<void(bool)> onComplete)
{
    if (startupProtected_ || slotIndex < 0 || slotIndex >= kNumSlots
        || activeSlot_ != slotIndex || !srcFile.existsAsFile()) {
        if (onComplete)
            onComplete(false);
        return;
    }

    const auto json = srcFile.loadFileAsString();
    if (!isChainJSONStructurallyValid(json)) {
        if (onComplete)
            onComplete(false);
        return;
    }

    applyActiveSlotTransactionAsync(slotIndex, json, false, std::move(onComplete));
}

void PresetManager::copySlotToActiveAsync(
    int fromSlot, int toSlot, std::function<void(bool)> onComplete)
{
    if (startupProtected_ || fromSlot < 0 || fromSlot >= kNumSlots
        || toSlot < 0 || toSlot >= kNumSlots
        || fromSlot == toSlot || activeSlot_ != toSlot) {
        if (onComplete)
            onComplete(false);
        return;
    }

    const bool sourceExists = slotFileFamilyExists(fromSlot);
    const auto sourceJson = loadPresetJSONWithBackupFallback(getSlotFile(fromSlot), true);
    if (sourceJson.isEmpty()) {
        if (sourceExists) {
            if (onComplete)
                onComplete(false);
            return;
        }

        applyActiveSlotTransactionAsync(
            toSlot,
            R"({"version":4,"type":"chain","plugins":[]})",
            true,
            std::move(onComplete));
        return;
    }

    applyActiveSlotTransactionAsync(toSlot, sourceJson, false, std::move(onComplete));
}

void PresetManager::applyActiveSlotTransactionAsync(
    int slotIndex, juce::String json, bool deleteDestination,
    std::function<void(bool)> onComplete)
{
    if (slotIndex < 0 || slotIndex >= kNumSlots || activeSlot_ != slotIndex) {
        if (onComplete)
            onComplete(false);
        return;
    }

    auto parsed = juce::JSON::parse(json);
    auto* root = parsed.getDynamicObject();
    auto* plugins = root ? root->getProperty("plugins").getArray() : nullptr;
    if (!parsed.isObject() || !root || !plugins) {
        if (onComplete)
            onComplete(false);
        return;
    }

    auto targets = parseTargetPlugins(plugins);
    if (targets.size() != static_cast<size_t>(plugins->size())
        || !resolveForLoad(targets)) {
        if (onComplete)
            onComplete(false);
        return;
    }

    std::vector<FileSnapshot> fileSnapshots;
    if (!captureSlotFileFamily(slotIndex, fileSnapshots)) {
        Log::warn("PRESET", "Could not snapshot active destination before transaction");
        if (onComplete)
            onComplete(false);
        return;
    }

    const auto importedName = deleteDestination || !root->hasProperty("name")
        ? juce::String{}
        : root->getProperty("name").toString();
    auto requests = buildLoadRequests(std::move(targets));
    auto& chain = engine_.getVSTChain();
    auto aliveFlag = alive_;

    suppressPreload_.store(true, std::memory_order_release);
    preloadCache_.requestCancel();

    chain.prepareChainAsync(
        std::move(requests),
        [this, slotIndex, json = std::move(json), deleteDestination,
         importedName, fileSnapshots = std::move(fileSnapshots),
         onComplete = std::move(onComplete), aliveFlag]
        (std::vector<VSTChain::PreloadedPlugin> prepared, bool ready) mutable
        {
            if (!aliveFlag->load(std::memory_order_acquire))
                return;

            auto finish = [this, &onComplete](bool ok) {
                suppressPreload_.store(false, std::memory_order_release);
                triggerPreload();
                if (onComplete)
                    onComplete(ok);
            };

            if (!ready) {
                Log::warn("PRESET", "Active slot transaction preparation failed; keeping current slot");
                finish(false);
                return;
            }

            const bool diskCommitted = deleteDestination
                ? deleteSlotFileFamily(slotIndex)
                : atomicWriteFile(getSlotFile(slotIndex), json, isChainJSONStructurallyValid);
            if (!diskCommitted) {
                if (!restoreSlotFileFamily(fileSnapshots))
                    Log::warn("PRESET", "Active slot disk rollback was incomplete after commit failure");
                finish(false);
                return;
            }

            auto& liveChain = engine_.getVSTChain();
            if (!liveChain.replaceChainWithPreloaded(std::move(prepared), nullptr, "active slot replacement")) {
                if (!restoreSlotFileFamily(fileSnapshots))
                    Log::warn("PRESET", "Active slot disk rollback was incomplete after swap failure");
                refreshSlotOccupancyCache();
                loadSlotNames();
                preloadCache_.invalidateSlot(slotIndex);
                finish(false);
                return;
            }

            setActiveSlotInternal(slotIndex, "active slot transaction");
            slotOccupiedCache_[static_cast<size_t>(slotIndex)] = !deleteDestination;
            slotNames_[static_cast<size_t>(slotIndex)] = importedName;
            preloadCache_.invalidateSlot(slotIndex);
            juce::Logger::writeToLog("[PRESET] Active slot transaction committed: "
                + formatSlotForLog(slotIndex));
            finish(true);
        },
        preloadCache_.makeJoinTask());
}

} // namespace directpipe
