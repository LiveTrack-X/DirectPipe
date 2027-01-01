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
 * @file HotkeyTab.cpp
 * @brief Hotkey bindings tab implementation
 */

#include "HotkeyTab.h"

namespace directpipe {

// =============================================================================
//  HotkeyTab::BindingRow — per-row drag source + drop target
// =============================================================================

HotkeyTab::BindingRow::BindingRow(HotkeyTab& owner, int rowIndex)
    : owner_(owner), rowIndex_(rowIndex)
{
    // Action label — mouse clicks pass through to row (for drag initiation)
    actionLabel_.setColour(juce::Label::textColourId, juce::Colour(kTextColour));
    actionLabel_.setFont(juce::Font(12.0f));
    actionLabel_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(actionLabel_);

    // Shortcut label (prominent badge style) — mouse clicks pass through
    shortcutLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFAA99FF));
    shortcutLabel_.setColour(juce::Label::backgroundColourId, juce::Colour(0xFF3D3870));
    shortcutLabel_.setFont(juce::Font(13.0f, juce::Font::bold));
    shortcutLabel_.setJustificationType(juce::Justification::centred);
    shortcutLabel_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(shortcutLabel_);

    // [Set] button
    setButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(kSurfaceColour));
    setButton_.setColour(juce::TextButton::textColourOnId, juce::Colour(kTextColour));
    setButton_.setColour(juce::TextButton::textColourOffId, juce::Colour(kTextColour));
    setButton_.onClick = [this] { owner_.onSetClicked(rowIndex_); };
    addAndMakeVisible(setButton_);

    // [X] remove button
    removeButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(kSurfaceColour));
    removeButton_.setColour(juce::TextButton::textColourOnId, juce::Colour(0xFFE05050));
    removeButton_.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFE05050));
    removeButton_.onClick = [this] { owner_.onRemoveClicked(rowIndex_); };
    addAndMakeVisible(removeButton_);
}

void HotkeyTab::BindingRow::update(int newRowIndex, const juce::String& actionName,
                                    const juce::String& shortcutName, bool alt)
{
    rowIndex_ = newRowIndex;
    altBg_ = alt;
    actionLabel_.setText(actionName, juce::dontSendNotification);
    shortcutLabel_.setText(shortcutName, juce::dontSendNotification);
    setButton_.onClick = [this] { owner_.onSetClicked(rowIndex_); };
    removeButton_.onClick = [this] { owner_.onRemoveClicked(rowIndex_); };
}

void HotkeyTab::BindingRow::resized()
{
    auto bounds = getLocalBounds();
    constexpr int gap = 4;
    constexpr int btnW = 44;
    constexpr int removeBtnW = 26;

    int usable = bounds.getWidth() - btnW - removeBtnW - gap * 3;
    int actionW = usable / 2;
    int shortcutW = usable - actionW;

    int x = 0;
    actionLabel_.setBounds(x, 0, actionW, bounds.getHeight());
    x += actionW + gap;
    shortcutLabel_.setBounds(x, 0, shortcutW, bounds.getHeight());
    x += shortcutW + gap;
    setButton_.setBounds(x, 0, btnW, bounds.getHeight());
    x += btnW + gap;
    removeButton_.setBounds(x, 0, removeBtnW, bounds.getHeight());
}

void HotkeyTab::BindingRow::paint(juce::Graphics& g)
{
    // Alternating row background
    if (altBg_)
        g.fillAll(juce::Colour(kRowAltColour));

    // Drag-over highlight (like PluginChainEditor)
    if (dragOver_) {
        g.setColour(juce::Colour(0xFF5050FF));
        g.drawRect(getLocalBounds(), 2);
    }
}

