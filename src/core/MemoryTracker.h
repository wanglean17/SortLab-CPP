#pragma once
// Lightweight accounting of the extra memory an algorithm allocates.
//
// Usage inside an algorithm:
//   MemoryTracker tracker;
//   {
//       ScopedMemoryTracking scope(tracker);           // makes tracker "active"
//       TrackedVector<SortItem> buffer(n);             // counted automatically
//       MemoryReservation stack(tracker, depth * 16);  // manual RAII accounting
//   }
//   metrics.peakExtraBytes = tracker.peakBytes();

#include <atomic>
#include <cstddef>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

namespace sortlab {

class MemoryTracker {
public:
    MemoryTracker() = default;
    MemoryTracker(const MemoryTracker&) = delete;
    MemoryTracker& operator=(const MemoryTracker&) = delete;

    void allocate(std::size_t bytes) noexcept;
    void deallocate(std::size_t bytes) noexcept;
    void reset() noexcept;

    [[nodiscard]] std::size_t currentBytes() const noexcept {
        return current_.load(std::memory_order_relaxed);
    }
    [[nodiscard]] std::size_t peakBytes() const noexcept {
        return peak_.load(std::memory_order_relaxed);
    }
    [[nodiscard]] std::size_t allocationCount() const noexcept {
        return allocations_.load(std::memory_order_relaxed);
    }

    // Tracker installed for the current thread by ScopedMemoryTracking (may be null).
    [[nodiscard]] static MemoryTracker* active() noexcept;

private:
    friend class ScopedMemoryTracking;
    static void setActive(MemoryTracker* tracker) noexcept;

    std::atomic<std::size_t> current_{0};
    std::atomic<std::size_t> peak_{0};
    std::atomic<std::size_t> allocations_{0};
};

// RAII: installs a tracker as the thread's active one, restores the previous on exit.
class ScopedMemoryTracking {
public:
    explicit ScopedMemoryTracking(MemoryTracker& tracker) noexcept;
    ~ScopedMemoryTracking();
    ScopedMemoryTracking(const ScopedMemoryTracking&) = delete;
    ScopedMemoryTracking& operator=(const ScopedMemoryTracking&) = delete;

private:
    MemoryTracker* previous_;
};

// RAII: accounts a fixed number of bytes (e.g. recursion stack, raw buffers).
class MemoryReservation {
public:
    MemoryReservation(MemoryTracker* tracker, std::size_t bytes) noexcept;
    MemoryReservation(MemoryTracker& tracker, std::size_t bytes) noexcept
        : MemoryReservation(&tracker, bytes) {}
    ~MemoryReservation();
    MemoryReservation(const MemoryReservation&) = delete;
    MemoryReservation& operator=(const MemoryReservation&) = delete;

private:
    MemoryTracker* tracker_;
    std::size_t bytes_;
};

// Stateful allocator that reports to a MemoryTracker. A default-constructed
// allocator binds to MemoryTracker::active() at construction time; with no
// active tracker it behaves like std::allocator.
template <class T>
class TrackingAllocator {
public:
    using value_type = T;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;
    using propagate_on_container_copy_assignment = std::true_type;

    TrackingAllocator() noexcept : tracker_(MemoryTracker::active()) {}
    explicit TrackingAllocator(MemoryTracker* tracker) noexcept : tracker_(tracker) {}
    template <class U>
    TrackingAllocator(const TrackingAllocator<U>& other) noexcept : tracker_(other.tracker()) {}

    [[nodiscard]] T* allocate(std::size_t n) {
        if (n > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            throw std::bad_array_new_length();
        }
        const std::size_t bytes = n * sizeof(T);
        T* p = static_cast<T*>(::operator new(bytes, std::align_val_t{alignof(T)}));
        if (tracker_ != nullptr) {
            tracker_->allocate(bytes);
        }
        return p;
    }

    void deallocate(T* p, std::size_t n) noexcept {
        if (tracker_ != nullptr) {
            tracker_->deallocate(n * sizeof(T));
        }
        ::operator delete(p, std::align_val_t{alignof(T)});
    }

    [[nodiscard]] MemoryTracker* tracker() const noexcept { return tracker_; }

    template <class U>
    friend bool operator==(const TrackingAllocator& lhs, const TrackingAllocator<U>& rhs) noexcept {
        return lhs.tracker() == rhs.tracker();
    }

private:
    MemoryTracker* tracker_;
};

template <class T>
using TrackedVector = std::vector<T, TrackingAllocator<T>>;

}  // namespace sortlab
