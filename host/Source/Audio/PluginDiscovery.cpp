// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginDiscovery.h"
#include <cstring>
#include <map>
#include <new>
#include <set>
#include <tuple>

#if JUCE_WINDOWS
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace directpipe::plugin_scan {
namespace {
using Key = std::pair<juce::String, juce::String>; // format and file/identifier
struct Module {
    juce::String fingerprint;
    bool crashed = false;
    int expectedTypes = 0;
    juce::Array<juce::PluginDescription> types;
};
using Modules = std::map<Key, Module>;

// A worker owns one mapping until it exits. The supervisor reads only after exit.
// The limit covers even a 32,767 UTF-16-unit Windows path encoded as UTF-8.
constexpr size_t maxMarkerPathBytes = 128 * 1024;
#if JUCE_WINDOWS
using MarkerLength = LONG;
#else
using MarkerLength = std::int32_t;
#endif
struct MarkerHeader {
    char magic[4];
    MarkerLength length;
};
static_assert(sizeof(MarkerHeader) == 8);
constexpr size_t markerFileBytes = sizeof(MarkerHeader) + maxMarkerPathBytes + 1;

void publishMarkerLength(MarkerHeader& header, MarkerLength length) noexcept
{
    // A single aligned store publishes the payload; clear it before reusing the bytes.
#if JUCE_WINDOWS
    InterlockedExchange(&header.length, length);
#else
    __atomic_exchange_n(&header.length, length, __ATOMIC_ACQ_REL);
#endif
}

class CrashMarker {
public:
    explicit CrashMarker(const juce::File& file) : file_(file) {}

    bool begin(const juce::String& path)
    {
        const size_t bytes = path.getNumBytesAsUTF8();
        if (bytes == 0 || bytes > maxMarkerPathBytes || (!mapping_ && !open()))
            return false;
        auto* data = static_cast<char*>(mapping_->getData());
        std::memcpy(data + sizeof(MarkerHeader), path.toRawUTF8(), bytes + 1);
        publishMarkerLength(*header_, static_cast<MarkerLength>(bytes));
        return true;
    }

    void clear() { publishMarkerLength(*header_, 0); }

    bool finish()
    {
        mapping_.reset();
        return !file_.existsAsFile() || file_.deleteFile();
    }

private:
    bool open()
    {
        if (file_ == juce::File()) return false;
        {
            juce::FileOutputStream stream(file_);
            if (!stream.openedOk() || !stream.setPosition(0) || stream.truncate().failed()
                || !stream.setPosition(static_cast<juce::int64>(markerFileBytes - 1)) || !stream.writeByte(0))
                return false;
            stream.flush();
            if (stream.getStatus().failed()) return false;
        }
        auto mapping = std::make_unique<juce::MemoryMappedFile>(file_, juce::MemoryMappedFile::readWrite);
        if (!mapping->getData() || mapping->getSize() != markerFileBytes) return false;
        mapping_ = std::move(mapping);
        header_ = new (mapping_->getData()) MarkerHeader{{'D', 'P', 'M', '1'}, 0};
        return true;
    }

    juce::File file_;
    std::unique_ptr<juce::MemoryMappedFile> mapping_;
    MarkerHeader* header_ = nullptr;
};

bool validMarkerUtf8(const unsigned char* data, size_t size)
{
    for (size_t i = 0; i < size;) {
        const auto first = data[i++];
        if (first == 0) return false;
        if (first < 0x80) continue;
        if (first < 0xc2 || first > 0xf4) return false;
        const size_t tails = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
        if (size - i < tails) return false;
        const auto second = data[i];
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0)
            || (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90))
            return false;  // Overlong sequence, surrogate, or beyond U+10FFFF.
        for (size_t n = 0; n < tails; ++n)
            if ((data[i++] & 0xc0) != 0x80) return false;
    }
    return true;
}