void HotkeyTab::BindingRow::mouseDrag(const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 5) return;

    if (auto* ddc = juce::DragAndDropContainer::findParentDragContainerFor(this)) {
        if (!ddc->isDragAndDropActive()) {
            // Create a snapshot of this row as drag image
            auto b = getLocalBounds();
            juce::Image dragImage(juce::Image::ARGB, b.getWidth(), b.getHeight(), true);
            juce::Graphics g(dragImage);

            g.setColour(juce::Colour(0xDD2A2A40));
            g.fillRoundedRectangle(b.toFloat(), 4.0f);
            g.setColour(juce::Colour(0xFF6C63FF));
            g.drawRoundedRectangle(b.toFloat().reduced(0.5f), 4.0f, 1.0f);

            // Action text
            g.setColour(juce::Colour(0xFFB0B0C0));
            g.setFont(juce::Font(12.0f));
            g.drawText(actionLabel_.getText(), 8, 0, b.getWidth() / 2 - 12,
                       b.getHeight(), juce::Justification::centredLeft);

            // Shortcut badge
            auto shortcutText = shortcutLabel_.getText();
            g.setFont(juce::Font(13.0f, juce::Font::bold));
            int badgeX = b.getWidth() / 2;
            int badgeW = b.getWidth() / 2 - 80;
            g.setColour(juce::Colour(0xFF3D3870));
            g.fillRoundedRectangle(static_cast<float>(badgeX), 4.0f,
                                   static_cast<float>(badgeW),
                                   static_cast<float>(b.getHeight() - 8), 3.0f);
            g.setColour(juce::Colour(0xFFAA99FF));
            g.drawText(shortcutText, badgeX, 0, badgeW, b.getHeight(),
                       juce::Justification::centred);

            ddc->startDragging(juce::var(rowIndex_), this, juce::ScaledImage(dragImage), true);
        }
    }
}

void HotkeyTab::BindingRow::itemDragEnter(const SourceDetails&)
{
    dragOver_ = true;
    repaint();
}

void HotkeyTab::BindingRow::itemDragExit(const SourceDetails&)
{
    dragOver_ = false;
    repaint();
}

void HotkeyTab::BindingRow::itemDropped(const SourceDetails& details)
{
    dragOver_ = false;
    repaint();

    int fromIndex = static_cast<int>(details.description);
    if (fromIndex != rowIndex_ && !owner_.edit_) {
        const bool saved = owner_.manager_.getHotkeyHandler().moveBinding(
            fromIndex, rowIndex_, [this] { return owner_.manager_.saveConfig(); });
        owner_.refreshAfterRowEdit(saved);
    }
}

// =============================================================================
//  HotkeyTab implementation
// =============================================================================

HotkeyTab::HotkeyTab(ControlManager& manager, VSTChain* vstChain)
    : manager_(manager), vstChain_(vstChain)
{
    headerLabel_.setFont(juce::Font(14.0f, juce::Font::bold));
    headerLabel_.setColour(juce::Label::textColourId, juce::Colour(kTextColour));
    addAndMakeVisible(headerLabel_);

    addButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(kAccentColour));
    addButton_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addButton_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    addButton_.onClick = [this] { onAddClicked(); };
    addAndMakeVisible(addButton_);

    statusLabel_.setFont(juce::Font(13.0f));
    statusLabel_.setBorderSize(juce::BorderSize<int>(0));
    statusLabel_.setMinimumHorizontalScale(0.95f);
    statusLabel_.setColour(juce::Label::textColourId, juce::Colour(kWarningColour));
    addAndMakeVisible(statusLabel_);

    cancelButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE05050));
    cancelButton_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    cancelButton_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    cancelButton_.onClick = [this] { onCancelClicked(); };
    addChildComponent(cancelButton_);
    useKeyButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(kAccentColour));
    useKeyButton_.onClick = [this] {
        if (!edit_ || !edit_->singleKey) return;
        const auto key = edit_->singleKey;
        commitShortcut(0, key, HotkeyHandler::keyToString(0, key));
    };
    addChildComponent(useKeyButton_);

    viewport_.setViewedComponent(&rowContainer_, false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);

    refreshBindings();

#if JUCE_LINUX
    unsupportedLabel_.setText(
        "Global hotkeys are not supported on Linux.\n"
        "Use MIDI, WebSocket, or HTTP API for external control.",
        juce::dontSendNotification);
    unsupportedLabel_.setJustificationType(juce::Justification::centred);
    unsupportedLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFF8888AA));
    addAndMakeVisible(unsupportedLabel_);
    viewport_.setVisible(false);
    addButton_.setVisible(false);
#endif

}

HotkeyTab::~HotkeyTab()
{
    stopTimer();

    if (edit_) {
        manager_.getHotkeyHandler().stopRecording();
    }
}

