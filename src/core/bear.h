#pragma once
#include <vector>

#include "core/pile.h"
#include "core/plow.h"

namespace snow {

// A polar bear that walks across a floor surface from left to right, sweeping the snow away.
class Bear {
public:
    // speed is in pixels per second; a hopping rabbit is quicker than a walking bear.
    void start(const Surface& floor, float speed = 90.0f);
    bool active() const { return active_; }
    Vec2 pos() const { return pos_; }
    uint64_t floor() const { return floor_; }
    // Grows with the distance walked; drives the swing of arms and legs.
    float stride() const { return stride_; }
    void step(float dt, PileField& piles);

private:
    bool active_ = false;
    uint64_t floor_ = 0;
    Vec2 pos_{};
    float stride_ = 0;
    float speed_ = 90.0f;
};

// A floor counts as full when its snow is this deep on average, as a share of the deepest it gets.
constexpr float kFullFraction = 0.6f;

// fraction: the average depth, as a share of the deepest, that counts as full.
bool floorIsFull(const PileField& piles, const Surface& floor, float fraction = kFullFraction);
bool bearOn(const std::vector<Bear>& bears, uint64_t floor);

// Floors that are full and have neither a plow nor a bear on them.
std::vector<Surface> floorsForBears(const PileField& piles, const std::vector<Plow>& plows,
                                    const std::vector<Bear>& bears, float fraction = kFullFraction);

// A plow never shares a floor with a bear: requests for floors a bear is on must wait.
struct PlowSplit { std::vector<Surface> now, later; };
PlowSplit splitPlowRequests(const std::vector<Surface>& wanted, const std::vector<Bear>& bears);

}  // namespace snow
