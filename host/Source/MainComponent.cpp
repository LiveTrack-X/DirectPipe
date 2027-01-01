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
 * @file MainComponent.cpp
 * @brief Main application component implementation
 */

#include "MainComponent.h"
#include "Control/ControlMapping.h"
#include "UI/StartupRecoveryPanel.h"
#include "Audio/PluginDiscovery.h"
#include "UI/SettingsExporter.h"  // Used by onSaveSettings/onLoadSettings callbacks
#include "Platform/AutoStart.h"
#include <thread>


namespace directpipe {

MainComponent::MainComponent(bool enableExternalControls)
{
    juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel_);
    setLookAndFeel(&lookAndFeel_);

    // Apply isolation before the first audio callback can run.
    if (!enableExternalControls)
        audioEngine_.setIpcAllowed(false);
    const bool isolatedRecovery = ControlMappingStore::isRecoverySession();
    if (isolatedRecovery)
        audioEngine_.setOutputMuted(true);

    // Initialize audio engine
    if (!audioEngine_.initialize(isolatedRecovery)) {
        auto safeThis = juce::Component::SafePointer<MainComponent>(this);
        juce::MessageManager::callAsync([safeThis] {
            if (safeThis)
                safeThis->showNotification("Audio engine failed to start - check device settings",
                                           NotificationLevel::Critical);
        });
    }

    // Wire error callbacks (use SafePointer to guard callAsync lifetime)
    audioEngine_.onDeviceError = [safeThis = juce::Component::SafePointer<MainComponent>(this)](const juce::String& msg) {
        juce::MessageManager::callAsync([safeThis, msg] {
            if (safeThis) safeThis->showNotification(msg, NotificationLevel::Warning);
        });
    };
    audioEngine_.getVSTChain().onPluginLoadFailed = [safeThis = juce::Component::SafePointer<MainComponent>(this)](const juce::String& name, const juce::String& err) {
        juce::MessageManager::callAsync([safeThis, name, err] {
            if (safeThis) safeThis->showNotification("Plugin load failed: " + name + " - " + err,
                             NotificationLevel::Error);
        });
    };
    audioEngine_.onDeviceReconnected = [safeThis = juce::Component::SafePointer<MainComponent>(this)]() {
        juce::MessageManager::callAsync([safeThis] {
            if (safeThis)
                safeThis->refreshUI();
        });
    };

    // Initialize external control system
    controlManager_ = std::make_unique<ControlManager>(dispatcher_, broadcaster_, audioEngine_);
    controlManager_->onNotification = [this](const juce::String& msg, NotificationLevel level) {
        showNotification(msg, level);
    };
    controlManager_->initialize(enableExternalControls);
    dispatcher_.addListener(this);

    // Audio Settings
    windowsMicLevelKeeper_ = std::make_unique<WindowsMicLevelKeeper>();
    audioSettings_ = std::make_unique<AudioSettings>(audioEngine_, windowsMicLevelKeeper_.get());
    audioSettings_->onSettingsChanged = [this] {
        markSettingsDirty();
        syncWindowsMicLevelKeeper();
        // Only invalidate preload cache if SR/BS actually changed (device-only changes keep cache valid)
        auto* device = audioEngine_.getDeviceManager().getCurrentAudioDevice();
        if (device && presetManager_) {
            double sr = device->getCurrentSampleRate();
            int bs = device->getCurrentBufferSizeSamples();
            if (sr != lastCachedSR_ || bs != lastCachedBS_) {
                lastCachedSR_ = sr;
                lastCachedBS_ = bs;
                presetManager_->invalidatePreloadCache();
            }
        }
    };
    audioSettings_->onError = [this](const juce::String& msg) {
        showNotification(msg, NotificationLevel::Error);
    };

    // Plugin Chain Editor
    pluginChainEditor_ = std::make_unique<PluginChainEditor>(audioEngine_.getVSTChain());
    addAndMakeVisible(*pluginChainEditor_);

    // Level Meters
    inputMeter_ = std::make_unique<StereoLevelMeter>("INPUT");
    outputMeter_ = std::make_unique<StereoLevelMeter>("OUTPUT");
    addAndMakeVisible(*inputMeter_);
    addAndMakeVisible(*outputMeter_);

    // Input Gain Slider
    inputGainLabel_.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(inputGainLabel_);

    inputGainSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    inputGainSlider_.setRange(0.0, 2.0, 0.01);
    inputGainSlider_.setValue(1.0);
    inputGainSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 50, 20);
    // Direct engine call intentionally bypasses ActionDispatcher.
    // The slider sends continuous values on every mouse drag; routing through
    // ActionDispatcher would flood the event system and add latency.
    // Note: this means the gain slider is NOT blocked by panic mute
    // (but audio output is still zeroed by the mute fast-path in the RT callback).
    inputGainSlider_.onValueChange = [this] {
        audioEngine_.setInputGain(static_cast<float>(inputGainSlider_.getValue()));
        markSettingsDirty();
    };
    addAndMakeVisible(inputGainSlider_);

    // Auto Button (switches to Auto preset slot, index 5)
    //
    // ## Auto Slot Architecture
    //
    // Auto is a SPECIAL preset slot (index 5, defined as PresetSlotBar::kAutoSlotIndex).
    // It is NOT part of the A-E preset bar (indices 0-4). Key differences:
    //
    // 1. First click: If no Auto preset file exists yet, creates a DEFAULT chain
    //    with 3 built-in processors (Filter + Noise Removal + Auto Gain) and saves it.
    //    This provides instant "one-click audio improvement" for new users.
    //
    // 2. Subsequent clicks: Loads the saved Auto preset (which may have been customized
    //    by the user, e.g., different NR strength or AGC target).
    //
    // 3. Right-click: Shows a context menu with "Reset Auto to Defaults" option
    //    that recreates the default 3-processor chain (see mouseDown handler below).
    //
    // 4. Auto slot is EXCLUDED from Next/Previous preset cycling (A-E only).
    //    External controls (hotkeys, MIDI, Stream Deck) cycle only through A-E.
    //    Auto must be explicitly selected.
    //
    // 5. Auto button uses a two-step yellow scheme:
    //    - Active Auto slot: bright yellow
    //    - Inactive: darker "pressed" yellow
    //    See updateAutoButtonVisual().
    autoProcessorBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF7D6200));
    autoProcessorBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
    autoProcessorBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    autoProcessorBtn_.onClick = [this] {
        if (loadingSlot_) return;

        int autoIdx = PresetSlotBar::kAutoSlotIndex;
        if (presetManager_) {
            juce::Logger::writeToLog("[PRESET] GUI auto click: "
                + PresetManager::formatSlotForLog(presetManager_->getActiveSlot())
                + " -> " + PresetManager::formatSlotForLog(autoIdx));
        }

        // Already on Auto slot just save current state
        if (presetManager_ && presetManager_->getActiveSlot() == autoIdx) {
            if (!partialLoad_.load() && !presetManager_->saveSlot(autoIdx))
                showNotification("Auto preset could not be saved", NotificationLevel::Error);
            return;
        }

        // Save current A-E slot first
        if (presetManager_) {
            int currentSlot = presetManager_->getActiveSlot();
            if (currentSlot >= 0 && !partialLoad_.load()
                && !presetManager_->saveSlot(currentSlot)) {
                showNotification(
                    "Auto switch aborted because the current slot could not be saved",
                    NotificationLevel::Error);
                return;
            }
        }
        // If Auto preset file doesn't exist yet, create default (3 built-in processors)
        auto autoFile = PresetManager::getSlotFile(autoIdx);
        if (!presetManager_->isSlotOccupied(autoIdx) && !autoFile.existsAsFile()) {
            loadingSlot_ = true;
            if (windowsMicLevelKeeper_) windowsMicLevelKeeper_->setStartupReady(false);
            // Clear chain and add auto processors
            auto& chain = audioEngine_.getVSTChain();
            const VSTChain::ScopedPresetGapMeasurement gap(chain, "first Auto setup");
            while (chain.getPluginCount() > 0) {
                if (!chain.removePlugin(chain.getPluginCount() - 1)) {
                    showNotification("Auto setup: failed to remove plugin", NotificationLevel::Error);
                    loadingSlot_ = false;
                    return;
                }
            }
            auto result = chain.addAutoProcessors();
            if (!result.success) {
                showNotification("Auto setup failed: " + result.message, NotificationLevel::Error);
                partialLoad_ = true;
                loadingSlot_ = false;
                return;
            }
            partialLoad_ = presetManager_->isStartupProtected();
            presetManager_->setActiveSlot(autoIdx);
            if (!partialLoad_.load() && !presetManager_->saveSlot(autoIdx))
                showNotification("Auto preset could not be saved", NotificationLevel::Error);
            loadingSlot_ = false;

            // Native/converted/inactive RNNoise status is shown in its chain row.

            // Deselect A-E, highlight Auto button
            if (presetSlotBar_)
                presetSlotBar_->setActiveSlot(autoIdx);
            refreshUI();
            markSettingsDirty();
        } else {
            // Load existing Auto preset (same flow as A-E slot switch)
            const bool previousPartial = partialLoad_.load(std::memory_order_acquire);
            loadingSlot_ = true;
            if (windowsMicLevelKeeper_) windowsMicLevelKeeper_->setStartupReady(false);
            if (presetSlotBar_) {
                presetSlotBar_->setSlotButtonsEnabled(false);
                presetSlotBar_->setActiveSlot(autoIdx);
            }
            pluginChainEditor_->showLoadingState();
            updateAutoButtonVisual();

            auto safeThis = juce::Component::SafePointer<MainComponent>(this);
            presetManager_->loadSlotAsync(autoIdx,
                [safeThis, previousPartial](bool ok) {
                    if (!safeThis) return;
                    safeThis->loadingSlot_ = false;
                    safeThis->partialLoad_ = safeThis->presetManager_->isStartupProtected() || (!ok && previousPartial);
                    if (safeThis->presetSlotBar_)
                        safeThis->presetSlotBar_->setSlotButtonsEnabled(true);
                    if (safeThis->pluginChainEditor_)
                        safeThis->pluginChainEditor_->hideLoadingState();
                    safeThis->refreshUI();
                    if (safeThis->presetSlotBar_)
                        safeThis->presetSlotBar_->updateSlotButtonStates();
                    safeThis->updateAutoButtonVisual();
                    if (ok) safeThis->markSettingsDirty();
                });
        }
    };
    // Right-click context menu for Auto button (Reset to defaults)
    autoProcessorBtn_.setTriggeredOnMouseDown(false);
    autoProcessorBtn_.addMouseListener(this, false);
    addAndMakeVisible(autoProcessorBtn_);

    // Output Panel
    outputPanel_ = std::make_unique<OutputPanel>(audioEngine_);
    outputPanel_->onSettingsChanged = [this] { markSettingsDirty(); };
    outputPanel_->onError = [this](const juce::String& msg) {
        showNotification(msg, NotificationLevel::Error);
    };
    outputPanel_->onRecordToggle = [this] {
        ActionEvent ev;
        ev.action = Action::RecordingToggle;
        dispatcher_.dispatch(ev);
    };
    outputPanelPtr_ = outputPanel_.get();

    // Control Settings Panel
    controlSettingsPanel_ = std::make_unique<ControlSettingsPanel>(
        *controlManager_, &audioEngine_.getVSTChain());
    if (ControlMappingStore::isRecoverySession())
        controlSettingsPanel_->setEnabled(false);

    outputPanel_->onIpcToggle = [this](bool enabled) {
        audioEngine_.setIpcEnabled(enabled);
        markSettingsDirty();
    };

    // Right-column Tabbed Panel
    rightTabs_ = std::make_unique<juce::TabbedComponent>(juce::TabbedButtonBar::TabsAtTop);
    rightTabs_->setTabBarDepth(30);
    rightTabs_->setOutline(0);

    // Tab colours
    auto tabBg = juce::Colour(0xFF2A2A40);
    rightTabs_->addTab("Audio",    tabBg, audioSettings_.release(), true);
    rightTabs_->addTab("Output",   tabBg, outputPanel_.release(), true);
    rightTabs_->addTab("Controls", tabBg, controlSettingsPanel_.release(), true);

    // Settings panel owns logs, startup behavior, and maintenance actions.
    {
        auto settingsPanel = std::make_unique<LogPanel>(isolatedRecovery);
        settingsPanel->onPluginCacheCleared = [library = audioEngine_.getVSTChain().getPluginLibrary()] {
            library->clearAfterDeletion();
        };
        // Explicit maintenance discovers older installed Receivers and previews
        // destinations. Receiver-only installation keeps this host running.
        settingsPanel->onReceiverMaintenance = [safeThis = juce::Component::SafePointer<MainComponent>(this)] {
            if (safeThis) safeThis->updateChecker_.checkForReceiverUpdate();
        };
        settingsPanel->setStartMinimizedToTrayEnabled(startMinimizedToTrayOnLaunch_);
        settingsPanel->onStartMinimizedToTrayChanged = [this](bool enabled) {
            setStartMinimizedToTrayOnLaunch(enabled);
        };
        settingsPanel->onBeforePresetDeletion = [this] {
            if (loadingSlot_.load()) {
                showNotification("Wait for the current load to finish, then retry.", NotificationLevel::Warning);
                return false;
            }
            if (!presetManager_->isStartupProtected()) return true;
            const auto copy = settingsAutosaver_->saveRecoveryCopy();
            if (copy.failed()) showStartupRecovery(copy.getErrorMessage());
            return copy.wasOk();
        };
        settingsPanel->onPresetsCleared = [this] {
            clearPresetRuntimeForMaintenance();
            markSettingsDirty();
            if (presetSlotBar_)
                presetSlotBar_->updateSlotButtonStates();
            pluginChainEditor_->refreshList();
        };
        settingsPanel->onResetSettings = [this] {
            micLevelStartupBoundaryApplied_ = false;
            micLevelRestoreIncomplete_ = false;
            if (windowsMicLevelKeeper_) {
                windowsMicLevelKeeper_->setStartupReady(false);
                juce::String error;
                if (!windowsMicLevelKeeper_->setPreferences({}, error))
                    juce::Logger::writeToLog("[APP] Microphone level preferences reset failed: " + error);
            }
            clearPresetRuntimeForMaintenance();
            if (!SettingsAutosaver::deleteShutdownRecoveryFiles()) {
                juce::Logger::writeToLog(
                    "[PRESET] Factory Reset could not remove every shutdown recovery file");
            }
            // Reload with factory defaults
            controlManager_->reloadConfig();
            setStartMinimizedToTrayOnLaunch(false, false);
            if (outputPanelPtr_)
                outputPanelPtr_->resetRecordingFolder();
            if (settingsAutosaver_)
                settingsAutosaver_->loadFromFile();  // manages loadingSlot_ internally (sets true then false)
            refreshUI();
            if (presetSlotBar_)
                presetSlotBar_->updateSlotButtonStates();
            pluginChainEditor_->refreshList();
        };
        const auto needsRecovery = [safe = juce::Component::SafePointer<MainComponent>(this)] {
            if (!safe) return true;
            if (!safe->presetManager_->isStartupProtected()) return false;
            safe->showStartupRecovery("Save a copy of the original files here. Restore a complete preset before using backups.");
            return true;
        };
        settingsPanel->onSaveSettings = [safeThis = juce::Component::SafePointer<MainComponent>(this), needsRecovery] {
            if (needsRecovery()) return;
            SettingsExporter::showSaveDialog("DirectPipe_backup.dpbackup", "*.dpbackup", "dpbackup",
                [safeThis]() -> juce::String {
                    if (!safeThis) return {};
                    return SettingsExporter::exportAll(*safeThis->presetManager_,
                                                       safeThis->controlManager_->getConfigStore());
                });
        };
        settingsPanel->onLoadSettings = [safeThis = juce::Component::SafePointer<MainComponent>(this), needsRecovery] {
            if (needsRecovery()) return;
            auto diagnostics = std::make_shared<SettingsExporter::RestoreDiagnostics>();
            SettingsExporter::showLoadDialog("*.dpbackup",
                [safeThis, diagnostics](const juce::String& json) -> bool {
                    if (!safeThis)
                        return diagnostics->fail("runtime", "The application closed before restore started.",
                                                 "Reopen DirectPipe and load the backup again.");
                    bool expected = false;
                    if (!safeThis->loadingSlot_.compare_exchange_strong(
                            expected, true, std::memory_order_acq_rel,
                            std::memory_order_acquire)) {
                        return diagnostics->fail("runtime-busy", "Another preset or backup is loading.",
                                                 "Wait for the current load to finish, then retry.");
                    }
                    if (safeThis->partialLoad_.load(std::memory_order_acquire)
                        || !safeThis->audioEngine_.getVSTChain().isStable()) {
                        safeThis->loadingSlot_.store(false, std::memory_order_release);
                        return diagnostics->fail("runtime-state", "The current plug-in chain is not stable.",
                                                 "Finish or resolve the current preset load before restoring a backup.");
                    }
                    if (safeThis->windowsMicLevelKeeper_)
                        safeThis->windowsMicLevelKeeper_->setStartupReady(false);
                    const AudioEngine::ScopedSettingsMute silence(safeThis->audioEngine_);
                    if (!SettingsExporter::importAll(json, *safeThis->presetManager_,
                                                     safeThis->controlManager_->getConfigStore(),
                                                     diagnostics.get())) {
                        safeThis->loadingSlot_.store(false, std::memory_order_release);
                        if (diagnostics->rollbackIncomplete)
                            safeThis->micLevelRestoreIncomplete_ = true;
                        safeThis->syncWindowsMicLevelKeeper();
                        return false;
                    }
                    safeThis->actionHandler_->restorePanicMuteFromSettings();
                    safeThis->controlManager_->reloadConfig();
                    safeThis->loadingSlot_.store(false, std::memory_order_release);
                    safeThis->micLevelRestoreIncomplete_ = false;
                    safeThis->markSettingsDirty();
                    safeThis->refreshUI();
                    safeThis->presetSlotBar_->updateSlotButtonStates();
                    return true;
                }, diagnostics);
        };
        settingsPanel->onFullBackup = [safeThis = juce::Component::SafePointer<MainComponent>(this), needsRecovery] {
            if (needsRecovery()) return;
            SettingsExporter::showSaveDialog("DirectPipe_full.dpfullbackup", "*.dpfullbackup", "dpfullbackup",
                [safeThis]() -> juce::String {
                    if (!safeThis) return {};
                    const bool runtimeStateIsStable =
                        !safeThis->loadingSlot_.load(std::memory_order_acquire)
                        && !safeThis->partialLoad_.load(std::memory_order_acquire)
                        && safeThis->audioEngine_.getVSTChain().isStable();
                    auto json = SettingsExporter::exportFullBackup(*safeThis->presetManager_,
                                                                    safeThis->controlManager_->getConfigStore(),
                                                                    runtimeStateIsStable);
                    juce::Logger::writeToLog(json.isNotEmpty()
                        ? "[APP] Full backup prepared"
                        : "[APP] Full backup failed; no file was written");
                    return json;
                });
        };
        settingsPanel->onFullRestore = [safeThis = juce::Component::SafePointer<MainComponent>(this), needsRecovery] {
            if (needsRecovery()) return;
            auto diagnostics = std::make_shared<SettingsExporter::RestoreDiagnostics>();
            SettingsExporter::showLoadDialogAsync("*.dpfullbackup",
                [safeThis, diagnostics](const juce::String& json,
                           std::function<void(bool)> dialogComplete) {
                    if (!safeThis) {
                        diagnostics->fail("runtime", "The application closed before restore started.",
                                          "Reopen DirectPipe and load the backup again.");
                        dialogComplete(false);
                        return;
                    }
                    bool expected = false;
                    if (!safeThis->loadingSlot_.compare_exchange_strong(
                            expected, true, std::memory_order_acq_rel,
                            std::memory_order_acquire)) {
                        diagnostics->fail("runtime-busy", "Another preset or backup is loading.",
                                          "Wait for the current load to finish, then retry.");
                        dialogComplete(false);
                        return;
                    }
                    const bool runtimeStateWasStable =
                        !safeThis->partialLoad_.load(std::memory_order_acquire)
                        && safeThis->audioEngine_.getVSTChain().isStable();
                    if (!runtimeStateWasStable) {
                        safeThis->loadingSlot_.store(false, std::memory_order_release);
                        diagnostics->fail("runtime-state", "The current plug-in chain is not stable.",
                                          "Finish or resolve the current preset load before restoring a backup.");
                        dialogComplete(false);
                        return;
                    }

                    if (safeThis->windowsMicLevelKeeper_)
                        safeThis->windowsMicLevelKeeper_->setStartupReady(false);
                    safeThis->savePresetBtn_.setEnabled(false);
                    safeThis->loadPresetBtn_.setEnabled(false);
                    if (safeThis->presetSlotBar_)
                        safeThis->presetSlotBar_->setSlotButtonsEnabled(false);
                    if (safeThis->pluginChainEditor_)
                        safeThis->pluginChainEditor_->showLoadingState();

                    SettingsExporter::importFullBackupAsync(
                        json, *safeThis->presetManager_,
                        safeThis->controlManager_->getConfigStore(),
                        runtimeStateWasStable,
                        [safeThis, diagnostics, dialogComplete = std::move(dialogComplete)](
                            bool ok) mutable {
                            if (!safeThis) {
                                diagnostics->fail("runtime", "The application closed during restore.",
                                                  "Reopen DirectPipe and check the current settings before retrying.");
                                dialogComplete(false);
                                return;
                            }
                            safeThis->loadingSlot_.store(false, std::memory_order_release);
                            safeThis->actionHandler_->restorePanicMuteFromSettings();
                            safeThis->savePresetBtn_.setEnabled(true);
                            safeThis->loadPresetBtn_.setEnabled(true);
                            if (safeThis->presetSlotBar_)
                                safeThis->presetSlotBar_->setSlotButtonsEnabled(true);
                            if (safeThis->pluginChainEditor_)
                                safeThis->pluginChainEditor_->hideLoadingState();

                            if (ok) {
                                safeThis->micLevelRestoreIncomplete_ = false;
                                safeThis->partialLoad_.store(false, std::memory_order_release);
                                safeThis->controlManager_->reloadConfig();
                                safeThis->markSettingsDirty();
                                juce::Logger::writeToLog("[APP] Full backup restored");
                            } else if (diagnostics->rollbackIncomplete) {
                                safeThis->micLevelRestoreIncomplete_ = true;
                            }
                            safeThis->refreshUI();
                            if (safeThis->presetSlotBar_)
                                safeThis->presetSlotBar_->updateSlotButtonStates();
                            if (safeThis->pluginChainEditor_)
                                safeThis->pluginChainEditor_->refreshList();
                            if (!safeThis->recoveryPromptOpen_)
                                dialogComplete(ok);
                            if (ok) {
                                auto& engine = safeThis->audioEngine_;
                                const bool muted = engine.isOutputManuallyMuted();
                                const bool silent = engine.getOutputRouter()
                                    .getVolume(OutputRouter::Output::Main) <= 0.001f;
                                if (muted || silent) {
                                    juce::String message = "Main output is silent.";
                                    if (muted) message += " OUT is muted.";
                                    if (silent) message += " OUT volume is zero.";
                                    message += " Check OUT if you use the main device. Receiver uses separate IPC routing.";
                                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
                                        "Backup restored", message);
                                }
                            }
                        }, diagnostics);
                }, diagnostics);
        };
        rightTabs_->addTab("Settings", tabBg, settingsPanel.release(), true);
    }

    // Release unique_ptrs TabbedComponent now owns these components (passed via .release() above).
    // Calling .reset() on an already-released unique_ptr is a no-op, but makes ownership explicit.
    audioSettings_.reset();
    outputPanel_.reset();
    controlSettingsPanel_.reset();

    addAndMakeVisible(*rightTabs_);

    // Preset Manager
    presetManager_ = std::make_unique<PresetManager>(audioEngine_);
    presetManager_->onExportAppSettings = [this](juce::DynamicObject& root) {
        root.setProperty("startMinimizedToTray", startMinimizedToTrayOnLaunch_);
        if (windowsMicLevelKeeper_)
            root.setProperty("windowsMicLevelHold",
                WindowsMicLevelKeeper::serializePreferences(windowsMicLevelKeeper_->getPreferences()));
        if (outputPanelPtr_)
            root.setProperty("recordingFolder",
                             outputPanelPtr_->getRecordingFolder().getFullPathName());
    };
    presetManager_->onImportAppSettings = [this](const juce::DynamicObject& root) -> bool {
        const bool restoreMicPreferences = root.getProperty("type").toString() != "chain";
        WindowsMicLevelKeeper::Preferences micPreferences;
        juce::String micError;
        if (restoreMicPreferences) {
            if (windowsMicLevelKeeper_) windowsMicLevelKeeper_->setStartupReady(false);
            if (root.hasProperty("windowsMicLevelHold")
                && !WindowsMicLevelKeeper::parsePreferences(
                    root.getProperty("windowsMicLevelHold"), micPreferences, micError)) {
                juce::Logger::writeToLog("[APP] Windows microphone preferences restore failed: " + micError);
                return false;
            }
        }
        const bool enabled = root.hasProperty("startMinimizedToTray")
            ? static_cast<bool>(root.getProperty("startMinimizedToTray"))
            : false;
        setStartMinimizedToTrayOnLaunch(enabled, false);
        if (root.hasProperty("recordingFolder") && outputPanelPtr_) {
            const auto path = root.getProperty("recordingFolder").toString();
            if (path.isNotEmpty()
                && !outputPanelPtr_->setRecordingFolderAndSave(juce::File(path)))
                return false;
        }
        if (restoreMicPreferences && windowsMicLevelKeeper_
            && !windowsMicLevelKeeper_->setPreferences(micPreferences, micError)) {
            juce::Logger::writeToLog("[APP] Windows microphone preferences could not be staged: " + micError);
            return false;
        }
        return true;
    };
    presetManager_->onRecoveryAvailable = [safeThis = juce::Component::SafePointer<MainComponent>(this)](PresetManager::RecoveryPlan plan) {
        if (safeThis) safeThis->offerTemporaryChain(std::move(plan));
    };
    audioEngine_.getVSTChain().onPartialPreparation = presetManager_->onRecoveryAvailable;
    presetManager_->onImportWarning = [this](const juce::String& warning) {
        showNotification(warning, NotificationLevel::Warning);
    };

    // Auto-save chain to active slot when chain changes
    // Safety Guard toggle from chain editor UI (legacy SafetyLimiter API name).
    pluginChainEditor_->onLimiterToggled = [this](bool enabled) {
        audioEngine_.getSafetyLimiter().setEnabled(enabled);
        markSettingsDirty();
    };
    pluginChainEditor_->onLimiterCeilingChanged = [this](float dB) {
        audioEngine_.getSafetyLimiter().setCeiling(dB);
        markSettingsDirty();
    };
    pluginChainEditor_->onSafetyVolumeToggled = [this](bool enabled) {
        audioEngine_.setSafetyHeadroomEnabled(enabled);
        markSettingsDirty();
    };
    pluginChainEditor_->onSafetyHeadroomChanged = [this](float dB) {
        audioEngine_.setSafetyHeadroomdB(dB);
        markSettingsDirty();
    };
    pluginChainEditor_->setLimiterState(audioEngine_.getSafetyLimiter().isEnabled());
    pluginChainEditor_->setLimiterCeiling(audioEngine_.getSafetyLimiter().getCeilingdB());
    pluginChainEditor_->setSafetyVolumeState(audioEngine_.isSafetyHeadroomEnabled());
    pluginChainEditor_->setSafetyHeadroom(audioEngine_.getSafetyHeadroomdB());

    pluginChainEditor_->onChainModified = [this] {
        // Chain structure changed (plugin add/remove/reorder) clear crash flag
        // so audio resumes after the problematic plugin is removed.
        audioEngine_.clearChainCrash();

        if (loadingSlot_ || partialLoad_) return;
        int slot = presetManager_->getActiveSlot();
        if (slot >= 0)
            presetManager_->saveSlot(slot);
        markSettingsDirty();
    };

    // Auto-save when a plugin editor window is closed (captures parameter changes)
    audioEngine_.getVSTChain().onEditorClosed = [this] {
        if (loadingSlot_ || partialLoad_) return;
        int slot = presetManager_->getActiveSlot();
        if (slot >= 0)
            presetManager_->saveSlot(slot);
        markSettingsDirty();
    };

    savePresetBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF3A3A5A));
    savePresetBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    savePresetBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    savePresetBtn_.onClick = [this] {
        auto chooser = std::make_shared<juce::FileChooser>(
            "Save Preset", PresetManager::getPresetsDirectory(), "*.dppreset");
        auto safeThis = juce::Component::SafePointer<MainComponent>(this);
        chooser->launchAsync(juce::FileBrowserComponent::saveMode |
                             juce::FileBrowserComponent::warnAboutOverwriting |
                             juce::FileBrowserComponent::canSelectFiles,
                             [safeThis, chooser](const juce::FileChooser& fc) {
            if (!safeThis) return;
            auto file = fc.getResult();
            if (file != juce::File()) {
                auto target = file.withFileExtension("dppreset");
                if (!safeThis->presetManager_->savePreset(target))
                    safeThis->showNotification("Preset could not be saved",
                                               NotificationLevel::Error);
            }
        });
    };
    addAndMakeVisible(savePresetBtn_);

    loadPresetBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF3A3A5A));
    loadPresetBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    loadPresetBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    loadPresetBtn_.onClick = [this] {
        if (presetManager_->isStartupProtected()) showStartupRecovery();
        else chooseUserPreset();
    };
    addAndMakeVisible(loadPresetBtn_);

    // Quick Preset Slot Buttons (A..E)
    presetSlotBar_ = std::make_unique<PresetSlotBar>(
        *presetManager_, audioEngine_, *pluginChainEditor_, loadingSlot_, partialLoad_);
    presetSlotBar_->onSettingsDirty = [this] { markSettingsDirty(); };
    presetSlotBar_->onRefreshUI = [this] { refreshUI(); };
    presetSlotBar_->onNotification = [this](const juce::String& msg, NotificationLevel level) {
        showNotification(msg, level);
    };
    addAndMakeVisible(*presetSlotBar_);

    // Action Handler (routes ActionEvents to engine/UI)
    actionHandler_ = std::make_unique<ActionHandler>(
        audioEngine_, *presetManager_, *presetSlotBar_, loadingSlot_, partialLoad_);
    actionHandler_->onDirty = [this] { markSettingsDirty(); };
    actionHandler_->onInputGainSync = [this](float gain) {
        inputGainSlider_.setValue(gain, juce::dontSendNotification);
    };
    actionHandler_->onPanicStateChanged = [this](bool muted) {
        panicMuteBtn_.setButtonText(muted ? "UNMUTE" : "PANIC MUTE");
        panicMuteBtn_.setColour(juce::TextButton::buttonColourId,
                                juce::Colour(muted ? 0xFF4CAF50u : 0xFFE05050u));
    };
    actionHandler_->onIpcStateChanged = [this](bool enabled) {
        if (auto* outPanel = dynamic_cast<OutputPanel*>(rightTabs_->getTabContentComponent(1)))
            outPanel->setIpcToggleState(enabled);
    };
    actionHandler_->onNotification = [this](const juce::String& msg, NotificationLevel level) {
        showNotification(msg, level);
    };
    actionHandler_->getRecordingFolder = [this]() -> juce::File {
        return outputPanelPtr_ ? outputPanelPtr_->getRecordingFolder()
            : juce::File::getSpecialLocation(
                juce::File::userDocumentsDirectory).getChildFile("DirectPipe Recordings");
    };
    actionHandler_->onRecordingStopped = [this](const juce::File& file) {
        if (outputPanelPtr_ && audioEngine_.getRecorder().getRecordedSeconds() > 0.0)
            outputPanelPtr_->setLastRecordedFile(file);
    };
    actionHandler_->onAutoPresetSwitch = [this] {
        // Trigger the Auto button's onClick handler (same behavior for HTTP/WS/MIDI)
        if (autoProcessorBtn_.onClick)
            autoProcessorBtn_.onClick();
    };

    // Settings Autosaver (dirty-flag + debounce + save/load)
    settingsAutosaver_ = std::make_unique<SettingsAutosaver>(
        *presetManager_, audioEngine_, loadingSlot_, partialLoad_);
    settingsAutosaver_->onRestorePanicMute = [this] {
        actionHandler_->restorePanicMuteFromSettings();
    };
    settingsAutosaver_->onPostLoad = [this] {
        startupPlan_ = {};
        refreshUI();
        presetSlotBar_->updateSlotButtonStates();
    };
    settingsAutosaver_->onFlushLogs = [this] {
        if (auto* sp = dynamic_cast<LogPanel*>(rightTabs_->getTabContentComponent(3)))
            sp->flushPendingLogs();
    };
    settingsAutosaver_->onShowWindow = [safeThis = juce::Component::SafePointer<MainComponent>(this)] {
        if (!safeThis) return;
        if (auto* w = safeThis->getTopLevelComponent()) {
            // Startup-only behavior: if enabled, first show path routes to tray/minimized state.
            const bool tray = !safeThis->partialLoad_.load() && safeThis->isStartMinimizedToTrayOnLaunchEnabled();
            if (tray) {
                if (auto* docWindow = dynamic_cast<juce::DocumentWindow*>(w))
                    docWindow->closeButtonPressed();
                else
                    w->setVisible(false);
            } else {
                w->setVisible(true);
            }
            const auto* window = dynamic_cast<juce::DocumentWindow*>(w);
            const bool policyApplied = tray
                ? (!w->isVisible() || (window != nullptr && window->isMinimised()))
                : w->isVisible();
            const bool recovery = ControlMappingStore::isRecoverySession();
            const auto state = safeThis->settingsAutosaver_->startupState(recovery);
            const bool ready = state != SettingsAutosaver::StartupState::incomplete && policyApplied;
            if (ready && state == SettingsAutosaver::StartupState::recoveryOffline) {
                // Use the existing idle-audio merge. Do not serialize an unprepared graph.
                safeThis->settingsAutosaver_->markDirty();
                safeThis->showNotification("Recovery mode: no audio device available. Output remains muted.",
                                           NotificationLevel::Warning);
            }
            const auto mode = tray ? juce::String("tray") : juce::String("window");
            const auto reason = ready ? "startup ready (" + mode + ")"
                : (policyApplied ? "Initial settings or plug-in restore was incomplete (" + mode + ")"
                                 : "Startup window/tray policy was not applied");
            safeThis->micLevelStartupBoundaryApplied_ = policyApplied;
            safeThis->syncWindowsMicLevelKeeper();
            juce::Logger::writeToLog("[APP] " + reason);
            if (!recovery)
                safeThis->updateChecker_.cleanupPreviousUpdate(ready, reason);
        }
    };

    // Status Updater (mute indicators, status bar, broadcaster)
    statusUpdater_ = std::make_unique<StatusUpdater>(audioEngine_, broadcaster_);

    // Mute Status Indicators (clickable)
    auto setupMuteBtn = [this](juce::TextButton& btn) {
        btn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4CAF50));
        btn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        addAndMakeVisible(btn);
    };
    setupMuteBtn(outputMuteBtn_);
    setupMuteBtn(monitorMuteBtn_);
    setupMuteBtn(vstMuteBtn_);
    vstMuteBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4CAF50));
    outputMuteBtn_.onClick = [this] { actionHandler_->toggleOutputMute(); };
    monitorMuteBtn_.onClick = [this] { actionHandler_->toggleMonitorMute(); };
    vstMuteBtn_.onClick = [this] { actionHandler_->toggleIpcMute(); };

    // Panic Mute Button
    panicMuteBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE05050));
    panicMuteBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panicMuteBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    panicMuteBtn_.onClick = [this] { actionHandler_->togglePanicMute(); };
    addAndMakeVisible(panicMuteBtn_);

    // Input Mute Button
    inputMuteBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4CAF50));  // green = active
    inputMuteBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    inputMuteBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    inputMuteBtn_.onClick = [this] {
        dispatcher_.dispatch({Action::InputMuteToggle});
    };
    addAndMakeVisible(inputMuteBtn_);

    // Section Labels (left column only)
    auto setupLabel = [](juce::Label& label, const juce::String& text) {
        label.setText(text, juce::dontSendNotification);
        label.setFont(juce::Font(16.0f, juce::Font::bold));
        label.setColour(juce::Label::textColourId, juce::Colours::white);
    };
    setupLabel(inputSectionLabel_, "INPUT");
    setupLabel(vstSectionLabel_, "VST CHAIN");
    addAndMakeVisible(inputSectionLabel_);
    addAndMakeVisible(vstSectionLabel_);

    // Status Bar Labels
    auto setupStatusLabel = [this](juce::Label& label) {
        label.setFont(juce::Font(13.0f));
        label.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(label);
    };
    setupStatusLabel(latencyLabel_);
    setupStatusLabel(cpuLabel_);
    cpuLabel_.addMouseListener(this, false);  // Click to reset XRun counter
    setupStatusLabel(formatLabel_);
    setupStatusLabel(portableLabel_);

    // Show portable mode indicator
    if (ControlMappingStore::isPortableMode()) {
        portableLabel_.setText(ControlMappingStore::isRecoverySession() ? "Recovery" : "Portable",
                               juce::dontSendNotification);
        portableLabel_.setColour(juce::Label::textColourId,
            enableExternalControls ? juce::Colour(0xFF6C63FF) : juce::Colour(0xFFFF9800));

        // Audio-only mode: append to window title for persistent visibility
        if (!enableExternalControls) {
            auto safeThis = juce::Component::SafePointer<MainComponent>(this);
            juce::MessageManager::callAsync([safeThis] {
                if (!safeThis) return;
                if (auto* w = safeThis->getTopLevelComponent())
                    if (auto* dw = dynamic_cast<juce::DocumentWindow*>(w))
                        dw->setName(dw->getName() + (ControlMappingStore::isRecoverySession()
                            ? " (Recovery)" : " (Audio Only)"));
            });
        }
    }

    // Credit + version hyperlink (click opens GitHub)
    creditLink_.setButtonText("v" + juce::String(ProjectInfo::versionString) + " | Created by LiveTrack");
    creditLink_.setFont(juce::Font(12.0f), false);
    creditLink_.setColour(juce::HyperlinkButton::textColourId, juce::Colour(0xFF666680));
    creditLink_.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(creditLink_);

    // Notification Bar (overlays status bar labels on error)
    addAndMakeVisible(notificationBar_);
    notificationBar_.setVisible(false);

    // Bind UI component pointers to StatusUpdater (all components created above)
    statusUpdater_->setUI(&latencyLabel_, &cpuLabel_, &formatLabel_,
                          &inputMuteBtn_, &outputMuteBtn_, &monitorMuteBtn_, &vstMuteBtn_,
                          &panicMuteBtn_,
                          &inputGainSlider_, inputMeter_.get(), outputMeter_.get());

    // Start UI update timer (30 Hz)
    startTimerHz(30);

    setSize(kDefaultWidth, kDefaultHeight);

    // Auto-load last saved settings
    settingsAutosaver_->loadFromFile();
    presetSlotBar_->updateSlotButtonStates();
    updateAutoButtonVisual();

    // Startup only marks a strictly newer published host release in the link.
    // It does not open Receiver maintenance or prompt when current/ahead.
    updateChecker_.onUpdateAvailable = [safeThis = juce::Component::SafePointer<MainComponent>(this)](
            const juce::String& version, const juce::String& /*downloadUrl*/) {
        if (!safeThis) return;
        safeThis->creditLink_.setButtonText(
            "NEW v" + version + " | v" +
            juce::String(ProjectInfo::versionString) + " | Created by LiveTrack");
        safeThis->creditLink_.setColour(juce::HyperlinkButton::textColourId,
                                        juce::Colour(0xFFFFAA33));
        safeThis->creditLink_.setURL({});
        safeThis->creditLink_.onClick = [safeThis]() {
            if (safeThis) safeThis->updateChecker_.showUpdateDialog();
        };
    };
    updateChecker_.onPostUpdateNotification = [safeThis = juce::Component::SafePointer<MainComponent>(this)](
            const juce::String& version) {
        if (!safeThis) return;
        safeThis->showNotification("Updated to v" + version + " successfully!",
                                   NotificationLevel::Info);
    };
    if (!ControlMappingStore::isRecoverySession())
        updateChecker_.checkForUpdate();

    // Notify if running in audio-only mode (external controls disabled)
    if (!controlManager_->isExternalControlsActive()) {
        auto safeThis = juce::Component::SafePointer<MainComponent>(this);
        juce::MessageManager::callAsync([safeThis] {
            if (safeThis)
                safeThis->showNotification(ControlMappingStore::isRecoverySession()
                        ? "Recovery mode: separate settings, external controls disabled"
                        : "Audio only mode (another DirectPipe controls hotkeys/MIDI/API)",
                    NotificationLevel::Info);
        });
    }
}