void HotkeyTab::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(kBgColour));
}

void HotkeyTab::resized()
{
#if JUCE_LINUX
    unsupportedLabel_.setBounds(getLocalBounds().reduced(20));
    return;
#endif
    auto bounds = getLocalBounds().reduced(8);
    constexpr int rowH = 28;
    constexpr int gap  = 6;

    int y = bounds.getY();

    // Header + Add button
    headerLabel_.setBounds(bounds.getX(), y, bounds.getWidth() - 130, rowH);
    addButton_.setBounds(bounds.getRight() - 120, y, 120, rowH);
    y += rowH + gap;

    auto status = juce::Rectangle<int>(bounds.getX(), y, bounds.getWidth(), 36);
    for (auto* button : { &cancelButton_, &useKeyButton_ }) {
        if (!button->isVisible()) continue;
        button->setBounds(status.removeFromRight(64).reduced(0, 4));
        status.removeFromRight(gap);
    }
    statusLabel_.setBounds(status);
    y += status.getHeight() + gap;

    // Viewport fills the rest
    viewport_.setBounds(bounds.getX(), y, bounds.getWidth(), bounds.getBottom() - y);

    // Lay out rows inside the row container (each row is a full-width component)
    constexpr int innerRowH = 30;
    constexpr int innerGap  = 2;
    int totalH = static_cast<int>(rows_.size()) * (innerRowH + innerGap);
    int containerW = viewport_.getWidth() - viewport_.getScrollBarThickness();
    rowContainer_.setSize(containerW, totalH);

    int ry = 0;
    for (auto* row : rows_) {
        row->setBounds(0, ry, containerW, innerRowH);
        ry += innerRowH + innerGap;
    }
}

void HotkeyTab::refreshBindings()
{
    if (edit_) onCancelClicked();
    rows_.clear();

    auto& handler = manager_.getHotkeyHandler();
    const auto& bindings = handler.getBindings();
    const bool enabled = manager_.isExternalControlsActive() && handler.isAvailable();
    addButton_.setEnabled(enabled);
    rowContainer_.setEnabled(enabled);
    bool unavailable = false;

    for (int i = 0; i < static_cast<int>(bindings.size()); ++i) {
        const auto& binding = bindings[static_cast<size_t>(i)];
        auto* row = new BindingRow(*this, i);
        row->update(i,
                    actionToDisplayName(binding.action),
                    (enabled && !binding.registered ? juce::String("! ") : juce::String{})
                        + juce::String::fromUTF8(binding.displayName.c_str()),
                    (i % 2 == 1));
        unavailable |= !binding.registered;
        rowContainer_.addAndMakeVisible(row);
        rows_.add(row);
    }

    if (!manager_.isExternalControlsActive())
        showStatus(ControlMappingStore::isRecoverySession() ? "Shortcuts are disabled in Recovery mode."
            : "Audio Only. Edit shortcuts in the main DirectPipe window.");
    else if (!enabled)
        showStatus("Shortcuts unavailable. Check system permissions and restart DirectPipe.");
    else if (unavailable)
        showStatus("!  Shortcut unavailable. Use Set to retry or change it.");
    else
        showStatus("Use a single key or a key combination. Shortcuts work in all apps.", true);
    resized();
}

void HotkeyTab::showStatus(const juce::String& text, bool success)
{
    statusLabel_.setColour(juce::Label::textColourId,
                           juce::Colour(success ? 0xFFA9EAD3u : kWarningColour));
    statusLabel_.setText(text, juce::dontSendNotification);
}

void HotkeyTab::visibilityChanged()
{
    if (edit_ && !isShowing()) onCancelClicked();
}

bool HotkeyTab::keyPressed(const juce::KeyPress& key)
{
    if (!edit_) return false;
    if (key == juce::KeyPress::escapeKey) onCancelClicked();
    return true;
}

void HotkeyTab::timerCallback()
{
    // This timer only updates the prompt. Key capture is event-driven.
    if (!edit_) return;
    if (!isShowing() || !hasKeyboardFocus(true) || !juce::Process::isForegroundProcess()
        || !manager_.getHotkeyHandler().isRecording()) {
        onCancelClicked();
        return;
    }
    if (!edit_->singleKey && ++captureTicks_ == 50)
        showStatus("No key received. Another app may own it. Try a different shortcut or Esc.");
}

