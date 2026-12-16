#include "core/algorithms/CocktailShakerSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void cocktailSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    std::size_t left = 0;
    std::size_t right = n - 1;

    while (left < right) {
        if (ctx.checkCancelNow()) return;
        ctx.setRange(static_cast<int>(left), static_cast<int>(right));
        ctx.highlightLine(0);

        bool swapped = false;
        ctx.highlightLine(1);
        for (std::size_t i = left; i < right; ++i) {
            if (ctx.shouldCancel()) return;
            if (ctx.greater(i, i + 1)) {
                ctx.highlightLine(2);
                ctx.swap(i, i + 1);
                swapped = true;
            }
        }
        ctx.markSorted(right);
        --right;
        if (!swapped) {
            ctx.markRangeSorted(left, right);
            return;
        }
        if (left >= right) {
            ctx.markSorted(left);
            return;
        }

        ctx.setRange(static_cast<int>(left), static_cast<int>(right));
        swapped = false;
        ctx.highlightLine(3);
        for (std::size_t i = right; i > left; --i) {
            if (ctx.shouldCancel()) return;
            if (ctx.greater(i - 1, i)) {
                ctx.highlightLine(4);
                ctx.swap(i - 1, i);
                swapped = true;
            }
        }
        ctx.markSorted(left);
        ++left;
        if (!swapped) {
            ctx.markRangeSorted(left, right);
            return;
        }
    }
    if (left == right) {
        ctx.markSorted(left);
    }
}

}  // namespace

std::string_view CocktailShakerSort::pseudocode() const {
    return "while left < right:\n"
           "    for i = left .. right - 1: if A[i] > A[i + 1]:\n"
           "        swap(A[i], A[i + 1]); swapped = true\n"
           "    right = right - 1; if not swapped: break; for i = right down to left + 1:\n"
           "        if A[i - 1] > A[i]: swap(A[i - 1], A[i]); swapped = true; left = left + 1";
}

std::string_view CocktailShakerSort::cppSnippet() const {
    return "std::size_t left = 0, right = a.size() - 1;\n"
           "while (left < right) {\n"
           "    bool swapped = false;\n"
           "    for (std::size_t i = left; i < right; ++i)\n"
           "        if (a[i] > a[i + 1]) { std::swap(a[i], a[i + 1]); swapped = true; }\n"
           "    if (!swapped) break;\n"
           "    --right; swapped = false;\n"
           "    for (std::size_t i = right; i > left; --i)\n"
           "        if (a[i - 1] > a[i]) { std::swap(a[i - 1], a[i]); swapped = true; }\n"
           "    if (!swapped) break;\n"
           "    ++left;\n"
           "}";
}

void CocktailShakerSort::runVisual(std::vector<SortItem>& items,
                                   [[maybe_unused]] const SortConfig& config, EventLog& log,
                                   SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { cocktailSortImpl(ctx); });
}

void CocktailShakerSort::runBenchmark(std::vector<SortItem>& items,
                                      [[maybe_unused]] const SortConfig& config,
                                      SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { cocktailSortImpl(ctx); });
}

}  // namespace sortlab
