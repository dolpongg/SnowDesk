#pragma once
#include <cstdint>
#include <random>
#include <vector>

#include "core/season.h"
#include "core/types.h"

namespace snow {

enum class Kind : uint8_t { Snow, Plum, Cherry, Cornelian, Spicebush, Ginkgo, Rain };

// spin is the current angle (radians) and turn how fast it changes. For rain, size is the streak length.
struct Flake { Vec2 pos, prev; float size, speed, phase; Kind kind = Kind::Snow; float spin = 0; float turn = 0; };

class Snowfall {
public:
    Snowfall() { reseed(12345); }
    void setAmount(Amount a) { amount_ = a; }
    void setPaused(bool paused) { paused_ = paused; }
    // Choosing summer starts a shower right away, so the choice shows at once.
    void setSeason(Season s);
    // Restarts the random numbers (and so the weather timetable) from this seed.
    void reseed(unsigned seed);
    void step(float dt, const std::vector<Screen>& screens);
    std::vector<Flake>& flakes() { return flakes_; }
    const std::vector<Flake>& flakes() const { return flakes_; }
    void respawn(size_t i);

private:
    Flake make(bool anywhere);
    bool alive(const Flake& f) const;
    Kind pickKind();
    size_t targetCount(float megapixels) const;
    void stepWeather(float dt);

    Amount amount_ = Amount::Normal;
    bool paused_ = false;
    Season season_ = Season::Winter;
    size_t target_ = 0;
    // Spring: one petal kind is "featured" and changes every so often.
    Kind featured_ = Kind::Plum;
    float featuredLeft_ = 45.0f;
    // Summer: calm spells and showers take turns; intensity eases between 0 and 1.
    bool shower_ = false;
    float phaseLeft_ = 60.0f;
    float intensity_ = 0.0f;
    std::vector<Screen> screens_;
    std::vector<Flake> flakes_;
    std::mt19937 rng_{12345};
};

}  // namespace snow
