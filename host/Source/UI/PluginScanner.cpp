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
 * @file PluginScanner.cpp
 * @brief VST plugin scanner dialog implementation
 */

#include "PluginScanner.h"
#include "DpwimInstaller.h"
#include "../Audio/PluginDiscovery.h"
#include "../Audio/FullPluginScan.h"
#include "../Control/ControlMapping.h"
#include <set>
#include <tuple>

namespace directpipe {

namespace {
juce::File folderPreferences()
{
    return plugin_scan::cacheFile().getSiblingFile("plugin-folders.xml");
}

// JUCE can report the outer bundle or its Windows binary. Use the bundle
// for matching only; the original identifier is still needed to load it.
juce::File dpwimBundle(const juce::PluginDescription& description)
{
    if (description.pluginFormatName != "VST3" || description.name != "DirectPipe Windows Input Mixer"
        || !juce::File::isAbsolutePath(description.fileOrIdentifier))
        return {};
    const juce::File file(description.fileOrIdentifier);
    const auto outer = file.getParentDirectory().getParentDirectory().getParentDirectory();
    const auto bundle = file == outer.getChildFile("Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3")
        ? outer : file;
    return bundle == bundle.getSiblingFile("DirectPipe Windows Input Mixer.vst3") ? bundle : juce::File();
}
}

juce::StringArray plugin_scan::loadScanFolders(const juce::File& preferences,
                                               const juce::StringArray& defaults,
                                               const juce::File& legacyCache)
{
    auto folders = defaults;
    if (auto xml = juce::parseXML(preferences); xml && xml->hasTagName("SCANFOLDERS")) {
        for (const auto* item : xml->getChildIterator()) {
            const auto path = item->getStringAttribute("path");
            if (!juce::File::isAbsolutePath(path)) continue;
            if (item->hasTagName("REMOVED")) folders.removeString(path, !juce::File::areFileNamesCaseSensitive());
            if (item->hasTagName("FOLDER")) folders.addIfNotAlreadyThere(path, !juce::File::areFileNamesCaseSensitive());
        }
        return folders;
    }

    // Older installations only saved plugin paths. Recover their containing
    // folders without adding the interior of a VST3 bundle as a search root.
    auto saved = juce::parseXML(legacyCache);
    if (!saved || !saved->hasTagName("KNOWNPLUGINS") || !saved->getBoolAttribute("scanComplete", true))
        return folders;
    juce::FileSearchPath covered;
    for (const auto& path : defaults) covered.add(juce::File(path));
    const auto managed = dpwim::managedRoot();
    if (managed != juce::File()) covered.add(managed);
    for (const auto* type : saved->getChildWithTagNameIterator("PLUGIN")) {
        const auto path = type->getStringAttribute("scanModule", type->getStringAttribute("file"));
        if (!juce::File::isAbsolutePath(path)) continue;
        const juce::File module(path);
        if (!module.hasFileExtension("dll;vst;vst3;so;component")) continue;
        if (covered.isFileInPath(module, true)) continue;
        auto directory = module.getParentDirectory();
        if (directory.getParentDirectory().getFileName() == "Contents"
            && directory.getParentDirectory().getParentDirectory().hasFileExtension("vst3;vst"))
            directory = directory.getParentDirectory().getParentDirectory().getParentDirectory();
        if (directory == directory.getParentDirectory()) continue;
        folders.addIfNotAlreadyThere(directory.getFullPathName(), !juce::File::areFileNamesCaseSensitive());
        covered.add(directory);
    }
    return folders;
}

bool plugin_scan::saveScanFolders(const juce::File& preferences, const juce::StringArray& folders,
                                  const juce::StringArray& defaults)
{
    // Keep only overrides. A new managed DPWIM installation can change the
    // default search path between launches.
    juce::XmlElement xml("SCANFOLDERS");
    for (const auto& path : folders)
        if (!defaults.contains(path, !juce::File::areFileNamesCaseSensitive()))
            xml.createNewChildElement("FOLDER")->setAttribute("path", path);
    for (const auto& path : defaults)
        if (!folders.contains(path, !juce::File::areFileNamesCaseSensitive()))
            xml.createNewChildElement("REMOVED")->setAttribute("path", path);
    return preferences.getParentDirectory().createDirectory().wasOk() && xml.writeTo(preferences);
}

void plugin_scan::applyResults(juce::KnownPluginList& cached, const juce::XmlElement& results,
                                bool targeted, const juce::File& managedDpwimRoot,
                                const juce::XmlElement* previousSnapshot)
{
    if (!results.hasTagName("KNOWNPLUGINS")) return;
    if (!targeted) {
        cached.recreateFromXml(results);
        return;
    }

    juce::KnownPluginList discovered;
    discovered.recreateFromXml(results);
    // Replace every class of a scanned module, including classes dropped by
    // an updated shell. Other modules in a targeted library remain intact.
    std::set<std::pair<juce::String, juce::String>> touched;
    for (const auto* entry : results.getChildWithTagNameIterator("MODULE")) {
        const auto path = entry->getStringAttribute("path");
        touched.emplace(entry->getStringAttribute("format"), path);
        cached.removeFromBlacklist(path);
    }
    // A JUCE load identifier can point inside its scanned bundle. Include the
    // previous classes even if the new version no longer exposes any of them.
    for (const auto* snapshot : {previousSnapshot, &results}) {
        if (!snapshot) continue;
        for (const auto* entry : snapshot->getChildWithTagNameIterator("PLUGIN")) {
            const auto format = entry->getStringAttribute("format");
            if (touched.count({format, entry->getStringAttribute("scanModule")}) != 0)
                touched.emplace(format, entry->getStringAttribute("file"));
        }
    }
    for (const auto& description : cached.getTypes())
        if (touched.count({description.pluginFormatName, description.fileOrIdentifier}) != 0)
            cached.removeType(description);
    const auto managedVersion = [&managedDpwimRoot](const juce::PluginDescription& description) {
        if (managedDpwimRoot == juce::File()) return juce::String();
        const auto bundle = dpwimBundle(description);
        if (bundle == juce::File() || bundle.getParentDirectory().getParentDirectory() != managedDpwimRoot)
            return juce::String();
        const auto directory = bundle.getParentDirectory().getFileName();
        if (!directory.startsWithChar('v')) return juce::String();
        const auto version = directory.substring(1).upToFirstOccurrenceOf("-", false, false);
        return dpwim::validVersion(version) ? version : juce::String();
    };
    for (const auto& description : discovered.getTypes()) {
        const auto version = managedVersion(description);
        if (version.isNotEmpty()) {
            for (const auto& previous : cached.getTypes()) {
                if (previous.manufacturerName != description.manufacturerName
                    || previous.uniqueId != description.uniqueId
                    || previous.deprecatedUid != description.deprecatedUid
                    || previous.fileOrIdentifier == description.fileOrIdentifier)
                    continue;
                const auto previousVersion = managedVersion(previous);
                if (previousVersion.isNotEmpty() && dpwim::compareVersions(previousVersion, version) <= 0)
                    cached.removeType(previous);
            }
        }
        cached.addType(description);
    }
    for (const auto& file : discovered.getBlacklistedFiles())
        cached.addToBlacklist(file);
}

juce::Result plugin_scan::commitScan(Library& cached, std::uint64_t startRevision, const juce::File& cacheFile,
                                     const juce::Result& childStatus, const juce::XmlElement* results,
                                     bool targeted, const juce::File& managedDpwimRoot)
{
    if (startRevision != cached.revision)
        return juce::Result::fail("Library changed during this scan. Scan again");
    if (childStatus.failed()) return childStatus;
    if (results == nullptr || !results->hasTagName("KNOWNPLUGINS") || !results->getBoolAttribute("scanComplete"))
        return juce::Result::fail("Missing or incomplete scanner results");

    juce::KnownPluginList candidate;
    std::unique_ptr<juce::XmlElement> latest;
    if (targeted) {
        // Another scanner window may have published a full scan since this one opened.
        latest = juce::parseXML(cacheFile);
        if (latest && latest->hasTagName("KNOWNPLUGINS") && latest->getBoolAttribute("scanComplete", true)) {
            candidate.recreateFromXml(*latest);
            // A caller of VSTChain::scanForPlugins can also have runtime-only entries.
            const auto identity = [](const juce::PluginDescription& type) {
                return std::make_tuple(type.fileOrIdentifier, type.deprecatedUid, type.uniqueId);
            };
            std::set<std::tuple<juce::String, int, int>> onDisk;
            for (const auto& type : candidate.getTypes()) onDisk.insert(identity(type));
            for (const auto& type : cached.getTypes())
                if (onDisk.count(identity(type)) == 0) candidate.addType(type);
        } else {
            latest.reset();
            candidate.recreateFromXml(*cached.createXml());
        }
    }
    applyResults(candidate, *results, targeted, managedDpwimRoot, latest.get());
    const auto xml = candidate.createXml();
    mergeDiscoveryIndex(*xml, latest.get(), *results);
    if (cacheFile.getParentDirectory().createDirectory().failed() || !xml->writeTo(cacheFile))
        return juce::Result::fail("Could not save the plugin cache");
    cached.recreateFromXml(*xml);
    ++cached.revision;
    return juce::Result::ok();
}

// ─── DirectoryListModel ──────────────────────────────────────────

void PluginScannerComponent::DirectoryListModel::paintListBoxItem(
    int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (rowIsSelected)
        g.fillAll(juce::Colour(0xFF3A3A5A));

    g.setColour(juce::Colour(kTextColour));
    g.setFont(juce::Font(13.0f));

    if (rowNumber >= 0 && rowNumber < owner_.scanDirectories_.size())
        g.drawText(owner_.scanDirectories_[rowNumber], 8, 0, width - 8, height,
                   juce::Justification::centredLeft);
}

// ─── PluginTableModel ────────────────────────────────────────────

int PluginScannerComponent::PluginTableModel::getNumRows()
{
    return static_cast<int>(owner_.filteredIndices_.size());
}

void PluginScannerComponent::PluginTableModel::paintRowBackground(
    juce::Graphics& g, int /*rowNumber*/, int /*width*/, int /*height*/, bool rowIsSelected)
{
    if (rowIsSelected)
        g.fillAll(juce::Colour(0xFF3A3A5A));
    else
        g.fillAll(juce::Colour(kSurfaceColour));
}

void PluginScannerComponent::PluginTableModel::paintCell(
    juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool /*rowIsSelected*/)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(owner_.filteredIndices_.size()))
        return;

    const auto& types = owner_.displayedTypes_;
    int actualIndex = owner_.filteredIndices_[static_cast<size_t>(rowNumber)];
    if (actualIndex < 0 || actualIndex >= types.size()) return;

    const auto& desc = types[actualIndex];
    g.setColour(juce::Colour(kTextColour));
    g.setFont(juce::Font(13.0f));

    juce::String text;
    switch (columnId) {
        case 1: text = desc.name; break;
        case 2: text = desc.manufacturerName; break;
        case 3: text = desc.pluginFormatName; break;
        default: break;
    }
    g.drawText(text, 4, 0, width - 8, height, juce::Justification::centredLeft);
}

