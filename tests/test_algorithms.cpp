#include <gtest/gtest.h>

#include <algorithm>
#include <climits>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/ArrayGenerator.h"
#include "core/EventLog.h"
#include "core/ISortAlgorithm.h"
#include "core/SortTypes.h"
#include "core/SortVerifier.h"
#include "core/algorithms/AlgorithmRegistry.h"
#include "core/algorithms/CountingSort.h"

using namespace sortlab;

namespace {

std::vector<SortItem> makeItems(std::initializer_list<int> values) {
    const std::vector<int> v(values);
    return ArrayGenerator::toItems(v);
}

std::vector<int> extractValues(std::span<const SortItem> items) {
    std::vector<int> out;
    out.reserve(items.size());
    for (const SortItem& it : items) {
        out.push_back(it.value);
    }
    return out;
}

// Verifies that `after` is an exact permutation of `before` (preserving every
// (value, originalIndex) pair) AND its values match `std::sort`.
void expectMatchesStdSort(const std::vector<SortItem>& before,
                          const std::vector<SortItem>& after) {
    ASSERT_EQ(after.size(), before.size());
    EXPECT_TRUE(isSorted(after));

    std::vector<int> expectedValues = extractValues(before);
    std::sort(expectedValues.begin(), expectedValues.end());
    EXPECT_EQ(extractValues(after), expectedValues);

    auto byPair = [](const SortItem& a, const SortItem& b) {
        if (a.value != b.value) return a.value < b.value;
        return a.originalIndex < b.originalIndex;
    };
    std::vector<SortItem> normBefore = before;
    std::vector<SortItem> normAfter = after;
    std::sort(normBefore.begin(), normBefore.end(), byPair);
    std::sort(normAfter.begin(), normAfter.end(), byPair);
    EXPECT_EQ(normAfter, normBefore);
}

int countPseudocodeLines(std::string_view code) {
    if (code.empty()) return 0;
    int lines = 1;
    for (char c : code) {
        if (c == '\n') ++lines;
    }
    return lines;
}

constexpr std::string_view kAllAlgorithmIds[] = {
    "bubble",   "selection", "insertion", "merge", "quick", "heap",
    "cocktail", "comb",      "gnome",     "counting", "radix",
    "shell",    "intro",     "tim",       "parallel_merge",
    "std_sort", "std_stable_sort",
};

std::string algoParamName(const ::testing::TestParamInfo<std::string_view>& info) {
    std::string s(info.param);
    for (char& c : s) {
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9')) {
            c = '_';
        }
    }
    return s;
}

}  // namespace

// ---------- SortVerifier unit tests ----------

TEST(SortVerifier, OrderedAndStableChecks) {
    EXPECT_TRUE(isSorted({}));
    EXPECT_TRUE(isStable({}));

    const auto single = makeItems({42});
    EXPECT_TRUE(isSorted(single));
    EXPECT_TRUE(isStable(single));

    const std::vector<SortItem> stableSorted = {
        {-5, 1}, {-5, 3}, {0, 0}, {7, 2}, {7, 4},
    };
    EXPECT_TRUE(isSorted(stableSorted));
    EXPECT_TRUE(isStable(stableSorted));

    const std::vector<SortItem> unstableSorted = {
        {-5, 3}, {-5, 1}, {0, 0}, {7, 2}, {7, 4},
    };
    EXPECT_TRUE(isSorted(unstableSorted));
    EXPECT_FALSE(isStable(unstableSorted));

    const std::vector<SortItem> unsorted = {
        {2, 0}, {1, 1}, {2, 2},
    };
    EXPECT_FALSE(isSorted(unsorted));
    EXPECT_FALSE(isStable(unsorted));
}

// ---------- AlgorithmRegistry tests ----------