// Include the native change time so a replaced or edited binary with a
// restored mtime and identical size cannot normally reuse its earlier listing.
juce::String fileStamp(const juce::File& file)
{
#if JUCE_WINDOWS
    const auto handle = CreateFileW(file.getFullPathName().toWideCharPointer(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return {};
    FILE_BASIC_INFO basic{};
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, sizeof(basic))
                 && GetFileInformationByHandle(handle, &info);
    CloseHandle(handle);
    if (!ok || basic.ChangeTime.QuadPart == 0) return {};
    return juce::String(basic.ChangeTime.QuadPart) + ":" + juce::String(basic.LastWriteTime.QuadPart)
        + ":" + juce::String(info.nFileSizeHigh) + ":" + juce::String(info.nFileSizeLow)
        + ":" + juce::String(info.nFileIndexHigh) + ":" + juce::String(info.nFileIndexLow);
#else
    struct stat info{};
    if (stat(file.getFullPathName().toRawUTF8(), &info) != 0) return {};
   #if JUCE_MAC
    const auto changed = info.st_ctimespec;
    const auto modified = info.st_mtimespec;
   #else
    const auto changed = info.st_ctim;
    const auto modified = info.st_mtim;
   #endif
    return juce::String((juce::int64) info.st_ino) + ":" + juce::String((juce::int64) info.st_size)
        + ":" + juce::String((juce::int64) changed.tv_sec) + ":" + juce::String((juce::int64) changed.tv_nsec)
        + ":" + juce::String((juce::int64) modified.tv_sec) + ":" + juce::String((juce::int64) modified.tv_nsec);
#endif
}

juce::String fingerprint(const juce::String& identifier)
{
    if (!juce::File::isAbsolutePath(identifier)) return {};
    const juce::File file(identifier);
    if (file.existsAsFile()) return fileStamp(file);
    const auto contents = file.getChildFile("Contents");
    if (!contents.isDirectory()) return {};

    // VST3 bundles (and macOS VST2 bundles) store executable modules below
    // Contents/<architecture> or Contents/MacOS. The outer directory's mtime
    // does not follow changes to these files or to JUCE's moduleinfo metadata.
    juce::Array<juce::File> files;
    for (const auto& directory : contents.findChildFiles(juce::File::findDirectories, false)) {
        if (directory.getFileName() != "Resources")
            files.addArray(directory.findChildFiles(juce::File::findFiles, false));
    }
    if (files.isEmpty()) return {};
    for (const auto* relative : {"Info.plist", "moduleinfo.json", "Resources/moduleinfo.json"}) {
        const auto metadata = contents.getChildFile(relative);
        if (metadata.existsAsFile()) files.add(metadata);
    }
    juce::StringArray stamps;
    for (const auto& entry : files) {
        const auto stamp = fileStamp(entry);
        if (stamp.isEmpty()) return {};
        stamps.add(entry.getRelativePathFrom(contents) + "=" + stamp);
    }
    stamps.sort(false);
    return juce::SHA256(stamps.joinIntoString("\n").toUTF8()).toHexString();
}

Modules readSnapshot(const juce::File& file, bool checkpointOnly = false)
{
    Modules result;
    if (file == juce::File() || !file.existsAsFile()) return result;
    const auto xml = juce::parseXML(file);
    if (!xml || !xml->hasTagName("KNOWNPLUGINS") || xml->getIntAttribute("discoveryVersion") != 1)
        return result;
    if (checkpointOnly && xml->getBoolAttribute("scanComplete", true)) return result;
    for (const auto* entry : xml->getChildWithTagNameIterator("MODULE")) {
        // Missing dependencies and licensing can change without modifying
        // the binary. Only reuse zero-class probes within this run or after
        // an actual crash, which requires an explicit retry or changed file.
        if (!checkpointOnly && entry->getIntAttribute("types") == 0 && !entry->getBoolAttribute("crashed"))
            continue;
        auto& module = result[{entry->getStringAttribute("format"), entry->getStringAttribute("path")}];
        module.fingerprint = entry->getStringAttribute("stamp");
        module.crashed = entry->getBoolAttribute("crashed");
        module.expectedTypes = entry->getIntAttribute("types", -1);
    }
    for (const auto* entry : xml->getChildWithTagNameIterator("PLUGIN")) {
        juce::PluginDescription description;
        if (description.loadFromXml(*entry)) {
            const auto owner = entry->getStringAttribute("scanModule", description.fileOrIdentifier);
            const auto it = result.find({description.pluginFormatName, owner});
            if (it != result.end()) it->second.types.add(description);
        }
    }
    return result;
}

bool writeSnapshot(const Modules& discovered, const juce::File& file, bool complete, int probed, int reused,
                   const juce::File& previous = {}, const juce::StringArray& unavailable = {})
{
    juce::XmlElement xml("KNOWNPLUGINS");
    xml.setAttribute("discoveryVersion", 1);
    xml.setAttribute("scanComplete", complete);
    xml.setAttribute("probed", probed);
    xml.setAttribute("reused", reused);
    for (const auto& [key, module] : discovered) {
        for (const auto& description : module.types) {
            auto type = description.createXml();
            if (description.fileOrIdentifier != key.second)
                type->setAttribute("scanModule", key.second);
            xml.addChildElement(type.release());
        }
        auto* entry = xml.createNewChildElement("MODULE");
        entry->setAttribute("format", key.first);
        entry->setAttribute("path", key.second);
        entry->setAttribute("stamp", module.fingerprint);
        entry->setAttribute("types", module.types.size());
        if (module.crashed) {
            entry->setAttribute("crashed", true);
            xml.createNewChildElement("BLACKLISTED")->setAttribute("id", key.second);
        }
        if (module.types.isEmpty())
            xml.createNewChildElement("FAILED_FILE")->setAttribute("path", key.second);
    }
    retainUnavailablePlugins(xml, previous, unavailable);
    return xml.writeTo(file);
}
} // namespace

