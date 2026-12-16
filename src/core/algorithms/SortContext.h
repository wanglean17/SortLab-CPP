#pragma once
// Zero-overhead dual-mode execution context for sorting algorithms.
//
// Each investigated algorithm writes its sorting kernel once as a template over
// SortContext<Visual>. When Visual == false (benchmark mode), all EventLog calls
// compile down to zero instructions while metrics and memory tracking stay exact.

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "core/EventLog.h"
#include "core/ISortAlgorithm.h"
#include "core/MemoryTracker.h"
#include "core/SortTypes.h"
#include "core/SortVerifier.h"

namespace sortlab::detail {

template <bool Visual>
class SortContext {
public:
    static constexpr bool kIsVisual = Visual;

    SortContext(std::vector<SortItem>& items, SortMetrics& metrics, EventLog* log,
                const CancelFlag* cancel) noexcept
        : items_(items), metrics_(metrics), log_(log), cancel_(cancel) {}

    [[nodiscard]] std::size_t size() const noexcept { return items_.size(); }
    [[nodiscard]] bool empty() const noexcept { return items_.empty(); }

    // Periodic cancellation poll (no-op in visual mode).
    [[nodiscard]] bool shouldCancel() noexcept {
        if constexpr (!Visual) {
            if (metrics_.cancelled) return true;
            if ((++pollCounter_ & 0x3FFu) == 0u && cancel_ != nullptr &&
                cancel_->load(std::memory_order_relaxed)) {
                metrics_.cancelled = true;
                return true;
            }
        }
        return false;
    }

    // Immediate cancellation poll for outer loops.
    [[nodiscard]] bool checkCancelNow() noexcept {
        if constexpr (!Visual) {
            if (metrics_.cancelled) return true;
            if (cancel_ != nullptr && cancel_->load(std::memory_order_relaxed)) {
                metrics_.cancelled = true;
                return true;
            }
        }
        return false;
    }

    // Reads items[i] and counts 1 main-array access.
    [[nodiscard]] SortItem read(std::size_t i) noexcept {
        ++metrics_.arrayAccesses;
        return items_[i];
    }

    [[nodiscard]] int readValue(std::size_t i) noexcept {
        ++metrics_.arrayAccesses;
        return items_[i].value;
    }

    // Compares items[i].value < items[j].value (2 reads + 1 comparison).
    [[nodiscard]] bool less(std::size_t i, std::size_t j) {
        ++metrics_.comparisons;
        metrics_.arrayAccesses += 2;
        if constexpr (Visual) {
            log_->compare(static_cast<int>(i), static_cast<int>(j));
        }
        return items_[i].value < items_[j].value;
    }

    // Compares items[i].value > items[j].value (2 reads + 1 comparison).
    [[nodiscard]] bool greater(std::size_t i, std::size_t j) {
        ++metrics_.comparisons;
        metrics_.arrayAccesses += 2;
        if constexpr (Visual) {
            log_->compare(static_cast<int>(i), static_cast<int>(j));
        }
        return items_[i].value > items_[j].value;
    }

    // Compares items[i].value <= items[j].value (2 reads + 1 comparison).
    [[nodiscard]] bool lessEqual(std::size_t i, std::size_t j) {
        ++metrics_.comparisons;
        metrics_.arrayAccesses += 2;
        if constexpr (Visual) {
            log_->compare(static_cast<int>(i), static_cast<int>(j));
        }
        return items_[i].value <= items_[j].value;
    }

    // Records a comparison between auxiliary values associated with visual slots (visA, visB)
    // without counting extra main-array reads (used e.g. when merging from an aux buffer).
    void recordAuxCompare(std::size_t visA, std::size_t visB) {
        ++metrics_.comparisons;
        if constexpr (Visual) {
            log_->compare(static_cast<int>(visA), static_cast<int>(visB));
        } else {
            (void)visA;
            (void)visB;
        }
    }

    // Compares items[idx] against a cached key value (1 main-array read + 1 comparison).
    // Highlights (idx, keyVisIdx) in visual mode. Returns the read SortItem via outItem.
    [[nodiscard]] bool readAndCompareGreaterThanKey(std::size_t idx, std::size_t keyVisIdx,
                                                    int keyValue, SortItem& outItem) {
        ++metrics_.comparisons;
        ++metrics_.arrayAccesses;
        if constexpr (Visual) {
            log_->compare(static_cast<int>(idx), static_cast<int>(keyVisIdx));
        } else {
            (void)keyVisIdx;
        }
        outItem = items_[idx];
        return outItem.value > keyValue;
    }

