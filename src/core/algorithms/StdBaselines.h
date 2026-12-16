#pragma once
// Benchmark baseline wrappers around std::sort and std::stable_sort.
// Per AGENTS.md, this is the ONLY algorithm unit permitted to use <algorithm>.

#include "core/ISortAlgorithm.h"

namespace sortlab {

class StdSortBaseline final : public ISortAlgorithm {
public:
    static constexpr bool isBaselineFlag = true;

    [[nodiscard]] std::string_view id() const override { return "std_sort"; }
    [[nodiscard]] std::string_view name() const override { return "Эталон STL (std::sort)"; }
    [[nodiscard]] AlgorithmCategory category() const override { return AlgorithmCategory::Baseline; }
    [[nodiscard]] bool isBaseline() const noexcept override { return true; }
    [[nodiscard]] ComplexityInfo theoreticalComplexity() const override {
        return {"O(n log n)", "O(n log n)", "O(n log n)", "O(log n)"};
    }
    [[nodiscard]] bool isStableByTheory() const override { return false; }
    [[nodiscard]] std::string_view pseudocode() const override;
    [[nodiscard]] std::string_view cppSnippet() const override;

    void runVisual(std::vector<SortItem>& items, const SortConfig& config,
                   EventLog& log, SortMetrics& metrics) override;
    void runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                      SortMetrics& metrics, const CancelFlag& cancel) override;
};

class StdStableSortBaseline final : public ISortAlgorithm {
public:
    static constexpr bool isBaselineFlag = true;

    [[nodiscard]] std::string_view id() const override { return "std_stable_sort"; }
    [[nodiscard]] std::string_view name() const override {
        return "Эталон STL (std::stable_sort)";
    }
    [[nodiscard]] AlgorithmCategory category() const override { return AlgorithmCategory::Baseline; }
    [[nodiscard]] bool isBaseline() const noexcept override { return true; }
    [[nodiscard]] ComplexityInfo theoreticalComplexity() const override {
        return {"O(n log n)", "O(n log n)", "O(n log² n)", "O(n)"};
    }
    [[nodiscard]] bool isStableByTheory() const override { return true; }
    [[nodiscard]] std::string_view pseudocode() const override;
    [[nodiscard]] std::string_view cppSnippet() const override;

    void runVisual(std::vector<SortItem>& items, const SortConfig& config,
                   EventLog& log, SortMetrics& metrics) override;
    void runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                      SortMetrics& metrics, const CancelFlag& cancel) override;
};

}  // namespace sortlab