MainComponent::~MainComponent()
{
    stopTimer();
    if (windowsMicLevelKeeper_)
        windowsMicLevelKeeper_->stop();
    if (!settingsAutosaver_->flushForShutdown()) {
        juce::Logger::writeToLog(
            "[PRESET] Shutdown completed without persisting the latest non-plugin settings");
    }
    dispatcher_.removeListener(this);
    controlManager_->shutdown();
    audioEngine_.shutdown();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

// Action handling

void MainComponent::onAction(const ActionEvent& event)
{
    // ActionDispatcher guarantees message-thread delivery, so no thread check needed.
    handleAction(event);
}

void MainComponent::handleAction(const ActionEvent& event)
{
    actionHandler_->handle(event);
}

// Paint

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xFF1E1E2E));

    // Status bar background
    g.setColour(juce::Colour(0xFF15152A));
    g.fillRect(0, getHeight() - kStatusBarHeight, getWidth(), kStatusBarHeight);
}

// Layout

void MainComponent::resized()
{
    auto bounds = getLocalBounds().reduced(10);
    int halfW = bounds.getWidth() / 2 - 5;

    // Left Column: Input Meter (left edge) + Controls
    int lx = bounds.getX();
    int ly = bounds.getY();

    // Input meter: full height on left edge (like output meter on right)
    int meterAreaBottom = bounds.getBottom() - 34;
    inputMeter_->setBounds(lx, ly, kMeterWidth, meterAreaBottom - ly);

    // Content area starts after the meter
    int cx = lx + kMeterWidth + 8;
    int cw = halfW - kMeterWidth - 8;
    int y = ly;

    // INPUT Section
    {
        int btnW = (cw - 4 * 2) / 3; // match OUT button width
        int btnH = 30;               // match OUT/MON/VST button height
        inputSectionLabel_.setBounds(cx, y, cw - btnW - 6, 24);
        inputMuteBtn_.setBounds(cx + cw - btnW, y, btnW, btnH);
    }
    y += 32;

    // Input gain row: [Gain:] [slider] [Auto]
    {
        int autoBtnW = 56;
        int autoBtnH = 28;
        int gap = 6;
        inputGainLabel_.setBounds(cx, y, 40, 24);
        inputGainSlider_.setBounds(cx + 44, y, cw - 44 - autoBtnW - gap, 24);
        autoProcessorBtn_.setBounds(cx + cw - autoBtnW, y - 2, autoBtnW, autoBtnH);
    }
    y += 30;

    // VST CHAIN Section
    {
        // Layout: [LABEL] [Save][Load]
        int lblW = 70;
        int btnGap = 2;
        int availW = cw - lblW - btnGap;
        int nBtns = 2;
        int bw = (availW - btnGap * (nBtns - 1)) / nBtns;

        vstSectionLabel_.setBounds(cx, y, lblW, 24);
        int bx = cx + lblW + btnGap;
        savePresetBtn_.setBounds(bx, y, bw, 24);
        bx += bw + btnGap;
        loadPresetBtn_.setBounds(bx, y, bw, 24);
    }
    y += 26;

    // Quick preset slot buttons (A..E) layout handled by PresetSlotBar::resized()
    presetSlotBar_->setBounds(cx, y, cw, 26);
    y += 30;

    // Bottom controls: OUT/MON/VST indicators (30px) + gap (4px) + PANIC MUTE (32px) = 66px
    int bottomControlsH = 30 + 4 + 32;
    int bottomY = bounds.getBottom() - kStatusBarHeight - bottomControlsH;

    // Plugin chain fills remaining space between preset slots and bottom controls
    int chainH = (std::max)(0, bottomY - y - 4);
    pluginChainEditor_->setBounds(cx, y, cw, chainH);

    // Mute status indicators (OUT / MON / VST)
    {
        int gap = 4;
        int indicatorW = (cw - gap * 2) / 3;
        int lastW = cw - (indicatorW + gap) * 2;
        outputMuteBtn_.setBounds(cx, bottomY, indicatorW, 30);
        monitorMuteBtn_.setBounds(cx + indicatorW + gap, bottomY, indicatorW, 30);
        vstMuteBtn_.setBounds(cx + (indicatorW + gap) * 2, bottomY, lastW, 30);
    }

    // PANIC MUTE button (below indicators: 30px height + 4px gap)
    panicMuteBtn_.setBounds(cx, bottomY + 30 + 4, cw, 32);

    // Right Column: Tabbed Panel + Output Meter
    int rx = bounds.getX() + halfW + 10;
    int rw = bounds.getWidth() - halfW - 10;
    int ry = bounds.getY();

    int tabH = bounds.getBottom() - ry - 34;

    // Output meter alongside tabs
    outputMeter_->setBounds(rx + rw - (kMeterWidth + 5), ry + 30, kMeterWidth, tabH - 30);

    // Tabbed panel (leaves space for output meter)
    rightTabs_->setBounds(rx, ry, rw - 50, tabH);

    // Status Bar
    int statusY = getHeight() - kStatusBarHeight + 3;
    int creditW = 200;
    int infoW = getWidth() - creditW - 10;  // all space minus credit area
    int col3 = infoW / 3;
    latencyLabel_.setBounds(5, statusY, col3, 24);
    cpuLabel_.setBounds(5 + col3, statusY, col3, 24);
    formatLabel_.setBounds(5 + col3 * 2, statusY, col3, 24);
    portableLabel_.setBounds(5 + infoW, statusY, 100, 24);
    creditLink_.setBounds(getWidth() - creditW, statusY, creditW - 5, 24);
    notificationBar_.setBounds(0, statusY - 3, getWidth(), kStatusBarHeight);
}

