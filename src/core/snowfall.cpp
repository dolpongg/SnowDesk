#include "core/snowfall.h"

#include <algorithm>
#include <cmath>

namespace snow {
namespace {

constexpr float kMaxDt = 0.1f;
constexpr float kTopMargin = 20.0f;
constexpr float kGone = 1.0e9f;

float area(const Screen& s) { return (s.bounds.r - s.bounds.l) * (s.bounds.b - s.bounds.t); }

float perMegapixel(Amount a) {
    return a == Amount::Light ? 80.0f : a == Amount::Heavy ? 450.0f : 200.0f;
}

}  // namespace

Flake Snowfall::make(bool anywhere) {
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    float total = 0;
    for (const auto& s : screens_) total += area(s);
    float pick = unit(rng_) * total;
    const Screen* screen = &screens_.back();
    for (const auto& s : screens_) {
        pick -= area(s);
        if (pick <= 0) { screen = &s; break; }
    }
    const Rect& r = screen->bounds;
    const float depth = unit(rng_);
    Flake f{};
    f.size = 1.2f + depth * 2.8f;
    f.speed = 30.0f + depth * 60.0f;
    f.phase = unit(rng_) * 6.2831853f;
    f.pos.x = r.l + unit(rng_) * (r.r - r.l);
    f.pos.y = anywhere ? r.t + unit(rng_) * (r.b - r.t) : r.t - unit(rng_) * kTopMargin;
    f.prev = f.pos;
    return f;
}

bool Snowfall::alive(const Flake& f) const {
    for (const auto& s : screens_) {
        const Rect& r = s.bounds;
        if (f.pos.x >= r.l && f.pos.x < r.r && f.pos.y >= r.t - kTopMargin && f.pos.y < r.b) return true;
    }
    return false;
}

void Snowfall::respawn(size_t i) {
    if (i >= flakes_.size() || screens_.empty()) return;
    flakes_[i] = make(false);
    // While paused a landed flake is not replaced: park it off screen for step to drop.
    if (paused_) flakes_[i].pos.y = flakes_[i].prev.y = kGone;
}

void Snowfall::step(float dt, const std::vector<Screen>& screens) {
    screens_ = screens;
    if (screens_.empty()) {
        flakes_.clear();
        return;
    }
    float total = 0;
    for (const auto& s : screens_) total += area(s);
    const auto target = static_cast<size_t>(std::lround(total / 1e6f * perMegapixel(amount_)));
    if (flakes_.size() > target) flakes_.resize(target);
    if (paused_) {
        std::erase_if(flakes_, [&](const Flake& f) { return !alive(f); });
    } else {
        while (flakes_.size() < target) flakes_.push_back(make(true));
    }

    const float step = std::clamp(dt, 0.0f, kMaxDt);
    for (auto& f : flakes_) {
        if (!alive(f)) {
            f = make(false);
            continue;
        }
        f.prev = f.pos;
        f.phase += step * 1.5f;
        f.pos.x += std::sin(f.phase) * 14.0f * step;
        f.pos.y += f.speed * step;
    }
}

}  // namespace snow