void PluginScannerComponent::PluginTableModel::cellDoubleClicked(
    int rowNumber, int /*columnId*/, const juce::MouseEvent&)
{
    if (rowNumber < 0 || rowNumber >= static_cast<int>(owner_.filteredIndices_.size()))
        return;

    const auto& types = owner_.displayedTypes_;
    int actualIndex = owner_.filteredIndices_[static_cast<size_t>(rowNumber)];
    if (actualIndex >= 0 && actualIndex < types.size()) {
        if (owner_.onPluginSelected)
            owner_.onPluginSelected(types[actualIndex]);
    }
}

// ─── PluginScannerComponent ──────────────────────────────────────

PluginScannerComponent::PluginScannerComponent(VSTChain& vstChain, const juce::File& directoryToScan)
    : juce::Thread("VST Scanner"),
      library_(vstChain.getPluginLibrary()),
      targetedScan_(directoryToScan != juce::File())
{
    tableModel_ = std::make_unique<PluginTableModel>(*this);
    dirListModel_ = std::make_unique<DirectoryListModel>(*this);

    // Section labels
    dirSectionLabel_.setFont(juce::Font(14.0f, juce::Font::bold));
    dirSectionLabel_.setColour(juce::Label::textColourId, juce::Colour(kTextColour));
    addAndMakeVisible(dirSectionLabel_);

    pluginSectionLabel_.setFont(juce::Font(14.0f, juce::Font::bold));
    pluginSectionLabel_.setColour(juce::Label::textColourId, juce::Colour(kTextColour));
    addAndMakeVisible(pluginSectionLabel_);

    // Directory list
    directoryListBox_.setModel(dirListModel_.get());
    directoryListBox_.setRowHeight(22);
    directoryListBox_.setColour(juce::ListBox::backgroundColourId, juce::Colour(kSurfaceColour));
    addAndMakeVisible(directoryListBox_);

    // Directory buttons
    addDirButton_.onClick = [this] { addCustomDirectory(); };
    removeDirButton_.onClick = [this] { removeSelectedDirectory(); };
    addAndMakeVisible(addDirButton_);
    addAndMakeVisible(removeDirButton_);

    // Scan button
    scanButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(kAccentColour));
    scanButton_.onClick = [this] {
        if (!scanning_) return startScan();
        cancelling_ = true;
        scanButton_.setEnabled(false);
        progressLabel_.setText("Cancelling scan...", juce::dontSendNotification);
        signalThreadShouldExit();
    };
    addAndMakeVisible(scanButton_);

    // Clear cache & rescan button
    clearCacheButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFFE05050));
    clearCacheButton_.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    clearCacheButton_.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    clearCacheButton_.onClick = [this] { beginScan(true); };
    if (!targetedScan_) addAndMakeVisible(clearCacheButton_);

    // Progress label
    progressLabel_.setColour(juce::Label::textColourId, juce::Colour(kTextColour));
    progressLabel_.setFont(juce::Font(12.0f));
    addAndMakeVisible(progressLabel_);
    skippedFilesButton_.onClick = [this] {
        juce::PopupMenu menu;
        menu.addSectionHeader("Retry one skipped plugin");
        const auto paths = library_->skippedFiles;
        for (int i = 0; i < paths.size(); ++i) menu.addItem(i + 1, paths[i]);
        auto self = juce::Component::SafePointer<PluginScannerComponent>(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&skippedFilesButton_),
            [self, paths](int choice) {
                if (self && choice > 0 && choice <= paths.size()) self->beginScan(false, paths[choice - 1]);
            });
    };
    addChildComponent(skippedFilesButton_);

    // Search box
    searchBox_.setColour(juce::TextEditor::backgroundColourId, juce::Colour(kSurfaceColour));
    searchBox_.setColour(juce::TextEditor::textColourId, juce::Colour(kTextColour));
    searchBox_.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xFF3A3A5A));
    searchBox_.setTextToShowWhenEmpty("Type to filter plugins...", juce::Colour(0xFF808090));
    searchBox_.onTextChange = [this] { updateFilteredList(); };
    addAndMakeVisible(searchBox_);

    // Plugin table
    pluginTable_.setModel(tableModel_.get());
    pluginTable_.setRowHeight(24);
    pluginTable_.setColour(juce::ListBox::backgroundColourId, juce::Colour(kSurfaceColour));
    pluginTable_.getHeader().addColumn("Plugin Name", 1, 250, 100, 400,
        juce::TableHeaderComponent::defaultFlags | juce::TableHeaderComponent::sortable);
    pluginTable_.getHeader().addColumn("Vendor", 2, 150, 80, 250,
        juce::TableHeaderComponent::defaultFlags | juce::TableHeaderComponent::sortable);
    pluginTable_.getHeader().addColumn("Format", 3, 80, 60, 120,
        juce::TableHeaderComponent::defaultFlags | juce::TableHeaderComponent::sortable);
    pluginTable_.getHeader().setColour(juce::TableHeaderComponent::backgroundColourId,
                                       juce::Colour(0xFF2A2A40));
    pluginTable_.getHeader().setColour(juce::TableHeaderComponent::textColourId,
                                       juce::Colour(kTextColour));
    pluginTable_.getHeader().addListener(this);
    addAndMakeVisible(pluginTable_);

    // Add plugin button
    addPluginButton_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF4CAF50));
    addPluginButton_.onClick = [this] {
        int selected = pluginTable_.getSelectedRow();
        if (selected >= 0 && selected < static_cast<int>(filteredIndices_.size()) && onPluginSelected) {
            const auto& types = displayedTypes_;
            int actualIndex = filteredIndices_[static_cast<size_t>(selected)];
            if (actualIndex >= 0 && actualIndex < types.size())
                onPluginSelected(types[actualIndex]);
        }
    };
    addAndMakeVisible(addPluginButton_);

    if (targetedScan_) {
        scanDirectories_.add(directoryToScan.getFullPathName());
        directoryListBox_.updateContent();
    } else {
        addDefaultDirectories();
    }

    // Load cached plugin list if available
    library_->loadOnce(plugin_scan::cacheFile());
    scanRevision_ = library_->revision;
    library_->addChangeListener(this);
    refreshSkippedFilesButton();
    refreshPluginList();
}

