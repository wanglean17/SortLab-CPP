#include "core/algorithms/ShellSort.h"

#include <array>
#include <cstddef>
#include <utility>

#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

constexpr std::size_t kMaxGaps = 64;

std::size_t buildGapSequence(std::size_t n, GapSequence seq,
                             std::array<std::size_t, kMaxGaps>& gaps) noexcept {
    std::size_t count = 0;
    if (n <= 1) return 0;

    switch (seq) {
        case GapSequence::Shell: {
            for (std::size_t g = n / 2; g > 0 && count < kMaxGaps; g /= 2) {
                gaps[count++] = g;
            }
            return count;
        }
        case GapSequence::Knuth: {
            std::size_t h = 1;
            while (h < n && count < kMaxGaps) {
                gaps[count++] = h;
                if (h > (n - 1) / 3) break;
                h = 3 * h + 1;
            }
            break;
        }
        case GapSequence::Ciura: {
            constexpr std::size_t kCiuraBase[] = {1, 4, 10, 23, 57, 132, 301, 701, 1750};
            for (std::size_t g : kCiuraBase) {
                if (g >= n || count >= kMaxGaps) break;
                gaps[count++] = g;
            }
            if (count > 0 && gaps[count - 1] == 1750) {
                std::size_t next = static_cast<std::size_t>(static_cast<double>(gaps[count - 1]) * 2.25);
                while (next < n && count < kMaxGaps) {
                    gaps[count++] = next;
                    const std::size_t grown =
                        static_cast<std::size_t>(static_cast<double>(next) * 2.25);
                    if (grown <= next) break;
                    next = grown;
                }
            }
            break;
        }
    }

    // Reverse ascending sequences (Knuth, Ciura) to descending order ending with 1.
    for (std::size_t i = 0; i < count / 2; ++i) {
        std::swap(gaps[i], gaps[count - 1 - i]);
    }
    return count;
}

template <bool Visual>
void shellSortImpl(detail::SortContext<Visual>& ctx, GapSequence gapSeq) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    std::array<std::size_t, kMaxGaps> gaps{};
    const std::size_t gapCount = buildGapSequence(n, gapSeq, gaps);

    ctx.setRange(0, static_cast<int>(n - 1));
    for (std::size_t gi = 0; gi < gapCount; ++gi) {
        if (ctx.checkCancelNow()) return;
        const std::size_t gap = gaps[gi];
        ctx.highlightLine(0);

        for (std::size_t i = gap; i < n; ++i) {
            if (ctx.checkCancelNow()) return;
            ctx.highlightLine(1);
            const SortItem key = ctx.read(i);
            std::size_t j = i;

            while (j >= gap) {
                if (ctx.shouldCancel()) return;
                ctx.highlightLine(2);
                SortItem prev{};
                if (ctx.readAndCompareGreaterThanKey(j - gap, j, key.value, prev)) {
                    ctx.highlightLine(3);
                    ctx.write(j, prev);
                    j -= gap;
                } else {
                    break;
                }
            }

            if (j != i) {
                ctx.highlightLine(4);
                ctx.write(j, key);
            }
        }
    }

    ctx.markRangeSorted(0, n - 1);
}

}  // namespace

std::string_view ShellSort::pseudocode() const {
    return "for gap in gapSequence(n) (to 1):\n"
           "  for i = gap .. n - 1: key = A[i]; j = i\n"
           "    while j >= gap and A[j - gap] > key:\n"
           "      A[j] = A[j - gap]; j -= gap\n"
           "    A[j] = key";
}

std::string_view ShellSort::cppSnippet() const {
    return "for (size_t gap : ciuraGaps(n)) {\n"
           "  for (size_t i = gap; i < n; ++i) {\n"
           "    int key = a[i]; size_t j = i;\n"
           "    while (j >= gap && a[j - gap] > key) {\n"
           "      a[j] = a[j - gap];\n"
           "      j -= gap;\n"
           "    }\n"
           "    a[j] = key;\n"
           "  }\n"
           "}";
}

std::span<const int> ShellSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 2, 3, 4, 7};
    return kMap;
}

void ShellSort::runVisual(std::vector<SortItem>& items, const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics,
                          [&](auto& ctx) { shellSortImpl(ctx, config.gaps); });
}

void ShellSort::runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                             SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel,
                             [&](auto& ctx) { shellSortImpl(ctx, config.gaps); });
}

}  // namespace sortlab
