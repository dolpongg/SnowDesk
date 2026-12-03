#include "win/desktop_icons.h"

#include <windows.h>
#include <ole2.h>
#include <exdisp.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl/client.h>

namespace snow {

using Microsoft::WRL::ComPtr;

std::vector<Rect> desktopIconRects() {
    std::vector<Rect> rects;
    ComPtr<IShellWindows> windows;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&windows)))) return rects;
    VARIANT where{};
    where.vt = VT_I4;
    where.lVal = CSIDL_DESKTOP;
    VARIANT empty{};
    long handle = 0;
    ComPtr<IDispatch> dispatch;
    if (windows->FindWindowSW(&where, &empty, SWC_DESKTOP, &handle, SWFO_NEEDDISPATCH, &dispatch) != S_OK) {
        return rects;
    }
    ComPtr<IShellBrowser> browser;
    if (FAILED(IUnknown_QueryService(dispatch.Get(), SID_STopLevelBrowser, IID_PPV_ARGS(&browser)))) return rects;
    ComPtr<IShellView> view;
    if (FAILED(browser->QueryActiveShellView(&view))) return rects;
    ComPtr<IFolderView> folder;
    if (FAILED(view.As(&folder))) return rects;

    HWND container = nullptr;
    if (FAILED(view->GetWindow(&container))) return rects;
    const HWND list = FindWindowExW(container, nullptr, L"SysListView32", nullptr);
    if (!list || !IsWindowVisible(list)) return rects;

    POINT spacing{};
    if (FAILED(folder->GetSpacing(&spacing)) || spacing.x <= 0 || spacing.y <= 0) spacing = {100, 100};
    int iconSize = 48;
    ComPtr<IFolderView2> folder2;
    FOLDERVIEWMODE mode{};
    if (SUCCEEDED(folder.As(&folder2))) folder2->GetViewModeAndIconSize(&mode, &iconSize);
    const float icon = static_cast<float>(MulDiv(iconSize, static_cast<int>(GetDpiForWindow(list)), 96));

    ComPtr<IEnumIDList> items;
    if (folder->Items(SVGIO_ALLVIEW, IID_PPV_ARGS(&items)) != S_OK) return rects;
    PITEMID_CHILD id = nullptr;
    while (items->Next(1, &id, nullptr) == S_OK) {
        POINT at{};
        if (SUCCEEDED(folder->GetItemPosition(id, &at)) && ClientToScreen(list, &at)) {
            // The position is the icon's corner; the label is centred under it and a cell wide.
            const float l = static_cast<float>(at.x) + (icon - static_cast<float>(spacing.x)) * 0.5f;
            const float t = static_cast<float>(at.y);
            rects.push_back({l, t, l + static_cast<float>(spacing.x), t + static_cast<float>(spacing.y)});
        }
        CoTaskMemFree(id);
    }
    return rects;
}

}  // namespace snow