PluginScannerComponent::~PluginScannerComponent()
{
    alive_->store(false);
    library_->removeChangeListener(this);
    if (isThreadRunning()) {
        signalThreadShouldExit();
        waitForThreadToExit(5000);
    }
}

void PluginScannerComponent::addDefaultDirectories()
{
    scanDirectories_.clear();

#if JUCE_WINDOWS
    const auto installedDpwim = dpwim::installedCopy(dpwim::managedRoot());
    if (installedDpwim.success)
        scanDirectories_.add(installedDpwim.bundle.getParentDirectory().getFullPathName());
    scanDirectories_.add("C:\\Program Files\\Common Files\\VST3");
    scanDirectories_.add("C:\\Program Files (x86)\\Common Files\\VST3");
    scanDirectories_.add("C:\\Program Files\\Common Files\\VST");
    scanDirectories_.add("C:\\Program Files\\VstPlugins");
    scanDirectories_.add("C:\\Program Files (x86)\\VstPlugins");
    scanDirectories_.add("C:\\Program Files\\Steinberg\\VST3");
    scanDirectories_.add("C:\\Program Files\\Steinberg\\VSTPlugins");
    scanDirectories_.add("C:\\Program Files (x86)\\Steinberg\\VSTPlugins");
#elif JUCE_MAC
    scanDirectories_.add("/Library/Audio/Plug-Ins/VST3");
    scanDirectories_.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Audio/Plug-Ins/VST3").getFullPathName());
    scanDirectories_.add("/Library/Audio/Plug-Ins/VST");
    scanDirectories_.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Audio/Plug-Ins/VST").getFullPathName());
    scanDirectories_.add("/Library/Audio/Plug-Ins/Components");
    scanDirectories_.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Audio/Plug-Ins/Components").getFullPathName());
#elif JUCE_LINUX
    scanDirectories_.add("/usr/lib/vst3");
    scanDirectories_.add("/usr/local/lib/vst3");
    scanDirectories_.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile(".vst3").getFullPathName());
    scanDirectories_.add("/usr/lib/vst");
    scanDirectories_.add("/usr/local/lib/vst");
    scanDirectories_.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile(".vst").getFullPathName());
    scanDirectories_.add("/usr/lib/lxvst");
    scanDirectories_.add("/usr/local/lib/lxvst");
