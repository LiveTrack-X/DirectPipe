// SPDX-License-Identifier: GPL-3.0-or-later
#include "LegacyDpwim.h"
#if JUCE_WINDOWS
#include <windows.h>
#endif

namespace directpipe::dpwim {
namespace {
constexpr int64_t maxExpanded = 96 * 1024 * 1024;
const juce::String bundleName = "DirectPipe Windows Input Mixer.vst3";
const juce::String binaryRelative = "Contents/x86_64-win/DirectPipe Windows Input Mixer.vst3";
juce::Result fail(const juce::String& text) { return juce::Result::fail(text); }
bool validHash(const juce::String& hash)
{
    return hash.length() == 64 && hash.containsOnly("0123456789abcdef");
}
bool reparseAncestor(juce::File file)
{
   #if JUCE_WINDOWS
    while (file != juce::File()) {
        const auto attrs = GetFileAttributesW(file.getFullPathName().toWideCharPointer());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            const auto error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) return true;
        } else if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return true;
        const auto parent = file.getParentDirectory();
        if (parent == file) break;
        file = parent;
    }
   #else
    while (file != juce::File()) {
        if (file.isSymbolicLink()) return true;
        const auto parent = file.getParentDirectory();
        if (parent == file) break;
        file = parent;
    }
   #endif
    return false;
}
// JUCE's VST3 helper emits trailing commas. Remove only commas outside strings
// immediately before a closing object/array, without changing string values.
juce::String moduleJson(const juce::String& input)
{
    juce::String result;
    bool quoted = false, escaped = false;
    for (int i = 0; i < input.length(); ++i) {
        const auto c = input[i];
        if (!quoted && c == ',') {
            int next = i + 1;
            while (next < input.length() && juce::CharacterFunctions::isWhitespace(input[next])) ++next;
            if (next < input.length() && (input[next] == '}' || input[next] == ']')) continue;
        }
        result += juce::String::charToString(c);
        if (quoted && c == '\\' && !escaped) { escaped = true; continue; }
        if (c == '"' && !escaped) quoted = !quoted;
        escaped = false;
    }
    return result;
}
} // namespace

