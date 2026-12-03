#pragma once
#include <windows.h>

#include <functional>
#include <vector>

#include "core/types.h"

namespace snow {

enum class Pointer { Press, DoubleClick, Drag, Release, Cancel };

// An almost invisible window shaped to the snow things, so only clicks on them are taken.
class InputSurface {
public:
    ~InputSurface();
    bool create(std::function<void(Vec2, Pointer)> onPointer);
    // Shows the surface over hit minus icons while play is on; hides it otherwise.
    // A changed shape is applied at most a few times a second, unless urgent (freeing busy monitors).
    void update(bool play, const std::vector<Rect>& hit, const std::vector<Rect>& icons, bool urgent = false);

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(UINT message, WPARAM wp, LPARAM lp);

    HWND hwnd_ = nullptr;
    std::function<void(Vec2, Pointer)> onPointer_;
    std::vector<RECT> hit_, icons_;  // what the current shape was built from
    bool shown_ = false;
    ULONGLONG lastShape_ = 0;
};

}  // namespace snow
