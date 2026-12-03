#pragma once
#include <windows.h>

#include <functional>

#include "win/renderer.h"

namespace snow {

// Click-through transparent window covering one monitor.
class Overlay {
public:
    Overlay() = default;
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;
    ~Overlay();

    bool create(const Screen& screen, Graphics& graphics);
    // Draws in virtual screen coordinates. False means the device was lost.
    bool render(const std::function<void(ID2D1DeviceContext*)>& draw);
    void setVisible(bool visible);
    bool visible() const { return visible_; }
    void raise();
    const Rect& bounds() const { return screen_.bounds; }

private:
    HWND hwnd_ = nullptr;
    Screen screen_{};
    bool visible_ = false;
    ComPtr<IDXGISwapChain1> swap_;
    ComPtr<ID2D1DeviceContext> dc_;
    ComPtr<ID2D1Bitmap1> target_;
    ComPtr<IDCompositionTarget> compTarget_;
    ComPtr<IDCompositionVisual> visual_;
};

}  // namespace snow
