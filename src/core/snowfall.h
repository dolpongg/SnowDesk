#pragma once
#include <random>
#include <vector>

#include "core/types.h"

namespace snow {

struct Flake { Vec2 pos, prev; float size, speed, phase; };

class Snowfall {
public:
    void setAmount(Amount a) { amount_ = a; }
    void setPaused(bool paused) { paused_ = paused; }
    void step(float dt, const std::vector<Screen>& screens);
    std::vector<Flake>& flakes() { return flakes_; }
    void respawn(size_t i);

private:
    Flake make(bool anywhere);
    bool alive(const Flake& f) const;

    Amount amount_ = Amount::Normal;
    bool paused_ = false;
    std::vector<Screen> screens_;
    std::vector<Flake> flakes_;
    std::mt19937 rng_{12345};
};

}  // namespace snow
