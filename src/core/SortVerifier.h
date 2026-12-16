#pragma once
// Post-sort verification utilities: ordering and empirical stability checks.
// Pure C++20 + STL (no <algorithm> needed).

#include <span>

#include "core/SortTypes.h"

namespace sortlab {

// Returns true iff `items` is in non-decreasing order by `value`.
[[nodiscard]] bool isSorted(std::span<const SortItem> items) noexcept;

// Returns true iff `items` is sorted by `value` AND elements with equal `value`
// strictly preserve ascending `originalIndex` order.
[[nodiscard]] bool isStable(std::span<const SortItem> items) noexcept;

}  // namespace sortlab
