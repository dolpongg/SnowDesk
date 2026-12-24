#include "core/santa.h"

#include <algorithm>
#include <cmath>

namespace snow {
namespace {

constexpr float kSpeed = 170.0f;
constexpr float kEvery = 60.0f;       // seconds from one setting off to the next
constexpr float kRest = 10.0f;        // at least this long out of sight, however wide the screens are
constexpr float kGiftEvery = 3.5f;
constexpr float kGiftFall = 95.0f;    // they have parachutes
constexpr float kGiftStays = 5.0f;
constexpr float kGiftFades = 0.6f;
constexpr float kHalfWidth = 90.0f;
constexpr float kHeight = 0.24f;      // how far down the screen he flies

}  // namespace

bool isSantaDay(int month, int day) { return month == 12 && (day == 24 || day == 25); }

float Gift::scale() const { return std::clamp((kGiftStays + kGiftFades - landed) / kGiftFades, 0.0f, 1.0f); }

Vec2 Santa::pos() const { return {path_.at.x, path_.at.y + std::sin(path_.time * 2.2f) * 12.0f}; }

void Santa::step(float dt, const std::vector<Screen>& screens, bool due) {
    if (screens.empty()) return;
    const float h = std::clamp(dt, 0.0f, 0.1f);
    if (path_.flying) {
        path_.step(h, screens, kSpeed, kHeight, kHalfWidth);
        if (!path_.flying) wait_ = std::max(kRest, kEvery - path_.time);
        if (path_.below(screens)) nextGift_ -= h;
        if (path_.flying && nextGift_ <= 0) {
            nextGift_ = kGiftEvery;
            gifts_.push_back({{path_.at.x - path_.facing * 30.0f, path_.at.y + 20.0f}, dropped_++});
        }
    } else if (due) {
        // Frames are far apart while everything is covered, so the wait counts the real time.
        wait_ -= std::clamp(dt, 0.0f, 1.0f);
        if (wait_ <= 0) {
            path_.start(screens, kHeight, kHalfWidth);
            nextGift_ = 1.5f;
        }
    }
    for (Gift& g : gifts_) {
        if (g.landed >= 0) {
            g.landed += h;
            continue;
        }
        g.pos.y += kGiftFall * h;
        // Onto the floor of the monitor it is over; one that is over none is dropped below.
        const auto s = std::find_if(screens.begin(), screens.end(), [&](const Screen& on) {
            return g.pos.x >= on.bounds.l && g.pos.x < on.bounds.r && g.pos.y >= on.bounds.t && g.pos.y < on.bounds.b;
        });
        if (s == screens.end()) {
            g.landed = kGiftStays + kGiftFades;
        } else if (const float floor = std::min(s->work.b, s->bounds.b); g.pos.y >= floor - 1.0f) {
            g.pos.y = floor - 1.0f;
            g.landed = 0;
        }
    }
    std::erase_if(gifts_, [](const Gift& g) { return g.landed >= 0 && g.scale() <= 0; });
}

Rect santaRect(Vec2 at) { return {at.x - kHalfWidth, at.y - 100.0f, at.x + kHalfWidth, at.y + 45.0f}; }

Rect giftRect(const Gift& g) { return {g.pos.x - 20.0f, g.pos.y - 66.0f, g.pos.x + 20.0f, g.pos.y}; }

}  // namespace snow
