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
 * @file ControlManager.cpp
 * @brief Control manager implementation
 */

#include "ControlManager.h"

namespace directpipe {

ControlManager::ControlManager(ActionDispatcher& dispatcher, StateBroadcaster& broadcaster,
                               AudioEngine& engine)
    : dispatcher_(dispatcher),
      broadcaster_(broadcaster),
      engine_(engine),
      hotkeyHandler_(dispatcher),
      midiHandler_(dispatcher)
{
    webSocketServer_ = std::make_unique<WebSocketServer>(dispatcher_, broadcaster_);
    httpApiServer_ = std::make_unique<HttpApiServer>(dispatcher_, broadcaster_, engine_, &midiHandler_);
}

ControlManager::~ControlManager()
{
    shutdown();
}

void ControlManager::initialize(bool enableExternalControls)
{
    if (initialized_) return;

    // Load configuration
    currentConfig_ = configStore_.load();

    if (enableExternalControls) {
        // Wire hotkey error callback before initialize (fires during init on macOS)
        hotkeyHandler_.onError = [this](const juce::String& msg) {
            if (onNotification)
                onNotification(msg, NotificationLevel::Warning);
        };

        // Initialize hotkey handler
        hotkeyHandler_.initialize();
        hotkeyHandler_.loadFromMappings(currentConfig_.hotkeys);

        // Initialize MIDI handler
        midiHandler_.initialize();
        midiHandler_.loadFromMappings(currentConfig_.midiMappings);

        // Start WebSocket server
        if (currentConfig_.server.websocketEnabled) {
            webSocketServer_->start(currentConfig_.server.websocketPort);
        }

        // Start HTTP API server
        if (currentConfig_.server.httpEnabled) {
            httpApiServer_->start(currentConfig_.server.httpPort);
        }
    } else {
        // Show the saved mappings read-only without opening a system
        // hotkey window, a MIDI device, or either control server.
        hotkeyHandler_.loadFromMappings(currentConfig_.hotkeys);
        midiHandler_.loadFromMappings(currentConfig_.midiMappings);
    }

    initialized_ = true;
    externalControlsActive_ = enableExternalControls;
    juce::Logger::writeToLog("[CONTROL] Initialized"
        + juce::String(enableExternalControls ? "" : " (audio-only mode — external controls disabled)"));
}

void ControlManager::shutdown()
{
    if (!initialized_) return;

    httpApiServer_->stop();
    webSocketServer_->stop();
    midiHandler_.shutdown();
    hotkeyHandler_.shutdown();

    initialized_ = false;
    externalControlsActive_ = false;
    juce::Logger::writeToLog("[CONTROL] Shut down");
}

void ControlManager::reloadConfig()
{
    const bool wasActive = externalControlsActive_;
    shutdown();
    initialize(wasActive);
    if (onConfigReloaded) onConfigReloaded();
}

bool ControlManager::saveConfig()
{
    // An Audio Only window has a read-only snapshot. Never overwrite
    // changes saved by the instance that owns the controls.
    if (!initialized_ || !externalControlsActive_) return false;
    auto next = currentConfig_;
    next.hotkeys = hotkeyHandler_.exportMappings();
    next.midiMappings = midiHandler_.exportMappings();

    // Editing mappings must not persist fallback ports from a transient
    // conflict, or the default ports of servers that were never started.

    const bool saved = configStore_.save(next);
    if (saved) currentConfig_ = std::move(next);
    if (!saved) {
        juce::Logger::writeToLog("[CONTROL] Failed to save hotkey/MIDI configuration");
        if (onNotification)
            onNotification("Hotkey/MIDI changes could not be saved",
                           NotificationLevel::Error);
    }
    return saved;
}

bool ControlManager::applyConfig(const ControlConfig& config)
{
    const bool saved = configStore_.save(config);
    if (!saved && onNotification)
        onNotification("Control settings could not be saved",
                       NotificationLevel::Error);
    if (saved) reloadConfig();
    return saved;
}

} // namespace directpipe
