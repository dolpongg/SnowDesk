#include "core/snowfall.h"

#include <algorithm>
#include <cmath>

namespace snow {
namespace {

constexpr float kMaxDt = 0.1f;
constexpr float kTopMargin = 20.0f;
constexpr float kGone = 1.0e9f;
constexpr float kTwoPi = 6.2831853f;

constexpr float kPetalDensity = 0.2f;    // of the snow density
constexpr float kLeafDensity = 0.15f;
constexpr float kRainDensity = 0.5f;    // at full shower intensity
constexpr float kFeaturedShare = 0.6f;
constexpr float kFeaturedEvery = 45.0f;  // seconds a petal kind stays the star
constexpr float kRampSeconds = 3.0f;     // a shower fades in and out over this long

float area(const Screen& s) { return (s.bounds.r - s.bounds.l) * (s.bounds.b - s.bounds.t); }

float perMegapixel(Amount a) {
    return a == Amount::Light ? 80.0f : a == Amount::Heavy ? 450.0f : 200.0f;
}

struct Motion { float sway, rate, drift; };  // sideways swing (px/s), its speed, steady push (px/s)

Motion motionOf(Kind k) {
    switch (k) {
        case Kind::Snow: return {14.0f, 1.5f, 0.0f};
        case Kind::Ginkgo: return {40.0f, 1.2f, 0.0f};
        case Kind::Rain: return {0.0f, 0.0f, 30.0f};
        default: return {30.0f, 1.0f, 0.0f};
    }
}

}  // namespace

void Snowfall::setSeason(Season s) {
    if (s == Season::Summer && season_ != Season::Summer) {
        std::uniform_real_distribution<float> unit(0.0f, 1.0f);
        shower_ = true;
        phaseLeft_ = 25.0f + unit(rng_) * 25.0f;
    }
    season_ = s;
}

void Snowfall::reseed(unsigned seed) {
    rng_.seed(seed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    shower_ = false;
    intensity_ = 0.0f;
    phaseLeft_ = 15.0f + unit(rng_) * 105.0f;  // the first calm spell never ends at the same moment
    featured_ = static_cast<Kind>(static_cast<int>(Kind::Plum) + std::min(3, static_cast<int>(unit(rng_) * 4)));
    featuredLeft_ = kFeaturedEvery;
}

Kind Snowfall::pickKind() {
    switch (season_) {
        case Season::Summer: return Kind::Rain;
        case Season::Autumn: return Kind::Ginkgo;
        case Season::Winter: return Kind::Snow;
        case Season::Spring: break;
    }
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    if (unit(rng_) < kFeaturedShare) return featured_;
    const int others[3] = {0, 1, 2};
    int pick = std::min(2, static_cast<int>(unit(rng_) * 3));
    int index = others[pick];
    if (index >= static_cast<int>(featured_) - static_cast<int>(Kind::Plum)) ++index;  // skip the featured kind
    return static_cast<Kind>(static_cast<int>(Kind::Plum) + index);
}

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
    f.kind = pickKind();
    switch (f.kind) {
        case Kind::Snow:
            f.size = 1.2f + depth * 2.8f;
            f.speed = 30.0f + depth * 60.0f;
            break;
        case Kind::Ginkgo:
            f.size = 5.5f + depth * 2.5f;
            f.speed = 25.0f + depth * 30.0f;
            f.turn = (unit(rng_) * 2.0f - 1.0f) * 2.5f;
            break;
        case Kind::Rain:
            f.size = 10.0f + depth * 8.0f;
            f.speed = 300.0f + depth * 120.0f;
            break;
        default:  // petals
            f.size = 3.0f + depth * 1.6f;
            f.speed = 25.0f + depth * 35.0f;
            f.turn = (unit(rng_) * 2.0f - 1.0f) * 1.5f;
            break;
    }
    if (f.kind != Kind::Snow) f.spin = unit(rng_) * kTwoPi;
    f.phase = unit(rng_) * kTwoPi;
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

size_t Snowfall::targetCount(float megapixels) const {
    const float perMp = perMegapixel(amount_);
    float density = perMp;
    switch (season_) {
        case Season::Winter: break;
        case Season::Spring: density = perMp * kPetalDensity; break;
        case Season::Autumn: density = perMp * kLeafDensity; break;
        case Season::Summer: density = perMp * kRainDensity * intensity_; break;
    }
    return static_cast<size_t>(std::lround(megapixels * density));
}

void Snowfall::stepWeather(float dt) {
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    featuredLeft_ -= dt;
    if (featuredLeft_ <= 0) {
        featured_ = static_cast<Kind>(static_cast<int>(Kind::Plum) + std::min(3, static_cast<int>(unit(rng_) * 4)));
        featuredLeft_ = kFeaturedEvery;
    }
    phaseLeft_ -= dt;
    if (phaseLeft_ <= 0) {
        shower_ = !shower_;
        phaseLeft_ = shower_ ? 25.0f + unit(rng_) * 25.0f : 40.0f + unit(rng_) * 80.0f;
    }
    const float goal = shower_ ? 1.0f : 0.0f;
    const float ease = dt / kRampSeconds;
    intensity_ = intensity_ < goal ? std::min(goal, intensity_ + ease) : std::max(goal, intensity_ - ease);
}

void Snowfall::respawn(size_t i) {
    if (i >= flakes_.size() || screens_.empty()) return;
    flakes_[i] = make(false);
    // While paused, or when there are more than wanted, a landed flake is not replaced:
    // park it off screen for step to drop.
    if (paused_ || flakes_.size() > target_) flakes_[i].pos.y = flakes_[i].prev.y = kGone;
}

void Snowfall::step(float dt, const std::vector<Screen>& screens) {
    screens_ = screens;
    if (screens_.empty()) {
        flakes_.clear();
        target_ = 0;
        return;
    }
    float total = 0;
    for (const auto& s : screens_) total += area(s);
    const float step = std::clamp(dt, 0.0f, kMaxDt);
    stepWeather(std::clamp(dt, 0.0f, 2.0f));  // weather keeps real time even when frames are slow  // weather keeps real time even when frames are slow
    target_ = targetCount(total / 1e6f);

    for (auto& f : flakes_) {
        const Motion m = motionOf(f.kind);
        f.prev = f.pos;
        f.phase += step * m.rate;
        f.pos.x += (std::sin(f.phase) * m.sway + m.drift) * step;
        f.pos.y += f.speed * step;
        f.spin += f.turn * step;
    }

    // Flakes that left the screen are replaced, unless there are already more than wanted
    // (or snowfall is paused); then they are simply dropped so the count eases to the target.
    size_t surplus = flakes_.size() > target_ ? flakes_.size() - target_ : 0;
    size_t kept = 0;
    for (size_t i = 0; i < flakes_.size(); ++i) {
        Flake f = flakes_[i];
        if (!alive(f)) {
            if (surplus > 0) { --surplus; continue; }
            if (paused_) continue;
            f = make(false);
        }
        flakes_[kept++] = f;
    }
    flakes_.resize(kept);
    if (!paused_) {
        while (flakes_.size() < target_) flakes_.push_back(make(true));
    }
}

}  // namespace snow
