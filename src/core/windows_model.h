#pragma once
#include <vector>

#include "core/types.h"

namespace snow {

// Window lists are always in z-order, topmost first.
struct WinInfo {
    uint64_t id;
    Rect rect;
    bool visible, minimized, maximized, cloaked, toolWindow, own, taskbar, desktop;
    bool topmost = false, titleBar = false, appWindow = false;  // appWindow: forced onto the taskbar
};

constexpr uint64_t kFloorBit = 0x8000000000000000ull;

// The windows a person can actually see: real app windows overlapping some screen.
std::vector<WinInfo> appWindows(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens);
// For each screen, whether no app window is on it, so the snow there can be played with.
std::vector<bool> clearScreens(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens);
// Whether any screen is clear.
bool isPlayState(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens);
// The parts of the rectangles that lie on clear screens.
std::vector<Rect> clipToScreens(const std::vector<Rect>& rects, const std::vector<Screen>& screens,
                                const std::vector<bool>& clear);
bool shouldHide(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens, uint64_t foreground);
std::vector<Surface> buildSurfaces(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens,
                                   bool onWindows);

// Areas of the screen taken by windows; falling snow is not shown over them.
std::vector<Rect> coverRects(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens);
// Areas of desktop widgets: they do not stop snow play, but keep their own clicks.
std::vector<Rect> floatingRects(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens);
// Whether a round bit of snow would overlap any of those areas.
bool isCovered(Vec2 at, float radius, const std::vector<Rect>& covers);
// What is left of a rectangle outside those areas, in pieces that do not overlap.
std::vector<Rect> uncovered(const Rect& whole, const std::vector<Rect>& covers);
// Whether a snowball or snowman there is behind a window, so it is not shown.
// A thin overlap, like a maximized window spilling onto the next monitor, does not count.
bool isBehind(const Rect& thing, const std::vector<Rect>& covers);

}  // namespace snow