#endif

    defaultDirectories_ = scanDirectories_;
    scanDirectories_ = plugin_scan::loadScanFolders(folderPreferences(), defaultDirectories_, plugin_scan::cacheFile());
    directoryListBox_.updateContent();
}

void PluginScannerComponent::setDirectories(juce::StringArray folders)
{
    if (scanning_) return;
    if (!targetedScan_) {
        if (scanRevision_ != library_->revision) {
            scanRevision_ = library_->revision;
            addDefaultDirectories();
            progressLabel_.setText("Scan folders refreshed. Please retry the change.", juce::dontSendNotification);
            return;
        }
        if (!plugin_scan::saveScanFolders(folderPreferences(), folders, defaultDirectories_)) {
            progressLabel_.setText("Could not save scan folders.", juce::dontSendNotification);
            return;
        }
        scanRevision_ = ++library_->revision;
        library_->sendChangeMessage();
    }
    scanDirectories_ = std::move(folders);
    directoryListBox_.updateContent();
}

void PluginScannerComponent::addCustomDirectory()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Select VST Plugin Directory", juce::File(), "", true);

    auto safeThis = juce::Component::SafePointer<PluginScannerComponent>(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode |
                         juce::FileBrowserComponent::canSelectDirectories,
                         [safeThis, chooser](const juce::FileChooser& fc) {
        if (!safeThis || safeThis->scanning_) return;
        auto result = fc.getResult();
        if (result.isDirectory()) {
            auto folders = safeThis->scanDirectories_;
            if (folders.addIfNotAlreadyThere(result.getFullPathName(), !juce::File::areFileNamesCaseSensitive()))
                safeThis->setDirectories(std::move(folders));
        }
    });
}

