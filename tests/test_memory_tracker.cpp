#include <gtest/gtest.h>

#include <cstdint>

#include "core/MemoryTracker.h"
#include "core/SortTypes.h"

using namespace sortlab;

TEST(MemoryTracker, StartsEmpty) {
    MemoryTracker t;
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_EQ(t.peakBytes(), 0u);
    EXPECT_EQ(t.allocationCount(), 0u);
}

TEST(MemoryTracker, TracksCurrentAndPeak) {
    MemoryTracker t;
    t.allocate(100);
    t.allocate(50);
    EXPECT_EQ(t.currentBytes(), 150u);
    t.deallocate(100);
    EXPECT_EQ(t.currentBytes(), 50u);
    t.allocate(30);
    EXPECT_EQ(t.currentBytes(), 80u);
    EXPECT_EQ(t.peakBytes(), 150u);
    EXPECT_EQ(t.allocationCount(), 3u);
    t.reset();
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_EQ(t.peakBytes(), 0u);
}

TEST(MemoryTracker, DeallocateNeverUnderflows) {
    MemoryTracker t;
    t.allocate(10);
    t.deallocate(25);
    EXPECT_EQ(t.currentBytes(), 0u);
}

TEST(MemoryTracker, ReservationIsRaii) {
    MemoryTracker t;
    {
        MemoryReservation r1(t, 64);
        {
            MemoryReservation r2(t, 32);
            EXPECT_EQ(t.currentBytes(), 96u);
        }
        EXPECT_EQ(t.currentBytes(), 64u);
    }
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_EQ(t.peakBytes(), 96u);

    MemoryReservation nothing(nullptr, 1000);  // null tracker is a no-op
}

TEST(MemoryTracker, TrackedVectorCountsBuffer) {
    MemoryTracker t;
    {
        TrackedVector<SortItem> buffer{TrackingAllocator<SortItem>(&t)};
        buffer.resize(1000);
        EXPECT_GE(t.currentBytes(), 1000 * sizeof(SortItem));
    }
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_GE(t.peakBytes(), 1000 * sizeof(SortItem));
}

namespace {

// MSVC Debug STL (_ITERATOR_DEBUG_LEVEL > 0) allocates a 16-byte proxy node per
// std::vector through a rebound allocator; Release and libstdc++/libc++ allocate 0.
template <class T>
std::size_t vectorProxyBytes() {
    MemoryTracker probe;
    TrackedVector<T> empty{TrackingAllocator<T>(&probe)};
    return probe.currentBytes();
}

}  // namespace

TEST(MemoryTracker, ReserveGivesExactPeak) {
    const std::size_t expected = vectorProxyBytes<std::int32_t>() + 256 * sizeof(std::int32_t);
    MemoryTracker t;
    {
        TrackedVector<std::int32_t> v{TrackingAllocator<std::int32_t>(&t)};
        v.reserve(256);
        EXPECT_EQ(t.currentBytes(), expected);
    }
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_EQ(t.peakBytes(), expected);
}

TEST(MemoryTracker, ScopedTrackingBindsDefaultAllocator) {
    const std::size_t expected = vectorProxyBytes<int>() + 100 * sizeof(int);
    MemoryTracker t;
    EXPECT_EQ(MemoryTracker::active(), nullptr);
    {
        ScopedMemoryTracking scope(t);
        EXPECT_EQ(MemoryTracker::active(), &t);
        TrackedVector<int> v;
        v.reserve(100);
        EXPECT_EQ(t.currentBytes(), expected);
    }
    EXPECT_EQ(MemoryTracker::active(), nullptr);
    EXPECT_EQ(t.currentBytes(), 0u);
    EXPECT_EQ(t.peakBytes(), expected);
}

TEST(MemoryTracker, NestedScopesRestorePrevious) {
    const std::size_t expected = vectorProxyBytes<char>() + 10u;
    MemoryTracker outer;
    MemoryTracker inner;
    ScopedMemoryTracking s1(outer);
    {
        ScopedMemoryTracking s2(inner);
        EXPECT_EQ(MemoryTracker::active(), &inner);
        TrackedVector<char> v(10);
        EXPECT_EQ(inner.currentBytes(), expected);
        EXPECT_EQ(outer.currentBytes(), 0u);
    }
    EXPECT_EQ(MemoryTracker::active(), &outer);
}

TEST(MemoryTracker, VectorWithoutTrackerWorks) {
    TrackedVector<int> v(50, 7);  // no active tracker -> behaves like std::allocator
    EXPECT_EQ(v.size(), 50u);
    EXPECT_EQ(v.get_allocator().tracker(), nullptr);
}

TEST(MemoryTracker, MoveKeepsAccountingConsistent) {
    const std::size_t proxy = vectorProxyBytes<int>();
    MemoryTracker t;
    {
        TrackedVector<int> a{TrackingAllocator<int>(&t)};
        a.reserve(10);
        a.resize(10, 7);
        const std::size_t bufA = a.capacity() * sizeof(int);
        TrackedVector<int> b = std::move(a);
        EXPECT_EQ(t.currentBytes(), bufA + 2 * proxy);
        TrackedVector<int> c = b;  // copy allocates a second buffer
        EXPECT_GT(c.capacity(), 0u);
        EXPECT_EQ(t.currentBytes(), bufA + c.capacity() * sizeof(int) + 3 * proxy);
    }
    EXPECT_EQ(t.currentBytes(), 0u);
}
