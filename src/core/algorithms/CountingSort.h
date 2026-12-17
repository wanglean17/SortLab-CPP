#pragma once

#include <cstddef>

#include "core/ISortAlgorithm.h"

namespace sortlab {

class CountingSort final : public ISortAlgorithm {
public:
    // Upper bound on direct histogram length (4M buckets = 32 MiB of size_t).
    // Larger key spans automatically fall back to 4-pass 256-bucket chunked
    // counting sort to prevent out-of-memory / integer-overflow allocations.
    static constexpr std::size_t kMaxDirectRange = 4'194'304;

    [[nodiscard]] std::string_view id() const override { return "counting"; }
    [[nodiscard]] std::string_view name() const override { return "Подсчётом (Counting Sort)"; }
    [[nodiscard]] AlgorithmCategory category() const override {
        return AlgorithmCategory::NonComparison;
    }
    [[nodiscard]] ComplexityInfo theoreticalComplexity() const override {
        return {"O(n + k)", "O(n + k)", "O(n + k)", "O(n + k)"};
    }
    [[nodiscard]] bool isStableByTheory() const override { return true; }
    [[nodiscard]] std::string_view pseudocode() const override;
    [[nodiscard]] std::string_view cppSnippet() const override;
    [[nodiscard]] std::span<const int> pseudocodeToCppLineMap() const noexcept override;

    void runVisual(std::vector<SortItem>& items, const SortConfig& config,
                   EventLog& log, SortMetrics& metrics) override;
    void runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                      SortMetrics& metrics, const CancelFlag& cancel) override;
};

}  // namespace sortlab
