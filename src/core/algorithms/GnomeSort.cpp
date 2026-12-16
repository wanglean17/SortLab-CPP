#include "core/algorithms/GnomeSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void gnomeSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    ctx.setRange(0, static_cast<int>(n - 1));
    std::size_t pos = 1;
    while (pos < n) {
        if (ctx.shouldCancel()) return;
        ctx.highlightLine(0);
        if (pos == 0) {
            ctx.highlightLine(1);
            pos = 1;
        } else if (!ctx.greater(pos - 1, pos)) {
            // A[pos - 1] <= A[pos]: equal elements do not swap -> stable.
            ctx.highlightLine(2);
            ++pos;
        } else {
            ctx.highlightLine(3);
            ctx.swap(pos - 1, pos);
            --pos;
        }
    }
    ctx.markRangeSorted(0, n - 1);
}

}  // namespace

std::string_view GnomeSort::pseudocode() const {
    return "pos = 1; while pos < n:\n"
           "    if pos == 0: pos = 1\n"
           "    else if A[pos - 1] <= A[pos]: pos = pos + 1\n"
           "    else: swap(A[pos - 1], A[pos]); pos = pos - 1";
}

std::string_view GnomeSort::cppSnippet() const {
    return "std::size_t pos = 1;\n"
           "while (pos < a.size()) {\n"
           "    if (pos == 0 || a[pos - 1] <= a[pos]) {\n"
           "        ++pos;\n"
           "    } else {\n"
           "        std::swap(a[pos - 1], a[pos]);\n"
           "        --pos;\n"
           "    }\n"
           "}";
}

void GnomeSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { gnomeSortImpl(ctx); });
}

void GnomeSort::runBenchmark(std::vector<SortItem>& items,
                             [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                             const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { gnomeSortImpl(ctx); });
}

}  // namespace sortlab
