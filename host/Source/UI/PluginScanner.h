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
 * @file PluginScanner.h
 * @brief VST plugin scanner dialog with directory management
 */
#pragma once

#include <JuceHeader.h>
#include "../Audio/VSTChain.h"
#include <memory>
#include <atomic>

namespace directpipe {

namespace plugin_scan {
juce::File cacheFile();
juce::StringArray loadScanFolders(const juce::File& preferences, const juce::StringArray& defaults,
                                  const juce::File& legacyCache);
bool saveScanFolders(const juce::File& preferences, const juce::StringArray& folders,
                     const juce::StringArray& defaults);
/** Apply scanner output without letting a targeted install erase the global cache.
    A nonempty managed root allows successful scans to retire only old managed
    DPWIM cache entries of the same VST3 identity; plugin files/instances stay intact. */
void applyResults(juce::KnownPluginList& cached, const juce::XmlElement& results,
                  bool targeted, const juce::File& managedDpwimRoot = {},
                  const juce::XmlElement* previous = nullptr);
/** Publish a complete result if the shared library still has its starting revision. */
juce::Result commitScan(Library& cached, std::uint64_t startRevision, const juce::File& cacheFile,
                        const juce::Result& childStatus, const juce::XmlElement* results,
                        bool targeted, const juce::File& managedDpwimRoot = {});
}

/**
 * @brief Content component for the plugin scanner dialog.
 *
 * Provides:
 * - Persistent search folders and isolated incremental or full scans
 * - Cancellation, full-scan progress and individual skipped-file retries
 * - Discovered plugin list with name/vendor/format
 * - Selection and callback to add to chain
 */
class PluginScannerComponent : public juce::Component,
                                public juce::Thread,
                                public juce::TableHeaderComponent::Listener,
                                private juce::ChangeListener {
public:
    explicit PluginScannerComponent(VSTChain& vstChain, const juce::File& directoryToScan = {});
    ~PluginScannerComponent() override;
    void startScan();

    void paint(juce::Graphics& g) override;
    void resized() override;

    /** Callback when user selects a plugin to add. */
    std::function<void(const juce::PluginDescription&)> onPluginSelected;

private:
    // juce::Thread
    void run() override;
    juce::Result runSingleScan(const juce::File& exe, const juce::String& roots,
                               const juce::File& output, juce::StringArray& skipped);

    void beginScan(bool forceFull, const juce::String& retryFile = {});
    void refreshSkippedFilesButton();

    void addDefaultDirectories();
    void setDirectories(juce::StringArray folders);
    void addCustomDirectory();
    void removeSelectedDirectory();
    void refreshPluginList();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    std::shared_ptr<plugin_scan::Library> library_;

    // Directory list
    juce::StringArray scanDirectories_;
    juce::StringArray defaultDirectories_;
    juce::ListBox directoryListBox_{"Scan Directories"};

    // Buttons
    juce::TextButton addDirButton_{"+ Add Directory"};
    juce::TextButton removeDirButton_{"- Remove"};
    juce::TextButton scanButton_{"Scan for Plugins"};
    juce::TextButton clearCacheButton_{"Clear Cache & Rescan"};
    juce::TextButton addPluginButton_{"Add Selected to Chain"};

    // Progress
    juce::Label progressLabel_;
    juce::TextButton skippedFilesButton_{"Skipped files"};
    bool scanning_ = false;
    bool cancelling_ = false;
    const bool targetedScan_;  // An installer-opened window always merges into the library.
    bool forceFullScan_ = false;
    juce::String retryFile_;
    std::uint64_t scanRevision_ = 0;

    // Plugin list
    juce::Array<juce::PluginDescription> displayedTypes_;
    juce::TableListBox pluginTable_{"Plugins"};

    // Section labels
    juce::Label dirSectionLabel_{"", "Scan Directories:"};
    juce::Label pluginSectionLabel_{"", "Discovered Plugins:"};

    // Table model
    class PluginTableModel : public juce::TableListBoxModel {
    public:
        explicit PluginTableModel(PluginScannerComponent& owner) : owner_(owner) {}
        int getNumRows() override;
        void paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
        void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
        void cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent&) override;
    private:
        PluginScannerComponent& owner_;
    };

    // Directory list model
    class DirectoryListModel : public juce::ListBoxModel {
    public:
        explicit DirectoryListModel(PluginScannerComponent& owner) : owner_(owner) {}
        int getNumRows() override { return owner_.scanDirectories_.size(); }
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    private:
        PluginScannerComponent& owner_;
    };

    std::unique_ptr<PluginTableModel> tableModel_;
    std::unique_ptr<DirectoryListModel> dirListModel_;

    // Search/filter
    juce::TextEditor searchBox_;
    std::vector<int> filteredIndices_;
    int sortColumnId_ = 0;
    bool sortAscending_ = true;
    void updateFilteredList();

    // TableHeaderComponent::Listener
    void tableColumnsChanged(juce::TableHeaderComponent*) override {}
    void tableColumnsResized(juce::TableHeaderComponent*) override {}
    void tableSortOrderChanged(juce::TableHeaderComponent*) override;

    // Thread-safe destruction flag (shared_ptr captured by callAsync lambdas)
    std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);

    static constexpr juce::uint32 kBgColour      = 0xFF1E1E2E;
    static constexpr juce::uint32 kSurfaceColour  = 0xFF2A2A40;
    static constexpr juce::uint32 kAccentColour   = 0xFF6C63FF;
    static constexpr juce::uint32 kTextColour     = 0xFFE0E0E0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginScannerComponent)
};

} // namespace directpipe
