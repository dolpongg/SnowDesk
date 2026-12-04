#pragma once

namespace snow {

enum class Season { Winter, Spring, Summer, Autumn };
enum class SeasonMode { Auto, Winter, Spring, Summer, Autumn };

// month is 1..12; anything else counts as winter.
Season seasonOfMonth(int month);
Season resolveSeason(SeasonMode mode, int month);

}  // namespace snow
