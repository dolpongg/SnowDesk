#include "core/new_year.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace snow {
namespace {

constexpr float kCraneSpeed = 55.0f;
constexpr float kCraneHeight = 0.2f;
constexpr float kCraneMargin = 270.0f;  // the last of them is this far behind
constexpr float kCraneWait = 45.0f;
constexpr Crane kFlock[] = {{{0, 0}, 1.0f, 0}, {{-105, 46}, 0.85f, 0}, {{-170, -30}, 0.75f, 0}};
constexpr float kMoneyPerMegapixel = 4.0f;  // against 200 flakes
constexpr float kMoneyRoom = 15.0f;

float area(const Screen& s) { return (s.bounds.r - s.bounds.l) * (s.bounds.b - s.bounds.t); }

}  // namespace

bool isNewYearDay(int month, int day) { return month == 1 && day >= 1 && day <= 8; }

void Cranes::step(float dt, const std::vector<Screen>& screens, bool due) {
    if (path_.flying) {
        path_.step(std::clamp(dt, 0.0f, 0.1f), screens, kCraneSpeed, kCraneHeight, kCraneMargin);
        if (!path_.flying) wait_ = kCraneWait;
    } else if (due) {
        wait_ -= std::clamp(dt, 0.0f, 1.0f);
        if (wait_ <= 0) path_.start(screens, kCraneHeight, kCraneMargin);
    }
}

std::vector<Crane> Cranes::all() const {
    std::vector<Crane> out;
    if (!path_.flying) return out;
    for (size_t i = 0; i < std::size(kFlock); ++i) {
        const float own = path_.time + static_cast<float>(i) * 1.7f;
        Crane c = kFlock[i];
        c.pos = {path_.at.x + path_.facing * c.pos.x, path_.at.y + c.pos.y + std::sin(own * 0.6f) * 12.0f};
        // A few slow beats, then a glide with the wings held out.
        const float beat = std::clamp(std::sin(own * 0.5f) * 2.0f + 1.0f, 0.0f, 1.0f);
        c.wing = 0.35f + (std::sin(own * 3.2f) * 0.75f - 0.1f) * beat;
        out.push_back(c);
    }
    return out;
}

Rect craneRect(const Crane& c) {
    return {c.pos.x - 70 * c.size, c.pos.y - 88 * c.size, c.pos.x + 70 * c.size, c.pos.y + 72 * c.size};
}

void MoneyFall::step(float dt, const std::vector<Screen>& screens, bool due) {
    if (screens.empty()) {
        all_.clear();
        return;
    }
    const float h = std::clamp(dt, 0.0f, 0.1f);
    for (Money& m : all_) {
        m.phase += h * 2.0f;
        m.pos.x += std::sin(m.phase) * (m.coin ? 8.0f : 34.0f) * h;
        m.pos.y += m.speed * h;
    }
    std::erase_if(all_, [&](const Money& m) {
        return std::none_of(screens.begin(), screens.end(), [&](const Screen& s) {
            // Up to a screen's height above it they are still on their way in.
            const float height = s.bounds.b - s.bounds.t;
            return m.pos.x >= s.bounds.l && m.pos.x < s.bounds.r && m.pos.y >= s.bounds.t - height &&
                   m.pos.y < std::min(s.work.b, s.bounds.b);
        });
    });
    if (!due) return;
    float total = 0;
    for (const Screen& s : screens) total += area(s);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    while (all_.size() < static_cast<size_t>(std::lround(total / 1e6f * kMoneyPerMegapixel))) {
        float pick = unit(rng_) * total;
        const Screen* on = &screens.back();
        for (const Screen& s : screens) {
            pick -= area(s);
            if (pick <= 0) {
                on = &s;
                break;
            }
        }
        const Rect& r = on->bounds;
        // From well above, so they come one at a time rather than in a row.
        all_.push_back({{r.l + unit(rng_) * (r.r - r.l - 1.0f), r.t - kMoneyRoom - unit(rng_) * (r.b - r.t) * 0.9f},
                        0, unit(rng_) * 6.2831853f, unit(rng_) < 0.4f});
        all_.back().speed = all_.back().coin ? 85.0f + unit(rng_) * 25.0f : 45.0f + unit(rng_) * 25.0f;
    }
}

}  // namespace snow