TEST(AlgorithmRegistry, ContainsFifteenAlgorithmsAndTwoBaselines) {
    const auto investigated = AlgorithmRegistry::investigated();
    const auto baselines = AlgorithmRegistry::baselines();
    const auto all = AlgorithmRegistry::all();

    EXPECT_EQ(investigated.size(), 15u);
    EXPECT_EQ(baselines.size(), 2u);
    EXPECT_EQ(all.size(), 17u);

    std::set<std::string_view> ids;
    for (ISortAlgorithm* algo : investigated) {
        ASSERT_NE(algo, nullptr);
        EXPECT_FALSE(algo->isBaseline()) << algo->id();
        EXPECT_NE(algo->category(), AlgorithmCategory::Baseline) << algo->id();
    }
    for (ISortAlgorithm* algo : baselines) {
        ASSERT_NE(algo, nullptr);
        EXPECT_TRUE(algo->isBaseline()) << algo->id();
        EXPECT_EQ(algo->category(), AlgorithmCategory::Baseline) << algo->id();
    }
    for (ISortAlgorithm* algo : all) {
        EXPECT_FALSE(algo->id().empty());
        EXPECT_FALSE(algo->name().empty());
        EXPECT_FALSE(algo->pseudocode().empty());
        EXPECT_FALSE(algo->cppSnippet().empty());
        EXPECT_FALSE(algo->theoreticalComplexity().average.empty());
        EXPECT_TRUE(ids.insert(algo->id()).second) << "Duplicate id: " << algo->id();
        EXPECT_EQ(AlgorithmRegistry::findById(algo->id()), algo);
    }
    EXPECT_EQ(AlgorithmRegistry::findById("non_existent_algo"), nullptr);

    for (std::string_view expectedId :
         {"bubble", "selection", "insertion", "merge", "quick", "heap", "cocktail", "comb",
          "gnome", "counting", "radix", "shell", "intro", "tim", "parallel_merge", "std_sort",
          "std_stable_sort"}) {
        EXPECT_NE(AlgorithmRegistry::findById(expectedId), nullptr) << "Missing: " << expectedId;
    }
}

// ---------- Parameterized tests across ALL 11 algorithms + 2 STL baselines ----------

class AllAlgorithmsTest : public ::testing::TestWithParam<std::string_view> {
protected:
    ISortAlgorithm* currentAlgo() const {
        ISortAlgorithm* algo = AlgorithmRegistry::findById(GetParam());
        EXPECT_NE(algo, nullptr) << GetParam();
        return algo;
    }

    void verifyBothModes(const std::vector<SortItem>& input, const SortConfig& cfg = {}) {
        ISortAlgorithm* algo = currentAlgo();
        ASSERT_NE(algo, nullptr);
        CancelFlag cancel{false};

        // Benchmark mode
        {
            std::vector<SortItem> arr = input;
            SortMetrics metrics;
            algo->runBenchmark(arr, cfg, metrics, cancel);
            EXPECT_FALSE(metrics.cancelled) << algo->id();
            EXPECT_TRUE(metrics.isSorted) << algo->id();
            expectMatchesStdSort(input, arr);
        }

        // Visual mode
        {
            std::vector<SortItem> arr = input;
            EventLog log;
            log.begin(arr);
            SortMetrics metrics;
            algo->runVisual(arr, cfg, log, metrics);
            EXPECT_FALSE(metrics.cancelled) << algo->id();
            EXPECT_TRUE(metrics.isSorted) << algo->id();
            expectMatchesStdSort(input, arr);
        }
    }
};

TEST_P(AllAlgorithmsTest, BoundaryEmptyAndSingleElement) {
    verifyBothModes({});
    verifyBothModes(makeItems({0}));
    verifyBothModes(makeItems({-42}));
    verifyBothModes(makeItems({INT_MAX}));
    verifyBothModes(makeItems({INT_MIN}));
}

TEST_P(AllAlgorithmsTest, BoundaryTwoElements) {
    verifyBothModes(makeItems({1, 2}));
    verifyBothModes(makeItems({2, 1}));
    verifyBothModes(makeItems({-5, -5}));
    verifyBothModes(makeItems({5, -5}));
    verifyBothModes(makeItems({INT_MAX, INT_MIN}));
}

TEST_P(AllAlgorithmsTest, BoundaryAllEqualElements) {
    verifyBothModes(makeItems({7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7}));
    verifyBothModes(makeItems({-9, -9, -9, -9, -9, -9, -9, -9}));
    verifyBothModes(makeItems({0, 0, 0, 0, 0, 0}));
}

TEST_P(AllAlgorithmsTest, NegativeNumbers) {
    verifyBothModes(makeItems({-10, -1, -500, -3, -10, -99, -2, -500, -42}));
    verifyBothModes(makeItems({0, -1, 1, -2, 2, -100, 100, -1, 0, 1}));
}

