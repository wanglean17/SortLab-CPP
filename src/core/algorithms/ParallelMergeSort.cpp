#include "core/algorithms/ParallelMergeSort.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>

#include "core/MemoryTracker.h"
#include "core/SortVerifier.h"
#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

constexpr std::size_t kParallelCutoff = 2048;

// ---------- Visual mode (deterministic sequential for reversible EventLog) ----------

void visualMergeRanges(detail::SortContext<true>& ctx, TrackedVector<SortItem>& aux,
                       std::size_t lo, std::size_t mid, std::size_t hi) {
    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.highlightLine(3);

    for (std::size_t k = lo; k <= hi; ++k) {
        aux[k] = ctx.read(k);
    }

    const bool isRoot = (lo == 0 && hi + 1 == ctx.size());
    std::size_t i = lo;
    std::size_t j = mid + 1;
    std::size_t out = lo;

    while (i <= mid && j <= hi) {
        ctx.highlightLine(4);
        ctx.recordAuxCompare(i, j);
        ctx.highlightLine(5);
        if (aux[i].value <= aux[j].value) {
            ctx.write(out, aux[i++]);
        } else {
            ctx.write(out, aux[j++]);
        }
        if (isRoot) ctx.markSorted(out);
        ++out;
    }

    ctx.highlightLine(6);
    while (i <= mid) {
        ctx.write(out, aux[i++]);
        if (isRoot) ctx.markSorted(out);
        ++out;
    }
    while (j <= hi) {
        ctx.write(out, aux[j++]);
        if (isRoot) ctx.markSorted(out);
        ++out;
    }
}

void visualMergeSortRec(detail::SortContext<true>& ctx, TrackedVector<SortItem>& aux,
                        std::size_t lo, std::size_t hi) {
    ctx.highlightLine(0);
    if (lo >= hi) return;

    const std::size_t mid = lo + (hi - lo) / 2;
    ctx.highlightLine(1);
    visualMergeSortRec(ctx, aux, lo, mid);

    ctx.highlightLine(2);
    visualMergeSortRec(ctx, aux, mid + 1, hi);

    visualMergeRanges(ctx, aux, lo, mid, hi);
}

// ---------- Benchmark mode (true std::thread parallelism, race-free metrics) ----------

struct ThreadLocalCounters {
    std::uint64_t comparisons = 0;
    std::uint64_t arrayAccesses = 0;
    std::uint32_t pollCounter = 0;
    bool cancelled = false;

    bool shouldCancel(const CancelFlag& cancel) noexcept {
        if (cancelled) return true;
        if ((++pollCounter & 0x3FFu) == 0u && cancel.load(std::memory_order_relaxed)) {
            cancelled = true;
            return true;
        }
        return false;
    }

    void mergeFrom(const ThreadLocalCounters& other) noexcept {
        comparisons += other.comparisons;
        arrayAccesses += other.arrayAccesses;
        cancelled = cancelled || other.cancelled;
    }
};

void parallelMergeRanges(std::vector<SortItem>& items, TrackedVector<SortItem>& aux,
                         std::size_t lo, std::size_t mid, std::size_t hi,
                         ThreadLocalCounters& counters, const CancelFlag& cancel) {
    for (std::size_t k = lo; k <= hi; ++k) {
        if (counters.shouldCancel(cancel)) return;
        aux[k] = items[k];
        ++counters.arrayAccesses;
    }

    std::size_t i = lo;
    std::size_t j = mid + 1;
    std::size_t out = lo;

    while (i <= mid && j <= hi) {
        if (counters.shouldCancel(cancel)) return;
        ++counters.comparisons;
        if (aux[i].value <= aux[j].value) {
            items[out++] = aux[i++];
        } else {
            items[out++] = aux[j++];
        }
        ++counters.arrayAccesses;
    }
    while (i <= mid) {
        if (counters.shouldCancel(cancel)) return;
        items[out++] = aux[i++];
        ++counters.arrayAccesses;
    }
    while (j <= hi) {
        if (counters.shouldCancel(cancel)) return;
        items[out++] = aux[j++];
        ++counters.arrayAccesses;
    }
}

