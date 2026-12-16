#include "core/MemoryTracker.h"

#include <algorithm>

namespace sortlab {

namespace {
thread_local MemoryTracker* g_activeTracker = nullptr;
}  // namespace

void MemoryTracker::allocate(std::size_t bytes) noexcept {
    current_ += bytes;
    peak_ = std::max(peak_, current_);
    ++allocations_;
}

void MemoryTracker::deallocate(std::size_t bytes) noexcept {
    current_ = bytes > current_ ? 0 : current_ - bytes;
}

void MemoryTracker::reset() noexcept {
    current_ = 0;
    peak_ = 0;
    allocations_ = 0;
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