TEST_P(AllAlgorithmsTest, WideAndExtremeIntRange) {
    verifyBothModes(
        makeItems({1'000'000, -1'000'000, 0, 500'000, -500'000, 42, -42, 1'000'000}));
    verifyBothModes(
        makeItems({INT_MAX, 0, INT_MIN, -1, 1, INT_MAX, INT_MIN, -123456789, 123456789}));
}

TEST_P(AllAlgorithmsTest, MatchesStdSortOnAllSevenDistributions) {
    for (ArrayDistribution dist : kAllDistributions) {
        GeneratorConfig gen;
        gen.size = 127;  // odd non-power-of-two size exercises split boundaries
        gen.minValue = -250;
        gen.maxValue = 250;
        gen.distribution = dist;
        gen.seed = 2026;
        const auto input = ArrayGenerator::generate(gen);
        verifyBothModes(input);
    }
}

TEST_P(AllAlgorithmsTest, StabilityMatchesTheoreticalGuarantee) {
    ISortAlgorithm* algo = currentAlgo();
    ASSERT_NE(algo, nullptr);

    // Expected stable set across all 15 algorithms (+ std::stable_sort baseline).
    const std::set<std::string_view> mustBeStable = {
        "bubble", "insertion", "merge", "cocktail", "gnome",
        "counting", "radix", "tim", "parallel_merge", "std_stable_sort",
    };
    const bool expectedStable = mustBeStable.contains(algo->id());
    EXPECT_EQ(algo->isStableByTheory(), expectedStable) << algo->id();

    if (!expectedStable) {
        return;
    }

    // 1. Duplicate-heavy random distribution with negative and positive values
    GeneratorConfig gen;
    gen.size = 160;
    gen.minValue = -8;
    gen.maxValue = 8;
    gen.distribution = ArrayDistribution::ManyDuplicates;
    gen.distinctValues = 6;
    gen.seed = 777;
    const auto dupInput = ArrayGenerator::generate(gen);

    // 2. Extreme-range array with duplicates (exercises CountingSort fallback & Radix signs)
    const auto extremeDup = makeItems(
        {INT_MAX, -5, INT_MIN, 0, -5, INT_MAX, INT_MIN, 0, -5, INT_MIN, INT_MAX, 0});

    for (const auto& input : {dupInput, extremeDup}) {
        CancelFlag cancel{false};
        std::vector<SortItem> benchArr = input;
        SortMetrics benchMetrics;
        algo->runBenchmark(benchArr, {}, benchMetrics, cancel);
        EXPECT_TRUE(isStable(benchArr)) << algo->id() << " failed stability in benchmark mode";
        EXPECT_TRUE(benchMetrics.isStable) << algo->id();

        std::vector<SortItem> visArr = input;
        EventLog log;
        log.begin(visArr);
        SortMetrics visMetrics;
        algo->runVisual(visArr, {}, log, visMetrics);
        EXPECT_TRUE(isStable(visArr)) << algo->id() << " failed stability in visual mode";
        EXPECT_TRUE(visMetrics.isStable) << algo->id();
    }
}