void HotkeyTab::beginCapture(int targetId, const ActionEvent& action)
{
    if (edit_ || !manager_.isExternalControlsActive() || !isShowing()) return;
    auto& handler = manager_.getHotkeyHandler();
    edit_ = Edit{targetId, action};
    setWantsKeyboardFocus(true);
    grabKeyboardFocus();
    auto safe = juce::Component::SafePointer<HotkeyTab>(this);
    if (!handler.startRecording(*this, [safe](uint32_t mods, uint32_t key, const std::string& name) {
            if (safe) safe->keyCaptured(mods, key, name);
        })) {
        onCancelClicked();
        showStatus(handler.lastError());
        return;
    }
    rowContainer_.setEnabled(false);
    addButton_.setEnabled(false);
    cancelButton_.setVisible(true);
    showStatus(actionToDisplayName(action) + "\nPress a key or combination. Esc cancels.");
    resized();
    captureTicks_ = 0;
    startTimerHz(10);
}

void HotkeyTab::keyCaptured(uint32_t mods, uint32_t key, const std::string& name)
{
    if (!edit_) return;
    if (mods == 0) {
        // A plain global key can swallow typing in other applications.
        // Keep it local until the user explicitly confirms this exact key.
        edit_->singleKey = key;
        useKeyButton_.setVisible(true);
        showStatus(juce::String::fromUTF8(name.c_str()) + " will trigger in all apps, even while typing.");
        resized();
        return;
    }
    commitShortcut(mods, key, name);
}

void HotkeyTab::commitShortcut(uint32_t mods, uint32_t key, const std::string& name)
{
    if (!edit_) return;
    const bool adding = edit_->targetId == 0;
    auto& handler = manager_.getHotkeyHandler();
    auto save = [this] { return manager_.saveConfig(); };
    const bool saved = adding ? handler.registerHotkey(mods, key, edit_->action, name, save)
                              : handler.updateHotkey(edit_->targetId, mods, key, name, save);
    onCancelClicked();
    if (!saved) {
        showStatus(handler.lastError());
        return;
    }
    refreshBindings();
    if (adding) viewport_.setViewPosition(0, rowContainer_.getHeight());
    showStatus("Saved " + juce::String::fromUTF8(name.c_str()), true);
}

void HotkeyTab::onSetClicked(int bindingIndex)
{
    const auto& bindings = manager_.getHotkeyHandler().getBindings();
    if (juce::isPositiveAndBelow(bindingIndex, static_cast<int>(bindings.size()))) {
        const auto& binding = bindings[static_cast<size_t>(bindingIndex)];
        beginCapture(binding.id, binding.action);
    }
}

void HotkeyTab::onRemoveClicked(int bindingIndex)
{
    if (edit_) return;
    auto& handler = manager_.getHotkeyHandler();
    const auto& bindings = handler.getBindings();
    if (juce::isPositiveAndBelow(bindingIndex, static_cast<int>(bindings.size()))) {
        const int id = bindings[static_cast<size_t>(bindingIndex)].id;
        refreshAfterRowEdit(handler.unregisterHotkey(id, [this] { return manager_.saveConfig(); }));
    }
}

void HotkeyTab::refreshAfterRowEdit(bool saved)
{
    const auto reason = manager_.getHotkeyHandler().lastError();
    // Do not destroy a row while one of its buttons or drop handlers is running.
    auto safe = juce::Component::SafePointer<HotkeyTab>(this);
    juce::MessageManager::callAsync([safe, saved, reason] {
        if (!safe) return;
        safe->refreshBindings();
        if (!saved) safe->showStatus(reason);
    });
}

