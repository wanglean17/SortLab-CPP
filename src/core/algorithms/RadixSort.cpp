#include "core/algorithms/RadixSort.h"

#include <cstddef>
#include <cstdint>

#include "core/MemoryTracker.h"
#include "core/algorithms/SortContext.h"

namespace sortlab {

namespace {

template <bool Visual>
void radixSortImpl(detail::SortContext<Visual>& ctx, const SortConfig& config) {
    const std::size_t n = ctx.size();
    if (n == 0) return;
    if (n == 1) {
        ctx.markSorted(0);
        return;
    }

    int rawBase = config.radixBase;
    if (rawBase < 2) rawBase = 10;
    if (rawBase > 65536) rawBase = 65536;
    const auto base = static_cast<std::uint64_t>(rawBase);
    const auto signedBase = static_cast<std::int64_t>(rawBase);

    ctx.setRange(0, static_cast<int>(n - 1));
    ctx.highlightLine(0);

    std::uint64_t maxAbs = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (ctx.shouldCancel()) return;
        const auto v = static_cast<std::int64_t>(ctx.readValue(i));
        const std::uint64_t absV =
            v < 0 ? static_cast<std::uint64_t>(-v) : static_cast<std::uint64_t>(v);
        if (absV > maxAbs) maxAbs = absV;
    }

    // Signed digits lie in [-(base - 1) .. +(base - 1)] -> (2 * base - 1) buckets.
    // Shifting by +(base - 1) orders negative digits before 0 before positive digits,
    // preserving exact integer order across all LSD passes without splitting the array.
    const auto numBuckets = static_cast<std::size_t>(2 * base - 1);
    TrackedVector<std::size_t> count(numBuckets, 0);
    TrackedVector<SortItem> output(n);

    std::uint64_t exp = 1;
    while (true) {
        if (ctx.checkCancelNow()) return;
        const bool isLastPass = (maxAbs / base < exp);
        const auto signedExp = static_cast<std::int64_t>(exp);
        count.assign(numBuckets, 0);

        ctx.highlightLine(1);
        for (std::size_t i = 0; i < n; ++i) {
            if (ctx.shouldCancel()) return;
            const auto v = static_cast<std::int64_t>(ctx.readValue(i));
            const int digit = static_cast<int>((v / signedExp) % signedBase);
            const auto bucket = static_cast<std::size_t>(digit + rawBase - 1);
            ++count[bucket];
        }

        ctx.highlightLine(2);
        for (std::size_t b = 1; b < numBuckets; ++b) {
            count[b] += count[b - 1];
        }

        ctx.highlightLine(3);
        for (std::size_t i = n; i > 0; --i) {
            if (ctx.shouldCancel()) return;
            const SortItem item = ctx.read(i - 1);
            const auto v = static_cast<std::int64_t>(item.value);
            const int digit = static_cast<int>((v / signedExp) % signedBase);
            const auto bucket = static_cast<std::size_t>(digit + rawBase - 1);
            output[--count[bucket]] = item;
        }

        ctx.highlightLine(4);
        for (std::size_t i = 0; i < n; ++i) {
            if (ctx.shouldCancel()) return;
            ctx.write(i, output[i]);
            if (isLastPass) ctx.markSorted(i);
        }

        ctx.highlightLine(5);
        if (isLastPass) break;
        exp *= base;
    }
}

}  // namespace

std::string_view RadixSort::pseudocode() const {
    return "maxAbs = max(|A[i]|); exp = 1\n"
           "for pass while exp <= maxAbs: count digits\n"
           "  prefix sums over signed digit buckets\n"
           "  for i = n - 1..0: place A[i] into out\n"
           "  copy out[0..n-1] back to A\n"
           "  if lastPass: break; exp *= base";
}

std::string_view RadixSort::cppSnippet() const {
    return "const int B = 10, K = 2 * B - 1;\n"
           "std::vector<size_t> cnt(K);\n"
           "std::vector<int> out(n);\n"
           "for (int64_t e = 1; ; e *= B) {\n"
           "  std::fill(cnt.begin(), cnt.end(), 0);\n"
           "  for (int x : a)\n"
           "    ++cnt[size_t((x / e) % B + B - 1)];\n"
           "  for (size_t b = 1; b < K; ++b)\n"
           "    cnt[b] += cnt[b - 1];\n"
           "  for (size_t i = n; i > 0; --i) {\n"
           "    auto b = size_t((a[i-1]/e)%B + B - 1);\n"
           "    out[--cnt[b]] = a[i - 1];\n"
           "  }\n"
           "  for (size_t i = 0; i < n; ++i) a[i] = out[i];\n"
           "  if (maxAbs / B < uint64_t(e)) break;\n"
           "}";
}

std::span<const int> RadixSort::pseudocodeToCppLineMap() const noexcept {
    static constexpr int kMap[] = {0, 6, 8, 11, 13, 14};
    return kMap;
}

void RadixSort::runVisual(std::vector<SortItem>& items, const SortConfig& config,
                          EventLog& log, SortMetrics& metrics) {
    detail::executeVisual(items, log, metrics, [&](auto& ctx) { radixSortImpl(ctx, config); });
}

void RadixSort::runBenchmark(std::vector<SortItem>& items, const SortConfig& config,
                             SortMetrics& metrics, const CancelFlag& cancel) {
    detail::executeBenchmark(items, metrics, cancel, [&](auto& ctx) { radixSortImpl(ctx, config); });
}

}  // namespace sortlab