TEST_P(AllAlgorithmsTest, EventLogTimeMachineForwardAndFullRewind) {
    ISortAlgorithm* algo = currentAlgo();
    ASSERT_NE(algo, nullptr);

    GeneratorConfig gen;
    gen.size = 45;
    gen.minValue = -30;
    gen.maxValue = 30;
    gen.distribution = ArrayDistribution::Random;
    gen.seed = 31415;

    const auto initial = ArrayGenerator::generate(gen);
    std::vector<SortItem> directSorted = initial;
    EventLog log;
    log.begin(directSorted);
    SortMetrics metrics;

    algo->runVisual(directSorted, {}, log, metrics);
    ASSERT_TRUE(isSorted(directSorted));
    EXPECT_GT(log.size(), 0u);
    EXPECT_TRUE(log.atStart());
    EXPECT_EQ(log.state().items, initial);

    // Validate pseudocode line numbers on every HighlightLine event.
    const int totalLines = countPseudocodeLines(algo->pseudocode());
    for (const SortEvent& ev : log.events()) {
        if (ev.type == SortEventType::HighlightLine) {
            EXPECT_GE(ev.a, -1) << algo->id();
            EXPECT_LT(ev.a, totalLines) << algo->id();
        }
    }

    // Play forward step-by-step to the end: must produce the exact sorted array.
    while (log.stepForward()) {
    }
    EXPECT_TRUE(log.atEnd());
    EXPECT_EQ(log.state().items, directSorted);
    EXPECT_TRUE(isSorted(log.state().items));
    if (algo->isStableByTheory()) {
        EXPECT_TRUE(isStable(log.state().items));
    }
    for (std::size_t i = 0; i < initial.size(); ++i) {
        EXPECT_EQ(log.state().sorted[i], 1u) << algo->id() << " index " << i << " not marked";
    }

    // Snapshot midpoint via seek, move to end, and seek back to midpoint.
    const std::size_t midStep = log.size() / 2;
    log.seek(midStep);
    const std::vector<SortItem> midItems = log.state().items;
    log.seek(log.size());
    EXPECT_EQ(log.state().items, directSorted);
    log.seek(midStep);
    EXPECT_EQ(log.state().items, midItems);

    // Step backward from the end all the way to step 0: must restore exact initial state.
    log.seek(log.size());
    while (log.stepBackward()) {
    }
    EXPECT_TRUE(log.atStart());
    EXPECT_EQ(log.cursor(), 0u);
    EXPECT_EQ(log.state().items, initial);
    EXPECT_EQ(log.state().comparisons, 0u);
    EXPECT_EQ(log.state().swaps, 0u);
    EXPECT_EQ(log.state().writes, 0u);
    EXPECT_EQ(log.state().pivot, -1);
    EXPECT_EQ(log.state().rangeLo, -1);
    EXPECT_EQ(log.state().rangeHi, -1);
    EXPECT_EQ(log.state().line, -1);
    for (std::uint8_t flag : log.state().sorted) {
        EXPECT_EQ(flag, 0u);
    }
}

TEST_P(AllAlgorithmsTest, MetricsAndPeakExtraBytes) {
    ISortAlgorithm* algo = currentAlgo();
    ASSERT_NE(algo, nullptr);

    GeneratorConfig gen;
    gen.size = 120;
    gen.minValue = -200;
    gen.maxValue = 200;
    gen.distribution = ArrayDistribution::Reversed;
    gen.seed = 99;

    std::vector<SortItem> items = ArrayGenerator::generate(gen);
    SortMetrics metrics;
    CancelFlag cancel{false};
    algo->runBenchmark(items, {}, metrics, cancel);

    EXPECT_TRUE(metrics.isSorted);
    EXPECT_FALSE(metrics.cancelled);
    EXPECT_GE(metrics.elapsedMicroseconds, 0.0);
    EXPECT_GT(metrics.arrayAccesses, 0u) << algo->id();

    if (algo->category() == AlgorithmCategory::NonComparison) {
        EXPECT_EQ(metrics.comparisons, 0u) << algo->id();
    } else {
        EXPECT_GT(metrics.comparisons, 0u) << algo->id();
    }

    const std::string_view id = algo->id();
    if (id == "merge" || id == "parallel_merge" || id == "counting" || id == "radix") {
        EXPECT_GE(metrics.peakExtraBytes, items.size() * sizeof(SortItem)) << id;
    } else if (id == "tim") {
        EXPECT_GT(metrics.peakExtraBytes, 0u) << id;
    } else if (!algo->isBaseline()) {
        EXPECT_EQ(metrics.peakExtraBytes, 0u) << id;
    }
}

