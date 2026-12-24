#include "core/windows_model.h"

#include <algorithm>

namespace snow {
namespace {

constexpr float kWindowDepth = 18.0f;
constexpr float kFloorDepth = 40.0f;
constexpr float kMinSeen = 4.0f;  // less than this on screen is not something a person sees
constexpr float kWidgetSize = 500.0f;
constexpr float kOnScreen = 16.0f;  // a thinner spill over a monitor edge does not occupy it

bool onSomeScreen(const Rect& w, const std::vector<Screen>& screens) {
    return std::any_of(screens.begin(), screens.end(), [&](const Screen& s) {
        return std::min(w.r, s.bounds.r) - std::max(w.l, s.bounds.l) >= kMinSeen &&
               std::min(w.b, s.bounds.b) - std::max(w.t, s.bounds.t) >= kMinSeen;
    });
}

void subtract(std::vector<Segment>& segments, float l, float r) {
    std::vector<Segment> out;
    for (const Segment& s : segments) {
        if (r <= s.l || l >= s.r) {
            out.push_back(s);
            continue;
        }
        if (s.l < l) out.push_back({s.l, l});
        if (s.r > r) out.push_back({r, s.r});
    }
    segments = std::move(out);
}

// A small always-on-top panel without a title bar: a clock, a countdown, a desktop pet.
bool isWidget(const WinInfo& w) {
    return w.topmost && !w.titleBar && !w.appWindow && w.rect.r - w.rect.l <= kWidgetSize &&
           w.rect.b - w.rect.t <= kWidgetSize;
}

// Windows showing above the desktop, widgets included.
std::vector<WinInfo> shownWindows(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    std::vector<WinInfo> out;
    for (const WinInfo& w : windows) {
        // "Show desktop" raises the desktop above windows without minimizing them.
        if (w.desktop) break;
        if (!w.visible || w.minimized || w.cloaked || w.toolWindow || w.own || w.taskbar) continue;
        if (!onSomeScreen(w.rect, screens)) continue;
        out.push_back(w);
    }
    return out;
}

}  // namespace

std::vector<WinInfo> appWindows(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    std::vector<WinInfo> out = shownWindows(windows, screens);
    std::erase_if(out, isWidget);
    return out;
}

std::vector<Rect> floatingRects(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    std::vector<Rect> out;
    for (const WinInfo& w : shownWindows(windows, screens)) {
        if (isWidget(w)) out.push_back(w.rect);
    }
    return out;
}

std::vector<bool> clearScreens(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    const std::vector<WinInfo> apps = appWindows(windows, screens);
    std::vector<bool> clear;
    for (const Screen& s : screens) {
        clear.push_back(std::none_of(apps.begin(), apps.end(), [&](const WinInfo& w) {
            return std::min(w.rect.r, s.bounds.r) - std::max(w.rect.l, s.bounds.l) >= kOnScreen &&
                   std::min(w.rect.b, s.bounds.b) - std::max(w.rect.t, s.bounds.t) >= kOnScreen;
        }));
    }
    return clear;
}

bool isPlayState(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    const std::vector<bool> clear = clearScreens(windows, screens);
    return std::find(clear.begin(), clear.end(), true) != clear.end();
}

std::vector<Rect> clipToScreens(const std::vector<Rect>& rects, const std::vector<Screen>& screens,
                                const std::vector<bool>& clear) {
    std::vector<Rect> out;
    for (size_t i = 0; i < screens.size() && i < clear.size(); ++i) {
        if (!clear[i]) continue;
        const Rect& b = screens[i].bounds;
        for (const Rect& r : rects) {
            const Rect part{std::max(r.l, b.l), std::max(r.t, b.t), std::min(r.r, b.r), std::min(r.b, b.b)};
            if (part.l < part.r && part.t < part.b) out.push_back(part);
        }
    }
    return out;
}

std::vector<Rect> coverRects(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens) {
    std::vector<Rect> covers;
    for (const WinInfo& w : appWindows(windows, screens)) covers.push_back(w.rect);
    return covers;
}

bool isCovered(Vec2 at, float radius, const std::vector<Rect>& covers) {
    return std::any_of(covers.begin(), covers.end(), [&](const Rect& r) {
        return at.x + radius > r.l && at.x - radius < r.r && at.y + radius > r.t && at.y - radius < r.b;
    });
}

std::vector<Rect> uncovered(const Rect& whole, const std::vector<Rect>& covers) {
    std::vector<Rect> left{whole};
    for (const Rect& c : covers) {
        std::vector<Rect> next;
        for (const Rect& p : left) {
            if (c.l >= p.r || c.r <= p.l || c.t >= p.b || c.b <= p.t) {
                next.push_back(p);
                continue;
            }
            const float top = std::max(p.t, c.t);
            const float bottom = std::min(p.b, c.b);
            if (c.t > p.t) next.push_back({p.l, p.t, p.r, c.t});
            if (c.l > p.l) next.push_back({p.l, top, c.l, bottom});
            if (c.r < p.r) next.push_back({c.r, top, p.r, bottom});
            if (c.b < p.b) next.push_back({p.l, c.b, p.r, p.b});
        }
        left = std::move(next);
    }
    return left;
}

bool isBehind(const Rect& thing, const std::vector<Rect>& covers) {
    return std::any_of(covers.begin(), covers.end(), [&](const Rect& r) {
        return std::min(r.r, thing.r) - std::max(r.l, thing.l) >= kOnScreen &&
               std::min(r.b, thing.b) - std::max(r.t, thing.t) >= kOnScreen;
    });
}

bool shouldHide(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens, uint64_t foreground) {
    for (const WinInfo& w : appWindows(windows, screens)) {
        if (w.id != foreground) continue;
        for (const Screen& s : screens) {
            const Rect& b = s.bounds;
            const bool covers = w.rect.l <= b.l && w.rect.t <= b.t && w.rect.r >= b.r && w.rect.b >= b.b;
            // Without a taskbar a maximized window also covers the whole screen.
            const bool noBar = s.work.l == b.l && s.work.t == b.t && s.work.r == b.r && s.work.b == b.b;
            if (covers && !(w.maximized && noBar)) return true;
        }
    }
    return false;
}

std::vector<Surface> buildSurfaces(const std::vector<WinInfo>& windows, const std::vector<Screen>& screens,
                                   bool onWindows) {
    const std::vector<WinInfo> apps = appWindows(windows, screens);
    std::vector<Surface> out;

    for (size_t i = 0; onWindows && i < apps.size(); ++i) {
        const WinInfo& w = apps[i];
        if (w.maximized) continue;
        const float y = w.rect.t;
        Surface s{w.id, w.rect.l, w.rect.r, y, kWindowDepth, {}};
        for (const Screen& screen : screens) {
            if (y <= screen.bounds.t || y >= screen.bounds.b) continue;
            const float l = std::max(w.rect.l, screen.bounds.l);
            const float r = std::min(w.rect.r, screen.bounds.r);
            if (l < r) s.visible.push_back({l, r});
        }
        std::sort(s.visible.begin(), s.visible.end(),
                  [](const Segment& a, const Segment& b) { return a.l < b.l; });
        for (size_t above = 0; above < i; ++above) {
            const Rect& a = apps[above].rect;
            if (a.t <= y && y < a.b) subtract(s.visible, a.l, a.r);
        }
        out.push_back(std::move(s));
    }

    for (size_t i = 0; i < screens.size(); ++i) {
        const Screen& screen = screens[i];
        const Rect& b = screen.bounds;
        const float y = screen.work.b < b.b ? screen.work.b : b.b;
        Surface floor{kFloorBit | i, b.l, b.r, y, kFloorDepth, {{b.l, b.r}}};
        for (const WinInfo& w : apps) {
            // Keep snow off the bottom of maximized windows.
            if (w.maximized && w.rect.t < y && w.rect.b > y - kFloorDepth) {
                subtract(floor.visible, w.rect.l, w.rect.r);
            }
        }
        out.push_back(std::move(floor));
    }
    return out;
}

}  // namespace snow
