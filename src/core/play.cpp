#include "core/play.h"

#include <algorithm>
#include <cmath>

namespace snow {
namespace {

constexpr float kScoopRadius = 12.0f;
constexpr float kMaxShare = 0.35f;  // radius over monitor height: a ball grows to 70% across
constexpr float kGrowth = 0.025f; // radius gained per pixel rolled
constexpr float kThrowSpeed = 600.0f;
constexpr float kShatterSpeed = 1400.0f;
constexpr float kMaxSpeed = 4000.0f;
constexpr float kBounce = 0.6f;
constexpr float kRestSpeed = 60.0f;
constexpr float kStillSpeed = 5.0f;  // friction never quite reaches zero
constexpr float kGravity = 1400.0f;
constexpr float kFriction = 3.0f;
constexpr float kStep = 1.0f / 120.0f;
constexpr double kTrailSeconds = 0.1;
constexpr size_t kMaxBalls = 30;
constexpr float kPlaceSpeed = 300.0f;  // faster balls fly past instead of stacking
constexpr float kHitSpeed = 300.0f;    // thrown balls this fast knock snowmen down
constexpr float kMaxPiece = 16.0f;

float floorOf(const Screen& s) { return std::min(s.work.b, s.bounds.b); }

const Screen* screenAt(const std::vector<Screen>& screens, Vec2 p) {
    for (const Screen& s : screens) {
        if (p.x >= s.bounds.l && p.x < s.bounds.r && p.y >= s.bounds.t && p.y < s.bounds.b) return &s;
    }
    return nullptr;
}

const Screen* nearestScreen(const std::vector<Screen>& screens, Vec2 p) {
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

// Clears the floor snow a ball covered while rolling between two points.
void sweep(PileField& piles, float floor, float from, float to, float radius) {
    const float l = std::min(from, to) - radius;
    const float r = std::max(from, to) + radius;
    for (const Surface& s : piles.surfaces()) {
        if (std::fabs(s.y - floor) < 1.0f && s.left < r && s.right > l) piles.clearRange(s.id, l, r);
    }
}

}  // namespace

Ball* PlayWorld::held() {
    for (Ball& b : balls_) {
        if (b.held) return &b;
    }
    return nullptr;
}

Ball* PlayWorld::ballAt(Vec2 at) {
    for (auto it = balls_.rbegin(); it != balls_.rend(); ++it) {
        if (std::hypot(at.x - it->pos.x, at.y - it->pos.y) <= it->radius + 4) return &*it;
    }
    return nullptr;
}

void PlayWorld::doubleClick(Vec2 at, double t, PileField& piles, Snowmen& snowmen) {
    cancel();
    if (!ballAt(at) && snowmen.knockDown(at, 0, debris_)) return;
    press(at, t, piles, &snowmen);
}

bool PlayWorld::press(Vec2 at, double t, PileField& piles, Snowmen* snowmen) {
    cancel();
    Ball* target = ballAt(at);
    if (!target && snowmen && snowmen->grab(at)) {
        carrying_ = snowmen;
        return true;
    }
    if (!target) {
        for (const Surface& s : piles.surfaces()) {
            const bool visible = std::any_of(s.visible.begin(), s.visible.end(), [&](const Segment& g) {
                return at.x >= g.l && at.x < g.r;
            });
            if (!visible) continue;
            const float depth = piles.depthAt(s.id, at.x);
            if (depth <= 1.0f || at.y < s.y - depth - 8 || at.y > s.y + 4) continue;
            piles.take(s.id, at.x, kScoopRadius);
            if (balls_.size() >= kMaxBalls) balls_.erase(balls_.begin());
            balls_.push_back({nextId_++, at, {0, 0}, kScoopRadius, false});
            target = &balls_.back();
            break;
        }
    }
    if (!target) return false;
    // Held where it was touched, so a big ball does not jump to the pointer. A new one has no offset.
    grab_ = {target->pos.x - at.x, target->pos.y - at.y};
    target->held = true;
    target->vel = {0, 0};
    onFloor_ = false;
    trail_.assign(1, {t, at});
    moveHeld(*target, {at.x + grab_.x, at.y + grab_.y}, &piles);
    return true;
}

void PlayWorld::moveHeld(Ball& ball, Vec2 at, PileField* piles) {
    const Vec2 before = ball.pos;
    const bool wasOnFloor = onFloor_;
    ball.pos = at;
    onFloor_ = false;
    const Screen* s = screenAt(screens_, at);
    if (!s) s = nearestScreen(screens_, at);
    if (!s || at.y < floorOf(*s) - ball.radius - 6) return;
    onFloor_ = true;
    if (wasOnFloor) {
        const float limit = (s->bounds.b - s->bounds.t) * kMaxShare;
        // A ball brought from a taller monitor keeps its size.
        ball.radius = std::max(ball.radius, std::min(limit, ball.radius + std::fabs(at.x - before.x) * kGrowth));
        if (piles) sweep(*piles, floorOf(*s), before.x, at.x, ball.radius);
    }
    ball.pos.y = floorOf(*s) - ball.radius;
}

void PlayWorld::drag(Vec2 at, double t, PileField* piles) {
    if (carrying_) {
        carrying_->carry(at, screens_);
        return;
    }
    Ball* ball = held();
    if (!ball) return;
    trail_.push_back({t, at});
    while (trail_.size() > 1 && trail_.front().first < t - kTrailSeconds) trail_.pop_front();
    moveHeld(*ball, {at.x + grab_.x, at.y + grab_.y}, piles);
}

void PlayWorld::release(double t) {
    if (carrying_) {
        carrying_->release(screens_);
        carrying_ = nullptr;
        return;
    }
    Ball* ball = held();
    if (!ball) return;
    while (!trail_.empty() && trail_.front().first <= t - kTrailSeconds + 1e-6) trail_.pop_front();
    Vec2 vel{0, 0};
    if (trail_.size() > 1) {
        const float span = static_cast<float>(trail_.back().first - trail_.front().first);
        if (span > 0.001f) {
            vel = {(trail_.back().second.x - trail_.front().second.x) / span,
                   (trail_.back().second.y - trail_.front().second.y) / span};
        }
    }
    const float speed = std::hypot(vel.x, vel.y);
    if (speed <= kThrowSpeed) {
        vel = {0, 0};
    } else if (speed > kMaxSpeed) {
        vel = {vel.x * kMaxSpeed / speed, vel.y * kMaxSpeed / speed};
    }
    ball->vel = vel;
    ball->thrown = speed > kThrowSpeed;
    ball->held = false;
    trail_.clear();
}

void PlayWorld::cancel() {
    if (carrying_) {
        carrying_->putDown(screens_);
        carrying_ = nullptr;
    }
    if (Ball* ball = held()) {
        ball->held = false;
        ball->thrown = false;
        ball->vel = {0, 0};
    }
    trail_.clear();
}

void PlayWorld::runOver(const Plow& plow) {
    std::erase_if(balls_, [&](const Ball& ball) {
        if (ball.held || !plow.touches(ball.pos, ball.radius)) return false;
        shatter(ball);
        return true;
    });
}

bool PlayWorld::moving() const {
    return std::any_of(balls_.begin(), balls_.end(), [](const Ball& b) {
        return b.held || b.vel.y != 0 || std::fabs(b.vel.x) > kStillSpeed;
    });
}

void PlayWorld::clear() {
    balls_.clear();
    debris_.clear();
    trail_.clear();
    carrying_ = nullptr;
}

bool PlayWorld::advance(Ball& ball, float h) {
    const Screen* s = screenAt(screens_, ball.pos);
    if (!s) {
        // The monitor under the ball went away: bring it onto the closest one.
        s = nearestScreen(screens_, ball.pos);
        if (!s) return true;
        const Rect& b = s->bounds;
        ball.pos.x = std::clamp(ball.pos.x, b.l + ball.radius, b.r - ball.radius);
        ball.pos.y = std::clamp(ball.pos.y, b.t + ball.radius, floorOf(*s) - ball.radius);
        ball.vel = {0, 0};
    }
    const Rect& b = s->bounds;
    const float r = ball.radius;
    ball.vel.y += kGravity * h;
    Vec2 next{ball.pos.x + ball.vel.x * h, ball.pos.y + ball.vel.y * h};
    float impact = 0;
    const bool hitLeft = ball.vel.x < 0 && next.x - r < b.l && !screenAt(screens_, {b.l - 1, ball.pos.y});
    const bool hitRight = ball.vel.x > 0 && next.x + r > b.r && !screenAt(screens_, {b.r, ball.pos.y});
    if (hitLeft || hitRight) {
        impact = std::fabs(ball.vel.x);
        next.x = hitLeft ? b.l + r : b.r - r;
        ball.vel.x = -ball.vel.x * kBounce;
    }
    if (ball.vel.y < 0 && next.y - r < b.t && !screenAt(screens_, {ball.pos.x, b.t - 1})) {
        impact = std::max(impact, -ball.vel.y);
        next.y = b.t + r;
        ball.vel.y = -ball.vel.y * kBounce;
    }
    const float floor = floorOf(*s);
    if (next.y + r >= floor) {
        next.y = floor - r;
        if (ball.vel.y > 0) {
            impact = std::max(impact, ball.vel.y);
            ball.vel.y = -ball.vel.y * kBounce;
            if (-ball.vel.y < kRestSpeed) ball.vel.y = 0;
        }
        ball.vel.x *= std::max(0.0f, 1.0f - kFriction * h);
    }
    ball.pos = next;
    return !ball.thrown || impact <= kShatterSpeed;
}

void PlayWorld::stack(Snowmen& snowmen) {
    for (size_t bottom = 0; bottom < balls_.size(); ++bottom) {
        const Ball& b = balls_[bottom];
        if (b.held || b.vel.y != 0 || std::fabs(b.vel.x) >= kRestSpeed) continue;
        for (size_t top = 0; top < balls_.size(); ++top) {
            const Ball& t = balls_[top];
            if (top == bottom || t.held || std::fabs(t.vel.x) >= kPlaceSpeed) continue;
            const Screen* s = screenAt(screens_, b.pos);
            if (!s) s = nearestScreen(screens_, b.pos);
            if (!snowmen.tryStack(t, b, s ? floorOf(*s) - s->bounds.t : 1e9f)) continue;
            balls_.erase(balls_.begin() + static_cast<ptrdiff_t>(std::max(top, bottom)));
            balls_.erase(balls_.begin() + static_cast<ptrdiff_t>(std::min(top, bottom)));
            return;
        }
    }
}

void PlayWorld::shatter(const Ball& ball) {
    // Big balls break into more pieces rather than bigger ones.
    const int pieces = std::max(10, static_cast<int>(ball.radius / 5));
    for (int i = 0; i < pieces; ++i) {
        const float angle = static_cast<float>(i) * 6.2832f / static_cast<float>(pieces);
        const float out = ball.radius * (i % 2 ? 0.7f : 0.35f);
        debris_.push_back({{ball.pos.x + std::cos(angle) * out, ball.pos.y + std::sin(angle) * out},
                           std::clamp(ball.radius * 0.22f, 2.0f, kMaxPiece)});
    }
}

void PlayWorld::step(float dt, const std::vector<Screen>& screens, Snowmen* snowmen) {
    screens_ = screens;
    float left = std::clamp(dt, 0.0f, 0.1f);
    while (left > 1e-5f) {
        const float h = std::min(left, kStep);
        left -= h;
        std::erase_if(balls_, [&](Ball& ball) {
            if (ball.held) return false;
            bool whole = advance(ball, h);
            if (whole && snowmen && ball.thrown && std::hypot(ball.vel.x, ball.vel.y) >= kHitSpeed) {
                whole = !snowmen->knockDown(ball.pos, ball.radius, debris_);
            }
            if (!whole) shatter(ball);
            return !whole;
        });
        if (snowmen) {
            stack(*snowmen);
            snowmen->fall(h, screens_, debris_);
        }
    }
}

}  // namespace snow

namespace snow {

Rect ballHitRect(const Ball& ball, const std::vector<Screen>& screens) {
    const float r = ball.radius + 4;
    Rect hit{ball.pos.x - r, ball.pos.y - r, ball.pos.x + r, ball.pos.y + r};
    if (const Screen* s = screenAt(screens, ball.pos)) hit.b = std::min(hit.b, floorOf(*s));
    return hit;
}

}  // namespace snow
