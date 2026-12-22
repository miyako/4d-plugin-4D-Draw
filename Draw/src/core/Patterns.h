// The 36 patterns: 1 none, 2 white, 3 solid, 4-36 are 8 x 8 cells of one point each.
// Bit maps from 4D Chart (Copyright (c) 2026 Keisuke Miyako, MIT licence); see decision D6.
#pragma once
#include <cstdint>

namespace dr {
inline constexpr int kPatternCount = 36;
const std::uint8_t* patternBits(std::int32_t pattern);    // 8 rows, high bit first; null for 1-3
}