bool validVersion(const juce::String& version)
{
    const auto parts = juce::StringArray::fromTokens(version, ".", "");
    if (parts.size() != 3) return false;
    for (const auto& part : parts)
        if (part.isEmpty() || !part.containsOnly("0123456789") || part.length() > 5
            || part.getIntValue() > 65535 || juce::String(part.getIntValue()) != part) return false;
    return true;
}
int compareVersions(const juce::String& a, const juce::String& b)
{
    const auto aa = juce::StringArray::fromTokens(a, ".", "");
    const auto bb = juce::StringArray::fromTokens(b, ".", "");
    for (int i = 0; i < 3; ++i) {
        if (aa[i].getIntValue() < bb[i].getIntValue()) return -1;
        if (aa[i].getIntValue() > bb[i].getIntValue()) return 1;
    }
    return 0;
}
juce::Result inspectBundle(const juce::File& bundle, const juce::String& version)
{
    const auto binary = bundle.getChildFile(binaryRelative);
    const auto metadata = bundle.getChildFile("Contents/Resources/moduleinfo.json");
    if (reparseAncestor(binary) || reparseAncestor(metadata) || !binary.existsAsFile() || binary.getSize() > maxExpanded
        || !metadata.existsAsFile() || metadata.getSize() > 1024 * 1024)
        return fail("Incomplete DPWIM VST3 bundle.");
    const auto json = juce::JSON::parse(moduleJson(metadata.loadFileAsString()));
    if (json["Name"].toString() != "DirectPipe Windows Input Mixer" || json["Version"].toString() != version)
        return fail("DPWIM bundle metadata/version mismatch.");
    juce::FileInputStream stream(binary);
    if (!stream.openedOk() || stream.getTotalLength() < 64 || stream.readShort() != 0x5a4d) return fail("Invalid DPWIM binary.");
    stream.setPosition(60);
    const auto offset = static_cast<int64_t>(static_cast<uint32_t>(stream.readInt()));
    if (offset > stream.getTotalLength() - 24) return fail("Invalid DPWIM PE header.");
    stream.setPosition(offset);
    if (stream.readInt() != 0x00004550 || static_cast<uint16_t>(stream.readShort()) != 0x8664)
        return fail("DPWIM requires a Windows x64 binary.");
   #if JUCE_WINDOWS
    DWORD unused = 0;
    const auto length = GetFileVersionInfoSizeW(binary.getFullPathName().toWideCharPointer(), &unused);
    if (length == 0 || length > 1024 * 1024) return fail("DPWIM binary has no version resource.");
    juce::MemoryBlock info(length);
    if (!GetFileVersionInfoW(binary.getFullPathName().toWideCharPointer(), 0, length, info.getData())) return fail("Cannot read DPWIM version.");
    VS_FIXEDFILEINFO* fixed = nullptr; UINT size = 0;
    if (!VerQueryValueW(info.getData(), L"\\", reinterpret_cast<void**>(&fixed), &size)
        || size < sizeof(VS_FIXEDFILEINFO) || fixed == nullptr) return fail("Invalid DPWIM version resource.");
    const auto expected = juce::StringArray::fromTokens(version, ".", "");
    if (fixed->dwSignature != 0xfeef04bd || HIWORD(fixed->dwFileVersionMS) != expected[0].getIntValue()
        || LOWORD(fixed->dwFileVersionMS) != expected[1].getIntValue()
        || HIWORD(fixed->dwFileVersionLS) != expected[2].getIntValue() || LOWORD(fixed->dwFileVersionLS) != 0
        || ((fixed->dwProductVersionMS != 0 || fixed->dwProductVersionLS != 0)
            && (fixed->dwProductVersionMS != fixed->dwFileVersionMS || fixed->dwProductVersionLS != fixed->dwFileVersionLS)))
        return fail("DPWIM binary version does not match the release.");
    // JUCE 7 leaves numeric PRODUCTVERSION zero but supplies ProductVersion
    // and ProductName strings. Require those as well as the numeric FILEVERSION.
    struct Translation { WORD language, codePage; };
    Translation* translations = nullptr; UINT translationBytes = 0;
    if (!VerQueryValueW(info.getData(), L"\\VarFileInfo\\Translation",
            reinterpret_cast<void**>(&translations), &translationBytes) || translations == nullptr)
        return fail("DPWIM product identity is missing.");
    bool productMatches = false;
    for (unsigned i = 0; i < translationBytes / sizeof(Translation) && i < 16; ++i) {
        const auto query = [&](const juce::String& field) {
            const auto path = juce::String::formatted("\\StringFileInfo\\%04x%04x\\",
                static_cast<unsigned>(translations[i].language), static_cast<unsigned>(translations[i].codePage)) + field;
            wchar_t* text = nullptr; UINT characters = 0;
            if (!VerQueryValueW(info.getData(), path.toWideCharPointer(), reinterpret_cast<void**>(&text), &characters)
                || text == nullptr || characters == 0) return juce::String();
            return juce::String(text, static_cast<int>(characters)).trim();
        };
        const auto productVersion = query("ProductVersion");
        if ((productVersion == version || productVersion == version + ".0")
            && query("ProductName") == "DirectPipe Windows Input Mixer") productMatches = true;
    }
    if (!productMatches) return fail("DPWIM product name/version does not match the release.");
   #endif
    return juce::Result::ok();
}
juce::File managedRoot()
{
   #if JUCE_WINDOWS
    const auto local = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
    if (local.isNotEmpty()) return juce::File(local).getChildFile("Programs/Common/VST3/DirectPipe-DPWIM");
   #endif
    return {};
}
juce::File installedBundle(const juce::File& root)
{
    if (root == juce::File() || reparseAncestor(root)) return {};
    const auto manifest = root.getChildFile("installed.json");
    if (!manifest.existsAsFile() || manifest.isSymbolicLink() || manifest.getSize() > 16384) return {};
    const auto json = juce::JSON::parse(manifest);
    const auto version = json["version"].toString(), directory = json["directory"].toString();
    if (!validVersion(version) || !directory.startsWith("v" + version + "-")
        || !directory.containsOnly("v0123456789abcdef.-") || directory.length() > 100)
        return {};
    const auto bundle = root.getChildFile(directory).getChildFile(bundleName);
    const auto binary = bundle.getChildFile(binaryRelative);
    const auto hash = json["binarySha256"].toString();
    if (!validHash(hash) || inspectBundle(bundle, version).failed()) return {};
    juce::FileInputStream input(binary);
    if (!input.openedOk()) return {};
    juce::BufferedInputStream stream(input, 64 * 1024);
    if (juce::SHA256(stream).toHexString() != hash) return {};
    return bundle;
}
} // namespace directpipe::dpwim
