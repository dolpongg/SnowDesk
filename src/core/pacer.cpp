#include "core/pacer.h"

#include <algorithm>

namespace snow {
namespace {

constexpr double kShortest = 0.001;

}  // namespace

double Pacer::wait(double now, double period) {
    due_ += period;
    // After a stall start over instead of rushing through the missed frames.
    if (!started_ || now - due_ > period) due_ = now + period;
    started_ = true;
    return std::max(kShortest, due_ - now);
}

}  // namespace snow
