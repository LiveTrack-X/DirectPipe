// SPDX-License-Identifier: GPL-3.0-or-later
#include "BundledVst3.h"
#include "../Control/ControlMapping.h"
#include <cwchar>
#include <filesystem>
#include <iterator>
#if defined(DIRECTPIPE_BUNDLE_LIVETRACK) || defined(DIRECTPIPE_BUNDLE_DPWIM)
 #include <PluginData.h>
#endif

namespace directpipe::bundled {
namespace {
struct Member {
    const char* relative;
    const char* sha256;
    juce::int64 bytes;
};
struct Payload {
    const char* bundle;
    const char* directory;
    const char* version;
    const Member* members;
    size_t count;
    const char* archive;
    int length;
};
#if defined(DIRECTPIPE_BUNDLE_LIVETRACK) || defined(DIRECTPIPE_BUNDLE_DPWIM)
 #include <BundledVst3Manifest.h>
#endif

const Payload* payload(Type type) noexcept
{
    juce::ignoreUnused(type);
   #if defined(DIRECTPIPE_BUNDLE_LIVETRACK) && JUCE_MAC && JUCE_ARM
    // The official Apple Silicon VST3 declares macOS 13 in LC_BUILD_VERSION.
    if (__builtin_available(macOS 13.0, *)) {
        if (type == Type::BuiltinLiveTrackRNNoise) return &livetrackPayload;
    }
   #elif defined(DIRECTPIPE_BUNDLE_LIVETRACK) && !JUCE_MAC
    if (type == Type::BuiltinLiveTrackRNNoise) return &livetrackPayload;
   #endif
   #if defined(DIRECTPIPE_BUNDLE_DPWIM) && JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
    if (type == Type::BuiltinDpwim) return &dpwimPayload;
   #endif
    return nullptr;
}

// Trust only members listed at build time. A manifest from a preset or a
// user-writable directory must never determine which module gets loaded.
bool verifiedTree(const juce::File& directory, const Payload& data)
{
    if (directory.isSymbolicLink() || !directory.isDirectory()) return false;
    juce::StringArray allowed;
    for (size_t i = 0; i < data.count; ++i) {
        const auto& member = data.members[i];
        const auto file = directory.getChildFile(member.relative);
        if (!file.isAChildOf(directory)) return false;
        for (auto p = file; p != directory; p = p.getParentDirectory()) {
            if (p.isSymbolicLink() || p == p.getParentDirectory()) return false;
            allowed.addIfNotAlreadyThere(p.getFullPathName());
        }
        if (!file.existsAsFile() || file.getSize() != member.bytes) return false;
        // JUCE 7's SHA256 reads 64 bytes at a time. Buffer disk reads so
        // a slot switch doesn't issue hundreds of thousands of tiny reads.
        juce::FileInputStream input(file);
        if (!input.openedOk()) return false;
        juce::BufferedInputStream buffered(input, 64 * 1024);
        if (juce::SHA256(buffered).toHexString() != member.sha256) return false;
    }
    // Reject unexpected side-by-side libraries and linked directories too.
    for (const auto& entry : juce::RangedDirectoryIterator(directory, true, "*",
            juce::File::findFilesAndDirectories, juce::File::FollowSymlinks::no)) {
        const auto file = entry.getFile();
        if (file.isSymbolicLink() || !allowed.contains(file.getFullPathName())) return false;
    }
    return true;
}

// The temporary directory can make a valid VST3 filename exceed MAX_PATH.
// Use the same native path for extraction, verification and module loading.
juce::File cachePath(const juce::File& root, const Payload& data)
{
   #if JUCE_WINDOWS
    const auto path = root.getFullPathName();
    const juce::String prefix = "\\\\?\\";
    if (path.isEmpty() || path.startsWith(prefix)) return root;
    const auto length = std::wcslen(path.toWideCharPointer());
    // Include both separators and the longer of the two directory names.
    const auto parent = length + 2 + std::max<size_t>(sizeof(".staging-") - 1 + 32,
                                                    juce::String(data.directory).length());
    for (size_t i = 0; i < data.count; ++i) {
        if (parent + std::wcslen(juce::String(data.members[i].relative).toWideCharPointer()) < 248)
            continue;
        if (path.startsWith("\\\\"))
            return juce::File(prefix + "UNC\\" + path.substring(2));
        return juce::File(prefix + path);
    }
   #else
    juce::ignoreUnused(data);
   #endif
    return root;
}

juce::Result prepare(Type type, const juce::File& cache, juce::File& bundle)
{
    bundle = juce::File();
    const auto* data = payload(type);
    if (data == nullptr) {
        if (type == Type::BuiltinDpwim)
            return juce::Result::fail("DPWIM requires Windows x64.");
        return juce::Result::fail("LiveTrack RNNoise requires Windows x64, Linux x64, or macOS 13+ on Apple Silicon.");
    }

    const auto root = cachePath(cache, *data);
    // The old Windows updater copies only the host executable. Materialise
    // its pinned release files on demand outside system VST scan paths.
    if (root == juce::File() || root.isSymbolicLink() || root.createDirectory().failed())
        return juce::Result::fail("Cannot open the DirectPipe plug-in folder.");
    const auto version = root.getChildFile(data->directory);
    if (!version.exists() && !version.isSymbolicLink()) {
        const auto staging = root.getChildFile(".staging-" + juce::Uuid().toString());
        if (staging.exists() || staging.isSymbolicLink() || staging.createDirectory().failed())
            return juce::Result::fail("Cannot create the temporary plug-in folder.");
        struct Cleanup {
            juce::File folder;
            ~Cleanup() { if (!folder.isSymbolicLink()) folder.deleteRecursively(); }
        } cleanup{staging};

        juce::MemoryInputStream input(data->archive, static_cast<size_t>(data->length), false);
        juce::ZipFile zip(input);
        for (size_t i = 0; i < data->count; ++i) {
            const auto& member = data->members[i];
            const auto* entry = zip.getEntry(member.relative);
            const auto dest = staging.getChildFile(member.relative);
            if (entry == nullptr || entry->isSymbolicLink || entry->uncompressedSize != member.bytes
                || !dest.isAChildOf(staging) || dest.getParentDirectory().createDirectory().failed())
                return juce::Result::fail("Incomplete bundled plug-in. Check the DirectPipe download.");
            std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(*entry));
            juce::FileOutputStream output(dest);
            if (!stream || !output.openedOk() || output.writeFromInputStream(*stream, member.bytes) != member.bytes)
                return juce::Result::fail("Cannot write the bundled plug-in. Check permissions and free space.");
            output.flush();
            if (output.getStatus().failed())
                return juce::Result::fail(output.getStatus().getErrorMessage());
           #if JUCE_MAC || JUCE_LINUX
            if ((dest.getParentDirectory().getFileName() == "MacOS" || dest.hasFileExtension("so"))
                && !dest.setExecutePermission(true))
                return juce::Result::fail("Cannot set the plug-in module's executable permission.");
           #endif
        }
        if (!verifiedTree(staging, *data))
            return juce::Result::fail("The bundled plug-in did not pass SHA-256 verification.");
        // Another host may already have published the same version. Never
        // overwrite its files. Check the winning directory before loading.
        if (!version.exists() && !version.isSymbolicLink()) {
            // File::moveFileTo first deletes the destination. A directory
            // rename cannot replace another non-empty cache or a plain file.
            std::error_code error;
            std::filesystem::rename(std::filesystem::u8path(staging.getFullPathName().toRawUTF8()),
                                    std::filesystem::u8path(version.getFullPathName().toRawUTF8()), error);
            if (error && !version.exists())
                return juce::Result::fail("Could not prepare the bundled plug-in folder.");
        }
    }
    if (!verifiedTree(version, *data))
        return juce::Result::fail("Plug-in verification failed. Close DirectPipe and move this cache folder to a backup before retrying:\n" + version.getFullPathName());
    bundle = version.getChildFile(data->bundle);
    return juce::Result::ok();
}
} // namespace

