#include "core/algorithms/TimSort.h"

#include <cstddef>

#include "core/MemoryTracker.h"
#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

struct TimRun {
    std::size_t start = 0;
    std::size_t len = 0;
};

std::size_t computeMinRun(std::size_t n) noexcept {
    std::size_t r = 0;
    while (n >= 64) {
        r |= (n & 1u);
        n >>= 1u;
    }
    return n + r;
}

template <bool Visual>
void insertionSortRun(detail::SortContext<Visual>& ctx, std::size_t lo, std::size_t hi,
                      std::size_t start) {
    if (start <= lo) start = lo + 1;
    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.highlightLine(2);

    for (std::size_t i = start; i <= hi; ++i) {
        if (ctx.checkCancelNow()) return;
        const SortItem key = ctx.read(i);
        std::size_t j = i;
        while (j > lo) {
            if (ctx.shouldCancel()) return;
            SortItem prev{};
            // Strict '>' keeps equal keys in their original order (stability).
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
void mergeTwoRuns(detail::SortContext<Visual>& ctx, TrackedVector<SortItem>& tmp,
                  std::size_t lo, std::size_t mid, std::size_t hi) {
    const std::size_t lenLeft = mid - lo + 1;
    const std::size_t lenRight = hi - mid;
    if (lenLeft == 0 || lenRight == 0) return;

    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.highlightLine(4);

    if (lenLeft <= lenRight) {
        tmp.resize(lenLeft);
        for (std::size_t k = 0; k < lenLeft; ++k) {
            if (ctx.shouldCancel()) return;
            tmp[k] = ctx.read(lo + k);
        }

        std::size_t i = 0;
        std::size_t j = mid + 1;
        std::size_t out = lo;
        SortItem rightItem = ctx.read(j);

        while (i < lenLeft && j <= hi) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(4);
            ctx.recordAuxCompare(lo + i, j);
            ctx.highlightLine(5);
            if (tmp[i].value <= rightItem.value) {
                ctx.write(out++, tmp[i++]);
            } else {
                ctx.write(out++, rightItem);
                ++j;
                if (j <= hi) {
                    rightItem = ctx.read(j);
                }
            }
        }
        ctx.highlightLine(5);
        while (i < lenLeft) {
            if (ctx.shouldCancel()) return;
            ctx.write(out++, tmp[i++]);
        }
    } else {
        tmp.resize(lenRight);
        for (std::size_t k = 0; k < lenRight; ++k) {
            if (ctx.shouldCancel()) return;
            tmp[k] = ctx.read(mid + 1 + k);
        }

        std::size_t leftRem = lenLeft;
        std::size_t rightRem = lenRight;
        std::size_t out = hi;
        SortItem leftItem = ctx.read(lo + leftRem - 1);

        while (leftRem > 0 && rightRem > 0) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(4);
            ctx.recordAuxCompare(lo + leftRem - 1, mid + rightRem);
            // Strict '>' puts the right element at the higher index on ties (stability).
            ctx.highlightLine(5);
            if (leftItem.value > tmp[rightRem - 1].value) {
                ctx.write(out, leftItem);
                if (out > 0) --out;
                --leftRem;
                if (leftRem > 0) {
                    leftItem = ctx.read(lo + leftRem - 1);
                }
            } else {
                ctx.write(out, tmp[rightRem - 1]);
                if (out > 0) --out;
                --rightRem;
            }
        }
        ctx.highlightLine(5);
        while (rightRem > 0) {
            if (ctx.shouldCancel()) return;
            ctx.write(out, tmp[rightRem - 1]);
            if (out > 0) --out;
            --rightRem;
        }
    }
}

template <bool Visual>
void mergeAt(detail::SortContext<Visual>& ctx, TrackedVector<TimRun>& runs,
             TrackedVector<SortItem>& tmp, std::size_t idx) {
    const std::size_t lo = runs[idx].start;
    const std::size_t mid = lo + runs[idx].len - 1;
    const std::size_t hi = runs[idx + 1].start + runs[idx + 1].len - 1;
    mergeTwoRuns(ctx, tmp, lo, mid, hi);
    runs[idx].len += runs[idx + 1].len;
    runs.erase(runs.begin() + static_cast<std::ptrdiff_t>(idx + 1));
}

template <bool Visual>
void mergeCollapse(detail::SortContext<Visual>& ctx, TrackedVector<TimRun>& runs,
                   TrackedVector<SortItem>& tmp) {
    ctx.highlightLine(3);
    while (runs.size() > 1) {
        if (ctx.checkCancelNow()) return;
        std::size_t k = runs.size() - 2;
        const bool inv3 = (k >= 1 && runs[k - 1].len <= runs[k].len + runs[k + 1].len);
        const bool inv4 = (k >= 2 && runs[k - 2].len <= runs[k - 1].len + runs[k].len);
        if (inv3 || inv4) {
            if (runs[k - 1].len < runs[k + 1].len) {
                --k;
            }
            mergeAt(ctx, runs, tmp, k);
        } else if (runs[k].len <= runs[k + 1].len) {
            mergeAt(ctx, runs, tmp, k);
        } else {
            break;
        }
    }
}

template <bool Visual>
void mergeForceCollapse(detail::SortContext<Visual>& ctx, TrackedVector<TimRun>& runs,
                        TrackedVector<SortItem>& tmp) {
    ctx.highlightLine(6);
    while (runs.size() > 1) {
        if (ctx.checkCancelNow()) return;
        ctx.highlightLine(6);
        std::size_t k = runs.size() - 2;
        if (k > 0 && runs[k - 1].len < runs[k + 1].len) {
            --k;
        }
        mergeAt(ctx, runs, tmp, k);
    }
}

template <bool Visual>
void timSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    ctx.highlightLine(0);
    const std::size_t minRun = computeMinRun(n);

    TrackedVector<TimRun> runs;
    runs.reserve(64);
    TrackedVector<SortItem> tmp;

    std::size_t lo = 0;
    while (lo < n) {
        if (ctx.checkCancelNow()) return;
        ctx.highlightLine(1);

        std::size_t runHi = lo + 1;
        if (runHi < n) {
            if (ctx.less(runHi, lo)) {
                // Strictly descending run — reversing preserves stability (no equal adjacent keys).
                ++runHi;
                while (runHi < n && ctx.less(runHi, runHi - 1)) {
                    if (ctx.shouldCancel()) return;
                    ++runHi;
                }
                std::size_t l = lo;
                std::size_t r = runHi - 1;
                while (l < r) {
                    ctx.swap(l++, r--);
                }
            } else {
                // Non-decreasing run.
                ++runHi;
                while (runHi < n && !ctx.less(runHi, runHi - 1)) {
                    if (ctx.shouldCancel()) return;
                    ++runHi;
                }
            }
        }

        std::size_t runLen = runHi - lo;
        const std::size_t remaining = n - lo;
        if (runLen < minRun) {
            const std::size_t forced = (remaining < minRun) ? remaining : minRun;
            insertionSortRun(ctx, lo, lo + forced - 1, lo + runLen);
            if (ctx.checkCancelNow()) return;
            runLen = forced;
        }

        runs.push_back(TimRun{lo, runLen});
        mergeCollapse(ctx, runs, tmp);
        lo += runLen;
    }

    mergeForceCollapse(ctx, runs, tmp);
    if (!ctx.checkCancelNow()) {
        ctx.markRangeSorted(0, n - 1);
    }
}

}  // namespace

