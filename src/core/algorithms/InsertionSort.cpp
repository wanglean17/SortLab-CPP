#include "core/algorithms/InsertionSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void insertionSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    for (std::size_t i = 1; i < n; ++i) {
        if (ctx.checkCancelNow()) return;
        ctx.setRange(0, static_cast<int>(i));
        ctx.highlightLine(0);

        const SortItem key = ctx.read(i);
        std::size_t hole = i;
        ctx.highlightLine(1);

        while (hole > 0) {
            if (ctx.shouldCancel()) return;
            ctx.highlightLine(2);
            SortItem leftItem{};
            if (!ctx.readAndCompareGreaterThanKey(hole - 1, hole, key.value, leftItem)) {
                break;
            }
            ctx.highlightLine(3);
            ctx.write(hole, leftItem);
            --hole;
        }

        ctx.highlightLine(4);
        if (hole != i) {
            ctx.write(hole, key);
        }
    }
    ctx.markRangeSorted(0, n - 1);
}

}  // namespace

std::string_view InsertionSort::pseudocode() const {
    return "for i = 1 .. n - 1:\n"
           "  key = A[i]; hole = i\n"
           "  while hole > 0 and A[hole - 1] > key:\n"
           "    A[hole] = A[hole - 1]; hole--\n"
           "  A[hole] = key";
}

std::string_view InsertionSort::cppSnippet() const {
    return "for (size_t i = 1; i < n; ++i) {\n"
           "  auto key = a[i]; size_t h = i;\n"
           "  while (h > 0 && a[h - 1] > key) {\n"
           "    a[h] = a[h - 1];\n"
           "    --h;\n"
           "  }\n"
           "  a[h] = key;\n"
           "}";
}

std::span<const int> InsertionSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 1, 2, 3, 6};
    return kMap;
}

void InsertionSort::runVisual(std::vector<SortItem>& items,
                              [[maybe_unused]] const SortConfig& config, EventLog& log,
                              SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { insertionSortImpl(ctx); });
}

void InsertionSort::runBenchmark(std::vector<SortItem>& items,
                                 [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                                 const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { insertionSortImpl(ctx); });
}

}  // namespace sortlab
