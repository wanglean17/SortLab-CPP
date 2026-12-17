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
            ctx.highlightLine(4);
            return;
        }
        ctx.highlightLine(5);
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
        ctx.highlightLine(0);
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
           "  siftDown(0, end) // heap [0..end-1]\n"
           "siftDown: compare root with left & right\n"
           "  if largest == root: return\n"
           "  swap(A[root], A[largest]); root = largest";
}

std::string_view HeapSort::cppSnippet() const {
    return "auto siftDown = [&](size_t r, size_t sz) {\n"
           "  while (r < sz / 2) {\n"
           "    size_t l = 2 * r + 1, big = r;\n"
           "    if (a[big] < a[l]) big = l;\n"
           "    if (l + 1 < sz && a[big] < a[l + 1])\n"
           "      big = l + 1;\n"
           "    if (big == r) break;\n"
           "    std::swap(a[r], a[big]);\n"
           "    r = big;\n"
           "  }\n"
           "};\n"
           "for (size_t i = n / 2; i > 0; --i)\n"
           "  siftDown(i - 1, n);\n"
           "for (size_t e = n - 1; e > 0; --e) {\n"
           "  std::swap(a[0], a[e]);\n"
           "  siftDown(0, e);\n"
           "}";
}

std::span<const int> HeapSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {12, 14, 15, 3, 6, 7};
    return kMap;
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
