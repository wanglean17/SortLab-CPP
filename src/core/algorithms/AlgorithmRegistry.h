#pragma once
// Central registry of all sorting algorithms and STL baselines in SortLab.

#include <span>
#include <string_view>

#include "core/ISortAlgorithm.h"

namespace sortlab {

class AlgorithmRegistry {
public:
    // Every registered algorithm in canonical UI order (investigated + baselines).
    [[nodiscard]] static std::span<ISortAlgorithm* const> all();

    // Investigated sorting algorithms only (!algo->isBaseline()).
    [[nodiscard]] static std::span<ISortAlgorithm* const> investigated();

    // STL baseline wrappers only (algo->isBaseline()).
    [[nodiscard]] static std::span<ISortAlgorithm* const> baselines();

    // Lookup by stable ASCII id (e.g. "bubble", "quick", "std_sort"); nullptr if not found.
    [[nodiscard]] static ISortAlgorithm* findById(std::string_view id) noexcept;
};

}  // namespace sortlab