juce::PopupMenu HotkeyTab::buildActionMenu()
{
    juce::PopupMenu menu;

    // Plugin bypass (dynamic — shows loaded plugin names, min 8 slots)
    juce::PopupMenu bypassMenu;
    int pluginCount = vstChain_ ? vstChain_->getPluginCount() : 0;
    int menuCount = juce::jmax(8, pluginCount);  // at least 8 slots shown
    for (int i = 1; i <= menuCount; ++i) {
        juce::String label;
        if (vstChain_ && i <= pluginCount) {
            auto* slot = vstChain_->getPluginSlot(i - 1);
            if (slot && !juce::String(slot->name).isEmpty())
                label = "Plugin " + juce::String(i) + " (" + juce::String(slot->name) + ") Bypass";
            else
                label = "Plugin " + juce::String(i) + " Bypass";
        } else {
            label = "Plugin " + juce::String(i) + " Bypass";
        }
        bypassMenu.addItem(100 + i, label);
    }
    menu.addSubMenu("Plugin Bypass", bypassMenu);

    // Master bypass
    menu.addItem(200, "Master Bypass");

    // Mute / Panic
    menu.addItem(201, "Panic Mute");
    menu.addItem(202, "Input Mute Toggle");
    menu.addItem(203, "Output Mute Toggle");
    menu.addItem(204, "Monitor Toggle");
    menu.addItem(205, "IPC Toggle");
    menu.addItem(206, "Recording Toggle");

    // Input gain
    menu.addItem(300, "Input Gain +1 dB");
    menu.addItem(301, "Input Gain -1 dB");

    // Preset slots (A..E)
    juce::PopupMenu slotMenu;
    for (int i = 0; i < 5; ++i) {
        char label = 'A' + static_cast<char>(i);
        slotMenu.addItem(600 + i, "Preset Slot " + juce::String::charToString(label));
    }
    menu.addSubMenu("Preset Slot", slotMenu);

    menu.addItem(500, "Next Preset");
    menu.addItem(501, "Previous Preset");

    return menu;
}

void HotkeyTab::onAddClicked()
{
    auto menu = buildActionMenu();

    auto safeThis = juce::Component::SafePointer<HotkeyTab>(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton_),
        [safeThis](int result) {
            if (!safeThis || result == 0) return;  // cancelled

            ActionEvent action;

            if (result >= 100 && result < 200) {
                int pluginIdx = result - 100 - 1;
                action = {Action::PluginBypass, pluginIdx, 0.0f,
                          "Plugin " + std::to_string(pluginIdx + 1) + " Bypass"};
            } else if (result == 200) {
                action = {Action::MasterBypass, 0, 0.0f, "Master Bypass"};
            } else if (result == 201) {
                action = {Action::PanicMute, 0, 0.0f, "Panic Mute"};
            } else if (result == 202) {
                action = {Action::InputMuteToggle, 0, 0.0f, "Input Mute Toggle"};
            } else if (result == 203) {
                action = {Action::ToggleMute, 0, 0.0f, "output"};
            } else if (result == 204) {
                action = {Action::MonitorToggle, 0, 0.0f, "Monitor Toggle"};
            } else if (result == 205) {
                action = {Action::IpcToggle, 0, 0.0f, "IPC Toggle"};
            } else if (result == 206) {
                action = {Action::RecordingToggle, 0, 0.0f, "Recording Toggle"};
            } else if (result == 300) {
                action = {Action::InputGainAdjust, 0, 1.0f, "Input Gain +1 dB"};
            } else if (result == 301) {
                action = {Action::InputGainAdjust, 0, -1.0f, "Input Gain -1 dB"};
            } else if (result == 500) {
                action = {Action::NextPreset, 0, 0.0f, "Next Preset"};
            } else if (result == 501) {
                action = {Action::PreviousPreset, 0, 0.0f, "Previous Preset"};
            } else if (result >= 600 && result < 700) {
                int slotIdx = result - 600;
                char label = 'A' + static_cast<char>(slotIdx);
                action = {Action::SwitchPresetSlot, slotIdx, 0.0f,
                          "Preset Slot " + std::string(1, label)};
            } else {
                return;
            }

            safeThis->beginCapture(0, action);
        });
}

void HotkeyTab::onCancelClicked()
{
    if (!edit_) return;
    stopTimer();
    edit_.reset();
    auto& handler = manager_.getHotkeyHandler();
    handler.stopRecording();
    setWantsKeyboardFocus(false);
    const bool enabled = manager_.isExternalControlsActive() && handler.isAvailable();
    rowContainer_.setEnabled(enabled);
    addButton_.setEnabled(enabled);
    cancelButton_.setVisible(false);
    useKeyButton_.setVisible(false);
    showStatus("Shortcut unchanged.", true);
    resized();
}

} // namespace directpipe
