#include "core/snowman.h"

#include <algorithm>
#include <cmath>

#include "core/play.h"

namespace snow {
namespace {

constexpr float kMinBody = 30.0f;
constexpr float kMaxHeadRatio = 0.8f;
constexpr float kMaxOffset = 0.5f;
constexpr float kTouchSlack = 8.0f;
constexpr float kPartSeconds = 0.4f;
constexpr float kPoseSeconds = 4.0f;
constexpr size_t kMaxSnowmen = 10;
constexpr float kMadeBody = 40.0f;
constexpr float kMadeHead = 28.0f;
constexpr float kHeadSink = 0.65f;  // how far the head sits above the body, in head radii
constexpr float kDragStart = 6.0f;  // smaller pointer moves are just a click
constexpr float kGravity = 1400.0f;
constexpr float kBreakShare = 0.45f;  // of the screen height above the floor
constexpr float kTopReach = 2.22f;    // height above the body, hat included, in head radii
constexpr float kMaxPiece = 16.0f;

// The screen holding x and y, or the closest one.
const Screen* screenFor(const std::vector<Screen>& screens, Vec2 p) {
    const Screen* best = nullptr;
    float bestDistance = 0;
    for (const Screen& s : screens) {
        const float dx = p.x - std::clamp(p.x, s.bounds.l, s.bounds.r);
        const float dy = p.y - std::clamp(p.y, s.bounds.t, s.bounds.b);
        const float distance = dx * dx + dy * dy;
        if (!best || distance < bestDistance) {
            best = &s;
            bestDistance = distance;
        }
    }
    return best;
}

float floorOf(const Screen& s) { return std::min(s.work.b, s.bounds.b); }

// Keeps the whole body between the sides of the screen.
float insideX(const Screen& s, const Snowman& m) {
    const float l = s.bounds.l + m.bodyR;
    return std::clamp(m.base.x, l, std::max(l, s.bounds.r - m.bodyR));
}

Vec2 bodyCentre(const Snowman& m) { return {m.base.x, m.base.y - m.bodyR}; }

Vec2 headCentre(const Snowman& m) { return {m.base.x, m.base.y - m.bodyR * 2 - m.headR * kHeadSink}; }

void scatter(Vec2 centre, float radius, std::vector<Clump>& debris) {
    const int pieces = std::max(14, static_cast<int>(radius / 5));
    for (int i = 0; i < pieces; ++i) {
        const float angle = static_cast<float>(i) * 6.2832f / static_cast<float>(pieces);
        const float out = i % 2 ? 0.8f : 0.4f;
        debris.push_back({{centre.x + std::cos(angle) * radius * out, centre.y + std::sin(angle) * radius * out},
                          std::clamp(radius * 0.2f, 3.0f, kMaxPiece)});
    }
}

}  // namespace

int Snowmen::hit(Vec2 at, float reach) const {
    for (int i = static_cast<int>(all_.size()) - 1; i >= 0; --i) {
        const Snowman& m = all_[static_cast<size_t>(i)];
        const Vec2 body = bodyCentre(m);
        const Vec2 head = headCentre(m);
        if (std::hypot(at.x - body.x, at.y - body.y) <= m.bodyR + reach ||
            std::hypot(at.x - head.x, at.y - head.y) <= m.headR + reach) return i;
    }
    return -1;
}

Snowman* Snowmen::held() {
    for (Snowman& m : all_) {
        if (m.held) return &m;
    }
    return nullptr;
}

bool Snowmen::grab(Vec2 at) {
    const int i = hit(at, 0);
    if (i < 0) return false;
    Snowman& m = all_[static_cast<size_t>(i)];
    m.held = true;
    m.falling = false;
    m.speed = 0;
    grip_ = at;
    offset_ = {m.base.x - at.x, m.base.y - at.y};
    dragged_ = false;
    return true;
}

void Snowmen::carry(Vec2 at, const std::vector<Screen>& screens) {
    Snowman* m = held();
    if (!m) return;
    if (!dragged_ && std::hypot(at.x - grip_.x, at.y - grip_.y) <= kDragStart) return;
    dragged_ = true;
    m->base = {at.x + offset_.x, at.y + offset_.y};
    if (const Screen* s = screenFor(screens, at)) m->base.y = std::min(m->base.y, floorOf(*s));
}

void Snowmen::release(const std::vector<Screen>& screens) {
    Snowman* m = held();
    if (!m) return;
    m->held = false;
    const Screen* s = screenFor(screens, m->base);
    if (!s || !dragged_) return;
    m->base.x = insideX(*s, *m);
    m->dropHeight = std::max(0.0f, floorOf(*s) - m->base.y);
    m->falling = m->dropHeight > 0;
    m->speed = 0;
}

void Snowmen::putDown(const std::vector<Screen>& screens) {
    Snowman* m = held();
    if (!m) return;
    m->held = false;
    if (const Screen* s = screenFor(screens, m->base)) {
        m->base = {insideX(*s, *m), floorOf(*s)};
    }
}

void Snowmen::fall(float dt, const std::vector<Screen>& screens, std::vector<Clump>& debris) {
    std::erase_if(all_, [&](Snowman& m) {
        if (!m.falling) return false;
        const Screen* s = screenFor(screens, m.base);
        if (!s) return false;
        m.speed += kGravity * dt;
        m.base.y += m.speed * dt;
        if (m.base.y < floorOf(*s)) return false;
        m.base.y = floorOf(*s);
        m.falling = false;
        if (m.dropHeight <= (floorOf(*s) - s->bounds.t) * kBreakShare) return false;
        scatter(bodyCentre(m), m.bodyR, debris);
        scatter(headCentre(m), m.headR, debris);
        return true;
    });
}

bool Snowmen::moving() const {
    return std::any_of(all_.begin(), all_.end(), [](const Snowman& m) { return m.held || m.falling; });
}

bool Snowmen::knockDown(Vec2 at, float reach, std::vector<Clump>& debris) {
    const int i = hit(at, reach);
    if (i < 0) return false;
    const Snowman& m = all_[static_cast<size_t>(i)];
    scatter(bodyCentre(m), m.bodyR, debris);
    scatter(headCentre(m), m.headR, debris);
    all_.erase(all_.begin() + i);
    return true;
}

Rect snowmanRect(const Snowman& m) {
    return {m.base.x - m.bodyR, m.base.y - m.bodyR * 2 - m.headR * kTopReach, m.base.x + m.bodyR, m.base.y};
}

int Snowman::parts() const { return std::min(4, static_cast<int>(age / kPartSeconds)); }

void Snowmen::add(int kind, Vec2 base, float bodyR, float headR) {
    if (all_.size() >= kMaxSnowmen) all_.erase(all_.begin());
    all_.push_back({nextId_++, kind, base, bodyR, headR, 0.0f, Pose::Breathe});
}

bool Snowmen::tryStack(const Ball& top, const Ball& bottom, float room) {
    const bool sizes = bottom.radius >= kMinBody && top.radius <= bottom.radius * kMaxHeadRatio;
    const bool centred = std::fabs(top.pos.x - bottom.pos.x) <= bottom.radius * kMaxOffset;
    const bool resting = top.pos.y < bottom.pos.y &&
                         top.pos.y + top.radius >= bottom.pos.y - bottom.radius - kTouchSlack;
    if (!sizes || !centred || !resting) return false;
    // Shrink one that would stick out of the top of the screen.
    const float fit = std::min(1.0f, room / (bottom.radius * 2 + top.radius * kTopReach));
    add(nextKind_, {bottom.pos.x, bottom.pos.y + bottom.radius}, bottom.radius * fit, top.radius * fit);
    nextKind_ = (nextKind_ + 1) % kSnowmanKinds;
    return true;
}

void Snowmen::make(int kind, const Screen& screen) {
    // Golden-ratio spacing keeps new snowmen apart from earlier ones.
    const float spot = std::fmod(0.5f + static_cast<float>(nextId_ - 1) * 0.618f, 1.0f);
    const float room = std::max(0.0f, screen.bounds.r - screen.bounds.l - kMadeBody * 2);
    add(kind, {screen.bounds.l + kMadeBody + room * spot, std::min(screen.work.b, screen.bounds.b)}, kMadeBody,
        kMadeHead);
}

void Snowmen::step(float dt) {
    for (Snowman& m : all_) {
        m.age += std::clamp(dt, 0.0f, 0.1f);
        if (m.age < kPoseSeconds) {
            m.pose = Pose::Breathe;
        } else {
            m.pose = static_cast<Pose>((static_cast<int>(m.age / kPoseSeconds) + m.id) % 3);
        }
    }
}

void Snowmen::keepInside(const std::vector<Screen>& screens) {
    for (Snowman& m : all_) {
        const Screen* s = screenFor(screens, m.base);
        if (!s) continue;
        m.base = {insideX(*s, m), floorOf(*s)};
        m.held = m.falling = false;
    }
}

}  // namespace snow
