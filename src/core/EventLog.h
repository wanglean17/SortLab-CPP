#pragma once
// Reversible log of visual-mode events ("time machine").
//
// Recording: an algorithm calls compare()/swap()/write()/... while sorting.
// The log keeps a shadow copy of the visual state so that each event stores
// whatever it overwrites (old item, old pivot, old range, ...).
//
// Playback: rewind() resets the playback state to the initial array;
// stepForward()/stepBackward() apply or revert exactly one event in O(1).

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "core/SortTypes.h"

namespace sortlab {

// Everything a renderer needs to draw a frame.
struct VisualState {
    std::vector<SortItem> items;
    std::vector<std::uint8_t> sorted;  // 1 = element marked as being in its final place
    int pivot = -1;
    int rangeLo = -1;
    int rangeHi = -1;
    int line = -1;     // highlighted pseudocode line
    int activeA = -1;  // indices touched by the last Compare/Swap/Write
    int activeB = -1;
    std::uint64_t comparisons = 0;
    std::uint64_t swaps = 0;
    std::uint64_t writes = 0;

    void reset(std::span<const SortItem> initial);
};

class EventLog {
public:
    EventLog() = default;

    // ---- recording ----
    // Starts a new recording from the given initial array (clears old events).
    void begin(std::span<const SortItem> initial);
    void reserve(std::size_t events) { events_.reserve(events); }

    void compare(int i, int j);
    void swap(int i, int j);
    void write(int index, SortItem item);
    void setPivot(int index);
    void setRange(int lo, int hi);
    void markSorted(int index);
    void highlightLine(int line);

    // Generic entry point; prev* fields of the event are filled in here.
    void record(SortEvent event);

    // ---- playback ----
    void rewind();                     // cursor = 0, state = initial
    bool stepForward();                // false when already at the end
    bool stepBackward();               // false when already at the start
    void seek(std::size_t position);   // moves the cursor step by step (O(distance))

    [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
    [[nodiscard]] bool empty() const noexcept { return events_.empty(); }
    [[nodiscard]] std::size_t cursor() const noexcept { return cursor_; }
    [[nodiscard]] bool atStart() const noexcept { return cursor_ == 0; }
    [[nodiscard]] bool atEnd() const noexcept { return cursor_ == events_.size(); }

    [[nodiscard]] const VisualState& state() const noexcept { return play_; }
    [[nodiscard]] std::span<const SortItem> initialItems() const noexcept { return initial_; }
    [[nodiscard]] std::span<const SortEvent> events() const noexcept { return events_; }
    // Event that produced the current frame (nullptr at the start).
    [[nodiscard]] const SortEvent* lastApplied() const noexcept {
        return cursor_ == 0 ? nullptr : &events_[cursor_ - 1];
    }

    void clear();

private:
    static void apply(VisualState& state, const SortEvent& event);
    static void revert(VisualState& state, const SortEvent& event);

    std::vector<SortItem> initial_;
    std::vector<SortEvent> events_;
    VisualState record_;  // shadow state used while recording
    VisualState play_;    // state at cursor_
    std::size_t cursor_ = 0;
};

}  // namespace sortlab
