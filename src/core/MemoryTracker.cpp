#include "core/MemoryTracker.h"

#include <algorithm>

namespace sortlab {

namespace {
thread_local MemoryTracker* g_activeTracker = nullptr;
}  // namespace

void MemoryTracker::allocate(std::size_t bytes) noexcept {
    const std::size_t next = current_.fetch_add(bytes, std::memory_order_relaxed) + bytes;
    std::size_t prevPeak = peak_.load(std::memory_order_relaxed);
    while (next > prevPeak &&
           !peak_.compare_exchange_weak(prevPeak, next, std::memory_order_relaxed)) {
    }
    allocations_.fetch_add(1, std::memory_order_relaxed);
}

void MemoryTracker::deallocate(std::size_t bytes) noexcept {
    std::size_t cur = current_.load(std::memory_order_relaxed);
    while (true) {
        const std::size_t next = (bytes > cur) ? 0 : (cur - bytes);
        if (current_.compare_exchange_weak(cur, next, std::memory_order_relaxed)) {
            break;
        }
    }
}

void MemoryTracker::reset() noexcept {
    current_.store(0, std::memory_order_relaxed);
    peak_.store(0, std::memory_order_relaxed);
    allocations_.store(0, std::memory_order_relaxed);
}

MemoryTracker* MemoryTracker::active() noexcept { return g_activeTracker; }

void MemoryTracker::setActive(MemoryTracker* tracker) noexcept { g_activeTracker = tracker; }

ScopedMemoryTracking::ScopedMemoryTracking(MemoryTracker& tracker) noexcept
    : previous_(MemoryTracker::active()) {
    MemoryTracker::setActive(&tracker);
}

ScopedMemoryTracking::~ScopedMemoryTracking() { MemoryTracker::setActive(previous_); }

MemoryReservation::MemoryReservation(MemoryTracker* tracker, std::size_t bytes) noexcept
    : tracker_(tracker), bytes_(bytes) {
    if (tracker_ != nullptr) {
        tracker_->allocate(bytes_);
    }
}

MemoryReservation::~MemoryReservation() {
    if (tracker_ != nullptr) {
        tracker_->deallocate(bytes_);
    }
}

}  // namespace sortlab
