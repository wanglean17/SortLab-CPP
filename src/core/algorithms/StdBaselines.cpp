#include "core/algorithms/StdBaselines.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "core/MemoryTracker.h"
#include "core/SortVerifier.h"

namespace sortlab {

namespace {

template <class SortFn>
void runBaselineVisualImpl(std::vector<SortItem>& items, EventLog& log, SortMetrics& metrics,
                           SortFn&& sortFn) {
    metrics.reset();
    log.begin(items);

    std::vector<SortItem> working = items;
    std::uint64_t comps = 0;

    MemoryTracker tracker;
    const auto t0 = std::chrono::steady_clock::now();
    {
        ScopedMemoryTracking scope(tracker);
        sortFn(working, comps);
    }
    const auto t1 = std::chrono::steady_clock::now();

    if (!working.empty()) {
        log.highlightLine(0);
        for (std::size_t i = 0; i < working.size(); ++i) {
            items[i] = working[i];
            log.write(static_cast<int>(i), working[i]);
            log.markSorted(static_cast<int>(i));
        }
        log.highlightLine(-1);
    }

    metrics.comparisons = comps;
    metrics.arrayAccesses = comps * 2 + working.size();
    metrics.peakExtraBytes = tracker.peakBytes();
    metrics.elapsedMicroseconds =
        std::chrono::duration<double, std::micro>(t1 - t0).count();
    metrics.isSorted = sortlab::isSorted(items);
    metrics.isStable = sortlab::isStable(items);
}

template <class SortFn>
void runBaselineBenchmarkImpl(std::vector<SortItem>& items, SortMetrics& metrics,
                              const CancelFlag& cancel, SortFn&& sortFn) {
    metrics.reset();
    if (cancel.load(std::memory_order_relaxed)) {
        metrics.cancelled = true;
        return;
    }

    std::uint64_t comps = 0;
    MemoryTracker tracker;
    const auto t0 = std::chrono::steady_clock::now();
    {
        ScopedMemoryTracking scope(tracker);
        sortFn(items, comps);
    }
    const auto t1 = std::chrono::steady_clock::now();

    metrics.comparisons = comps;
    metrics.arrayAccesses = comps * 2;
    metrics.peakExtraBytes = tracker.peakBytes();
    metrics.elapsedMicroseconds =
        std::chrono::duration<double, std::micro>(t1 - t0).count();
    metrics.isSorted = sortlab::isSorted(items);
    metrics.isStable = sortlab::isStable(items);
}

}  // namespace

std::string_view StdSortBaseline::pseudocode() const {
    return "std::sort(A.begin(), A.end(), byValue)";
}

std::string_view StdSortBaseline::cppSnippet() const {
    return "std::sort(a.begin(), a.end(), [](const SortItem& lhs, const SortItem& rhs) {\n"
           "    return lhs.value < rhs.value;\n"
           "});";
}

void StdSortBaseline::runVisual(std::vector<SortItem>& items,
                                [[maybe_unused]] const SortConfig& config, EventLog& log,
                                SortMetrics& metrics) {
    runBaselineVisualImpl(items, log, metrics, [](std::vector<SortItem>& v, std::uint64_t& comps) {
        std::sort(v.begin(), v.end(), [&comps](const SortItem& lhs, const SortItem& rhs) noexcept {
            ++comps;
            return lhs.value < rhs.value;
        });
    });
}

void StdSortBaseline::runBenchmark(std::vector<SortItem>& items,
                                   [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                                   const CancelFlag& cancel) {
    runBaselineBenchmarkImpl(items, metrics, cancel,
                             [](std::vector<SortItem>& v, std::uint64_t& comps) {
                                 std::sort(v.begin(), v.end(),
                                           [&comps](const SortItem& lhs,
                                                    const SortItem& rhs) noexcept {
                                               ++comps;
                                               return lhs.value < rhs.value;
                                           });
                             });
}

std::string_view StdStableSortBaseline::pseudocode() const {
    return "std::stable_sort(A.begin(), A.end(), byValue)";
}

std::string_view StdStableSortBaseline::cppSnippet() const {
    return "std::stable_sort(a.begin(), a.end(), [](const SortItem& lhs, const SortItem& rhs) {\n"
           "    return lhs.value < rhs.value;\n"
           "});";
}

void StdStableSortBaseline::runVisual(std::vector<SortItem>& items,
                                      [[maybe_unused]] const SortConfig& config, EventLog& log,
                                      SortMetrics& metrics) {
    runBaselineVisualImpl(items, log, metrics, [](std::vector<SortItem>& v, std::uint64_t& comps) {
        std::stable_sort(v.begin(), v.end(),
                         [&comps](const SortItem& lhs, const SortItem& rhs) noexcept {
                             ++comps;
                             return lhs.value < rhs.value;
                         });
    });
}

void StdStableSortBaseline::runBenchmark(std::vector<SortItem>& items,
                                         [[maybe_unused]] const SortConfig& config,
                                         SortMetrics& metrics, const CancelFlag& cancel) {
    runBaselineBenchmarkImpl(items, metrics, cancel,
                             [](std::vector<SortItem>& v, std::uint64_t& comps) {
                                 std::stable_sort(v.begin(), v.end(),
                                                  [&comps](const SortItem& lhs,
                                                           const SortItem& rhs) noexcept {
                                                      ++comps;
                                                      return lhs.value < rhs.value;
                                                  });
                             });
}

}  // namespace sortlab