bool available(Type type) noexcept { return payload(type) != nullptr; }

const char* name(Type type) noexcept
{
    if (type == Type::BuiltinLiveTrackRNNoise) return "LiveTrack RNNoise";
    if (type == Type::BuiltinDpwim) return "DPWIM";
    return "Bundled plug-in";
}

juce::Result resolve(Type type, juce::PluginDescription& result)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    result = juce::PluginDescription();
    auto root = ControlMappingStore::getConfigDirectory().getChildFile("BundledPlugins");
   #if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    if (cacheOverrideForTest() != juce::File()) root = cacheOverrideForTest();
   #endif
    juce::File bundle;
    const auto ready = prepare(type, root, bundle);
    if (ready.failed()) return ready;

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile(found, bundle.getFullPathName());
    if (found.size() != 1 || found[0]->name != bundle.getFileNameWithoutExtension()
        || found[0]->manufacturerName != "LiveTrack" || found[0]->version != payload(type)->version
        || found[0]->pluginFormatName != "VST3")
        return juce::Result::fail("The bundled VST3 could not be identified. Check OS support and plug-in dependencies.");
    result = *found[0];
    return juce::Result::ok();
}

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
juce::File& cacheOverrideForTest()
{
    static juce::File root;
    return root;
}

juce::Result prepareForTest(Type type, const juce::File& root, juce::File& bundle)
{
    return prepare(type, root, bundle);
}
#endif
} // namespace directpipe::bundled
