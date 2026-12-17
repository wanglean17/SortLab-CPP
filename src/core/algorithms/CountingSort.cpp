#include "core/algorithms/CountingSort.h"

#include <cstddef>
#include <cstdint>

#include "core/MemoryTracker.h"
#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

// Safe fallback when (maxVal - minVal + 1) exceeds CountingSort::kMaxDirectRange:
// 4 passes of 256-bucket counting sort over sign-flipped uint32 keys.
// Uses pure counting-sort steps (zero comparisons, zero std::sort), keeps extra
// memory bounded to O(n) + 256 buckets, handles INT_MIN..INT_MAX, and stays stable.
template <bool Visual>
void chunkedByteCountingSort(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    TrackedVector<std::size_t> count(256, 0);
    TrackedVector<SortItem> output(n);

    for (int pass = 0; pass < 4; ++pass) {
        if (ctx.checkCancelNow()) return;
        const unsigned shift = static_cast<unsigned>(pass * 8);
        count.assign(256, 0);

        ctx.highlightLine(1);
        for (std::size_t i = 0; i < n; ++i) {
            if (ctx.shouldCancel()) return;
            const std::uint32_t key =
                static_cast<std::uint32_t>(ctx.readValue(i)) ^ 0x80000000u;
            ++count[(key >> shift) & 0xFFu];
        }

        ctx.highlightLine(2);
        for (std::size_t b = 1; b < 256; ++b) {
            count[b] += count[b - 1];
        }

        ctx.highlightLine(3);
        for (std::size_t i = n; i > 0; --i) {
            if (ctx.shouldCancel()) return;
            const SortItem item = ctx.read(i - 1);
            const std::uint32_t key =
                static_cast<std::uint32_t>(item.value) ^ 0x80000000u;
            output[--count[(key >> shift) & 0xFFu]] = item;
        }

        ctx.highlightLine(4);
        const bool isLastPass = (pass == 3);
        for (std::size_t i = 0; i < n; ++i) {
            if (ctx.shouldCancel()) return;
            ctx.write(i, output[i]);
            if (isLastPass) ctx.markSorted(i);
        }
    }
}

template <bool Visual>
void countingSortImpl(detail::SortContext<Visual>& ctx) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    ctx.setRange(0, static_cast<int>(n - 1));
    ctx.highlightLine(0);

    int minVal = ctx.readValue(0);
    int maxVal = minVal;
    for (std::size_t i = 1; i < n; ++i) {
        if (ctx.shouldCancel()) return;
        const int v = ctx.readValue(i);
        if (v < minVal) minVal = v;
        if (v > maxVal) maxVal = v;
    }

    // Widened to int64/uint64 so (INT_MAX - INT_MIN + 1) = 2^32 never overflows.
    const auto min64 = static_cast<std::int64_t>(minVal);
    const auto max64 = static_cast<std::int64_t>(maxVal);
    const std::uint64_t span = static_cast<std::uint64_t>(max64 - min64) + 1ULL;

    if (span > CountingSort::kMaxDirectRange) {
        chunkedByteCountingSort(ctx);
        return;
    }

    const auto bucketCount = static_cast<std::size_t>(span);
    TrackedVector<std::size_t> count(bucketCount, 0);
    TrackedVector<SortItem> output(n);

    ctx.highlightLine(1);
    for (std::size_t i = 0; i < n; ++i) {
        if (ctx.shouldCancel()) return;
        const int v = ctx.readValue(i);
        const auto idx = static_cast<std::size_t>(static_cast<std::int64_t>(v) - min64);
        ++count[idx];
    }

    ctx.highlightLine(2);
    for (std::size_t b = 1; b < bucketCount; ++b) {
        count[b] += count[b - 1];
    }

    // Backward traversal guarantees stability for duplicate keys.
    ctx.highlightLine(3);
    for (std::size_t i = n; i > 0; --i) {
        if (ctx.shouldCancel()) return;
        const SortItem item = ctx.read(i - 1);
        const auto idx = static_cast<std::size_t>(static_cast<std::int64_t>(item.value) - min64);
        output[--count[idx]] = item;
    }

    ctx.highlightLine(4);
    for (std::size_t i = 0; i < n; ++i) {
        if (ctx.shouldCancel()) return;
        ctx.write(i, output[i]);
        ctx.markSorted(i);
    }
}

}  // namespace

std::string_view CountingSort::pseudocode() const {
    return "find minVal, maxVal; span = max - min + 1\n"
           "for x in A: count[x - minVal]++\n"
           "for b = 1 .. span - 1: count[b] += count[b - 1]\n"
           "for i = n - 1..0: out[--count[A[i] - min]] = A[i]\n"
           "copy out[0..n-1] back to A[0..n-1]";
}

std::string_view CountingSort::cppSnippet() const {
    return "int64_t lo = minVal, hi = maxVal;\n"
           "size_t span = size_t(hi - lo + 1);\n"
           "std::vector<size_t> cnt(span, 0);\n"
           "std::vector<int> out(n);\n"
           "for (int x : a) ++cnt[size_t(x - lo)];\n"
           "for (size_t b = 1; b < span; ++b)\n"
           "  cnt[b] += cnt[b - 1];\n"
           "for (size_t i = n; i > 0; --i)\n"
           "  out[--cnt[size_t(a[i - 1] - lo)]] = a[i - 1];\n"
           "for (size_t i = 0; i < n; ++i) a[i] = out[i];";
}

std::span<const int> CountingSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 4, 6, 8, 9};
    return kMap;
}

void CountingSort::runVisual(std::vector<SortItem>& items,
                             [[maybe_unused]] const SortConfig& config, EventLog& log,
                             SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [](auto& ctx) { countingSortImpl(ctx); });
}

void CountingSort::runBenchmark(std::vector<SortItem>& items,
                                [[maybe_unused]] const SortConfig& config, SortMetrics& metrics,
                                const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [](auto& ctx) { countingSortImpl(ctx); });
}

}  // namespace sortlab
