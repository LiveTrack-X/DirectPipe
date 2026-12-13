// SPDX-License-Identifier: GPL-3.0-or-later
// Private Windows VST2 fixture. The test renames copies to .dll in its own inventory.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <pluginterfaces/vst2.x/aeffectx.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
namespace {
fs::path modulePath(HMODULE module)
{
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (size == 0 || size >= path.size()) return {};
    path.resize(size);
    return fs::path(path);
}

VstIntPtr VSTCALLBACK dispatch(AEffect*, VstInt32 opcode, VstInt32, VstIntPtr, void*, float)
{
    if (opcode == effGetVstVersion) return 2400;
    if (opcode == effGetPlugCategory) return kPlugCategEffect;
    return 0;
}
} // namespace

extern "C" __declspec(dllexport) AEffect* VSTCALLBACK VSTPluginMain(audioMasterCallback)
{
    static AEffect effect{};
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&effect), &self)) return nullptr;
    const auto module = modulePath(self);
    const auto host = modulePath(nullptr);
    const auto root = host.parent_path();
    if (host.filename() != L"DirectPipeScanTestHost.exe" || module.parent_path() != root / L"modules"
        || !fs::is_regular_file(root / L"allow-scan-fixture")) return nullptr;

    const auto trace = root / L"traces" / (module.filename().wstring() + L".pids");
    {
        std::ofstream stream(trace, std::ios::binary | std::ios::app);
        const auto pid = GetCurrentProcessId();
        stream.write(reinterpret_cast<const char*>(&pid), sizeof(pid));
        stream.close();
        if (!stream) return nullptr;
    }
    if (fs::is_regular_file(root / (module.filename().wstring() + L".exit"))) ExitProcess(86);
    if (fs::is_regular_file(root / (module.filename().wstring() + L".exit-zero"))) ExitProcess(0);
    const auto release = GetTickCount64() + 30000;
    while (fs::is_regular_file(root / L"hold-workers") && GetTickCount64() < release) Sleep(20);

    effect.magic = kEffectMagic;
    effect.dispatcher = dispatch;
    effect.object = &effect;
    effect.uniqueID = 0x44505446;  // DPTF
    effect.version = 1;
    return &effect;
}
