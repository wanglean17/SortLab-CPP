#include "core/algorithms/SelectionSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void selectionSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    for (std::size_t i = 0; i + 1 < n; ++i) {
        if (ctx.checkCancelNow()) return;
        ctx.setRange(static_cast<int>(i), static_cast<int>(n - 1));
        ctx.highlightLine(0);

        std::size_t minIdx = i;
        ctx.setPivot(static_cast<int>(minIdx));
        ctx.highlightLine(1);

        for (std::size_t j = i + 1; j < n; ++j) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(2);
            if (ctx.less(j, minIdx)) {
                minIdx = j;
                ctx.highlightLine(3);
                ctx.setPivot(static_cast<int>(minIdx));
            }
        }

        ctx.highlightLine(4);
        if (minIdx != i) {
            ctx.swap(i, minIdx);
        }
        ctx.setPivot(-1);
        ctx.markSorted(i);
    }
    ctx.markSorted(n - 1);
}

}  // namespace

std::string_view SelectionSort::pseudocode() const {
    return "for i = 0 .. n - 2:\n"
           "  minIdx = i\n"
           "  for j = i + 1 .. n - 1: if A[j] < A[minIdx]:\n"
           "    minIdx = j\n"
           "  if minIdx != i: swap(A[i], A[minIdx])";
}

std::string_view SelectionSort::cppSnippet() const {
    return "for (size_t i = 0; i + 1 < n; ++i) {\n"
           "  size_t minIdx = i;\n"
           "  for (size_t j = i + 1; j < n; ++j) {\n"
           "    if (a[j] < a[minIdx])\n"
           "      minIdx = j;\n"
           "  }\n"
           "  if (minIdx != i) std::swap(a[i], a[minIdx]);\n"
           "}";
}

std::span<const int> SelectionSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 1, 3, 4, 6};
    return kMap;
}

void SelectionSort::runVisual(std::vector<SortItem>& items,
                              [[maybe_unused]] const SortConfig& config, EventLog& log,
                              SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { selectionSortImpl(ctx); });
}

void SelectionSort::runBenchmark(std::vector<SortItem>& items,
                                 [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                                 const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { selectionSortImpl(ctx); });
}

}  // namespace sortlab