// Auto button right-click menu

void MainComponent::mouseDown(const juce::MouseEvent& e)
{
    // Click CPU label to reset XRun counter
    if (e.eventComponent == &cpuLabel_) {
        audioEngine_.requestXRunReset();
        showNotification("XRun counter reset", NotificationLevel::Info);
        return;
    }

    // Right-click on Auto button shows context menu
    if (e.mods.isPopupMenu() && e.eventComponent == &autoProcessorBtn_) {
        if (presetManager_->isStartupProtected()) {
            showNotification("Auto is read-only. Open Recovery to restore your setup.", NotificationLevel::Info);
            return;
        }
        juce::PopupMenu menu;
        menu.addItem(1, "Reset Auto to Defaults");

        auto safeThis = juce::Component::SafePointer<MainComponent>(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&autoProcessorBtn_),
            [safeThis](int menuResult) {
                if (!safeThis) return;
                if (menuResult == 1) {
                    if (safeThis->loadingSlot_) return;
                    safeThis->loadingSlot_ = true;
                    if (safeThis->presetManager_) {
                        juce::Logger::writeToLog("[PRESET] GUI auto reset: "
                            + PresetManager::formatSlotForLog(safeThis->presetManager_->getActiveSlot())
                            + " -> " + PresetManager::formatSlotForLog(PresetSlotBar::kAutoSlotIndex));
                    }

                    // Reset: clear chain, add default processors, save
                    auto& chain = safeThis->audioEngine_.getVSTChain();
                    const VSTChain::ScopedPresetGapMeasurement gap(chain, "Auto reset to defaults");

                    // Remove all plugins from chain
                    while (chain.getPluginCount() > 0) {
                        if (!chain.removePlugin(0)) {
                            safeThis->showNotification("Auto reset: failed to remove plugin", NotificationLevel::Error);
                            safeThis->loadingSlot_ = false;
                            return;
                        }
                    }

                    // Add default built-in processors
                    auto result = chain.addAutoProcessors();
                    if (!result.success) {
                        safeThis->showNotification("Auto reset failed: " + result.message, NotificationLevel::Error);
                        safeThis->partialLoad_ = true;
                        safeThis->loadingSlot_ = false;
                        return;
                    }

                    safeThis->partialLoad_ = false;
                    // Save to Auto slot
                    int autoIdx = PresetSlotBar::kAutoSlotIndex;
                    if (safeThis->presetManager_) {
                        safeThis->presetManager_->setActiveSlot(autoIdx);
                        if (!safeThis->presetManager_->saveSlot(autoIdx))
                            safeThis->showNotification("Auto preset could not be saved",
                                                       NotificationLevel::Error);
                    }

                    safeThis->loadingSlot_ = false;

                    // The chain row reports actual RNNoise processing status.

                    safeThis->refreshUI();
                    safeThis->markSettingsDirty();
                }
            });
        return;
    }

    juce::Component::mouseDown(e);
}

