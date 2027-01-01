// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 LiveTrack

#include "StartupRecovery.h"
#include "../Platform/WindowsMicLevelKeeper.h"
#include "../UI/PresetManager.h"
#include <cmath>
#include <limits>

namespace directpipe {
namespace {
bool invalidMicHold(const juce::var& value)
{
    WindowsMicLevelKeeper::Preferences parsed;
    juce::String error;
    return value.hasProperty("windowsMicLevelHold")
        && !WindowsMicLevelKeeper::parsePreferences(value["windowsMicLevelHold"], parsed, error);
}

bool positiveNumber(const juce::var& value, bool integerOnly)
{
    if (!value.isInt() && !value.isInt64() && (integerOnly || !value.isDouble())) return false;
    const auto number = static_cast<double>(value);
    return std::isfinite(number) && number > 0 && number <= (std::numeric_limits<int>::max)();
}

bool validChannels(const juce::var& value, const char* key, bool single)
{
    if (!value.hasProperty(key)) return !single;
    const auto* indices = value[key].getArray();
    if (!indices || (single && indices->size() != 1)) return false;
    juce::BigInteger seen;
    for (const auto& entry : *indices) {
        if (!entry.isInt() && !entry.isInt64()) return false;
        const auto index = static_cast<juce::int64>(entry);
        if (index < 0 || index >= PresetManager::kUnknownChannelLayoutValidationLimit
            || seen[static_cast<int>(index)]) return false;
        seen.setBit(static_cast<int>(index));
    }
    return true;
}

juce::Array<juce::File> family(const juce::File& primary)
{
    const auto name = primary.getFileName();
    return { primary, primary.getSiblingFile(name + ".bak"), primary.getSiblingFile(name + ".backup") };
}
} // namespace

bool StartupRecovery::isCompleteSetup(const juce::String& json)
{
    const auto value = juce::JSON::parse(json);
    // A slot can have a version and valid plugins even when its type marker is absent.
    return value.isObject() && value["type"].toString() != "chain"
        && value["deviceType"].isString() && value["inputDevice"].isString()
        && value["outputDevice"].isString()
        && positiveNumber(value["sampleRate"], false) && positiveNumber(value["bufferSize"], true)
        && validChannels(value, "inputChannelMask", static_cast<bool>(value["monoInputEnabled"])
                         && value["inputDevice"].toString().isNotEmpty())
        && validChannels(value, "outputChannelMask", false)
        && PresetManager::isChainJSONStructurallyValid(json);
}

juce::String StartupRecovery::withoutInvalidMicHold(const juce::String& json)
{
    auto value = juce::JSON::parse(json);
    if (!value.isObject() || !invalidMicHold(value)) return {};
    value.getDynamicObject()->removeProperty("windowsMicLevelHold");
    const auto candidate = juce::JSON::toString(value, true);
    return isCompleteSetup(candidate) ? candidate : juce::String{};
}

StartupRecovery StartupRecovery::inspect()
{
    StartupRecovery info;
    const auto primary = PresetManager::getAutoSaveFile();
    const auto json = primary.loadFileAsString();
    const auto value = juce::JSON::parse(json);
    if (!primary.existsAsFile()) {
        info.reason = "The startup settings file is missing.";
    } else if (!value.isObject()) {
        info.reason = "DirectPipe could not read the startup settings file.";
    } else if (invalidMicHold(value)) {
        info.reason = "The saved Windows microphone level preference is invalid.";
        info.details = "The windowsMicLevelHold field in settings.dppreset is invalid.\n";
        info.canSkipMicHold = withoutInvalidMicHold(json).isNotEmpty();
    } else if (!PresetManager::hasValidSafetyFlags(*value.getDynamicObject())) {
        info.reason = "A saved mute or output setting is invalid.";
    } else if (value.hasProperty("monoInputEnabled") && !value["monoInputEnabled"].isBool()) {
        info.reason = "The saved mono input setting is invalid.";
        info.details = "Check monoInputEnabled in settings.dppreset.\n";
    } else if (!PresetManager::isChainJSONStructurallyValid(json)) {
        info.reason = "The startup preset is incomplete or has an invalid effects list.";
    } else {
        info.reason = "DirectPipe could not load all saved settings or effects.";
    }

    for (const auto& file : family(primary)) {
        const auto state = !file.existsAsFile() ? "missing"
            : PresetManager::isChainJSONStructurallyValid(file.loadFileAsString())
                ? "readable" : "invalid or unreadable";
        info.details += file.getFileName() + "  -  " + state + "\n";
    }
    for (const auto& file : family(primary.getSiblingFile("settings.last-good.dppreset"))) {
        if (file.existsAsFile() && !file.isSymbolicLink() && isCompleteSetup(file.loadFileAsString())) {
            info.lastWorking = file;
            break;
        }
    }
    info.details += info.lastWorking == juce::File{}
        ? juce::String("No complete last working setup was found.")
        : "Last working setup  -  " + info.lastWorking.getFileName();
    info.details += "\nA complete restore checks devices and effects before autosave resumes."
                    "\nSettings folder\n" + primary.getParentDirectory().getFullPathName();
    return info;
}

juce::Result StartupRecovery::copyOriginals(juce::File& verifiedFolder)
{
    const auto config = PresetManager::getAutoSaveFile().getParentDirectory();
    const auto parent = config.getChildFile("Recovery Copies");
    const auto slots = config.getChildFile("Slots");
    if (slots.isSymbolicLink() || parent.isSymbolicLink())
        return juce::Result::fail("Check the linked Slots or Recovery Copies folder.");

    juce::Array<juce::File> sources;
    auto addFamily = [&sources](const juce::File& primary) {
        sources.addArray(family(primary));
        sources.add(primary.getSiblingFile(primary.getFileName() + ".tmp"));
    };
    for (const auto* name : { "settings.dppreset", "settings.last-good.dppreset",
                              "settings.shutdown-recovery.json" })
        addFamily(config.getChildFile(name));
    sources.add(config.getChildFile("settings.restored.sha256"));
    for (int index = 0; index < PresetManager::kNumSlots; ++index) {
        if (index == 5) {
            addFamily(slots.getChildFile("slot_Auto.dppreset"));
        } else {
            const auto letter = PresetManager::slotLabel(index);
            addFamily(slots.getChildFile("slot_" + juce::String::charToString(letter) + ".dppreset"));
            addFamily(slots.getChildFile("slot_" + juce::String(static_cast<int>(letter)) + ".dppreset"));
        }
    }

    // Keep arbitrary files, logs, recordings, control credentials and previous copies out.
    auto matches = [&config, &sources](const juce::File& folder) {
        if (!folder.isDirectory() || folder.isSymbolicLink()) return false;
        for (const auto& source : sources) {
            const auto target = folder.getChildFile(source.getRelativePathFrom(config));
            if (source.exists() != target.exists() || source.isSymbolicLink() || target.isSymbolicLink()
                || (source.exists() && (!source.existsAsFile() || !source.hasIdenticalContentTo(target))))
                return false;
        }
        return true;
    };
    if (verifiedFolder != juce::File{} && verifiedFolder.getParentDirectory() == parent
        && matches(verifiedFolder))
        return juce::Result::ok();
    verifiedFolder = juce::File{};
    const auto name = juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S");
    const auto destination = parent.getNonexistentChildFile(name, "", false);
    const juce::TemporaryFile staging(destination);
    const auto folder = staging.getFile();
    if (folder.exists() || folder.createDirectory().failed())
        return juce::Result::fail("Could not create a local recovery folder. Check write access and disk space.");
    int count = 0;
    for (const auto& source : sources) {
        if (!source.exists()) continue;
        const auto target = folder.getChildFile(source.getRelativePathFrom(config));
        if (source.isSymbolicLink() || !source.existsAsFile() || target.getParentDirectory().createDirectory().failed()
            || !source.copyFileTo(target))
            return juce::Result::fail("Could not copy " + source.getFileName() + ". Check file access.");
        ++count;
    }
    if (count == 0 || !matches(folder) || destination.exists() || !folder.moveFileTo(destination))
        return juce::Result::fail("Could not verify and save the original settings. Check file access and disk space.");
    verifiedFolder = destination;
    juce::Logger::writeToLog("[PRESET] Verified original settings and slots in Recovery Copies/" + destination.getFileName());
    return juce::Result::ok();
}

} // namespace directpipe
