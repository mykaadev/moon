#pragma once

#include <cstddef>
#include <cstdint>

// Fixed-size integer types. Sizes and indices in engine containers are int32
using int8 = std::int8_t;
using int16 = std::int16_t;
using int32 = std::int32_t;
using int64 = std::int64_t;

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

/** Returned by search functions when nothing was found */
inline constexpr int32 IndexNone = -1;
