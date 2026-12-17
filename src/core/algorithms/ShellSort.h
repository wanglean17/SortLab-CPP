#pragma once

#include "core/ISortAlgorithm.h"

namespace sortlab {

class ShellSort final : public ISortAlgorithm {
public:
    [[nodiscard]] std::string_view id() const override { return "shell"; }
    [[nodiscard]] std::string_view name() const override { return "Шелла (Shell Sort)"; }
    [[nodiscard]] AlgorithmCategory category() const override { return AlgorithmCategory::Logarithmic; }
    [[nodiscard]] ComplexityInfo theoreticalComplexity() const override {
        return {"O(n log n)", "O(n^1.3)", "O(n²)", "O(1)"};
    }
    [[nodiscard]] bool isStableByTheory() const override { return false; }
    [[nodiscard]] std::string_view pseudocode() const override;
    [[nodiscard]] std::string_view cppSnippet() const override;
    [[nodiscard]] std::span<const int> pseudocodeToCppLineMap() const noexcept override;

    void runVisual(std::vector<SortItem>& items, const SortConfig& config,
                   EventLog& log, SortMetrics& metrics) override;
    void runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                      SortMetrics& metrics, const CancelFlag& cancel) override;
};

}  // namespace sortlab