TEST(XrayLineMapping, EveryInvestigatedAlgorithmHasValidExplicitCppLineMap) {
    auto splitLines = [](std::string_view code) {
        std::vector<std::string_view> lines;
        std::size_t start = 0;
        while (start <= code.size()) {
            const std::size_t nl = code.find('\n', start);
            if (nl == std::string_view::npos) {
                lines.push_back(code.substr(start));
                break;
            }
            lines.push_back(code.substr(start, nl - start));
            start = nl + 1;
        }
        return lines;
    };
    auto trim = [](std::string_view s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
            s.remove_prefix(1);
        }
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
            s.remove_suffix(1);
        }
        return s;
    };

    GeneratorConfig gen;
    gen.size = 45;
    gen.minValue = -40;
    gen.maxValue = 60;
    gen.distribution = ArrayDistribution::Random;
    gen.seed = 2026;
    const auto input = ArrayGenerator::generate(gen);

    for (ISortAlgorithm* algo : AlgorithmRegistry::investigated()) {
        const auto pseudoLines = splitLines(algo->pseudocode());
        const auto cppLines = splitLines(algo->cppSnippet());
        const auto map = algo->pseudocodeToCppLineMap();

        ASSERT_EQ(map.size(), pseudoLines.size()) << algo->id();
        for (std::size_t p = 0; p < map.size(); ++p) {
            const int cppIdx = map[p];
            ASSERT_GE(cppIdx, 0) << algo->id() << " pseudo line " << p;
            ASSERT_LT(cppIdx, static_cast<int>(cppLines.size()))
                << algo->id() << " pseudo line " << p;
            const std::string_view trimmed = trim(cppLines[static_cast<std::size_t>(cppIdx)]);
            EXPECT_FALSE(trimmed.empty()) << algo->id() << " maps to empty C++ line " << cppIdx;
            EXPECT_NE(trimmed, "}") << algo->id() << " maps pseudo " << p << " to closing brace";
            EXPECT_NE(trimmed, "};") << algo->id() << " maps pseudo " << p << " to closing brace";
            EXPECT_EQ(algo->mapPseudocodeToCppLine(static_cast<int>(p)), cppIdx);
        }
        EXPECT_EQ(algo->mapPseudocodeToCppLine(-1), -1);
        EXPECT_EQ(algo->mapPseudocodeToCppLine(static_cast<int>(pseudoLines.size())), -1);

        // Verify emitted HighlightLine events cover multiple distinct meaningful C++ lines.
        std::vector<SortItem> work = input;
        EventLog log;
        log.begin(work);
        SortMetrics metrics;
        algo->runVisual(work, {}, log, metrics);
        std::set<int> distinctCppLines;
        for (const SortEvent& ev : log.events()) {
            if (ev.type == SortEventType::HighlightLine && ev.a >= 0) {
                const int cppIdx = algo->mapPseudocodeToCppLine(ev.a);
                EXPECT_GE(cppIdx, 0) << algo->id() << " emitted unmapped line " << ev.a;
                if (cppIdx >= 0) distinctCppLines.insert(cppIdx);
            }
        }
        EXPECT_GE(distinctCppLines.size(), 3u) << algo->id();
    }
}

INSTANTIATE_TEST_SUITE_P(Algorithms, AllAlgorithmsTest,
                         ::testing::ValuesIn(kAllAlgorithmIds), algoParamName);

// ---------- Specialized algorithm behavior tests ----------

TEST(CountingSortSafety, ExtremeRangeProtectsAgainstMemoryOverflow) {
    ISortAlgorithm* counting = AlgorithmRegistry::findById("counting");
    ASSERT_NE(counting, nullptr);

    // Span is INT_MAX - INT_MIN + 1 = 4,294,967,296 (> CountingSort::kMaxDirectRange).
    // Naive counting sort would try to allocate 32 GiB or suffer signed int overflow.
    const auto input = makeItems({
        INT_MAX, -100'000'000, INT_MIN, 0, 42, -42, INT_MAX, INT_MIN, 100'000'000, 0,
    });

    std::vector<SortItem> arr = input;
    SortMetrics metrics;
    CancelFlag cancel{false};
    counting->runBenchmark(arr, {}, metrics, cancel);

    expectMatchesStdSort(input, arr);
    EXPECT_TRUE(isStable(arr));
    EXPECT_TRUE(metrics.isStable);
    EXPECT_GT(metrics.peakExtraBytes, 0u);
    // Bounded to O(n) + 256 buckets (a few KiB), nowhere near megabytes/gigabytes.
    EXPECT_LT(metrics.peakExtraBytes, 64u * 1024u);
}

