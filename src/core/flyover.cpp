#include "core/flyover.h"

#include <algorithm>

namespace snow {
namespace {

constexpr float kTopRoom = 130.0f;
constexpr float kClimb = 1.5f;  // how quickly it follows a monitor that sits higher or lower

float cruise(const Screen& s, float height) {
    return s.bounds.t + std::max(kTopRoom, (s.bounds.b - s.bounds.t) * height);
}

Segment across(const std::vector<Screen>& screens) {
    Segment all{screens.front().bounds.l, screens.front().bounds.r};
    for (const Screen& s : screens) {
        all.l = std::min(all.l, s.bounds.l);
        all.r = std::max(all.r, s.bounds.r);
    }
    return all;
}

}  // namespace

const Screen* Flyover::below(const std::vector<Screen>& screens) const {
    std::vector<const Screen*> here;
    for (const Screen& s : screens) {
        if (at.x >= s.bounds.l && at.x < s.bounds.r) here.push_back(&s);
    }
    return here.empty() ? nullptr : here[static_cast<size_t>(rounds) % here.size()];
}

void Flyover::start(const std::vector<Screen>& screens, float height, float margin) {
    if (screens.empty()) return;
    const Segment all = across(screens);
    flying = true;
    facing = rounds % 2 == 0 ? 1.0f : -1.0f;
    time = 0;
    // Set the height from the monitor just inside the edge, then back off out of sight.
    at.x = facing > 0 ? all.l : all.r - 1.0f;
    const Screen* first = below(screens);
    at.y = cruise(first ? *first : screens.front(), height);
    at.x -= facing * margin;
}

void Flyover::step(float dt, const std::vector<Screen>& screens, float speed, float height, float margin) {
    if (!flying || screens.empty()) return;
    time += dt;
    at.x += facing * speed * dt;
    if (const Screen* s = below(screens)) at.y += (cruise(*s, height) - at.y) * std::min(1.0f, kClimb * dt);
    const Segment all = across(screens);
    if (facing > 0 ? at.x > all.r + margin : at.x < all.l - margin) {
        flying = false;
        ++rounds;
    }
}

}  // namespace snow