std::string_view TimSort::pseudocode() const {
    return "minRun = computeMinRun(n)\n"
           "find natural run (asc or desc -> reverse)\n"
           "if runLen < minRun: extend via InsertionSort\n"
           "push run; restore stack invariants\n"
           "merge adjacent runs: compare left & right\n"
           "  write smaller element into A\n"
           "force-merge remaining runs on stack";
}

std::string_view TimSort::cppSnippet() const {
    return "size_t minRun = computeMinRun(n);\n"
           "for (size_t lo = 0; lo < n; ) {\n"
           "  size_t len = detectAndReverseRun(a, lo, n);\n"
           "  if (len < minRun) {\n"
           "    len = std::min(minRun, n - lo);\n"
           "    insertionSort(a, lo, lo + len - 1);\n"
           "  }\n"
           "  runs.push_back({lo, len});\n"
           "  mergeCollapse(a, runs, tmp);\n"
           "  lo += len;\n"
           "}\n"
           "mergeForceCollapse(a, runs, tmp);\n"
           "// mergeRuns(lo, mid, hi):\n"
           "// while (i < lenL && j <= hi)\n"
           "//   a[out++] = (tmp[i]<=a[j]) ? tmp[i++] : a[j++];";
}

std::span<const int> TimSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 2, 5, 8, 13, 14, 11};
    return kMap;
}

void TimSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                        EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { timSortImpl(ctx); });
}

void TimSort::runBenchmark(std::vector<SortItem>& items,
                           [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                           const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { timSortImpl(ctx); });
}

}  // namespace sortlab