    // Swaps items[i] and items[j] (2 reads + 2 writes = 4 main-array accesses).
    void swap(std::size_t i, std::size_t j) {
        if (i == j) return;
        ++metrics_.swaps;
        metrics_.arrayAccesses += 4;
        std::swap(items_[i], items_[j]);
        if constexpr (Visual) {
            log_->swap(static_cast<int>(i), static_cast<int>(j));
        }
    }

    // Writes `item` into items[i] (1 main-array access).
    void write(std::size_t i, SortItem item) {
        ++metrics_.arrayAccesses;
        items_[i] = item;
        if constexpr (Visual) {
            log_->write(static_cast<int>(i), item);
        }
    }

    void setPivot(int index) {
        if constexpr (Visual) {
            if (currentPivot_ != index) {
                currentPivot_ = index;
                log_->setPivot(index);
            }
        } else {
            (void)index;
        }
    }

    void setRange(int lo, int hi) {
        if constexpr (Visual) {
            if (currentRangeLo_ != lo || currentRangeHi_ != hi) {
                currentRangeLo_ = lo;
                currentRangeHi_ = hi;
                log_->setRange(lo, hi);
            }
        } else {
            (void)lo;
            (void)hi;
        }
    }

    void markSorted(std::size_t index) {
        if constexpr (Visual) {
            log_->markSorted(static_cast<int>(index));
        } else {
            (void)index;
        }
    }

    void markRangeSorted(std::size_t lo, std::size_t hiInclusive) {
        if constexpr (Visual) {
            for (std::size_t k = lo; k <= hiInclusive; ++k) {
                log_->markSorted(static_cast<int>(k));
            }
        } else {
            (void)lo;
            (void)hiInclusive;
        }
    }

    void highlightLine(int line) {
        if constexpr (Visual) {
            if (currentLine_ != line) {
                currentLine_ = line;
                log_->highlightLine(line);
            }
        } else {
            (void)line;
        }
    }

    void finishVisualCleanup() {
        if constexpr (Visual) {
            setPivot(-1);
            setRange(-1, -1);
            highlightLine(-1);
        }
    }

private:
    std::vector<SortItem>& items_;
    SortMetrics& metrics_;
    EventLog* log_;
    const CancelFlag* cancel_;
    std::uint32_t pollCounter_ = 0;
    int currentPivot_ = -1;
    int currentRangeLo_ = -1;
    int currentRangeHi_ = -1;
    int currentLine_ = -1;
};

template <class Kernel>
void executeVisual(std::vector<SortItem>& items, EventLog& log, SortMetrics& metrics,
                   Kernel&& kernel) {
    metrics.reset();
    log.begin(items);

    MemoryTracker tracker;
    const auto t0 = std::chrono::steady_clock::now();
    {
        ScopedMemoryTracking scope(tracker);
        SortContext<true> ctx(items, metrics, &log, nullptr);
        kernel(ctx);
        ctx.finishVisualCleanup();
    }
    const auto t1 = std::chrono::steady_clock::now();

    metrics.peakExtraBytes = tracker.peakBytes();
    metrics.elapsedMicroseconds =
        std::chrono::duration<double, std::micro>(t1 - t0).count();
    metrics.isSorted = sortlab::isSorted(items);
    metrics.isStable = sortlab::isStable(items);
}

template <class Kernel>
void executeBenchmark(std::vector<SortItem>& items, SortMetrics& metrics,
                      const CancelFlag& cancel, Kernel&& kernel) {
    metrics.reset();
    if (cancel.load(std::memory_order_relaxed)) {
        metrics.cancelled = true;
        return;
    }

    MemoryTracker tracker;
    const auto t0 = std::chrono::steady_clock::now();
    {
        ScopedMemoryTracking scope(tracker);
        SortContext<false> ctx(items, metrics, nullptr, &cancel);
        kernel(ctx);
    }
    const auto t1 = std::chrono::steady_clock::now();

    metrics.peakExtraBytes = tracker.peakBytes();
    metrics.elapsedMicroseconds =
        std::chrono::duration<double, std::micro>(t1 - t0).count();
    if (!metrics.cancelled) {
        metrics.isSorted = sortlab::isSorted(items);
        metrics.isStable = sortlab::isStable(items);
    }
}

}  // namespace sortlab::detail