void retainUnavailablePlugins(juce::XmlElement& snapshot, const juce::File& previous,
                              const juce::StringArray& unavailable)
{
    if (unavailable.isEmpty() || previous == juce::File() || !previous.existsAsFile()) return;
    auto saved = juce::parseXML(previous);
    if (!saved || !saved->hasTagName("KNOWNPLUGINS") || !saved->getBoolAttribute("scanComplete", true)) return;

    std::set<juce::File> scanned;
    for (const auto* module : snapshot.getChildWithTagNameIterator("MODULE")) {
        const auto path = module->getStringAttribute("path");
        if (juce::File::isAbsolutePath(path)) scanned.emplace(path);
    }
    juce::FileSearchPath roots;
    for (const auto& path : unavailable) roots.add(juce::File(path));
    int retained = 0;
    for (const auto* entry : saved->getChildIterator()) {
        juce::String path;
        if (entry->hasTagName("PLUGIN"))
            path = entry->getStringAttribute("scanModule", entry->getStringAttribute("file"));
        else if (entry->hasTagName("MODULE") || entry->hasTagName("FAILED_FILE"))
            path = entry->getStringAttribute("path");
        else if (entry->hasTagName("BLACKLISTED"))
            path = entry->getStringAttribute("id");
        if (!juce::File::isAbsolutePath(path)) continue;
        const juce::File file(path);
        if (scanned.count(file) || !roots.isFileInPath(file, true)) continue;
        snapshot.addChildElement(new juce::XmlElement(*entry));
        if (entry->hasTagName("PLUGIN")) ++retained;
    }
    if (retained > 0) snapshot.setAttribute("offline", retained);
}

juce::String readCrashMarker(const juce::File& file)
{
    if (file.getSize() != static_cast<juce::int64>(markerFileBytes)) return {};
    juce::MemoryMappedFile mapping(file, juce::Range<juce::int64>(0, markerFileBytes),
                                   juce::MemoryMappedFile::readOnly);
    if (!mapping.getData() || mapping.getSize() != markerFileBytes) return {};
    MarkerHeader header{};
    std::memcpy(&header, mapping.getData(), sizeof(header));
    if (std::memcmp(header.magic, "DPM1", 4) != 0 || header.length <= 0
        || static_cast<size_t>(header.length) > maxMarkerPathBytes)
        return {};
    const auto* path = static_cast<const unsigned char*>(mapping.getData()) + sizeof(header);
    if (path[header.length] != 0 || !validMarkerUtf8(path, static_cast<size_t>(header.length))) return {};
    return juce::String::fromUTF8(reinterpret_cast<const char*>(path), header.length);
}

void Library::loadOnce(const juce::File& file)
{
    if (loaded_) return;
    loaded_ = true;
    const auto xml = juce::parseXML(file);
    // Older published caches have no completion attribute. Child checkpoints
    // explicitly mark scanComplete=false and are never application libraries.
    if (!xml || !xml->hasTagName("KNOWNPLUGINS") || !xml->getBoolAttribute("scanComplete", true)) return;
    juce::KnownPluginList saved;
    saved.recreateFromXml(*xml);
    for (const auto& type : saved.getTypes()) addType(type);
    for (const auto& path : saved.getBlacklistedFiles()) {
        addToBlacklist(path);
        skippedFiles.addIfNotAlreadyThere(path);
    }
    for (const auto* failure : xml->getChildWithTagNameIterator("FAILED_FILE"))
        skippedFiles.addIfNotAlreadyThere(failure->getStringAttribute("path"));
}

void Library::clearAfterDeletion()
{
    ++revision;
    clear();
    clearBlacklistedFiles();
    skippedFiles.clear();
    sendChangeMessage();
}