void PluginScannerComponent::removeSelectedDirectory()
{
    int selected = directoryListBox_.getSelectedRow();
    if (selected >= 0 && selected < scanDirectories_.size()) {
        auto folders = scanDirectories_;
        folders.remove(selected);
        setDirectories(std::move(folders));
    }
}

void PluginScannerComponent::startScan()
{
    beginScan(false);
}

void PluginScannerComponent::beginScan(bool forceFull, const juce::String& retryFile)
{
    if (scanning_) return;
    if (isThreadRunning()) return;  // Safety: don't start if thread still active
    if (!targetedScan_ && scanRevision_ != library_->revision) addDefaultDirectories();
    if (retryFile.isEmpty() && scanDirectories_.isEmpty()) {
        progressLabel_.setText("Add a folder to scan.", juce::dontSendNotification);
        return;
    }

    scanning_ = true;
    cancelling_ = false;
    scanRevision_ = library_->revision;
    forceFullScan_ = forceFull;
    retryFile_ = retryFile;
    scanButton_.setButtonText("Cancel Scan");
    addDirButton_.setEnabled(false);
    removeDirButton_.setEnabled(false);
    clearCacheButton_.setEnabled(false);
    progressLabel_.setText("Preparing scan...", juce::dontSendNotification);
    skippedFilesButton_.setVisible(false);
    resized();

    if (!startThread()) {
        scanning_ = false;
        scanButton_.setButtonText("Scan for Plugins");
        addDirButton_.setEnabled(true);
        removeDirButton_.setEnabled(true);
        clearCacheButton_.setEnabled(true);
        progressLabel_.setText("Could not start scanner.", juce::dontSendNotification);
        refreshSkippedFilesButton();
    }
}

