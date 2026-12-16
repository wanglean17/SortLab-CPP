#include <gtest/gtest.h>

#include <random>
#include <stdexcept>
#include <vector>

#include "core/ArrayGenerator.h"
#include "core/EventLog.h"

using namespace sortlab;

namespace {

std::vector<SortItem> items(std::initializer_list<int> values) {
    const std::vector<int> v(values);
    return ArrayGenerator::toItems(v);
}

}  // namespace

TEST(EventLog, RecordingDoesNotChangePlaybackState) {
    EventLog log;
    const auto init = items({3, 1, 2});
    log.begin(init);
    log.swap(0, 1);
    EXPECT_EQ(log.size(), 1u);
    EXPECT_TRUE(log.atStart());
    EXPECT_EQ(log.state().items, init);
}

TEST(EventLog, SwapForwardAndBack) {
    EventLog log;
    const auto init = items({3, 1, 2});
    log.begin(init);
    log.compare(0, 1);
    log.swap(0, 1);

    ASSERT_TRUE(log.stepForward());
    EXPECT_EQ(log.state().comparisons, 1u);
    EXPECT_EQ(log.state().activeA, 0);
    ASSERT_TRUE(log.stepForward());
    EXPECT_EQ(log.state().items[0].value, 1);
    EXPECT_EQ(log.state().items[1].value, 3);
    EXPECT_EQ(log.state().swaps, 1u);
    EXPECT_FALSE(log.stepForward());
    EXPECT_TRUE(log.atEnd());

    ASSERT_TRUE(log.stepBackward());
    EXPECT_EQ(log.state().items, init);
    EXPECT_EQ(log.state().swaps, 0u);
    ASSERT_TRUE(log.stepBackward());
    EXPECT_EQ(log.state().comparisons, 0u);
    EXPECT_EQ(log.state().activeA, -1);
    EXPECT_FALSE(log.stepBackward());
}

TEST(EventLog, WriteStoresOverwrittenItem) {
    EventLog log;
    const auto init = items({5, 6});
    log.begin(init);
    log.write(1, SortItem{42, 0});
    log.write(1, SortItem{43, 0});
    EXPECT_EQ(log.events()[0].prevItem, (SortItem{6, 1}));
    EXPECT_EQ(log.events()[1].prevItem, (SortItem{42, 0}));

    log.seek(2);
    EXPECT_EQ(log.state().items[1], (SortItem{43, 0}));
    log.stepBackward();
    EXPECT_EQ(log.state().items[1], (SortItem{42, 0}));
    log.stepBackward();
    EXPECT_EQ(log.state().items, init);
}

TEST(EventLog, VisualMarkersAreReversible) {
    EventLog log;
    log.begin(items({1, 2, 3, 4}));
    log.setRange(0, 3);
    log.setPivot(2);
    log.highlightLine(5);
    log.markSorted(3);
    log.setRange(0, 1);
    log.setPivot(-1);
    log.highlightLine(7);
    log.markSorted(3);  // marking twice must be undone correctly

    log.seek(log.size());
    const auto& s = log.state();
    EXPECT_EQ(s.rangeLo, 0);
    EXPECT_EQ(s.rangeHi, 1);
    EXPECT_EQ(s.pivot, -1);
    EXPECT_EQ(s.line, 7);
    EXPECT_EQ(s.sorted[3], 1);

    log.seek(4);
    EXPECT_EQ(s.rangeHi, 3);
    EXPECT_EQ(s.pivot, 2);
    EXPECT_EQ(s.line, 5);
    EXPECT_EQ(s.sorted[3], 1);

    log.seek(3);
    EXPECT_EQ(s.sorted[3], 0);
    log.seek(0);
    EXPECT_EQ(s.rangeLo, -1);
    EXPECT_EQ(s.pivot, -1);
    EXPECT_EQ(s.line, -1);
}

TEST(EventLog, RandomizedRoundTrip) {
    // Bubble sort recorded through the log: forward replay must reproduce the
    // sorted array, full backward replay must restore the initial one.
    GeneratorConfig cfg;
    cfg.size = 60;
    cfg.minValue = -20;
    cfg.maxValue = 20;
    auto arr = ArrayGenerator::generate(cfg);
    const auto init = arr;

    EventLog log;
    log.begin(arr);
    std::mt19937 rng(7);
    for (std::size_t i = 0; i < arr.size(); ++i) {
        for (std::size_t j = 0; j + 1 < arr.size() - i; ++j) {
            const int a = static_cast<int>(j);
            log.compare(a, a + 1);
            if (arr[j].value > arr[j + 1].value) {
                if (rng() % 2 == 0) {
                    std::swap(arr[j], arr[j + 1]);
                    log.swap(a, a + 1);
                } else {  // same effect expressed as two writes
                    const SortItem tmp = arr[j];
                    arr[j] = arr[j + 1];
                    log.write(a, arr[j]);
                    arr[j + 1] = tmp;
                    log.write(a + 1, tmp);
                }
            }
        }
        log.markSorted(static_cast<int>(arr.size() - 1 - i));
    }

    log.seek(log.size());
    EXPECT_EQ(log.state().items, arr);
    while (log.stepBackward()) {
    }
    EXPECT_EQ(log.state().items, init);
    EXPECT_EQ(log.state().comparisons, 0u);
    EXPECT_EQ(log.state().swaps, 0u);
    EXPECT_EQ(log.state().writes, 0u);

    log.seek(log.size() / 2);
    const auto middle = log.state().items;
    log.seek(log.size());
    log.seek(log.size() / 2);
    EXPECT_EQ(log.state().items, middle);
}

TEST(EventLog, InvalidIndexThrows) {
    EventLog log;
    log.begin(items({1, 2}));
    EXPECT_THROW(log.swap(0, 2), std::out_of_range);
    EXPECT_THROW(log.write(-1, SortItem{}), std::out_of_range);
    EXPECT_EQ(log.size(), 0u);
}

TEST(EventLog, BeginClearsPreviousRecording) {
    EventLog log;
    log.begin(items({2, 1}));
    log.swap(0, 1);
    log.stepForward();
    log.begin(items({9}));
    EXPECT_EQ(log.size(), 0u);
    EXPECT_EQ(log.cursor(), 0u);
    ASSERT_EQ(log.state().items.size(), 1u);
    EXPECT_EQ(log.state().items[0].value, 9);
}
