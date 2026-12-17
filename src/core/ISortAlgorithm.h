#pragma once
// Common interface of every sorting algorithm in SortLab.

#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "core/EventLog.h"
#include "core/SortTypes.h"

namespace sortlab {

enum class AlgorithmCategory : std::uint8_t {
    Quadratic,      // Bubble, Insertion, Selection, ...
    Logarithmic,    // Merge, Quick, Heap, Shell, ...
    NonComparison,  // Counting, Radix, Bucket
    Hybrid,         // TimSort, IntroSort
    Baseline,       // std::sort / std::stable_sort wrappers (benchmark only)
};

struct ComplexityInfo {
    std::string_view best;     // e.g. "O(n)"
    std::string_view average;  // e.g. "O(n log n)"
    std::string_view worst;    // e.g. "O(n²)"
    std::string_view memory;   // extra memory, e.g. "O(1)"
};

// Run-time parameters shared by all algorithms (each uses what it needs).
struct SortConfig {
    PivotStrategy pivot = PivotStrategy::MedianOfThree;
    GapSequence gaps = GapSequence::Ciura;
    std::uint64_t seed = 42;  // for PivotStrategy::Random
    int radixBase = 10;
    int threadCount = 4;      // for ParallelMergeSort (1, 2, 4, 8)
};

using CancelFlag = std::atomic<bool>;

class ISortAlgorithm {
public:
    virtual ~ISortAlgorithm() = default;

    [[nodiscard]] virtual std::string_view id() const = 0;    // stable ASCII key: "quick"
    [[nodiscard]] virtual std::string_view name() const = 0;  // UI name (UTF-8)
    [[nodiscard]] virtual AlgorithmCategory category() const = 0;
    [[nodiscard]] virtual ComplexityInfo theoreticalComplexity() const = 0;
    [[nodiscard]] virtual bool isStableByTheory() const = 0;
    [[nodiscard]] virtual bool isBaseline() const noexcept {
        return category() == AlgorithmCategory::Baseline;
    }
    // Pseudocode lines separated by '\n'; HighlightLine events use 0-based line numbers.
    [[nodiscard]] virtual std::string_view pseudocode() const = 0;
    [[nodiscard]] virtual std::string_view cppSnippet() const = 0;
    // Explicit 0-based mapping table: index = pseudocode line -> value = C++ snippet line.
    [[nodiscard]] virtual std::span<const int> pseudocodeToCppLineMap() const noexcept { return {}; }
    [[nodiscard]] int mapPseudocodeToCppLine(int pseudoLine) const noexcept {
        const auto map = pseudocodeToCppLineMap();
        if (pseudoLine < 0 || static_cast<std::size_t>(pseudoLine) >= map.size()) {
            return -1;
        }
        return map[static_cast<std::size_t>(pseudoLine)];
    }

    // Visual mode: sorts `items` in place and records every step into `log`
    // (the caller has already called log.begin(items)).
    virtual void runVisual(std::vector<SortItem>& items, const SortConfig& config,
                           EventLog& log, SortMetrics& metrics) = 0;

    // Benchmark mode: no event recording. Implementations poll `cancel`
    // periodically and set metrics.cancelled when they stop early.
    virtual void runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                              SortMetrics& metrics, const CancelFlag& cancel) = 0;

protected:
    ISortAlgorithm() = default;
    ISortAlgorithm(const ISortAlgorithm&) = default;
    ISortAlgorithm& operator=(const ISortAlgorithm&) = default;
};

}  // namespace sortlab
