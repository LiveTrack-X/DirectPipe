// SPDX-License-Identifier: GPL-3.0-or-later
#include "DesktopIcon.h"
#include <windows.h>
#include <shlobj.h>
#include <exdisp.h>
#include <wrl/client.h>
#include <string>

namespace directpipe::windows {

juce::String DesktopIcon::encode() const
{
    return juce::StringArray{ juce::String(position.x), juce::String(position.y),
        juce::String(spacing.x), juce::String(spacing.y), juce::String(viewSize.x),
        juce::String(viewSize.y), juce::String(shellPid), juce::String(tick) }.joinIntoString(",");
}

std::optional<DesktopIcon> DesktopIcon::decode(const juce::String& text)
{
    if (text.isEmpty() || text.length() > 120 || !text.containsOnly("0123456789,-")) return {};
    const auto parts = juce::StringArray::fromTokens(text, ",", "");
    if (parts.size() != 8) return {};
    DesktopIcon saved{ { parts[0].getIntValue(), parts[1].getIntValue() },
                       { parts[2].getIntValue(), parts[3].getIntValue() },
                       { parts[4].getIntValue(), parts[5].getIntValue() },
                       parts[6].getLargeIntValue(), parts[7].getLargeIntValue() };
    if (saved.encode() != text || saved.shellPid <= 0 || saved.tick <= 0
        || saved.spacing.x <= 0 || saved.spacing.y <= 0
        || saved.position.x < 0 || saved.position.y < 0
        || saved.position.x >= saved.viewSize.x || saved.position.y >= saved.viewSize.y) return {};
    return saved;
}

bool DesktopIcon::canRestoreTo(const DesktopIcon& saved) const
{
    return shellPid == saved.shellPid && tick >= saved.tick && tick - saved.tick < 15 * 60 * 1000
        && viewSize == saved.viewSize && spacing == saved.spacing && position != saved.position;
}

bool DesktopIcon::overlaps(juce::Point<int> other) const
{
    return std::abs(static_cast<juce::int64>(position.x) - other.x) < spacing.x
        && std::abs(static_cast<juce::int64>(position.y) - other.y) < spacing.y;
}

namespace {
using Microsoft::WRL::ComPtr;
struct Child {
    PITEMID_CHILD value = nullptr;
    ~Child() { CoTaskMemFree(value); }
};

// Use the Shell's desktop folder view. Do not send mouse messages, edit the
// icon cache, or change auto-arrange, focus, selection or any other item.
struct DesktopView {
    ComPtr<IFolderView> view;
    Child item;
    DesktopIcon current;
    HWND window = nullptr;

    bool open(const juce::File& exe)
    {
        if (exe.getParentDirectory() != juce::File::getSpecialLocation(juce::File::userDesktopDirectory)
            || !exe.hasFileExtension("exe") || !exe.existsAsFile()) return false;
        ComPtr<IShellWindows> windows;
        ComPtr<IDispatch> desktop;
        ComPtr<IServiceProvider> services;
        ComPtr<IShellBrowser> browser;
        ComPtr<IShellView> shell;
        ComPtr<IShellFolder> folder;
        VARIANT location{}, empty{};
        location.vt = VT_I4;
        location.lVal = CSIDL_DESKTOP;
        long handle = 0;
        if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&windows)))
            || windows->FindWindowSW(&location, &empty, SWC_DESKTOP, &handle, SWFO_NEEDDISPATCH, &desktop) != S_OK
            || !desktop || FAILED(desktop.As(&services))
            || FAILED(services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser)))
            || FAILED(browser->QueryActiveShellView(&shell)) || !shell
            || FAILED(shell->GetWindow(&window)) || !IsWindow(window)
            || FAILED(shell.As(&view)) || view->GetAutoArrange() != S_FALSE
            || FAILED(view->GetFolder(IID_PPV_ARGS(&folder)))) return false;

        // Desktop merges public and per-user items. Resolve the exact path,
        // including the extension, and reject lookalikes and shortcuts.
        std::wstring name(exe.getFileName().toWideCharPointer());
        if (FAILED(folder->ParseDisplayName(nullptr, nullptr, name.data(), nullptr, &item.value, nullptr))
            || item.value == nullptr) return false;
        ComPtr<IShellItem> shellItem;
        if (FAILED(SHCreateItemWithParent(nullptr, folder.Get(), item.value, IID_PPV_ARGS(&shellItem)))) return false;
        PWSTR path = nullptr;
        if (FAILED(shellItem->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path) return false;
        const bool matches = exe.getFullPathName().equalsIgnoreCase(juce::String(path));
        CoTaskMemFree(path);
        if (!matches) return false;

        RECT bounds{};
        POINT pos{}, grid{};
        DWORD pid = 0;
        if (!GetWindowThreadProcessId(window, &pid) || !GetClientRect(window, &bounds)
            || view->GetItemPosition(item.value, &pos) != S_OK || view->GetSpacing(&grid) != S_OK) return false;
        current = { { static_cast<int>(pos.x), static_cast<int>(pos.y) },
                    { static_cast<int>(grid.x), static_cast<int>(grid.y) },
                    { static_cast<int>(bounds.right), static_cast<int>(bounds.bottom) },
                    pid, static_cast<juce::int64>(GetTickCount64()) };
        return DesktopIcon::decode(current.encode()).has_value();
    }

    bool isFree(const DesktopIcon& saved) const
    {
        POINT screen{ saved.position.x, saved.position.y };
        if (!ClientToScreen(window, &screen) || !MonitorFromPoint(screen, MONITOR_DEFAULTTONULL)) return false;
        int count = 0;
        if (FAILED(view->ItemCount(SVGIO_ALLVIEW, &count)) || count < 1 || count > 1024) return false;
        const auto start = GetTickCount64();
        for (int i = 0; i < count; ++i) {
            Child other;
            if (GetTickCount64() - start > 250 || view->Item(i, &other.value) != S_OK || !other.value)
                return false;
            if (ILIsEqual(item.value, other.value)) continue;
            POINT pt{};
            if (view->GetItemPosition(other.value, &pt) != S_OK
                || saved.overlaps({ static_cast<int>(pt.x), static_cast<int>(pt.y) })) return false;
        }
        return view->GetAutoArrange() == S_FALSE;
    }
};
}

juce::String captureDesktopIcon(const juce::File& executable)
{
    DesktopView desktop;
    return desktop.open(executable) ? desktop.current.encode() : juce::String();
}

void restoreDesktopIcon(const juce::File& executable, const juce::String& text)
{
    const auto saved = DesktopIcon::decode(text);
    if (!saved) return;
    DesktopView desktop;
    if (!desktop.open(executable) || !desktop.current.canRestoreTo(*saved) || !desktop.isFree(*saved))
        return;
    POINT point{ saved->position.x, saved->position.y };
    PCUITEMID_CHILD items[] = { desktop.item.value };
    const auto flags = SVSI_POSITIONITEM | SVSI_NOSTATECHANGE | SVSI_NOTAKEFOCUS;
    if (SUCCEEDED(desktop.view->SelectAndPositionItems(1, items, &point, flags))) {
        POINT actual{};
        if (desktop.view->GetItemPosition(desktop.item.value, &actual) == S_OK
            && actual.x == point.x && actual.y == point.y)
            juce::Logger::writeToLog("[APP] Desktop executable position restored.");
    }
}

} // namespace directpipe::windows
