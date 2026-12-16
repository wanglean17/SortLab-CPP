#include "benchmark/BenchmarkEngine.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>

#include "core/ArrayGenerator.h"
#include "core/algorithms/AlgorithmRegistry.h"

namespace sortlab {

namespace {

std::string toLowerAscii(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (unsigned char c : sv) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

BenchmarkStatus executeWithTimeout(ISortAlgorithm& algo, std::vector<SortItem>& data,
                                   const SortConfig& sortCfg, int timeoutMs,
                                   const CancelFlag& globalCancel, SortMetrics& outMetrics) {
    if (globalCancel.load(std::memory_order_relaxed)) {
        outMetrics.reset();
        outMetrics.cancelled = true;
        return BenchmarkStatus::Cancelled;
    }

    CancelFlag localCancel{false};
    std::mutex mtx;
    std::condition_variable cv;
    bool done = false;

    std::thread worker([&]() {
        algo.runBenchmark(data, sortCfg, outMetrics, localCancel);
        {
            std::lock_guard<std::mutex> lock(mtx);
            done = true;
        }
        cv.notify_one();
    });

    const bool hasTimeout = timeoutMs > 0;
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(hasTimeout ? timeoutMs : 0);

    bool timedOut = false;
    bool cancelled = false;

    {
        std::unique_lock<std::mutex> lock(mtx);
        while (!done) {
            if (globalCancel.load(std::memory_order_relaxed)) {
                cancelled = true;
                localCancel.store(true, std::memory_order_relaxed);
                break;
            }
            const auto now = std::chrono::steady_clock::now();
            if (hasTimeout && now >= deadline) {
                timedOut = true;
                localCancel.store(true, std::memory_order_relaxed);
                break;
            }

            auto waitStep = std::chrono::milliseconds(10);
            if (hasTimeout) {
                const auto remaining =
                    std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
                if (remaining < waitStep) {
                    waitStep = remaining > std::chrono::milliseconds(1)
                                   ? remaining
                                   : std::chrono::milliseconds(1);
                }
            }
            cv.wait_for(lock, waitStep, [&done]() { return done; });
        }
    }

    worker.join();

    if (cancelled) {
        outMetrics.cancelled = true;
        return BenchmarkStatus::Cancelled;
    }
    if (timedOut) {
        outMetrics.cancelled = true;
        return BenchmarkStatus::TimedOut;
    }
    if (outMetrics.cancelled) {
        return BenchmarkStatus::Cancelled;
    }
    return BenchmarkStatus::Ok;
}

std::vector<ISortAlgorithm*> resolveAlgorithms(const std::vector<std::string>& ids) {
    std::vector<ISortAlgorithm*> result;
    if (ids.empty()) {
        for (ISortAlgorithm* algo : AlgorithmRegistry::investigated()) {
            result.push_back(algo);
        }
        return result;
    }

    std::set<std::string_view> seen;
    for (const std::string& id : ids) {
        if (ISortAlgorithm* algo = AlgorithmRegistry::findById(id); algo != nullptr) {
            if (seen.insert(algo->id()).second) {
                result.push_back(algo);
            }
        }
    }
    return result;
}

}  // namespace

std::string_view benchmarkStatusName(BenchmarkStatus status) noexcept {
    switch (status) {
        case BenchmarkStatus::Ok:
            return "OK";
        case BenchmarkStatus::TimedOut:
            return "TimedOut";
        case BenchmarkStatus::Cancelled:
            return "Cancelled";
        case BenchmarkStatus::SkippedAfterTimeout:
            return "Skipped";
    }
    return "OK";
}

std::string_view distributionName(ArrayDistribution dist) noexcept {
    switch (dist) {
        case ArrayDistribution::Random:
            return "random";
        case ArrayDistribution::Sorted:
            return "sorted";
        case ArrayDistribution::Reversed:
            return "reversed";
        case ArrayDistribution::NearlySorted:
            return "nearly_sorted";
        case ArrayDistribution::ManyDuplicates:
            return "many_duplicates";
        case ArrayDistribution::OrganPipe:
            return "organ_pipe";
        case ArrayDistribution::AntiQuickSort:
            return "anti_quicksort";
    }
    return "random";
}

std::optional<ArrayDistribution> parseDistributionName(std::string_view name) noexcept {
    const std::string lower = toLowerAscii(name);
    if (lower == "random") return ArrayDistribution::Random;
    if (lower == "sorted") return ArrayDistribution::Sorted;
    if (lower == "reversed" || lower == "reverse") return ArrayDistribution::Reversed;
    if (lower == "nearly_sorted" || lower == "nearly-sorted" || lower == "nearlysorted")
        return ArrayDistribution::NearlySorted;
    if (lower == "many_duplicates" || lower == "many-duplicates" || lower == "duplicates")
        return ArrayDistribution::ManyDuplicates;
    if (lower == "organ_pipe" || lower == "organ-pipe" || lower == "organpipe")
        return ArrayDistribution::OrganPipe;
    if (lower == "anti_quicksort" || lower == "anti-quicksort" || lower == "antiquicksort" ||
        lower == "killer")
        return ArrayDistribution::AntiQuickSort;
    return std::nullopt;
}

BenchmarkReport BenchmarkEngine::run(const BenchmarkConfig& config, const CancelFlag& cancel,
                                     const BenchmarkProgressCallback& onProgress) {
    BenchmarkReport report{};
    report.config = config;

    const std::vector<ISortAlgorithm*> algos = resolveAlgorithms(config.algorithmIds);
    std::vector<std::size_t> sortedSizes = config.sizes;
    std::sort(sortedSizes.begin(), sortedSizes.end());
    sortedSizes.erase(std::unique(sortedSizes.begin(), sortedSizes.end()), sortedSizes.end());
    report.config.sizes = sortedSizes;

    const std::size_t totalSteps = algos.size() * sortedSizes.size();
    std::size_t completedSteps = 0;

    std::set<std::string> timedOutIds;
    std::unordered_map<std::string, std::vector<EmpiricalPoint>> timeSeries;
    std::unordered_map<std::string, std::vector<EmpiricalPoint>> opsSeries;

    for (std::size_t size : sortedSizes) {
        if (cancel.load(std::memory_order_relaxed)) {
            report.cancelled = true;
            break;
        }

        GeneratorConfig genCfg;
        genCfg.size = size;
        genCfg.minValue = config.minValue;
        genCfg.maxValue = config.maxValue;
        genCfg.distribution = config.distribution;
        genCfg.seed = config.seed;
        const std::vector<SortItem> baseArray = ArrayGenerator::generate(genCfg);

        for (ISortAlgorithm* algo : algos) {
            if (cancel.load(std::memory_order_relaxed)) {
                report.cancelled = true;
                break;
            }

            BenchmarkRow row{};
            row.algorithmId = std::string(algo->id());
            row.algorithmName = std::string(algo->name());
            row.size = size;

            if (timedOutIds.contains(row.algorithmId)) {
                row.status = BenchmarkStatus::SkippedAfterTimeout;
                row.metrics.cancelled = true;
            } else {
                // Every algorithm receives an independent copy of the exact same array.
                std::vector<SortItem> copy = baseArray;
                row.status = executeWithTimeout(*algo, copy, config.sortConfig, config.timeoutMs,
                                                cancel, row.metrics);
                if (row.status == BenchmarkStatus::TimedOut) {
                    timedOutIds.insert(row.algorithmId);
                } else if (row.status == BenchmarkStatus::Cancelled) {
                    report.cancelled = true;
                } else if (row.status == BenchmarkStatus::Ok && size >= 2) {
                    timeSeries[row.algorithmId].push_back(
                        EmpiricalPoint{static_cast<double>(size), row.metrics.elapsedMicroseconds});
                    const double ops = static_cast<double>(row.metrics.comparisons +
                                                           row.metrics.arrayAccesses);
                    opsSeries[row.algorithmId].push_back(
                        EmpiricalPoint{static_cast<double>(size), ops});
                }
            }

            report.rows.push_back(std::move(row));
            ++completedSteps;

            if (onProgress) {
                onProgress(BenchmarkProgress{completedSteps, totalSteps, std::string(algo->id()),
                                             size});
            }

            if (report.cancelled) {
                break;
            }
        }
    }

    // Compute Big-O fits per algorithm when >= 2 successful sizes were recorded.
    for (ISortAlgorithm* algo : algos) {
        const std::string id(algo->id());
        const auto itTime = timeSeries.find(id);
        const auto itOps = opsSeries.find(id);
        AlgorithmComplexitySummary summary{};
        summary.algorithmId = id;
        summary.algorithmName = std::string(algo->name());
        if (itTime != timeSeries.end()) {
            summary.timeFit = ComplexityFitter::fit(itTime->second);
        }
        if (itOps != opsSeries.end()) {
            summary.opsFit = ComplexityFitter::fit(itOps->second);
        }
        if (summary.timeFit.valid || summary.opsFit.valid) {
            report.complexityFits.push_back(std::move(summary));
        }
    }

    return report;
}

SpeedupReport BenchmarkEngine::runSpeedupExperiment(std::size_t size,
                                                    ArrayDistribution distribution,
                                                    std::uint64_t seed, int timeoutMs,
                                                    const CancelFlag& cancel,
                                                    std::vector<int> threadCounts, int minValue,
                                                    int maxValue) {
    SpeedupReport report{};
    report.size = size;
    report.distribution = distribution;
    report.seed = seed;

    ISortAlgorithm* parallelMerge = AlgorithmRegistry::findById("parallel_merge");
    if (parallelMerge == nullptr) {
        return report;
    }

    if (threadCounts.empty()) {
        threadCounts = {1, 2, 4, 8};
    }

    GeneratorConfig genCfg;
    genCfg.size = size;
    genCfg.minValue = minValue;
    genCfg.maxValue = maxValue;
    genCfg.distribution = distribution;
    genCfg.seed = seed;
    const std::vector<SortItem> baseArray = ArrayGenerator::generate(genCfg);

    double t1 = 0.0;
    for (int threads : threadCounts) {
        if (cancel.load(std::memory_order_relaxed)) {
            break;
        }
        if (threads < 1) threads = 1;

        SortConfig sortCfg{};
        sortCfg.seed = seed;
        sortCfg.threadCount = threads;

        std::vector<SortItem> copy = baseArray;
        SpeedupPoint point{};
        point.threads = threads;
        point.status =
            executeWithTimeout(*parallelMerge, copy, sortCfg, timeoutMs, cancel, point.metrics);
        point.elapsedMicroseconds = point.metrics.elapsedMicroseconds;

        if (point.status == BenchmarkStatus::Ok) {
            if (threads == 1 || t1 <= 0.0) {
                if (threads == 1) {
                    t1 = point.elapsedMicroseconds;
                }
            }
            if (t1 > 0.0 && point.elapsedMicroseconds > 0.0) {
                point.speedup = t1 / point.elapsedMicroseconds;
                point.efficiency = point.speedup / static_cast<double>(threads);
            } else {
                point.speedup = 1.0;
                point.efficiency = 1.0 / static_cast<double>(threads);
            }
        } else {
            point.speedup = 0.0;
            point.efficiency = 0.0;
        }

        report.points.push_back(point);
    }

    // If threads=1 wasn't first in threadCounts, normalize against the 1-thread point if present.
    if (t1 > 0.0) {
        for (SpeedupPoint& p : report.points) {
            if (p.status == BenchmarkStatus::Ok && p.elapsedMicroseconds > 0.0) {
                p.speedup = t1 / p.elapsedMicroseconds;
                p.efficiency = p.speedup / static_cast<double>(p.threads);
            }
        }
    }

    return report;
}

}  // namespace sortlab
