#pragma once

#include "core/ISortAlgorithm.h"

namespace sortlab {

class TimSort final : public ISortAlgorithm {
public:
    [[nodiscard]] std::string_view id() const override { return "tim"; }
    [[nodiscard]] std::string_view name() const override { return "TimSort"; }
    [[nodiscard]] AlgorithmCategory category() const override { return AlgorithmCategory::Hybrid; }
    [[nodiscard]] ComplexityInfo theoreticalComplexity() const override {
        return {"O(n)", "O(n log n)", "O(n log n)", "O(n)"};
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