juce::Result discover(const std::vector<DiscoveryFormat>& formats, const juce::File& output,
                      const juce::File& pedal, const juce::StringArray& blocked, const juce::File& seed,
                      DiscoveryStats* stats, const juce::StringArray& unavailable)
{
    CrashMarker marker(pedal);
    auto previous = readSnapshot(seed);
    for (auto& [key, module] : readSnapshot(output, true))
        previous[key] = std::move(module);
    Modules discovered;
    int probed = 0, reused = 0, dirty = 0;
    auto lastWrite = juce::Time::getMillisecondCounter();
    for (const auto& format : formats) {
        for (const auto& path : format.candidates) {
            const Key key{format.name, path};
            auto [it, inserted] = discovered.try_emplace(key);
            if (!inserted) continue;
            auto& module = it->second;
            module.fingerprint = fingerprint(path);
            if (blocked.contains(path)) {
                module.crashed = true;
                continue;
            }
            const auto old = previous.find(key);
            if (old != previous.end() && module.fingerprint.isNotEmpty()
                && old->second.fingerprint == module.fingerprint
                && old->second.types.size() == old->second.expectedTypes) {
                module = old->second;
                ++reused;
                continue;
            }
            if (!marker.begin(path))
                return juce::Result::fail("Could not record the module being scanned");
            juce::OwnedArray<juce::PluginDescription> found;
            format.probe(found, path);
            marker.clear();
            for (const auto* type : found) module.types.add(*type);
            ++probed;
            ++dirty;
            const auto now = juce::Time::getMillisecondCounter();
            if (dirty >= 8 || now - lastWrite >= 2000) {
                if (!writeSnapshot(discovered, output, false, probed, reused))
                    return juce::Result::fail("Could not checkpoint the scan");
                dirty = 0;
                lastWrite = now;
            }
        }
    }
    if (!marker.finish())
        return juce::Result::fail("Could not remove the scanner crash record");
    if (stats != nullptr) *stats = {probed, reused};
    return writeSnapshot(discovered, output, true, probed, reused, seed, unavailable)
        ? juce::Result::ok() : juce::Result::fail("Could not save the completed scan");
}

void mergeDiscoveryIndex(juce::XmlElement& library, const juce::XmlElement* previous,
                         const juce::XmlElement& results)
{
    std::map<Key, const juce::XmlElement*> entries;
    // JUCE serialises only the load identifier. Restore a distinct discovery
    // owner by class identity, including untouched classes from a targeted merge.
    const auto classKey = [](const juce::XmlElement& type) {
        return std::make_tuple(type.getStringAttribute("format"), type.getStringAttribute("file"),
                               type.getStringAttribute("uid").getHexValue32(),
                               type.getStringAttribute("uniqueId").getHexValue32());
    };
    std::map<std::tuple<juce::String, juce::String, int, int>, juce::String> owners;
    for (const auto* snapshot : {previous, &results}) {
        if (snapshot == nullptr || snapshot->getIntAttribute("discoveryVersion") != 1) continue;
        for (const auto* entry : snapshot->getChildWithTagNameIterator("MODULE"))
            entries[{entry->getStringAttribute("format"), entry->getStringAttribute("path")}] = entry;
        for (const auto* type : snapshot->getChildWithTagNameIterator("PLUGIN")) {
            const auto owner = type->getStringAttribute("scanModule");
            if (owner.isNotEmpty())
                owners[classKey(*type)] = owner;
            else if (!owners.empty())
                owners.erase(classKey(*type));
        }
    }
    library.setAttribute("discoveryVersion", 1);
    std::map<Key, int> classCounts;
    for (auto* type : library.getChildWithTagNameIterator("PLUGIN")) {
        auto owner = type->getStringAttribute("file");
        if (!owners.empty()) {
            const auto it = owners.find(classKey(*type));
            if (it != owners.end()) {
                owner = it->second;
                type->setAttribute("scanModule", owner);
            }
        }
        ++classCounts[{type->getStringAttribute("format"), owner}];
    }
    for (const auto& [key, entry] : entries) {
        // Targeted DPWIM updates can retire an older bundle at a different path.
        if (entry->getIntAttribute("types") != classCounts[key]) continue;
        library.addChildElement(new juce::XmlElement(*entry));
        if (entry->getIntAttribute("types") == 0)
            library.createNewChildElement("FAILED_FILE")->setAttribute("path", key.second);
    }
}
} // namespace directpipe::plugin_scan
