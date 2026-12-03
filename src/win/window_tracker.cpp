#include "win/window_tracker.h"

#include <windows.h>
#include <dwmapi.h>

#include <string_view>

namespace snow {
namespace {

Rect toRect(const RECT& r) {
    return {static_cast<float>(r.left), static_cast<float>(r.top),
            static_cast<float>(r.right), static_cast<float>(r.bottom)};
}

BOOL CALLBACK addScreen(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
    MONITORINFO info{};
    info.cbSize = sizeof info;
    if (GetMonitorInfoW(monitor, &info)) {
        reinterpret_cast<std::vector<Screen>*>(param)->push_back(
            {toRect(info.rcMonitor), toRect(info.rcWork), (info.dwFlags & MONITORINFOF_PRIMARY) != 0});
    }
    return TRUE;
}

BOOL CALLBACK addWindow(HWND hwnd, LPARAM param) {
    WinInfo w{};
    w.id = reinterpret_cast<uint64_t>(hwnd);
    w.visible = IsWindowVisible(hwnd) != FALSE;
    if (!w.visible) return TRUE;

    RECT r{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(hwnd, &r);
    w.rect = toRect(r);
    w.minimized = IsIconic(hwnd) != FALSE;
    w.maximized = IsZoomed(hwnd) != FALSE;
    DWORD cloaked = 0;
    w.cloaked = SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked != 0;
    // Other click-through overlays are treated like tool windows.
    const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    w.toolWindow = (ex & (WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT)) != 0;
    w.topmost = (ex & WS_EX_TOPMOST) != 0;
    w.appWindow = (ex & WS_EX_APPWINDOW) != 0;
    w.titleBar = (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    w.own = pid == GetCurrentProcessId();

    wchar_t name[64]{};
    GetClassNameW(hwnd, name, ARRAYSIZE(name));
    const std::wstring_view cls(name);
    w.taskbar = cls == L"Shell_TrayWnd" || cls == L"Shell_SecondaryTrayWnd";
    w.desktop = (cls == L"Progman" || cls == L"WorkerW") &&
                FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr) != nullptr;

    reinterpret_cast<std::vector<WinInfo>*>(param)->push_back(w);
    return TRUE;
}

}  // namespace

std::vector<Screen> snapshotScreens() {
    std::vector<Screen> screens;
    EnumDisplayMonitors(nullptr, nullptr, addScreen, reinterpret_cast<LPARAM>(&screens));
    return screens;
}

std::vector<WinInfo> snapshotWindows() {
    std::vector<WinInfo> windows;
    EnumWindows(addWindow, reinterpret_cast<LPARAM>(&windows));
    return windows;
}

}  // namespace snow
