#pragma once
// Comparative benchmark engine with independent array copies, per-algorithm timeouts,
// atomic cancellation, Big-O fitting, and Parallel Merge Sort speedup experiments.
// Pure C++20 + STL: no Qt here.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "benchmark/ComplexityFitter.h"
#include "core/ISortAlgorithm.h"
#include "core/SortTypes.h"

namespace sortlab {

enum class BenchmarkStatus : std::uint8_t {
    Ok,
    TimedOut,
    Cancelled,
    SkippedAfterTimeout,
};

[[nodiscard]] std::string_view benchmarkStatusName(BenchmarkStatus status) noexcept;
[[nodiscard]] std::string_view distributionName(ArrayDistribution dist) noexcept;
[[nodiscard]] std::optional<ArrayDistribution> parseDistributionName(std::string_view name) noexcept;

struct BenchmarkConfig {
    // Empty = all investigated algorithms from AlgorithmRegistry.
    std::vector<std::string> algorithmIds;
    std::vector<std::size_t> sizes = {1000, 5000, 10000};
    ArrayDistribution distribution = ArrayDistribution::Random;
    std::uint64_t seed = 42;
    int minValue = -100000;
    int maxValue = 100000;
    SortConfig sortConfig{};
    // Per-algorithm timeout in milliseconds (0 disables timeout).
    int timeoutMs = 3000;
};

struct BenchmarkProgress {
    std::size_t completedSteps = 0;
    std::size_t totalSteps = 0;
    std::string currentAlgorithmId;
    std::size_t currentSize = 0;
};

using BenchmarkProgressCallback = std::function<void(const BenchmarkProgress&)>;

struct BenchmarkRow {
    std::string algorithmId;
    std::string algorithmName;
    std::size_t size = 0;
    BenchmarkStatus status = BenchmarkStatus::Ok;
    SortMetrics metrics{};
};

struct AlgorithmComplexitySummary {
    std::string algorithmId;
    std::string algorithmName;
    FitResult timeFit{};
    FitResult opsFit{};
};

struct SpeedupPoint {
    int threads = 1;
    double elapsedMicroseconds = 0.0;
    double speedup = 1.0;     // S(p) = T(1) / T(p)
    double efficiency = 1.0;  // E(p) = S(p) / p
    BenchmarkStatus status = BenchmarkStatus::Ok;
    SortMetrics metrics{};
};

struct SpeedupReport {
    std::size_t size = 0;
    ArrayDistribution distribution = ArrayDistribution::Random;
    std::uint64_t seed = 42;
    std::vector<SpeedupPoint> points;
};

struct BenchmarkReport {
    BenchmarkConfig config{};
    std::vector<BenchmarkRow> rows;
    std::vector<AlgorithmComplexitySummary> complexityFits;
    std::optional<SpeedupReport> speedup;
    bool cancelled = false;
};

class BenchmarkEngine {
public:
    // Runs every configured algorithm on independent copies of the same generated
    // array for each size in ascending order. If an algorithm exceeds `config.timeoutMs`,
    // it is marked TimedOut and skipped (SkippedAfterTimeout) for all larger sizes.
    [[nodiscard]] static BenchmarkReport run(const BenchmarkConfig& config,
                                             const CancelFlag& cancel,
                                             const BenchmarkProgressCallback& onProgress = {});

    // Runs ParallelMergeSort on independent copies of the same generated array across
    // `threadCounts` (default {1, 2, 4, 8}) and computes S(p) = T(1) / T(p).
    [[nodiscard]] static SpeedupReport runSpeedupExperiment(
        std::size_t size, ArrayDistribution distribution, std::uint64_t seed, int timeoutMs,
        const CancelFlag& cancel, std::vector<int> threadCounts = {1, 2, 4, 8},
        int minValue = -100000, int maxValue = 100000);
};

}  // namespace sortlab