// Timer

void MainComponent::timerCallback()
{
    syncWindowsMicLevelKeeper();
    audioEngine_.getRecorder().stopIfWriteFailed();
    // Drain notification queue
    {
        PendingNotification notif;
        while (audioEngine_.popNotification(notif))
            showNotification(notif.message, notif.level);

        notificationBar_.tick();
        if (!notificationBar_.isActive()) {
            const auto warning = audioEngine_.getRecorder().takeNextRecordingLossWarning();
            if (warning.isNotEmpty())
                showNotification(warning, NotificationLevel::Warning);
        }
        bool notifActive = notificationBar_.isActive();
        if (notifActive != cachedNotifActive_) {
            cachedNotifActive_ = notifActive;
            latencyLabel_.setVisible(!notifActive);
            cpuLabel_.setVisible(!notifActive);
            formatLabel_.setVisible(!notifActive);
            portableLabel_.setVisible(!notifActive);
        }
    }

    // Flush log entries to Log tab
    if (auto* logComp = dynamic_cast<LogPanel*>(rightTabs_->getTabContentComponent(3)))
        logComp->flushPendingLogs();

    // Status bar, mute indicators, level meters, broadcaster
    statusUpdater_->tick(presetManager_.get(), PresetManager::kNumSlots);

    // Sync Auto button visual (active/inactive)
    updateAutoButtonVisual();

    // Sync limiter toggle + ceiling + GR in chain editor
    if (pluginChainEditor_) {
        pluginChainEditor_->setLimiterState(audioEngine_.getSafetyLimiter().isEnabled());
        pluginChainEditor_->setLimiterCeiling(audioEngine_.getSafetyLimiter().getCeilingdB());
        pluginChainEditor_->setSafetyVolumeState(audioEngine_.isSafetyHeadroomEnabled());
        pluginChainEditor_->setSafetyHeadroom(audioEngine_.getSafetyHeadroomdB());
        pluginChainEditor_->setLimiterGR(audioEngine_.getSafetyLimiter().getCurrentGainReduction());
    }

    // Update recording state in OutputPanel (Output tab)
    if (outputPanelPtr_) {
        bool isRec = audioEngine_.getRecorder().isRecording();
        double recSecs = audioEngine_.getRecorder().getRecordedSeconds();
        outputPanelPtr_->updateRecordingState(isRec, recSecs);
    }

    // Device reconnection check (~3s interval fallback for missed change notifications)
    audioEngine_.checkReconnection();

    // Dirty-flag auto-save with 1-second debounce
    settingsAutosaver_->tick();
}

