#include "core/algorithms/QuickSort.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

int uniformPivotIndex(std::mt19937_64& rng, int lo, int hi) {
    const auto span = static_cast<std::uint64_t>(hi - lo) + 1u;
    constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t limit = kMax - (kMax % span);
    std::uint64_t x = rng();
    while (x >= limit) {
        x = rng();
    }
    return lo + static_cast<int>(x % span);
}

template <bool Visual>
int choosePivotIndex(detail::SortContext<Visual>& ctx, int lo, int hi,
                     PivotStrategy strategy, std::mt19937_64& rng) {
    switch (strategy) {
        case PivotStrategy::First:
            return lo;
        case PivotStrategy::Last:
            return hi;
        case PivotStrategy::Random:
            return uniformPivotIndex(rng, lo, hi);
        case PivotStrategy::MedianOfThree: {
            if (hi - lo < 2) return hi;
            const int mid = lo + (hi - lo) / 2;
            const auto ua = static_cast<std::size_t>(lo);
            const auto ub = static_cast<std::size_t>(mid);
            const auto uc = static_cast<std::size_t>(hi);
            if (ctx.less(ua, ub)) {
                if (ctx.less(ub, uc)) return mid;
                return ctx.less(ua, uc) ? hi : lo;
            }
            if (ctx.less(ua, uc)) return lo;
            return ctx.less(ub, uc) ? hi : mid;
        }
    }
    return hi;
}

template <bool Visual>
int partitionRange(detail::SortContext<Visual>& ctx, int lo, int hi,
                   PivotStrategy strategy, std::mt19937_64& rng) {
    ctx.highlightLine(1);
    const int pivotChoice = choosePivotIndex(ctx, lo, hi, strategy, rng);
    const auto uh = static_cast<std::size_t>(hi);
    if (pivotChoice != hi) {
        ctx.swap(static_cast<std::size_t>(pivotChoice), uh);
    }
    ctx.setPivot(hi);

    int i = lo;
    int j = hi - 1;
    while (true) {
        ctx.highlightLine(2);
        while (i <= j) {
            if (ctx.shouldCancel()) return lo;
            if (!ctx.less(static_cast<std::size_t>(i), uh)) break;
            ++i;
        }
        while (j >= i) {
            if (ctx.shouldCancel()) return lo;
            if (!ctx.greater(static_cast<std::size_t>(j), uh)) break;
            --j;
        }
        if (i >= j) {
            break;
        }
        ctx.highlightLine(3);
        ctx.swap(static_cast<std::size_t>(i), static_cast<std::size_t>(j));
        ++i;
        --j;
    }

    ctx.highlightLine(4);
    if (i != hi) {
        ctx.swap(static_cast<std::size_t>(i), uh);
    }
    ctx.setPivot(i);
    ctx.markSorted(static_cast<std::size_t>(i));
    return i;
}

template <bool Visual>
void quickSortRange(detail::SortContext<Visual>& ctx, int lo, int hi,
                    PivotStrategy strategy, std::mt19937_64& rng) {
    while (lo < hi) {
        if (ctx.checkCancelNow()) return;
        ctx.setRange(lo, hi);
        ctx.highlightLine(0);

        const int p = partitionRange(ctx, lo, hi, strategy, rng);
        if (ctx.checkCancelNow()) return;

        // Recurse into the smaller partition first -> worst-case stack depth <= log2(n).
        ctx.highlightLine(5);
        if (p - lo < hi - p) {
            quickSortRange(ctx, lo, p - 1, strategy, rng);
            lo = p + 1;
        } else {
            quickSortRange(ctx, p + 1, hi, strategy, rng);
            hi = p - 1;
        }
    }
    if (lo == hi && lo >= 0) {
        ctx.markSorted(static_cast<std::size_t>(lo));
    }
}

template <bool Visual>
void quickSortImpl(detail::SortContext<Visual>& ctx, const SortConfig& config) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }
    std::mt19937_64 rng(config.seed);
    quickSortRange(ctx, 0, static_cast<int>(n - 1), config.pivot, rng);
}

}  // namespace

std::string_view QuickSort::pseudocode() const {
    return "while lo < hi:\n"
           "    choose pivot in [lo..hi] and move to A[hi]\n"
           "    advance i right (A[i] < pivot), j left (A[j] > pivot)\n"
           "    if i < j: swap(A[i], A[j]); ++i; --j\n"
           "    swap(A[i], A[hi]); p = i\n"
           "    quickSort smaller partition, tail-loop on larger";
}

std::string_view QuickSort::cppSnippet() const {
    return "void quickSort(std::vector<int>& a, int lo, int hi) {\n"
           "    while (lo < hi) {\n"
           "        const int pivot = a[hi];\n"
           "        int i = lo, j = hi - 1;\n"
           "        while (true) {\n"
           "            while (i <= j && a[i] < pivot) ++i;\n"
           "            while (j >= i && a[j] > pivot) --j;\n"
           "            if (i >= j) break;\n"
           "            std::swap(a[i++], a[j--]);\n"
           "        }\n"
           "        std::swap(a[i], a[hi]);\n"
           "        if (i - lo < hi - i) { quickSort(a, lo, i - 1); lo = i + 1; }\n"
           "        else                 { quickSort(a, i + 1, hi); hi = i - 1; }\n"
           "    }\n"
           "}";
}

void QuickSort::runVisual(std::vector<SortItem>& items, const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [&](auto& ctx) { quickSortImpl(ctx, config); });
}

void QuickSort::runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                             SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [&](auto& ctx) { quickSortImpl(ctx, config); });
}

}  // namespace sortlab
