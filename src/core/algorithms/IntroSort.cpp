#include "core/algorithms/IntroSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

constexpr std::size_t kInsertionCutoff = 16;

std::size_t floorLog2(std::size_t n) noexcept {
    std::size_t log = 0;
    while (n > 1) {
        n >>= 1u;
        ++log;
    }
    return log;
}

template <bool Visual>
void insertionSortRange(detail::SortContext<Visual>& ctx, std::size_t lo, std::size_t hi) {
    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.setPivot(-1);
    ctx.highlightLine(1);

    for (std::size_t i = lo + 1; i <= hi; ++i) {
        if (ctx.checkCancelNow()) return;
        const SortItem key = ctx.read(i);
        std::size_t j = i;
        while (j > lo) {
            if (ctx.shouldCancel()) return;
            SortItem prev{};
            if (ctx.readAndCompareGreaterThanKey(j - 1, j, key.value, prev)) {
                ctx.write(j, prev);
                --j;
            } else {
                break;
            }
        }
        if (j != i) {
            ctx.write(j, key);
        }
    }
}

template <bool Visual>
void siftDownRange(detail::SortContext<Visual>& ctx, std::size_t lo, std::size_t len,
                   std::size_t root) {
    while (true) {
        if (ctx.shouldCancel()) return;
        const std::size_t left = 2 * root + 1;
        if (left >= len) break;

        std::size_t largest = root;
        if (ctx.greater(lo + left, lo + largest)) {
            largest = left;
        }
        const std::size_t right = left + 1;
        if (right < len && ctx.greater(lo + right, lo + largest)) {
            largest = right;
        }
        if (largest == root) break;

        ctx.swap(lo + root, lo + largest);
        root = largest;
    }
}

template <bool Visual>
void heapSortRange(detail::SortContext<Visual>& ctx, std::size_t lo, std::size_t hi) {
    const std::size_t len = hi - lo + 1;
    if (len <= 1) return;

    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.setPivot(-1);
    ctx.highlightLine(2);

    for (std::size_t i = len / 2; i > 0; --i) {
        if (ctx.checkCancelNow()) return;
        siftDownRange(ctx, lo, len, i - 1);
    }

    for (std::size_t end = len - 1; end > 0; --end) {
        if (ctx.checkCancelNow()) return;
        ctx.swap(lo, lo + end);
        siftDownRange(ctx, lo, end, 0);
    }
}

template <bool Visual>
std::size_t partitionHoareMedian3(detail::SortContext<Visual>& ctx, std::size_t lo,
                                  std::size_t hi) {
    const std::size_t mid = lo + (hi - lo) / 2;
    ctx.highlightLine(3);

    // Sort (lo, mid, hi) so items[lo] <= items[mid] <= items[hi].
    if (ctx.greater(lo, mid)) ctx.swap(lo, mid);
    if (ctx.greater(lo, hi)) ctx.swap(lo, hi);
    if (ctx.greater(mid, hi)) ctx.swap(mid, hi);

    std::size_t pivotVis = mid;
    const int pivotValue = ctx.readValue(mid);
    ctx.setPivot(static_cast<int>(pivotVis));
    ctx.highlightLine(4);

    std::size_t i = lo;
    std::size_t j = hi;
    while (true) {
        while (true) {
            if (ctx.shouldCancel()) return j;
            ctx.recordAuxCompare(i, pivotVis);
            if (ctx.readValue(i) < pivotValue) {
                ++i;
            } else {
                break;
            }
        }
        while (true) {
            if (ctx.shouldCancel()) return j;
            ctx.recordAuxCompare(j, pivotVis);
            if (ctx.readValue(j) > pivotValue) {
                --j;
            } else {
                break;
            }
        }
        if (i >= j) {
            return j;
        }
        ctx.swap(i, j);
        if (pivotVis == i) {
            pivotVis = j;
            ctx.setPivot(static_cast<int>(pivotVis));
        } else if (pivotVis == j) {
            pivotVis = i;
            ctx.setPivot(static_cast<int>(pivotVis));
        }
        ++i;
        --j;
    }
}

template <bool Visual>
void introSortLoop(detail::SortContext<Visual>& ctx, std::size_t lo, std::size_t hi,
                   std::size_t depthLimit) {
    while (hi > lo) {
        if (ctx.checkCancelNow()) return;
        const std::size_t len = hi - lo + 1;
        ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
        ctx.highlightLine(0);

        if (len <= kInsertionCutoff) {
            insertionSortRange(ctx, lo, hi);
            return;
        }
        if (depthLimit == 0) {
            heapSortRange(ctx, lo, hi);
            return;
        }

        const std::size_t p = partitionHoareMedian3(ctx, lo, hi);
        if (ctx.checkCancelNow()) return;

        --depthLimit;
        // Recurse on the smaller half, iterate on the larger half to bound stack depth.
        const std::size_t leftLen = p - lo + 1;
        const std::size_t rightLen = hi - p;
        ctx.highlightLine(5);
        if (leftLen < rightLen) {
            introSortLoop(ctx, lo, p, depthLimit);
            lo = p + 1;
        } else {
            introSortLoop(ctx, p + 1, hi, depthLimit);
            hi = p;
        }
    }
}

template <bool Visual>
void introSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    const std::size_t maxDepth = 2 * floorLog2(n);
    introSortLoop(ctx, 0, n - 1, maxDepth);
    if (!ctx.checkCancelNow()) {
        ctx.markRangeSorted(0, n - 1);
    }
}

}  // namespace

std::string_view IntroSort::pseudocode() const {
    return "if hi - lo + 1 <= 16: insertionSort(lo, hi); return\n"
           "insertionSort(lo, hi) on small partition\n"
           "if depthLimit == 0: heapSort(lo, hi); return\n"
           "pivot = medianOfThree(lo, mid, hi)\n"
           "p = hoarePartition(lo, hi, pivot)\n"
           "recurse on smaller side with depthLimit - 1, loop on larger";
}

std::string_view IntroSort::cppSnippet() const {
    return "void introSort(std::vector<int>& a, size_t lo, size_t hi, size_t depth) {\n"
           "    while (hi > lo) {\n"
           "        if (hi - lo + 1 <= 16) { insertionSort(a, lo, hi); return; }\n"
           "        if (depth == 0) { heapSort(a, lo, hi); return; }\n"
           "        size_t p = partitionHoareMedian3(a, lo, hi);\n"
           "        --depth;\n"
           "        if (p - lo < hi - p) { introSort(a, lo, p, depth); lo = p + 1; }\n"
           "        else                 { introSort(a, p + 1, hi, depth); hi = p; }\n"
           "    }\n"
           "}";
}

void IntroSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { introSortImpl(ctx); });
}

void IntroSort::runBenchmark(std::vector<SortItem>& items,
                             [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                             const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { introSortImpl(ctx); });
}

}  // namespace sortlab
