#include "core/season.h"

namespace snow {

Season seasonOfMonth(int month) {
    if (month >= 3 && month <= 5) return Season::Spring;
    if (month >= 6 && month <= 8) return Season::Summer;
    if (month >= 9 && month <= 10) return Season::Autumn;
    return Season::Winter;
}

Season resolveSeason(SeasonMode mode, int month) {
    switch (mode) {
        case SeasonMode::Winter: return Season::Winter;
        case SeasonMode::Spring: return Season::Spring;
        case SeasonMode::Summer: return Season::Summer;
        case SeasonMode::Autumn: return Season::Autumn;
        default: return seasonOfMonth(month);
    }
}

}  // namespace snow