TEST(QuickSortStrategies, AllFourPivotStrategiesAndVisualMarkersWork) {
    ISortAlgorithm* quick = AlgorithmRegistry::findById("quick");
    ASSERT_NE(quick, nullptr);

    const PivotStrategy strategies[] = {
        PivotStrategy::First,
        PivotStrategy::Last,
        PivotStrategy::Random,
        PivotStrategy::MedianOfThree,
    };

    for (PivotStrategy strategy : strategies) {
        SortConfig cfg;
        cfg.pivot = strategy;
        cfg.seed = 1337;

        for (ArrayDistribution dist : kAllDistributions) {
            GeneratorConfig gen;
            gen.size = 96;
            gen.minValue = -100;
            gen.maxValue = 100;
            gen.distribution = dist;
            gen.seed = 555;
            const auto input = ArrayGenerator::generate(gen);

            std::vector<SortItem> arr = input;
            EventLog log;
            log.begin(arr);
            SortMetrics metrics;
            quick->runVisual(arr, cfg, log, metrics);
            expectMatchesStdSort(input, arr);

            bool sawPivot = false;
            bool sawRange = false;
            for (const SortEvent& e : log.events()) {
                if (e.type == SortEventType::SetPivot && e.a >= 0) sawPivot = true;
                if (e.type == SortEventType::SetRange && e.a >= 0 && e.b >= 0) sawRange = true;
            }
            EXPECT_TRUE(sawPivot);
            EXPECT_TRUE(sawRange);
        }
    }
}

TEST(HeapSortVisual, MarksShrinkingHeapBoundaries) {
    ISortAlgorithm* heap = AlgorithmRegistry::findById("heap");
    ASSERT_NE(heap, nullptr);

    auto arr = makeItems({9, -3, 5, 0, 12, -8, 5, 1});
    EventLog log;
    log.begin(arr);
    SortMetrics metrics;
    heap->runVisual(arr, {}, log, metrics);

    EXPECT_TRUE(isSorted(arr));
    std::set<int> distinctRangeEnds;
    for (const SortEvent& e : log.events()) {
        if (e.type == SortEventType::SetRange && e.a == 0 && e.b >= 0) {
            distinctRangeEnds.insert(e.b);
        }
    }
    // Heap boundary [0..end] shrinks step-by-step across extraction passes.
    EXPECT_GE(distinctRangeEnds.size(), 5u);
}

TEST(BubbleAndCocktail, EarlyExitOnSortedArrayIsLinear) {
    GeneratorConfig gen;
    gen.size = 100;
    gen.minValue = -50;
    gen.maxValue = 50;
    gen.distribution = ArrayDistribution::Sorted;
    const auto sortedInput = ArrayGenerator::generate(gen);

    for (std::string_view id : {"bubble", "cocktail"}) {
        ISortAlgorithm* algo = AlgorithmRegistry::findById(id);
        ASSERT_NE(algo, nullptr);
        std::vector<SortItem> arr = sortedInput;
        SortMetrics metrics;
        CancelFlag cancel{false};
        algo->runBenchmark(arr, {}, metrics, cancel);
        EXPECT_EQ(metrics.comparisons, 99u) << id;
        EXPECT_EQ(metrics.swaps, 0u) << id;
        EXPECT_TRUE(metrics.isSorted);
        EXPECT_TRUE(metrics.isStable);
    }
}

TEST(RadixSortBases, SupportsVariousBasesWithNegativesAndStability) {
    ISortAlgorithm* radix = AlgorithmRegistry::findById("radix");
    ASSERT_NE(radix, nullptr);

    GeneratorConfig gen;
    gen.size = 150;
    gen.minValue = -5000;
    gen.maxValue = 5000;
    gen.distribution = ArrayDistribution::ManyDuplicates;
    gen.distinctValues = 15;
    gen.seed = 2025;
    const auto input = ArrayGenerator::generate(gen);

    for (int base : {2, 3, 8, 10, 16, 256}) {
        SortConfig cfg;
        cfg.radixBase = base;
        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        CancelFlag cancel{false};
        radix->runBenchmark(arr, cfg, metrics, cancel);
        expectMatchesStdSort(input, arr);
        EXPECT_TRUE(isStable(arr)) << "base=" << base;
    }
}

TEST(Cancellation, StopsEarlyWhenCancelFlagIsSet) {
    GeneratorConfig gen;
    gen.size = 200;
    gen.distribution = ArrayDistribution::Reversed;
    const auto input = ArrayGenerator::generate(gen);

    CancelFlag presetCancel{true};
    for (ISortAlgorithm* algo : AlgorithmRegistry::all()) {
        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        algo->runBenchmark(arr, {}, metrics, presetCancel);
        EXPECT_TRUE(metrics.cancelled) << algo->id();
        EXPECT_EQ(metrics.comparisons, 0u) << algo->id();
    }
}

