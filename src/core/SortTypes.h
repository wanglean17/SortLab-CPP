#pragma once
// Core value types shared by algorithms, benchmark engine, CLI and GUI.
// Pure C++20 + STL: no Qt here.

#include <cstdint>
#include <cstddef>

namespace sortlab {

// Element being sorted. originalIndex lets us verify stability after sorting.
struct SortItem {
    int value = 0;
    int originalIndex = 0;

    friend constexpr bool operator==(const SortItem&, const SortItem&) = default;
};

// Counters and results collected during a single sort run.
struct SortMetrics {
    std::uint64_t comparisons = 0;
    std::uint64_t swaps = 0;
    std::uint64_t arrayAccesses = 0;   // reads + writes of the main array
    std::size_t peakExtraBytes = 0;    // peak additional memory (buffers), bytes
    double elapsedMicroseconds = 0.0;  // wall time measured around the sort only
    bool isSorted = false;
    bool isStable = false;
    bool cancelled = false;            // stopped by the cancel flag / timeout

    constexpr void reset() noexcept { *this = SortMetrics{}; }
};

// Visual-mode event kinds (see EventLog for the reversible playback).
enum class SortEventType : std::uint8_t {
    Compare,        // a = i, b = j
    Swap,           // a = i, b = j
    Write,          // a = index, item = new value, prevItem = overwritten value
    SetPivot,       // a = pivot index (-1 = none)
    SetRange,       // a = lo, b = hi (inclusive, -1/-1 = none)
    MarkSorted,     // a = index
    HighlightLine,  // a = pseudocode line (0-based, -1 = none)
};

// One recorded step. The prev* fields hold the state that the event overwrote,
// so that a step backward is O(1) and never requires replaying from the start.
// They are filled in by EventLog when the event is recorded.
struct SortEvent {
    SortEventType type = SortEventType::Compare;
    int a = -1;
    int b = -1;
    int prevA = -1;      // previous value of the slot modified by this event
    int prevB = -1;
    SortItem item{};     // Write: new item
    SortItem prevItem{}; // Write: overwritten item
};

enum class PivotStrategy : std::uint8_t {
    First,
    Last,
    Random,
    MedianOfThree,
};

enum class GapSequence : std::uint8_t {
    Shell,  // n/2, n/4, ..., 1
    Knuth,  // 1, 4, 13, 40, ... (3h+1)
    Ciura,  // 1, 4, 10, 23, 57, 132, 301, 701, 1750, then *2.25
};

enum class ArrayDistribution : std::uint8_t {
    Random,
    Sorted,
    Reversed,
    NearlySorted,
    ManyDuplicates,
    OrganPipe,
    AntiQuickSort,  // Musser's median-of-three killer sequence
};

inline constexpr ArrayDistribution kAllDistributions[] = {
    ArrayDistribution::Random,       ArrayDistribution::Sorted,
    ArrayDistribution::Reversed,     ArrayDistribution::NearlySorted,
    ArrayDistribution::ManyDuplicates, ArrayDistribution::OrganPipe,
    ArrayDistribution::AntiQuickSort,
};

}  // namespace sortlab
