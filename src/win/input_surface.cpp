#include "win/input_surface.h"

#include <windowsx.h>

#include "core/frame.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace snow {
namespace {

constexpr wchar_t kClass[] = L"SnowDeskInput";

std::vector<RECT> rounded(const std::vector<Rect>& rects) {
    std::vector<RECT> out;
    out.reserve(rects.size());
    for (const Rect& r : rects) {
        out.push_back({static_cast<LONG>(std::floor(r.l)), static_cast<LONG>(std::floor(r.t)),
                       static_cast<LONG>(std::ceil(r.r)), static_cast<LONG>(std::ceil(r.b))});
    }
    return out;
}

bool same(const std::vector<RECT>& a, const std::vector<RECT>& b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](const RECT& x, const RECT& y) { return EqualRect(&x, &y); });
}

void combine(HRGN region, const std::vector<RECT>& rects, int mode) {
    HRGN piece = CreateRectRgn(0, 0, 0, 0);
    for (const RECT& r : rects) {
        SetRectRgn(piece, r.left, r.top, r.right, r.bottom);
        CombineRgn(region, region, piece, mode);
    }
    DeleteObject(piece);
}

}  // namespace

InputSurface::~InputSurface() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool InputSurface::create(std::function<void(Vec2, Pointer)> onPointer) {
    onPointer_ = std::move(onPointer);
    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    RegisterClassW(&wc);
    hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, kClass, L"",
                            WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
    if (!hwnd_) return false;
    // Alpha 1 cannot be seen but still receives clicks.
    SetLayeredWindowAttributes(hwnd_, 0, 1, LWA_ALPHA);
    return true;
}

void InputSurface::update(bool play, const std::vector<Rect>& hit, const std::vector<Rect>& icons, bool urgent) {
    if (!hwnd_) return;
    if (!play || hit.empty()) {
        if (!shown_) return;
        shown_ = false;
        if (GetCapture() == hwnd_) ReleaseCapture();
        ShowWindow(hwnd_, SW_HIDE);
        return;
    }
    std::vector<RECT> nextHit = rounded(hit);
    std::vector<RECT> nextIcons = rounded(icons);
    if (shown_ && same(nextHit, hit_) && same(nextIcons, icons_)) return;
    const ULONGLONG now = GetTickCount64();
    if (shown_ && !urgent && !inputReshapeDue(static_cast<unsigned>(now - lastShape_))) return;
    lastShape_ = now;
    hit_ = std::move(nextHit);
    icons_ = std::move(nextIcons);

    RECT box = hit_.front();
    for (const RECT& r : hit_) UnionRect(&box, &box, &r);
    // Never cover a whole monitor, so the shell does not see a full-screen app.
    box.bottom = std::min<LONG>(box.bottom, GetSystemMetrics(SM_YVIRTUALSCREEN) +
                                                GetSystemMetrics(SM_CYVIRTUALSCREEN) - 1);
    HRGN region = CreateRectRgn(0, 0, 0, 0);
    combine(region, hit_, RGN_OR);
    combine(region, icons_, RGN_DIFF);
    OffsetRgn(region, -box.left, -box.top);

    // Shape first, so a newly shown window never takes clicks outside the snow.
    SetWindowRgn(hwnd_, region, TRUE);  // the window owns the region now
    SetWindowPos(hwnd_, shown_ ? nullptr : HWND_TOPMOST, box.left, box.top, box.right - box.left,
                 box.bottom - box.top, SWP_NOACTIVATE | (shown_ ? SWP_NOZORDER : SWP_SHOWWINDOW));
    shown_ = true;
}

LRESULT CALLBACK InputSurface::proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lp);
        auto* self = static_cast<InputSurface*>(create->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<InputSurface*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle(message, wp, lp) : DefWindowProcW(hwnd, message, wp, lp);
}

LRESULT InputSurface::handle(UINT message, WPARAM wp, LPARAM lp) {
    // Screen position from when the message was made: the window may have been reshaped since.
    auto send = [&](Pointer what) {
        const DWORD at = GetMessagePos();
        onPointer_({static_cast<float>(GET_X_LPARAM(at)), static_cast<float>(GET_Y_LPARAM(at))}, what);
    };
    switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            SetCapture(hwnd_);
            send(message == WM_LBUTTONDOWN ? Pointer::Press : Pointer::DoubleClick);
            return 0;
        case WM_MOUSEMOVE:
            if (GetCapture() == hwnd_) send(Pointer::Drag);
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd_) {
                send(Pointer::Release);
                ReleaseCapture();
            }
            return 0;
        case WM_CAPTURECHANGED:
            // After a normal release nothing is held, so this only matters when capture is taken away.
            onPointer_({0, 0}, Pointer::Cancel);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wp, lp);
    }
}

}  // namespace snow