TEST(ShellSortGaps, AllGapSequencesProduceSortedInPlaceOutput) {
    ISortAlgorithm* shell = AlgorithmRegistry::findById("shell");
    ASSERT_NE(shell, nullptr);

    GeneratorConfig gen;
    gen.size = 400;
    gen.minValue = -2000;
    gen.maxValue = 2000;
    gen.distribution = ArrayDistribution::Random;
    gen.seed = 9001;
    const auto input = ArrayGenerator::generate(gen);

    for (GapSequence seq : {GapSequence::Shell, GapSequence::Knuth, GapSequence::Ciura}) {
        SortConfig cfg;
        cfg.gaps = seq;
        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        CancelFlag cancel{false};
        shell->runBenchmark(arr, cfg, metrics, cancel);
        expectMatchesStdSort(input, arr);
        EXPECT_EQ(metrics.peakExtraBytes, 0u);
        EXPECT_TRUE(metrics.isSorted);
    }
}

TEST(IntroSort, HandlesAntiQuickSortAndLargeReversedArrays) {
    ISortAlgorithm* intro = AlgorithmRegistry::findById("intro");
    ASSERT_NE(intro, nullptr);

    for (ArrayDistribution dist : {ArrayDistribution::AntiQuickSort, ArrayDistribution::Reversed,
                                   ArrayDistribution::ManyDuplicates}) {
        GeneratorConfig gen;
        gen.size = 2000;
        gen.minValue = -10000;
        gen.maxValue = 10000;
        gen.distribution = dist;
        gen.seed = 777;
        const auto input = ArrayGenerator::generate(gen);

        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        CancelFlag cancel{false};
        intro->runBenchmark(arr, {}, metrics, cancel);
        expectMatchesStdSort(input, arr);
        EXPECT_TRUE(metrics.isSorted);
    }
}

TEST(TimSort, StrictlyStableOnLargeDuplicateAndMixedRuns) {
    ISortAlgorithm* tim = AlgorithmRegistry::findById("tim");
    ASSERT_NE(tim, nullptr);

    for (ArrayDistribution dist :
         {ArrayDistribution::ManyDuplicates, ArrayDistribution::OrganPipe,
          ArrayDistribution::Reversed, ArrayDistribution::Random}) {
        GeneratorConfig gen;
        gen.size = 1500;
        gen.minValue = -50;
        gen.maxValue = 50;
        gen.distribution = dist;
        gen.distinctValues = 12;
        gen.seed = 31415;
        const auto input = ArrayGenerator::generate(gen);

        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        CancelFlag cancel{false};
        tim->runBenchmark(arr, {}, metrics, cancel);
        expectMatchesStdSort(input, arr);
        EXPECT_TRUE(isStable(arr));
        EXPECT_TRUE(metrics.isStable);
        EXPECT_GT(metrics.peakExtraBytes, 0u);
    }
}

TEST(ParallelMergeSort, CorrectAndStableAcrossThreadCounts) {
    ISortAlgorithm* pmerge = AlgorithmRegistry::findById("parallel_merge");
    ASSERT_NE(pmerge, nullptr);

    // Above kParallelCutoff (2048) so real std::thread workers are spawned.
    GeneratorConfig gen;
    gen.size = 6000;
    gen.minValue = -500;
    gen.maxValue = 500;
    gen.distribution = ArrayDistribution::ManyDuplicates;
    gen.distinctValues = 25;
    gen.seed = 2026;
    const auto input = ArrayGenerator::generate(gen);

    for (int threads : {1, 2, 4, 8}) {
        SortConfig cfg;
        cfg.threadCount = threads;
        std::vector<SortItem> arr = input;
        SortMetrics metrics;
        CancelFlag cancel{false};
        pmerge->runBenchmark(arr, cfg, metrics, cancel);
        expectMatchesStdSort(input, arr);
        EXPECT_TRUE(isStable(arr)) << "threads=" << threads;
        EXPECT_TRUE(metrics.isSorted) << "threads=" << threads;
        EXPECT_TRUE(metrics.isStable) << "threads=" << threads;
        EXPECT_GT(metrics.comparisons, 0u) << "threads=" << threads;
        EXPECT_GT(metrics.arrayAccesses, 0u) << "threads=" << threads;
        EXPECT_GE(metrics.peakExtraBytes, input.size() * sizeof(SortItem)) << "threads=" << threads;
    }
}
