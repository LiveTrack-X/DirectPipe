// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>

namespace directpipe::windows {

// Explorer remembers the notification area's visibility choice per icon.
// Use the same GUID on every launch at this location, independent of the
// executable version, PID, audio mode, settings and current icon image.
// Distinct portable folders can be active at the same time.
inline juce::String trayIdentity(const juce::String& executable)
{
    const auto key = "LiveTrack/DirectPipe/Tray/" + executable.replaceCharacter('/', '\\').toLowerCase();
    auto bytes = juce::SHA256(key.toRawUTF8(), key.getNumBytesAsUTF8()).getRawData();
    // The JUCE extension copies these bytes directly to a Windows GUID.
    // Version 8 uses the high nibble of Data3 (little-endian on Windows).
    bytes[7] = static_cast<char>((bytes[7] & 0x0f) | 0x80);
    bytes[8] = static_cast<char>((bytes[8] & 0x3f) | 0x80);
    return juce::Uuid(static_cast<const juce::uint8*>(bytes.getData())).toString();
}

} // namespace directpipe::windows
