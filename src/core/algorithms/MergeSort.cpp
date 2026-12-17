#include "core/algorithms/MergeSort.h"

#include <cstddef>

#include "core/MemoryTracker.h"
#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void mergeRanges(detail::SortContext<Visual>& ctx, TrackedVector<SortItem>& aux,
                 std::size_t lo, std::size_t mid, std::size_t hi) {
    ctx.setRange(static_cast<int>(lo), static_cast<int>(hi));
    ctx.highlightLine(3);

    for (std::size_t k = lo; k <= hi; ++k) {
        if (ctx.shouldCancel()) return;
        aux[k] = ctx.read(k);
    }

    const bool isRoot = (lo == 0 && hi + 1 == ctx.size());
    std::size_t i = lo;
    std::size_t j = mid + 1;
    std::size_t out = lo;

    while (i <= mid && j <= hi) {
        if (ctx.shouldCancel()) return;
        ctx.highlightLine(4);
        ctx.recordAuxCompare(i, j);
        // <= preserves relative order of equal keys (stability).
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
        if (ctx.shouldCancel()) return;
        ctx.write(out, aux[i++]);
        if (isRoot) ctx.markSorted(out);
        ++out;
    }
    while (j <= hi) {
        if (ctx.shouldCancel()) return;
        ctx.write(out, aux[j++]);
        if (isRoot) ctx.markSorted(out);
        ++out;
    }
}

template <bool Visual>
void mergeSortRec(detail::SortContext<Visual>& ctx, TrackedVector<SortItem>& aux,
                  std::size_t lo, std::size_t hi) {
    if (ctx.checkCancelNow()) return;
    ctx.highlightLine(0);
    if (lo >= hi) return;

    const std::size_t mid = lo + (hi - lo) / 2;
    ctx.highlightLine(1);
    mergeSortRec(ctx, aux, lo, mid);
    if (ctx.checkCancelNow()) return;

    ctx.highlightLine(2);
    mergeSortRec(ctx, aux, mid + 1, hi);
    if (ctx.checkCancelNow()) return;

    mergeRanges(ctx, aux, lo, mid, hi);
}

template <bool Visual>
void mergeSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    TrackedVector<SortItem> aux(n);
    mergeSortRec(ctx, aux, 0, n - 1);
}

}  // namespace

std::string_view MergeSort::pseudocode() const {
    return "if lo >= hi: return\n"
           "mid = (lo + hi) / 2; mergeSort(lo, mid)\n"
           "mergeSort(mid + 1, hi)\n"
           "copy A[lo..hi] into aux[lo..hi]\n"
           "while i <= mid and j <= hi: compare aux[i], aux[j]\n"
           "  A[k++] = min(aux[i], aux[j])\n"
           "copy remaining tail into A";
}

std::string_view MergeSort::cppSnippet() const {
    return "void mergeSort(Vec& a, Vec& aux,\n"
           "               size_t lo, size_t hi) {\n"
           "  if (lo >= hi) return;\n"
           "  size_t mid = lo + (hi - lo) / 2;\n"
           "  mergeSort(a, aux, lo, mid);\n"
           "  mergeSort(a, aux, mid + 1, hi);\n"
           "  for (size_t k = lo; k <= hi; ++k) aux[k] = a[k];\n"
           "  size_t i = lo, j = mid + 1, k = lo;\n"
           "  while (i <= mid && j <= hi)\n"
           "    a[k++] = (aux[i]<=aux[j]) ? aux[i++] : aux[j++];\n"
           "  while (i <= mid) a[k++] = aux[i++];\n"
           "  while (j <= hi)  a[k++] = aux[j++];\n"
           "}";
}

std::span<const int> MergeSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {2, 4, 5, 6, 8, 9, 10};
    return kMap;
}

void MergeSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { mergeSortImpl(ctx); });
}

void MergeSort::runBenchmark(std::vector<SortItem>& items,
                             [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                             const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { mergeSortImpl(ctx); });
}

}  // namespace sortlab