// Settings dirty flag

void MainComponent::syncWindowsMicLevelKeeper()
{
    if (!windowsMicLevelKeeper_)
        return;

    // App-settings imports can run before their containing transaction commits.
    // Only a completed startup boundary and stable outer restore may arm the worker.
    const bool ready = micLevelStartupBoundaryApplied_
        && !micLevelRestoreIncomplete_
        && !presetManager_->isStartupProtected()
        && !loadingSlot_.load(std::memory_order_acquire)
        && !partialLoad_.load(std::memory_order_acquire)
        && audioEngine_.getVSTChain().isStable();
    if (!ready)
        windowsMicLevelKeeper_->setStartupReady(false);

    const auto setup = audioEngine_.getDeviceManager().getAudioDeviceSetup();
    auto* device = audioEngine_.getDeviceManager().getCurrentAudioDevice();
    const bool active = device && device->isPlaying()
        && !audioEngine_.isInputDeviceLost()
        && !device->getActiveInputChannels().isZero();
    windowsMicLevelKeeper_->updateInputContext({ audioEngine_.getCurrentDeviceType(),
                                                setup.inputDeviceName, active,
                                                active ? device->getWindowsInputEndpointId() : juce::String{} });
    if (ready)
        windowsMicLevelKeeper_->setStartupReady(true);
}