juce::Result PluginScannerComponent::runSingleScan(const juce::File& exe, const juce::String& roots,
                                                   const juce::File& output, juce::StringArray& skipped)
{
    const juce::TemporaryFile marker(".marker"), blacklist(".txt");
    const int maxAttempts = retryFile_.isEmpty() ? 10 : 1;
    for (int attempt = 1; attempt <= maxAttempts && !threadShouldExit(); ++attempt) {
        if (!marker.getFile().deleteFile()
            || (!skipped.isEmpty() && !blacklist.getFile().replaceWithText(skipped.joinIntoString("\n"))))
            return juce::Result::fail("Could not prepare scanner recovery files");

        const auto alive = alive_;
        juce::MessageManager::callAsync([this, alive, attempt, count = skipped.size()] {
            if (alive->load() && !cancelling_) progressLabel_.setText("Scanning (attempt " + juce::String(attempt)
                + ", skipped " + juce::String(count) + ")...", juce::dontSendNotification);
        });
        const auto command = ControlMappingStore::isRecoverySession() ? "--scan-recovery" : "--scan";
        juce::StringArray args{exe.getFullPathName(), command, roots, output.getFullPathName(),
                               marker.getFile().getFullPathName(), blacklist.getFile().getFullPathName()};
        if (retryFile_.isNotEmpty()) args.addArray(juce::StringArray{"file", retryFile_});
        else if (targetedScan_) args.add("directory");
        else args.addArray(juce::StringArray{"incremental", plugin_scan::cacheFile().getFullPathName()});

        juce::ChildProcess scanner;
        if (!scanner.start(args, 0)) return juce::Result::fail("Could not launch the scanner");
        const auto start = juce::Time::getMillisecondCounter();
        while (!scanner.waitForProcessToFinish(50)) {
            if (threadShouldExit() || juce::Time::getMillisecondCounter() - start >= 300000) {
                scanner.kill();
                scanner.waitForProcessToFinish(2000);
                return juce::Result::fail(threadShouldExit() ? "Scan cancelled" : "Scanner timed out");
            }
        }
        if (threadShouldExit()) break;
        const auto crashed = plugin_scan::readCrashMarker(marker.getFile());
        if (crashed.isEmpty())
            return scanner.getExitCode() == 0 ? juce::Result::ok() : juce::Result::fail("Scanner exited with an error");
        if (skipped.contains(crashed)) return juce::Result::fail("Scanner could not skip a failed plugin");
        skipped.add(crashed);
    }
    return juce::Result::fail(threadShouldExit() ? "Scan cancelled" : "Scanner retry limit reached");
}

