#include "win/overlay.h"

namespace snow {
namespace {

constexpr wchar_t kClass[] = L"SnowDeskOverlay";

void registerClass() {
    static bool done = false;
    if (done) return;
    WNDCLASSW wc{};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);
    done = true;
}

}  // namespace

Overlay::~Overlay() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool Overlay::create(const Screen& screen, Graphics& g) {
    registerClass();
    screen_ = screen;
    const int x = static_cast<int>(screen.bounds.l);
    const int y = static_cast<int>(screen.bounds.t);
    const int w = static_cast<int>(screen.bounds.r) - x;
    // One pixel short so the shell does not treat it as a full-screen app.
    const int h = static_cast<int>(screen.bounds.b) - y - 1;
    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kClass, L"", WS_POPUP, x, y, w, h, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd_) return false;
    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(w);
    desc.Height = static_cast<UINT>(h);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (FAILED(g.factory->CreateSwapChainForComposition(g.d3d.Get(), &desc, nullptr, &swap_))) return false;

    if (FAILED(g.d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_))) return false;
    ComPtr<IDXGISurface> surface;
    if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&surface)))) return false;
    const auto props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    if (FAILED(dc_->CreateBitmapFromDxgiSurface(surface.Get(), &props, &target_))) return false;
    dc_->SetTarget(target_.Get());
    dc_->SetDpi(96.0f, 96.0f);

    if (FAILED(g.comp->CreateTargetForHwnd(hwnd_, TRUE, &compTarget_))) return false;
    if (FAILED(g.comp->CreateVisual(&visual_))) return false;
    visual_->SetContent(swap_.Get());
    compTarget_->SetRoot(visual_.Get());
    if (FAILED(g.comp->Commit())) return false;
    // Stays hidden until the first frame is drawn (App::present shows it), so no blank frame flashes.
    return true;
}

bool Overlay::render(const std::function<void(ID2D1DeviceContext*)>& draw) {
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc_->SetTransform(D2D1::Matrix3x2F::Translation(-screen_.bounds.l, -screen_.bounds.t));
    draw(dc_.Get());
    if (FAILED(dc_->EndDraw())) return false;
    return SUCCEEDED(swap_->Present(0, 0));
}

void Overlay::setVisible(bool visible) {
    if (visible == visible_) return;
    visible_ = visible;
    ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (visible) raise();
}

void Overlay::raise() {
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

}  // namespace snow