void MainComponent::markSettingsDirty()
{
    settingsAutosaver_->markDirty();
}

void MainComponent::clearPresetRuntimeForMaintenance()
{
    if (presetSlotBar_)
        presetSlotBar_->resetPendingSlot();

    loadingSlot_ = true;  // suppress autosave while the destructive transition is active
    auto& chain = audioEngine_.getVSTChain();
    chain.cancelPendingAsyncLoad();
    for (int i = chain.getPluginCount() - 1; i >= 0; --i) {
        if (!chain.removePlugin(i))
            showNotification("A plug-in could not be removed during maintenance",
                             NotificationLevel::Error);
    }

    presetManager_->clearRuntimeSlotState();
    partialLoad_ = presetManager_->isStartupProtected();
    loadingSlot_ = false;

    if (presetSlotBar_)
        presetSlotBar_->setSlotButtonsEnabled(true);
    if (pluginChainEditor_)
        pluginChainEditor_->hideLoadingState();
}

void MainComponent::setStartMinimizedToTrayOnLaunch(bool enabled, bool markDirty)
{
    if (startMinimizedToTrayOnLaunch_ == enabled)
        return;

    startMinimizedToTrayOnLaunch_ = enabled;
    syncStartMinimizedToTrayToggle();

    if (markDirty)
        markSettingsDirty();
}

void MainComponent::syncStartMinimizedToTrayToggle()
{
    if (!rightTabs_) return;
    if (auto* logComp = dynamic_cast<LogPanel*>(rightTabs_->getTabContentComponent(3)))
        logComp->setStartMinimizedToTrayEnabled(startMinimizedToTrayOnLaunch_);
}

void MainComponent::syncAutoStartToggle()
{
    if (!rightTabs_) return;
    if (auto* logComp = dynamic_cast<LogPanel*>(rightTabs_->getTabContentComponent(3)))
        logComp->setAutoStartEnabled(Platform::isAutoStartEnabled());
}

void MainComponent::togglePanicMute()
{
    if (actionHandler_)
        actionHandler_->togglePanicMute();
}

void MainComponent::chooseUserPreset()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Load Preset", PresetManager::getPresetsDirectory(), "*.dppreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent>(this), chooser](const juce::FileChooser& fc) {
            if (safe && fc.getResult().existsAsFile()) safe->loadUserPreset(fc.getResult());
        });
}

void MainComponent::loadUserPreset(const juce::File& file, bool skipInvalidMicHold)
{
    const bool retry = presetManager_->isStartupProtected();
    auto safe = juce::Component::SafePointer<MainComponent>(this);
    const auto request = settingsAutosaver_->loadUserPresetAsync(file, [safe] {
        if (!safe) return;
        safe->savePresetBtn_.setEnabled(false);
        safe->loadPresetBtn_.setEnabled(false);
        if (safe->windowsMicLevelKeeper_) safe->windowsMicLevelKeeper_->setStartupReady(false);
        safe->presetSlotBar_->setSlotButtonsEnabled(false);
        safe->pluginChainEditor_->showLoadingState();
    }, [safe, retry](bool loaded) {
        if (!safe) return;
        safe->savePresetBtn_.setEnabled(true);
        safe->loadPresetBtn_.setEnabled(true);
        safe->presetSlotBar_->setSlotButtonsEnabled(true);
        safe->pluginChainEditor_->hideLoadingState();
        if (retry && loaded) {
            safe->startupPlan_ = {};
            safe->showNotification("Setup restored. Check devices before unmuting input and output.",
                                   NotificationLevel::Info);
        } else if (!loaded && retry) {
            safe->showStartupRecovery("Restore failed. Check the saved audio devices and effects.");
        } else if (!loaded) {
            safe->showNotification("Preset could not be loaded. Check the log for details.",
                                   NotificationLevel::Warning);
        }
        safe->refreshUI();
        safe->presetSlotBar_->updateSlotButtonStates();
    }, skipInvalidMicHold);
    if (safe && !request) {
        if (retry) safe->showStartupRecovery(request.message);
        else safe->showNotification(request.message, NotificationLevel::Warning);
    }
}

