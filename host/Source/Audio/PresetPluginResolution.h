// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>

namespace directpipe::preset_plugin {

inline bool sameLocation(const juce::String& a, const juce::String& b)
{
    if (a == b) return true;
    return juce::File::isAbsolutePath(a) && juce::File::isAbsolutePath(b)
        && juce::File(a) == juce::File(b);
}

inline bool sameClass(const juce::PluginDescription& saved, const juce::PluginDescription& candidate)
{
    if (saved.pluginFormatName != candidate.pluginFormatName) return false;
    if (saved.uniqueId != 0 && candidate.uniqueId != 0) return saved.uniqueId == candidate.uniqueId;
    return saved.deprecatedUid != 0 && saved.deprecatedUid == candidate.deprecatedUid;
}

inline bool sameDescription(const juce::PluginDescription& saved, const juce::PluginDescription& candidate)
{
    if (saved.pluginFormatName != candidate.pluginFormatName
        || !sameLocation(saved.fileOrIdentifier, candidate.fileOrIdentifier)) return false;
    if (saved.uniqueId != 0 || saved.deprecatedUid != 0) return sameClass(saved, candidate);
    return saved.name.isNotEmpty() && saved.name == candidate.name;
}

// Only descriptors with a class ID may move between modules. A legacy name
// disambiguates classes at its saved file but cannot identify another file.
inline std::optional<juce::PluginDescription> resolve(
    const juce::PluginDescription* saved, const juce::String& path, const juce::String& name,
    const juce::Array<juce::PluginDescription>& known)
{
    const auto original = saved && saved->fileOrIdentifier.isNotEmpty() ? saved->fileOrIdentifier : path;
    if (original.isEmpty()) return {};
    // An imported Windows drive path is not an absolute path on macOS.
    // Filesystem-free identifiers such as AudioUnit:... remain valid.
    const bool absolute = juce::File::isAbsolutePath(original);
    const bool originalAvailable = absolute ? juce::File(original).exists()
        : saved && saved->pluginFormatName != "VST" && saved->pluginFormatName != "VST3";
    std::optional<juce::PluginDescription> exact, moved;
    bool exactConflict = false, movedConflict = false, originalIndexed = false;
    for (const auto& candidate : known) {
        const bool atOriginal = sameLocation(candidate.fileOrIdentifier, original);
        if (atOriginal) originalIndexed = true;
        if (saved && saved->pluginFormatName.isNotEmpty() && candidate.pluginFormatName != saved->pluginFormatName)
            continue;
        const bool identified = saved && (saved->uniqueId != 0 || saved->deprecatedUid != 0);
        if (identified ? !sameClass(*saved, candidate) : (name.isNotEmpty() && name != candidate.name)) continue;
        const bool registeredIdentifier = !absolute && candidate.pluginFormatName != "VST" && candidate.pluginFormatName != "VST3";
        if (atOriginal && (originalAvailable || registeredIdentifier)) {
            if (exact && !sameDescription(*exact, candidate)) exactConflict = true;
            exact = candidate;
        } else if (!atOriginal && identified && juce::File::isAbsolutePath(candidate.fileOrIdentifier)
                   && juce::File(candidate.fileOrIdentifier).exists()) {
            if (saved->manufacturerName.isNotEmpty() && candidate.manufacturerName.isNotEmpty()
                && !saved->manufacturerName.equalsIgnoreCase(candidate.manufacturerName)) continue;
            if (moved && !sameDescription(*moved, candidate)) movedConflict = true;
            moved = candidate;
        }
    }
    if (exactConflict) return {};
    if (exact) return exact;
    // A descriptor from the preset can open its original, unindexed module.
    // A scanner entry for another class at that location is not a match.
    if (saved && originalAvailable && !originalIndexed && saved->pluginFormatName.isNotEmpty()
        && saved->fileOrIdentifier.isNotEmpty()) return *saved;
    if (movedConflict) return {};
    return moved;
}

} // namespace directpipe::preset_plugin