void PluginScannerComponent::run()
{
    const auto retryFile = retryFile_;
    const bool targetedScan = targetedScan_ || retryFile.isNotEmpty();
    const auto targetedDirectory = targetedScan_ && retryFile.isEmpty() && scanDirectories_.size() == 1
        ? juce::File(scanDirectories_[0]) : juce::File();
    const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const juce::TemporaryFile folderList(".xml");
    const auto roots = "@" + folderList.getFile().getFullPathName();
    const juce::TemporaryFile output(".xml");
    const auto& outputFile = output.getFile();
    juce::StringArray skippedFiles;
    bool full = !targetedScan && forceFullScan_;
    if (!targetedScan && !full) {
        const auto cache = juce::XmlDocument(plugin_scan::cacheFile()).getDocumentElement(true);
        full = !cache || !cache->hasTagName("KNOWNPLUGINS") || cache->getIntAttribute("discoveryVersion") != 1;
    }
    auto childStatus = juce::Result::fail("Could not prepare the list of scan folders");
    if (plugin_scan::saveScanFolders(folderList.getFile(), scanDirectories_, {})) {
        const auto showProgress = [this, alive = alive_](int done, int total) {
            juce::MessageManager::callAsync([this, alive, done, total] {
                if (alive->load() && !cancelling_)
                    progressLabel_.setText("Scanning " + juce::String(done) + " / " + juce::String(total)
                        + " modules", juce::dontSendNotification);
            });
        };
        childStatus = full
            ? plugin_scan::runFullScan(exe, roots, outputFile, {}, skippedFiles, [this] { return threadShouldExit(); },
                                       plugin_scan::cacheFile(), showProgress)
            : runSingleScan(exe, roots, outputFile, skippedFiles);
    }
    if (!alive_->load()) return;
    if (full) {
        const auto cacheDir = plugin_scan::cacheFile().getParentDirectory();
        cacheDir.createDirectory();
        auto summary = childStatus.getErrorMessage();
        if (childStatus.wasOk()) {
            if (auto xml = juce::XmlDocument(outputFile).getDocumentElement(true))
                summary = xml->getStringAttribute("probed") + " probed, " + xml->getStringAttribute("workers") + " worker(s)";
        }
        cacheDir.getChildFile("scanner-log.txt").replaceWithText("Full scan: " + summary + "\nSearch paths: "
            + scanDirectories_.joinIntoString(";") + "\n");
    }

    // Final read
    juce::String finalXml;
    if (outputFile.existsAsFile())
        finalXml = outputFile.loadFileAsString();

    auto aliveFlag3 = alive_;
    auto* self3 = this;
    juce::MessageManager::callAsync([aliveFlag3, self3, finalXml, childStatus, skippedFiles, targetedScan, targetedDirectory, retryFile] {
        if (!aliveFlag3->load()) return;
        const auto parsed = juce::parseXML(finalXml);
        auto status = childStatus;
        auto& library = *self3->library_;
        const bool staleScan = self3->scanRevision_ != library.revision;
        if (self3->cancelling_) status = juce::Result::fail("Scan cancelled");
        if (status.wasOk() && retryFile.isNotEmpty() && (!parsed || !parsed->getChildByName("PLUGIN")))
            status = juce::Result::fail("Selected file could not be loaded");
        const auto result = plugin_scan::commitScan(library, self3->scanRevision_, plugin_scan::cacheFile(),
            status, parsed.get(), targetedScan, targetedScan ? dpwim::managedRoot() : juce::File());
        if (result.wasOk()) {
            if (targetedScan) {
                for (const auto* entry : parsed->getChildWithTagNameIterator("MODULE"))
                    library.skippedFiles.removeString(entry->getStringAttribute("path"));
            } else {
                library.skippedFiles.clear();
            }
        }
        if (!staleScan && !self3->cancelling_) {
            for (const auto& skipped : skippedFiles) library.skippedFiles.addIfNotAlreadyThere(skipped);
            if (parsed)
                for (const auto* failure : parsed->getChildWithTagNameIterator("FAILED_FILE"))
                    library.skippedFiles.addIfNotAlreadyThere(failure->getStringAttribute("path"));
            library.sendChangeMessage();
        }
        self3->refreshPluginList();
        if (targetedScan && result.wasOk() && targetedDirectory != juce::File()) {
            const auto expectedBundle = targetedDirectory.getChildFile("DirectPipe Windows Input Mixer.vst3");
            const auto& types = self3->displayedTypes_;
            for (size_t row = 0; row < self3->filteredIndices_.size(); ++row) {
                const auto& description = types[self3->filteredIndices_[row]];
                if (dpwimBundle(description) == expectedBundle) {
                    self3->pluginTable_.selectRow(static_cast<int>(row));
                    self3->pluginTable_.scrollToEnsureRowIsOnscreen(static_cast<int>(row));
                    break;
                }
            }
        }
        self3->scanning_ = false;
        if (staleScan && !self3->targetedScan_) self3->addDefaultDirectories();
        self3->scanButton_.setEnabled(true);
        self3->scanButton_.setButtonText("Scan for Plugins");
        self3->addDirButton_.setEnabled(true);
        self3->removeDirButton_.setEnabled(true);
        self3->clearCacheButton_.setEnabled(true);

        auto statusText = result.failed()
            ? "Scan incomplete: " + result.getErrorMessage() + ". Previous list kept."
            : juce::String(library.getNumTypes()) + " plugins in library";
        self3->scanRevision_ = library.revision;
        if (result.wasOk() && parsed->getIntAttribute("workers") == 2)
            statusText += ", 2 scanners";
        if (result.wasOk() && parsed->getIntAttribute("offline") > 0)
            statusText += ", " + parsed->getStringAttribute("offline") + " offline";
        if (self3->cancelling_)
            statusText = "Scan cancelled. Previous list kept.";
        else if (staleScan)
            statusText = result.getErrorMessage() + ".";
        else if (result.wasOk() && !targetedScan)
            statusText += " (" + juce::String(parsed->getIntAttribute("probed")) + " probed, "
                + juce::String(parsed->getIntAttribute("reused")) + " reused)";
        self3->progressLabel_.setText(statusText, juce::dontSendNotification);
        self3->refreshSkippedFilesButton();
    });
}

