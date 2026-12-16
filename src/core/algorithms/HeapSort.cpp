#include "core/algorithms/HeapSort.h"

#include <cstddef>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void siftDown(detail::SortContext<Visual>& ctx, std::size_t root, std::size_t heapSize) {
    while (root < heapSize / 2) {
        if (ctx.shouldCancel()) return;
        const std::size_t left = 2 * root + 1;
        const std::size_t right = left + 1;
        std::size_t largest = root;

        ctx.highlightLine(3);
        if (ctx.less(largest, left)) {
            largest = left;
        }
        if (right < heapSize && ctx.less(largest, right)) {
            largest = right;
        }
        if (largest == root) {
            return;
        }
        ctx.highlightLine(4);
        ctx.swap(root, largest);
        root = largest;
    }
}

template <bool Visual>
void heapSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    // Phase 1: build max-heap over [0 .. n - 1].
    ctx.setRange(0, static_cast<int>(n - 1));
    ctx.highlightLine(0);
    for (std::size_t i = n / 2; i > 0; --i) {
        if (ctx.checkCancelNow()) return;
        siftDown(ctx, i - 1, n);
    }

    // Phase 2: repeatedly extract maximum and shrink heap boundary [0 .. end - 1].
    for (std::size_t end = n - 1; end > 0; --end) {
        if (ctx.checkCancelNow()) return;
        ctx.setRange(0, static_cast<int>(end));
        ctx.highlightLine(1);
        ctx.swap(0, end);
        ctx.markSorted(end);

        ctx.setRange(0, static_cast<int>(end - 1));
        ctx.highlightLine(2);
        siftDown(ctx, 0, end);
    }
    ctx.markSorted(0);
}

}  // namespace

std::string_view HeapSort::pseudocode() const {
    return "for i = n/2 - 1 down to 0: siftDown(i, n)\n"
           "for end = n - 1 down to 1: swap(A[0], A[end])\n"
           "    siftDown(0, end)  // heap boundary [0..end-1]\n"
           "siftDown: pick largest among root, left, right\n"
           "    if largest != root: swap(A[root], A[largest]); root = largest";
}

std::string_view HeapSort::cppSnippet() const {
    return "auto siftDown = [&](std::size_t root, std::size_t sz) {\n"
           "    while (root < sz / 2) {\n"
           "        std::size_t left = 2 * root + 1, largest = root;\n"
           "        if (a[largest] < a[left]) largest = left;\n"
           "        if (left + 1 < sz && a[largest] < a[left + 1]) largest = left + 1;\n"
           "        if (largest == root) break;\n"
           "        std::swap(a[root], a[largest]);\n"
           "        root = largest;\n"
           "    }\n"
           "};\n"
           "for (std::size_t i = a.size() / 2; i > 0; --i) siftDown(i - 1, a.size());\n"
           "for (std::size_t end = a.size() - 1; end > 0; --end) {\n"
           "    std::swap(a[0], a[end]);\n"
           "    siftDown(0, end);\n"
           "}";
}

void HeapSort::runVisual(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                         EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { heapSortImpl(ctx); });
}

void HeapSort::runBenchmark(std::vector<SortItem>& items, [[maybe_unused]] const SortConfig& config,
                            SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { heapSortImpl(ctx); });
}

}  // namespace sortlab
