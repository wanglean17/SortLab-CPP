#include "core/algorithms/CombSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void combSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    ctx.setRange(0, static_cast<int>(n - 1));
    std::size_t gap = n;
    bool swapped = true;

    while (gap > 1 || swapped) {
        if (ctx.checkCancelNow()) return;
        ctx.highlightLine(0);
        gap = (gap * 10) / 13;
        if (gap < 1) gap = 1;
        if ((gap == 9 || gap == 10) && n > 11) gap = 11;  // Comb Sort-11 rule

        swapped = false;
        ctx.highlightLine(1);
        ctx.highlightLine(2);
        for (std::size_t i = 0; i + gap < n; ++i) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(3);
            if (ctx.greater(i, i + gap)) {
                ctx.highlightLine(4);
                ctx.swap(i, i + gap);
                swapped = true;
            }
        }
    }

    ctx.markRangeSorted(0, n - 1);
}

}  // namespace

std::string_view CombSort::pseudocode() const {
    return "while gap > 1 or swapped:\n"
           "  gap = max(1, floor(gap / 1.3)); swapped = false\n"
           "  for i = 0 .. n - 1 - gap:\n"
           "    if A[i] > A[i + gap]:\n"
           "      swap(A[i], A[i + gap]); swapped = true";
}

std::string_view CombSort::cppSnippet() const {
    return "size_t gap = n; bool swapped = true;\n"
           "while (gap > 1 || swapped) {\n"
           "  gap = std::max<size_t>(1, gap * 10 / 13);\n"
           "  swapped = false;\n"
           "  for (size_t i = 0; i + gap < n; ++i) {\n"
           "    if (a[i] > a[i + gap]) {\n"
           "      std::swap(a[i], a[i + gap]);\n"
           "      swapped = true;\n"
           "    }\n"
           "  }\n"
           "}";
}

std::span<const int> CombSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {1, 2, 4, 5, 6};
    return kMap;
}

void CombSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                         EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { combSortImpl(ctx); });
}

void CombSort::runBenchmark(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                            SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { combSortImpl(ctx); });
}

}  // namespace sortlab