void PluginScannerComponent::refreshSkippedFilesButton()
{
    skippedFilesButton_.setButtonText("Skipped files (" + juce::String(library_->skippedFiles.size()) + ")");
    skippedFilesButton_.setVisible(!scanning_ && !library_->skippedFiles.isEmpty());
    resized();
}

void PluginScannerComponent::refreshPluginList()
{
    updateFilteredList();
}

void PluginScannerComponent::updateFilteredList()
{
    filteredIndices_.clear();
    displayedTypes_ = library_->getTypes();
    const auto& types = displayedTypes_;
    auto searchText = searchBox_.getText().toLowerCase();

    for (int i = 0; i < types.size(); ++i) {
        if (searchText.isEmpty()) {
            filteredIndices_.push_back(i);
        } else {
            const auto& desc = types[i];
            if (desc.name.toLowerCase().contains(searchText) ||
                desc.manufacturerName.toLowerCase().contains(searchText)) {
                filteredIndices_.push_back(i);
            }
        }
    }

    if (sortColumnId_ > 0) {
        std::sort(filteredIndices_.begin(), filteredIndices_.end(),
            [this, &types](int a, int b) {
                juce::String valA, valB;
                switch (sortColumnId_) {
                    case 1: valA = types[a].name;             valB = types[b].name; break;
                    case 2: valA = types[a].manufacturerName; valB = types[b].manufacturerName; break;
                    case 3: valA = types[a].pluginFormatName; valB = types[b].pluginFormatName; break;
                    default: return false;
                }
                int cmp = valA.compareIgnoreCase(valB);
                return sortAscending_ ? (cmp < 0) : (cmp > 0);
            });
    }

    pluginTable_.updateContent();
    pluginTable_.repaint();

    auto total = types.size();
    auto filtered = static_cast<int>(filteredIndices_.size());
    if (searchText.isEmpty())
        pluginSectionLabel_.setText(
            "Discovered Plugins (" + juce::String(total) + "):",
            juce::dontSendNotification);
    else
        pluginSectionLabel_.setText(
            "Discovered Plugins (" + juce::String(filtered) + "/" + juce::String(total) + "):",
            juce::dontSendNotification);
}

void PluginScannerComponent::tableSortOrderChanged(juce::TableHeaderComponent* header)
{
    sortColumnId_ = header->getSortColumnId();
    sortAscending_ = header->isSortedForwards();
    updateFilteredList();
}

juce::File plugin_scan::cacheFile()
{
    return ControlMappingStore::getConfigDirectory().getChildFile("plugin-cache.xml");
}

void PluginScannerComponent::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (!scanning_ && scanRevision_ != library_->revision) {
        scanRevision_ = library_->revision;
        if (!targetedScan_) addDefaultDirectories();
        progressLabel_.setText(juce::String(library_->getNumTypes()) + " plugins in library",
                               juce::dontSendNotification);
    }
    refreshPluginList();
    refreshSkippedFilesButton();
}

// ─── Paint / Layout ──────────────────────────────────────────────

void PluginScannerComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(kBgColour));
}

void PluginScannerComponent::resized()
{
    auto bounds = getLocalBounds().reduced(10);
    int y = bounds.getY();

    // Directory section label
    dirSectionLabel_.setBounds(bounds.getX(), y, bounds.getWidth(), 22);
    y += 24;

    // Directory list (120px)
    directoryListBox_.setBounds(bounds.getX(), y, bounds.getWidth(), 100);
    y += 104;

    // Directory buttons
    addDirButton_.setBounds(bounds.getX(), y, 120, 26);
    removeDirButton_.setBounds(bounds.getX() + 124, y, 80, 26);
    clearCacheButton_.setBounds(bounds.getRight() - 310, y, 150, 26);
    scanButton_.setBounds(bounds.getRight() - 150, y, 150, 26);
    y += 32;

    // Progress
    auto progressRow = juce::Rectangle<int>(bounds.getX(), y, bounds.getWidth(), 20);
    if (skippedFilesButton_.isVisible())
        skippedFilesButton_.setBounds(progressRow.removeFromRight(122));
    progressLabel_.setBounds(progressRow);
    y += 24;

    // Plugin section label + search box
    pluginSectionLabel_.setBounds(bounds.getX(), y, 200, 22);
    searchBox_.setBounds(bounds.getX() + 210, y, bounds.getWidth() - 210, 22);
    y += 26;

    // Plugin table (fill remaining minus button)
    int tableH = bounds.getBottom() - y - 34;
    pluginTable_.setBounds(bounds.getX(), y, bounds.getWidth(), tableH);
    y += tableH + 4;

    // Add plugin button
    addPluginButton_.setBounds(bounds.getRight() - 200, y, 200, 28);
}

} // namespace directpipe
