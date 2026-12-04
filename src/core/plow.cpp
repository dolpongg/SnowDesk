#include "core/plow.h"

#include <algorithm>
#include <cmath>

#include "core/windows_model.h"

namespace snow {
namespace {

constexpr float kSpeed = 300.0f;
constexpr float kHalfLength = 60.0f;
constexpr float kBladeReach = 30.0f;
constexpr float kTruckHalf = 46.0f;
constexpr float kTruckHeight = 56.0f;
constexpr float kButtonWidth = 68.0f;
constexpr float kButtonHeight = 44.0f;
constexpr float kButtonMargin = 12.0f;
constexpr float kButtonRaise = 48.0f;  // clear of the deepest floor snow
constexpr float kIconGap = 8.0f;

}  // namespace

void Plow::start(const Surface& floor) {
    active_ = true;
    floor_ = floor.id;
    pos_ = {floor.left - kHalfLength, floor.y};
    left_ = floor.left;
    right_ = floor.right;
}

void Plow::step(float dt, PileField& piles) {
    if (!active_) return;
    for (const Surface& s : piles.surfaces()) {
        if (s.id != floor_) continue;
        pos_.x += kSpeed * std::clamp(dt, 0.0f, 0.1f);
        pos_.y = s.y;
        left_ = s.left;
        right_ = s.right;
        piles.clearRange(floor_, s.left, pos_.x + kBladeReach);
        if (pos_.x - kHalfLength > s.right) active_ = false;
        return;
    }
    active_ = false;
}

bool Plow::touches(Vec2 centre, float radius) const {
    // Things beyond the floor's ends belong to the neighbouring monitor.
    return active_ && centre.x >= left_ && centre.x < right_ && std::fabs(centre.x - pos_.x) < kTruckHalf + radius &&
           centre.y + radius > pos_.y - kTruckHeight && centre.y - radius < pos_.y;
}

bool plowOn(const std::vector<Plow>& plows, uint64_t floor) {
    return std::any_of(plows.begin(), plows.end(), [&](const Plow& p) { return p.active() && p.floor() == floor; });
}

std::vector<Plow> startPlows(const std::vector<Surface>& surfaces) {
    std::vector<Plow> plows;
    for (const Surface& s : surfaces) {
        if (!(s.id & kFloorBit)) continue;
        plows.emplace_back();
        plows.back().start(s);
    }
    return plows;
}

void sendPlows(std::vector<Plow>& running, const std::vector<Surface>& surfaces) {
    for (Plow& plow : startPlows(surfaces)) {
        const bool busy = std::any_of(running.begin(), running.end(),
                                      [&](const Plow& other) { return other.floor() == plow.floor(); });
        if (!busy) running.push_back(plow);
    }
}

std::optional<Rect> plowButtonRect(const Screen& screen, const std::vector<Rect>& icons) {
    const float bottom = std::min(screen.work.b, screen.bounds.b) - kButtonRaise;
    Rect at{screen.work.l + kButtonMargin, bottom - kButtonHeight, 0, bottom};
    while (at.l + kButtonWidth <= screen.work.r) {
        at.r = at.l + kButtonWidth;
        const auto hit = std::find_if(icons.begin(), icons.end(), [&](const Rect& icon) {
            return icon.l < at.r && icon.r > at.l && icon.t < at.b && icon.b > at.t;
        });
        if (hit == icons.end()) return at;
        at.l = hit->r + kIconGap;
    }
    return std::nullopt;
}

}  // namespace snow