void MainComponent::showStartupRecovery(const juce::String& failure)
{
    if (recoveryPromptOpen_ || !presetManager_->isStartupProtected()) return;
    auto info = StartupRecovery::inspect();
    if (!startupPlan_.problems.isEmpty()) {
        info.reason = "Some plug-ins are unavailable. View details for their names.";
        info.details = "Unavailable plug-ins\n" + startupPlan_.problems.joinIntoString("\n")
            + "\nCheck the installed versions and rescan their folders.\n\n" + info.details;
        if (!startupPlan_.available.empty())
            info.details = "Load temporarily opens only the available effects. Use Save Temp As to keep a separate preset.\n"
                + info.details;
    }
    if (failure.isNotEmpty()) {
        info.details = "Last attempt\n" + failure + "\n\n" + info.reason + "\n" + info.details;
        info.reason = failure;
    }
    recoveryPromptOpen_ = true;
    auto safe = juce::Component::SafePointer<MainComponent>(this);
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "DirectPipe Recovery";
    options.dialogBackgroundColour = juce::Colour(0xFF1E1E2E);
    options.componentToCentreAround = this;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    const bool muted = audioEngine_.isInputMuted() && audioEngine_.isOutputMuted()
        && !audioEngine_.isMonitorEnabled() && !audioEngine_.isIpcEnabled();
    options.content.setOwned(new StartupRecoveryPanel(info, muted, !startupPlan_.available.empty(),
        [safe](juce::File& saved) {
            if (!safe) return juce::Result::fail("DirectPipe is closing.");
            const auto result = safe->settingsAutosaver_->saveRecoveryCopy();
            if (result.wasOk()) saved = safe->settingsAutosaver_->getRecoveryCopy();
            return result;
        }));
    options.create()->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe, last = info.lastWorking](int result) {
            if (!safe) return;
            safe->recoveryPromptOpen_ = false;
            if (!safe->presetManager_->isStartupProtected()) return;
            switch (result) {
                case StartupRecoveryPanel::lastWorking: safe->loadUserPreset(last); break;
                case StartupRecoveryPanel::choosePreset: safe->chooseUserPreset(); break;
                case StartupRecoveryPanel::skipMicHold:
                    safe->loadUserPreset(PresetManager::getAutoSaveFile(), true);
                    break;
                case StartupRecoveryPanel::temporary: safe->loadTemporaryChain(safe->startupPlan_); break;
                default: break;
            }
        }), true);
}

void MainComponent::offerTemporaryChain(PresetManager::RecoveryPlan plan)
{
    if (recoveryPromptOpen_) return;
    if (presetManager_->isStartupProtected()) {
        startupPlan_ = std::move(plan);
        showStartupRecovery();
        return;
    }
    if (plan.problems.isEmpty()) return;

    recoveryPromptOpen_ = true;
    auto message = "DirectPipe could not load these plug-ins.\n\n" + plan.problems.joinIntoString("\n")
        + "\n\nCheck the installed versions and scan their folders again. See the log for saved paths.";
    auto options = juce::MessageBoxOptions()
        .withIconType(juce::MessageBoxIconType::NoIcon)
        .withTitle("Plug-ins unavailable");
    if (!plan.available.empty()) {
        message += "\n\nLoad the other " + juce::String(static_cast<int>(plan.available.size()))
            + (plan.available.size() == 1 ? " processor" : " processors")
            + " temporarily? This replaces the live chain and keeps current audio and control settings."
              " Autosave pauses until you select a slot. Restart to retry the saved setup.";
        options = options.withButton("Load temporarily").withButton("Cancel");
    } else {
        options = options.withButton("Close");
    }
    juce::AlertWindow::showAsync(options.withMessage(message),
        [safe = juce::Component::SafePointer<MainComponent>(this), plan = std::move(plan)](int result) mutable {
            if (!safe) return;
            safe->recoveryPromptOpen_ = false;
            if (result == 1 && !plan.available.empty()) safe->loadTemporaryChain(std::move(plan));
        });
}

void MainComponent::loadTemporaryChain(PresetManager::RecoveryPlan plan)
{
    if (loadingSlot_.exchange(true)) {
        showNotification("Another preset is loading. Retry after it finishes.", NotificationLevel::Warning);
        return;
    }
    presetSlotBar_->setSlotButtonsEnabled(false);
    pluginChainEditor_->showLoadingState();
    presetManager_->loadTemporaryChain(std::move(plan),
        [safe = juce::Component::SafePointer<MainComponent>(this)](bool ok) {
            if (!safe) return;
            if (ok) safe->partialLoad_ = true;
            safe->loadingSlot_ = false;
            safe->presetSlotBar_->setSlotButtonsEnabled(true);
            safe->pluginChainEditor_->hideLoadingState();
            safe->presetSlotBar_->updateSlotButtonStates();
            safe->refreshUI();
            const auto message = safe->presetManager_->isStartupProtected()
                ? "Temporary effects active. Autosave stays paused until you restore your setup."
                : "Temporary chain active. Select a slot to resume autosave.";
            safe->showNotification(ok ? message : "Temporary load failed. Check the plug-in log.",
                                   ok ? NotificationLevel::Info : NotificationLevel::Error);
        });
}

void MainComponent::refreshUI()
{
    const bool protectedStartup = presetManager_ && presetManager_->isStartupProtected();
    loadPresetBtn_.setButtonText(protectedStartup ? "Recovery..." : "Load Preset");
    loadPresetBtn_.setColour(juce::TextButton::buttonColourId,
                             juce::Colour(protectedStartup ? 0xFF554BCC : 0xFF3A3A5A));
    loadPresetBtn_.setTooltip(protectedStartup ? "Autosave paused. Reopen recovery options." : "Load a preset");
    savePresetBtn_.setButtonText(protectedStartup || (presetManager_ && presetManager_->isTemporaryChain())
        ? "Save Temp As" : "Save Preset");
    syncWindowsMicLevelKeeper();
    inputGainSlider_.setValue(audioEngine_.getInputGain(), juce::dontSendNotification);

    // Get tab content components for refresh
    if (auto* audioSettingsComp = dynamic_cast<AudioSettings*>(rightTabs_->getTabContentComponent(0))) {
        audioSettingsComp->refreshFromEngine();
    }

    if (pluginChainEditor_)
        pluginChainEditor_->refreshList();

    if (auto* outputComp = dynamic_cast<OutputPanel*>(rightTabs_->getTabContentComponent(1)))
        outputComp->refreshDeviceLists();

    syncAutoStartToggle();

    bool muted = audioEngine_.isMuted();
    panicMuteBtn_.setButtonText(muted ? "UNMUTE" : "PANIC MUTE");
    panicMuteBtn_.setColour(juce::TextButton::buttonColourId,
                            juce::Colour(muted ? 0xFF4CAF50u : 0xFFE05050u));

    // IPC toggle state (Output tab = index 1)
    if (auto* outPanel = dynamic_cast<OutputPanel*>(rightTabs_->getTabContentComponent(1)))
        outPanel->setIpcToggleState(audioEngine_.isIpcEnabled());

    // Auto button visual state
    updateAutoButtonVisual();
}

// Auto Button Visual

void MainComponent::updateAutoButtonVisual()
{
    bool autoActive = (presetManager_ && presetManager_->getActiveSlot() == PresetSlotBar::kAutoSlotIndex);
    if (autoActive) {
        autoProcessorBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFFFC107));   // Bright yellow (active)
        autoProcessorBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
        autoProcessorBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
    } else {
        autoProcessorBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF7D6200));   // Darker pressed yellow (inactive)
        autoProcessorBtn_.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
        autoProcessorBtn_.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
    }
}

// Notification

void MainComponent::showNotification(const juce::String& message, NotificationLevel level)
{
    int durationTicks;
    switch (level) {
        case NotificationLevel::Critical: durationTicks = 240; break; // 8s
        case NotificationLevel::Error:    durationTicks = 150; break; // 5s
        case NotificationLevel::Warning:  durationTicks = 120; break; // 4s
        default:                          durationTicks = 90;  break; // 3s
    }
    notificationBar_.showNotification(message, level, durationTicks);
    juce::Logger::writeToLog("[Notification] " + message);
}

} // namespace directpipe
