#pragma once
#include <random>
#include <vector>

#include "core/flyover.h"
#include "core/types.h"

namespace snow {

// January 1 to 8.
bool isNewYearDay(int month, int day);

struct Crane { Vec2 pos; float size, wing; };  // wing: -1 down to 1 up

// A few cranes gliding slowly across the monitors, behind the windows.
class Cranes {
public:
    // Pass due = false on other days: they finish crossing but do not come back.
    void step(float dt, const std::vector<Screen>& screens, bool due);
    void clear() { *this = Cranes{}; }
    float facing() const { return path_.facing; }
    std::vector<Crane> all() const;  // empty between crossings

private:
    Flyover path_;
    float wait_ = 3;  // seconds until the next crossing
};

Rect craneRect(const Crane& crane);

struct Money { Vec2 pos; float speed, phase; bool coin; };

// Notes and coins falling here and there among the snow.
class MoneyFall {
public:
    // Pass due = false to let the last ones land without new ones following.
    void step(float dt, const std::vector<Screen>& screens, bool due);
    void clear() { all_.clear(); }
    const std::vector<Money>& all() const { return all_; }

private:
    std::vector<Money> all_;
    std::mt19937 rng_{2027};
};

}  // namespace snow
