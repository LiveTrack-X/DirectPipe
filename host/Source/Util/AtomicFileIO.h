// host/Source/Util/AtomicFileIO.h
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack
#pragma once

#include <JuceHeader.h>

namespace directpipe {

/**
 * Stage content in .tmp, move an existing target to .bak, then move .tmp into place.
 * If the final move fails, try to restore .bak and return false. The target
 * may still be absent if restoration also fails. For validated imports, check
 * the staged bytes before rotation and never replace a good .bak with a
 * primary that the same reader rejects.
 */
[[nodiscard]] inline bool atomicWriteFile(const juce::File& targetFile, const juce::String& content,
                                          bool (*validate)(const juce::String&) = nullptr)
{
    auto tmpFile = targetFile.getSiblingFile(targetFile.getFileName() + ".tmp");
    if (!tmpFile.replaceWithText(content, false, false, validate ? nullptr : "\r\n"))
        return false;
    if (validate) {
        const auto staged = tmpFile.loadFileAsString();
        if (staged != content || !validate(staged)) {
            tmpFile.deleteFile();
            return false;
        }
    }

    auto bakFile = targetFile.getSiblingFile(targetFile.getFileName() + ".bak");
    if (targetFile.existsAsFile()) {
        if (validate && bakFile.existsAsFile() && !validate(targetFile.loadFileAsString())
            && validate(bakFile.loadFileAsString())) {
            if (tmpFile.replaceFileIn(targetFile)) return true;
            tmpFile.deleteFile();
            return false;
        }
        if (!targetFile.moveFileTo(bakFile)) {
            tmpFile.deleteFile();
            return false;
        }
    }

    if (!tmpFile.moveFileTo(targetFile)) {
        if (bakFile.existsAsFile())
            bakFile.moveFileTo(targetFile);
        tmpFile.deleteFile();
        return false;
    }

    return true;
}

/**
 * Return the first JSON object found in the main file, .bak or legacy .backup.
 * Backup recovery attempts to repair the primary file. A failed copy does
 * not prevent returning the backup content. Return an empty string if none parses.
 */
inline juce::String loadFileWithBackupFallback(const juce::File& file)
{
    // Try main file
    if (file.existsAsFile()) {
        auto content = file.loadFileAsString();
        if (juce::JSON::parse(content).isObject())
            return content;
        juce::Logger::writeToLog("[IO] JSON parse failed: " + file.getFileName()
            + " — first 200 chars: " + content.substring(0, 200));
    }

    // Try .bak
    auto bakFile = file.getSiblingFile(file.getFileName() + ".bak");
    if (bakFile.existsAsFile()) {
        auto content = bakFile.loadFileAsString();
        if (juce::JSON::parse(content).isObject()) {
            juce::Logger::writeToLog("[IO] Restored from backup: " + bakFile.getFileName());
            bakFile.copyFileTo(file);
            return content;
        }
    }

    // Try legacy .backup extension (v3 compat)
    auto legacyBak = file.withFileExtension(file.getFileExtension() + ".backup");
    if (legacyBak.existsAsFile()) {
        auto content = legacyBak.loadFileAsString();
        if (juce::JSON::parse(content).isObject()) {
            juce::Logger::writeToLog("[IO] Restored from legacy backup: " + legacyBak.getFileName());
            legacyBak.copyFileTo(file);
            return content;
        }
    }

    return {};
}

} // namespace directpipe
