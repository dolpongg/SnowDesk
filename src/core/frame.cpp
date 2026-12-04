#include "core/frame.h"

#include <algorithm>
#include <cmath>

#include "core/windows_model.h"

namespace snow {
namespace {

constexpr float kMinGap = 4.0f;   // thinner strips of desktop are not worth drawing for
constexpr float kMinDepth = 0.3f;  // the renderer skips shallower snow
constexpr unsigned kReshapeMs = 1000;

bool overlap(const Rect& a, const Rect& b) { return a.l < b.r && a.r > b.l && a.t < b.b && a.b > b.t; }

// Whether the windows leave any of the area bare.
bool anyBare(const Rect& area, const std::vector<Rect>& covers) {
    std::vector<Rect> bare{area};
    for (const Rect& c : covers) {
        std::vector<Rect> rest;
        for (const Rect& r : bare) {
            if (!overlap(r, c)) {
                rest.push_back(r);
                continue;
            }
            if (c.t > r.t) rest.push_back({r.l, r.t, r.r, c.t});
            if (c.b < r.b) rest.push_back({r.l, c.b, r.r, r.b});
            const float top = std::max(r.t, c.t);
            const float bottom = std::min(r.b, c.b);
            if (c.l > r.l) rest.push_back({r.l, top, c.l, bottom});
            if (c.r < r.r) rest.push_back({c.r, top, r.r, bottom});
        }
        bare = std::move(rest);
    }
    return std::any_of(bare.begin(), bare.end(),
                       [](const Rect& r) { return r.r - r.l >= kMinGap && r.b - r.t >= kMinGap; });
}

bool snowShows(const Screen& screen, const PileField& piles) {
    const Rect& b = screen.bounds;
    for (const Surface& s : piles.surfaces()) {
        if (s.y <= b.t || s.y > b.b) continue;
        const std::vector<float>& columns = piles.columns(s.id);
        for (const Segment& g : s.visible) {
            if (g.l >= b.r || g.r <= b.l) continue;
            for (size_t i = 0; i < columns.size(); ++i) {
                const float x = s.left + (static_cast<float>(i) + 0.5f) * kColumnWidth;
                if (x >= g.l && x < g.r && x >= b.l && x < b.r && columns[i] >= kMinDepth) return true;
            }
        }
    }
    return false;
}

}  // namespace

std::vector<Rect> hiddenFloorStrips(const PileField& piles, const std::vector<Screen>& screens) {
    std::vector<Rect> strips;
    for (const Surface& s : piles.surfaces()) {
        if (!(s.id & kFloorBit)) continue;
        const size_t index = static_cast<size_t>(s.id & ~kFloorBit);
        if (index >= screens.size()) continue;
        const float bottom = screens[index].bounds.b;
        if (s.y >= bottom) continue;
        // Walk along the floor, closing every stretch that no segment of it shows.
        std::vector<Segment> shown = s.visible;
        std::sort(shown.begin(), shown.end(), [](const Segment& a, const Segment& b) { return a.l < b.l; });
        float at = s.left;
        for (const Segment& g : shown) {
            if (g.l > at) strips.push_back({at, s.y, g.l, bottom});
            at = std::max(at, g.r);
        }
        if (at < s.right) strips.push_back({at, s.y, s.right, bottom});
    }
    return strips;
}

Rect snapOut(const Rect& r, float grid) {
    return {std::floor(r.l / grid) * grid, std::floor(r.t / grid) * grid, std::ceil(r.r / grid) * grid,
            std::ceil(r.b / grid) * grid};
}

bool inputReshapeDue(unsigned sinceLastMs) { return sinceLastMs >= kReshapeMs; }

unsigned iconQueryDelayMs(unsigned lastQueryMs) {
    // A busy shell would stall the animation, so ask it much less often.
    return lastQueryMs > 100 ? 10000 : 1000;
}

bool screenNeedsDrawing(const Screen& screen, const std::vector<Rect>& covers, const PileField& piles,
                        const std::vector<Rect>& things, bool somethingFalls) {
    const bool occupied = std::any_of(things.begin(), things.end(),
                                      [&](const Rect& t) { return overlap(t, screen.bounds); });
    return occupied || (somethingFalls && anyBare(screen.work, covers)) || snowShows(screen, piles);
}

int frameRate(const FrameState& state) {
    if (state.resting) return 5;
    // Three or more monitors cost half as much again, so each frame gets rarer.
    const bool many = state.screens >= 3;
    if (state.onBattery) return 20;
    // Slowly falling snow looks fine at a lower rate; thrown balls and plows do not.
    if (state.fastMotion) return many ? 40 : 60;
    // 30 and 20 divide a 60 Hz screen evenly; 25 shows every frame for 2 or 3 refreshes in turn (judder).
    return many ? 20 : 30;
}

}  // namespace snow
