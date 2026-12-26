// SPDX-License-Identifier: GPL-3.0-or-later
#include "WindowsRecovery.h"

#include <windows.h>
#include <array>
#include <cstring>

namespace directpipe::recovery {
namespace {
struct FileHandle {
    HANDLE value;
    ~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    explicit FileHandle(HANDLE h) : value(h) {}
};

bool installNewFile(const juce::File& file, const char* expected, DWORD size)
{
    FileHandle handle(CreateFileW(file.getFullPathName().toWideCharPointer(),
        GENERIC_WRITE | DELETE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (handle.value == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    if (WriteFile(handle.value, expected, size, &written, nullptr)
        && written == size && FlushFileBuffers(handle.value))
        return true;

    // Dispose only the file we just created, never a replacement at the path.
    FILE_DISPOSITION_INFO dispose{ TRUE };
    SetFileInformationByHandle(handle.value, FileDispositionInfo, &dispose, sizeof(dispose));
    return false;
}
} // namespace

Result withVerifiedHelper(const juce::File& folder, const char* expected, int length,
                          bool installIfMissing, const std::function<bool(const juce::File&)>& action)
{
    if (expected == nullptr || length <= 0 || !action) return Result::failed;
    const auto file = folder.getChildFile("DirectPipe Recovery.exe");
    const auto size = static_cast<DWORD>(length);
    if (installIfMissing && !installNewFile(file, expected, size))
        return Result::failed;

    // A host-only upgrade may encounter an older or unrelated file. Never trust
    // it by name, run it through a shell, or silently overwrite the user's copy.
    FileHandle handle(CreateFileW(file.getFullPathName().toWideCharPointer(), GENERIC_READ,
        FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (handle.value == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? Result::missing : Result::failed;

    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(handle.value, &info)) return Result::failed;
    if ((info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0
        || info.nFileSizeHigh != 0 || info.nFileSizeLow != size)
        return Result::mismatch;

    std::array<char, 8192> buffer{};
    for (DWORD offset = 0; offset < size;) {
        const auto count = juce::jmin(size - offset, static_cast<DWORD>(buffer.size()));
        DWORD actual = 0;
        if (!ReadFile(handle.value, buffer.data(), count, &actual, nullptr) || actual != count)
            return Result::failed;
        if (std::memcmp(buffer.data(), expected + offset, count) != 0)
            return Result::mismatch;
        offset += count;
    }
    return action(file) ? Result::ok : Result::failed;
}

bool startHelper(const juce::File& file)
{
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(file.getFullPathName().toWideCharPointer(), nullptr, nullptr, nullptr,
                        FALSE, 0, nullptr, file.getParentDirectory().getFullPathName().toWideCharPointer(),
                        &startup, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
} // namespace directpipe::recovery
