#include "core/algorithms/BubbleSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void bubbleSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    for (std::size_t i = 0; i + 1 < n; ++i) {
        if (ctx.checkCancelNow()) return;
        const std::size_t bound = n - 1 - i;
        ctx.setRange(0, static_cast<int>(bound));
        ctx.highlightLine(0);

        bool swapped = false;
        ctx.highlightLine(1);
        ctx.highlightLine(2);
        for (std::size_t j = 0; j < bound; ++j) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(3);
            if (ctx.greater(j, j + 1)) {
                ctx.highlightLine(4);
                ctx.swap(j, j + 1);
                swapped = true;
            }
        }
        ctx.markSorted(bound);
        ctx.highlightLine(5);
        if (!swapped) {
            if (bound > 0) {
                ctx.markRangeSorted(0, bound - 1);
            }
            return;
        }
    }
    ctx.markSorted(0);
}

}  // namespace

std::string_view BubbleSort::pseudocode() const {
    return "for i = 0 .. n - 2:\n"
           "  swapped = false\n"
           "  for j = 0 .. n - 2 - i:\n"
           "    if A[j] > A[j + 1]:\n"
           "      swap(A[j], A[j + 1]); swapped = true\n"
           "  if not swapped: break";
}

std::string_view BubbleSort::cppSnippet() const {
    return "for (size_t i = 0; i + 1 < n; ++i) {\n"
           "  bool swapped = false;\n"
           "  for (size_t j = 0; j + 1 < n - i; ++j) {\n"
           "    if (a[j] > a[j + 1]) {\n"
           "      std::swap(a[j], a[j + 1]);\n"
           "      swapped = true;\n"
           "    }\n"
           "  }\n"
           "  if (!swapped) break;\n"
           "}";
}

std::span<const int> BubbleSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 1, 2, 3, 4, 8};
    return kMap;
}

void BubbleSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                           EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { bubbleSortImpl(ctx); });
}

void BubbleSort::runBenchmark(std::vector<SortItem>& items,
                              [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                              const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { bubbleSortImpl(ctx); });
}

}  // namespace sortlab
