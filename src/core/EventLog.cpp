#include "core/EventLog.h"

#include <stdexcept>
#include <utility>

namespace sortlab {

void VisualState::reset(std::span<const SortItem> initial) {
    items.assign(initial.begin(), initial.end());
    sorted.assign(initial.size(), 0);
    pivot = rangeLo = rangeHi = line = activeA = activeB = -1;
    comparisons = swaps = writes = 0;
}

namespace {

void checkIndex(const VisualState& state, int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= state.items.size()) {
        throw std::out_of_range("EventLog: element index out of range");
    }
}

// Stores in the event whatever applying it will overwrite in `state`.
void capturePrevious(const VisualState& state, SortEvent& e) {
    switch (e.type) {
        case SortEventType::Compare:
        case SortEventType::Swap:
            checkIndex(state, e.a);
            checkIndex(state, e.b);
            e.prevA = state.activeA;
            e.prevB = state.activeB;
            break;
        case SortEventType::Write:
            checkIndex(state, e.a);
            e.prevItem = state.items[static_cast<std::size_t>(e.a)];
            e.prevA = state.activeA;
            e.prevB = state.activeB;
            break;
        case SortEventType::SetPivot:
            if (e.a != -1) checkIndex(state, e.a);
            e.prevA = state.pivot;
            break;
        case SortEventType::SetRange:
            e.prevA = state.rangeLo;
            e.prevB = state.rangeHi;
            break;
        case SortEventType::MarkSorted:
            checkIndex(state, e.a);
            e.prevA = state.sorted[static_cast<std::size_t>(e.a)];
            break;
        case SortEventType::HighlightLine:
            e.prevA = state.line;
            break;
    }
}

}  // namespace

void EventLog::begin(std::span<const SortItem> initial) {
    initial_.assign(initial.begin(), initial.end());
    events_.clear();
    record_.reset(initial_);
    play_.reset(initial_);
    cursor_ = 0;
}

void EventLog::clear() { begin({}); }

void EventLog::compare(int i, int j) { record({SortEventType::Compare, i, j}); }
void EventLog::swap(int i, int j) { record({SortEventType::Swap, i, j}); }
void EventLog::setPivot(int index) { record({SortEventType::SetPivot, index}); }
void EventLog::setRange(int lo, int hi) { record({SortEventType::SetRange, lo, hi}); }
void EventLog::markSorted(int index) { record({SortEventType::MarkSorted, index}); }
void EventLog::highlightLine(int line) { record({SortEventType::HighlightLine, line}); }

void EventLog::write(int index, SortItem item) {
    SortEvent e;
    e.type = SortEventType::Write;
    e.a = index;
    e.item = item;
    record(e);
}

void EventLog::record(SortEvent event) {
    capturePrevious(record_, event);
    apply(record_, event);
    events_.push_back(event);
}

void EventLog::rewind() {
    play_.reset(initial_);
    cursor_ = 0;
}

bool EventLog::stepForward() {
    if (cursor_ >= events_.size()) return false;
    apply(play_, events_[cursor_]);
    ++cursor_;
    return true;
}

bool EventLog::stepBackward() {
    if (cursor_ == 0) return false;
    --cursor_;
    revert(play_, events_[cursor_]);
    return true;
}

void EventLog::seek(std::size_t position) {
    if (position > events_.size()) position = events_.size();
    if (position == 0 && cursor_ > events_.size() / 2) {
        rewind();  // cheaper than undoing most of the log
        return;
    }
    while (cursor_ < position) stepForward();
    while (cursor_ > position) stepBackward();
}

void EventLog::apply(VisualState& s, const SortEvent& e) {
    const auto a = static_cast<std::size_t>(e.a);
    switch (e.type) {
        case SortEventType::Compare:
            s.activeA = e.a;
            s.activeB = e.b;
            ++s.comparisons;
            break;
        case SortEventType::Swap:
            std::swap(s.items[a], s.items[static_cast<std::size_t>(e.b)]);
            s.activeA = e.a;
            s.activeB = e.b;
            ++s.swaps;
            break;
        case SortEventType::Write:
            s.items[a] = e.item;
            s.activeA = e.a;
            s.activeB = -1;
            ++s.writes;
            break;
        case SortEventType::SetPivot:
            s.pivot = e.a;
            break;
        case SortEventType::SetRange:
            s.rangeLo = e.a;
            s.rangeHi = e.b;
            break;
        case SortEventType::MarkSorted:
            s.sorted[a] = 1;
            break;
        case SortEventType::HighlightLine:
            s.line = e.a;
            break;
    }
}

void EventLog::revert(VisualState& s, const SortEvent& e) {
    const auto a = static_cast<std::size_t>(e.a);
    switch (e.type) {
        case SortEventType::Compare:
            s.activeA = e.prevA;
            s.activeB = e.prevB;
            --s.comparisons;
            break;
        case SortEventType::Swap:
            std::swap(s.items[a], s.items[static_cast<std::size_t>(e.b)]);
            s.activeA = e.prevA;
            s.activeB = e.prevB;
            --s.swaps;
            break;
        case SortEventType::Write:
            s.items[a] = e.prevItem;
            s.activeA = e.prevA;
            s.activeB = e.prevB;
            --s.writes;
            break;
        case SortEventType::SetPivot:
            s.pivot = e.prevA;
            break;
        case SortEventType::SetRange:
            s.rangeLo = e.prevA;
            s.rangeHi = e.prevB;
            break;
        case SortEventType::MarkSorted:
            s.sorted[a] = static_cast<std::uint8_t>(e.prevA);
            break;
        case SortEventType::HighlightLine:
            s.line = e.prevA;
            break;
    }
}

}  // namespace sortlab
