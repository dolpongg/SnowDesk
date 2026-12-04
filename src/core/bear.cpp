#include "core/bear.h"

#include <algorithm>

#include "core/windows_model.h"

namespace snow {
namespace {

constexpr float kHalfWidth = 40.0f;
constexpr float kSweepReach = 48.0f;
constexpr float kStridePerPixel = 0.06f;  // radians of leg swing per pixel walked

}  // namespace

void Bear::start(const Surface& floor, float speed) {
    active_ = true;
    speed_ = speed;
    floor_ = floor.id;
    pos_ = {floor.left - kHalfWidth, floor.y};
    stride_ = 0;
}

void Bear::step(float dt, PileField& piles) {
    if (!active_) return;
    for (const Surface& s : piles.surfaces()) {
        if (s.id != floor_) continue;
        const float walked = speed_ * std::clamp(dt, 0.0f, 0.1f);
        pos_.x += walked;
        pos_.y = s.y;
        stride_ += walked * kStridePerPixel;
        piles.clearRange(floor_, s.left, pos_.x + kSweepReach);
        if (pos_.x - kHalfWidth > s.right) active_ = false;
        return;
    }
    active_ = false;
}

bool floorIsFull(const PileField& piles, const Surface& floor, float fraction) {
    const std::vector<float>& columns = piles.columns(floor.id);
    if (columns.empty() || floor.maxDepth <= 0) return false;
    float sum = 0;
    for (float d : columns) sum += d;
    return sum / static_cast<float>(columns.size()) >= fraction * floor.maxDepth;
}

bool bearOn(const std::vector<Bear>& bears, uint64_t floor) {
    return std::any_of(bears.begin(), bears.end(), [&](const Bear& b) { return b.active() && b.floor() == floor; });
}

std::vector<Surface> floorsForBears(const PileField& piles, const std::vector<Plow>& plows,
                                    const std::vector<Bear>& bears, float fraction) {
    std::vector<Surface> out;
    for (const Surface& s : piles.surfaces()) {
        if (!(s.id & kFloorBit)) continue;
        if (plowOn(plows, s.id) || bearOn(bears, s.id)) continue;
        if (floorIsFull(piles, s, fraction)) out.push_back(s);
    }
    return out;
}

PlowSplit splitPlowRequests(const std::vector<Surface>& wanted, const std::vector<Bear>& bears) {
    PlowSplit split;
    for (const Surface& s : wanted) (bearOn(bears, s.id) ? split.later : split.now).push_back(s);
    return split;
}

}  // namespace snow