void parallelMergeSortRec(std::vector<SortItem>& items, TrackedVector<SortItem>& aux,
                          std::size_t lo, std::size_t hi, int threads,
                          ThreadLocalCounters& counters, const CancelFlag& cancel,
                          MemoryTracker& tracker) {
    if (lo >= hi) return;
    if (cancel.load(std::memory_order_relaxed)) {
        counters.cancelled = true;
        return;
    }

    const std::size_t mid = lo + (hi - lo) / 2;
    const std::size_t len = hi - lo + 1;

    if (threads > 1 && len >= kParallelCutoff) {
        const int leftThreads = threads / 2;
        const int rightThreads = threads - leftThreads;
        ThreadLocalCounters leftCounters{};

        std::thread leftWorker([&, lo, mid, leftThreads]() {
            ScopedMemoryTracking threadScope(tracker);
            parallelMergeSortRec(items, aux, lo, mid, leftThreads, leftCounters, cancel, tracker);
        });

        parallelMergeSortRec(items, aux, mid + 1, hi, rightThreads, counters, cancel, tracker);
        leftWorker.join();
        counters.mergeFrom(leftCounters);
    } else {
        parallelMergeSortRec(items, aux, lo, mid, 1, counters, cancel, tracker);
        if (counters.cancelled) return;
        parallelMergeSortRec(items, aux, mid + 1, hi, 1, counters, cancel, tracker);
    }

    if (counters.cancelled) return;
    parallelMergeRanges(items, aux, lo, mid, hi, counters, cancel);
}

}  // namespace

std::string_view ParallelMergeSort::pseudocode() const {
    return "if lo >= hi: return\n"
           "mid = (lo+hi)/2; spawn thread for [lo..mid]\n"
           "sort [mid+1..hi] on current thread; join\n"
           "copy A[lo..hi] into aux[lo..hi]\n"
           "while i <= mid and j <= hi: compare aux[i], aux[j]\n"
           "  A[k++] = min(aux[i], aux[j])\n"
           "copy remaining tail into A";
}

std::string_view ParallelMergeSort::cppSnippet() const {
    return "void pMergeSort(Vec& a, Vec& aux,\n"
           "                size_t lo, size_t hi, int t) {\n"
           "  if (lo >= hi) return;\n"
           "  size_t mid = lo + (hi - lo) / 2;\n"
           "  if (t > 1 && hi - lo + 1 >= 2048) {\n"
           "    std::thread w(pMergeSort, ref(a), ref(aux),\n"
           "                  lo, mid, t / 2);\n"
           "    pMergeSort(a, aux, mid + 1, hi, t - t / 2);\n"
           "    w.join();\n"
           "  } else {\n"
           "    pMergeSort(a, aux, lo, mid, 1);\n"
           "    pMergeSort(a, aux, mid + 1, hi, 1);\n"
           "  }\n"
           "  for (size_t k = lo; k <= hi; ++k) aux[k] = a[k];\n"
           "  size_t i = lo, j = mid + 1, k = lo;\n"
           "  while (i <= mid && j <= hi)\n"
           "    a[k++] = (aux[i]<=aux[j]) ? aux[i++] : aux[j++];\n"
           "  while (i <= mid) a[k++] = aux[i++];\n"
           "  while (j <= hi)  a[k++] = aux[j++];\n"
           "}";
}

std::span<const int> ParallelMergeSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {2, 5, 7, 13, 15, 16, 17};
    return kMap;
}

void ParallelMergeSort::runVisual(std::vector<SortItem>& items,
                                  [[maybe_unused]] const SortConfig& config, EventLog& log,
                                  SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](detail::SortContext<true>& ctx) {
        const std::size_t n = ctx.size();
        if (n == 0) return;
        if (n == 1) {
            ctx.markSorted(0);
            return;
        }
        TrackedVector<SortItem> aux(n);
        visualMergeSortRec(ctx, aux, 0, n - 1);
    });
}

void ParallelMergeSort::runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                                     SortMetrics& metrics, const CancelFlag& cancel) {
    metrics.reset();
    if (cancel.load(std::memory_order_relaxed)) {
        metrics.cancelled = true;
        return;
    }

    int threads = config.threadCount;
    if (threads < 1) threads = 1;
    if (threads > 16) threads = 16;

    MemoryTracker tracker;
    ThreadLocalCounters counters{};
    const auto t0 = std::chrono::steady_clock::now();
    {
        ScopedMemoryTracking scope(tracker);
        const std::size_t n = items.size();
        if (n > 1) {
            TrackedVector<SortItem> aux(n);
            parallelMergeSortRec(items, aux, 0, n - 1, threads, counters, cancel, tracker);
        }
    }
    const auto t1 = std::chrono::steady_clock::now();

    metrics.comparisons = counters.comparisons;
    metrics.swaps = 0;
    metrics.arrayAccesses = counters.arrayAccesses;
    metrics.cancelled = counters.cancelled;
    metrics.peakExtraBytes = tracker.peakBytes();
    metrics.elapsedMicroseconds = std::chrono::duration<double, std::micro>(t1 - t0).count();
    if (!metrics.cancelled) {
        metrics.isSorted = sortlab::isSorted(items);
        metrics.isStable = sortlab::isStable(items);
    }
}

}  // namespace sortlab
