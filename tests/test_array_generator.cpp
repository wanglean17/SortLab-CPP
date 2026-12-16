#include <gtest/gtest.h>

#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/ArrayGenerator.h"

using namespace sortlab;

namespace {

GeneratorConfig makeConfig(ArrayDistribution d, std::size_t n = 1000, int lo = -500, int hi = 500,
                           std::uint64_t seed = 12345) {
    GeneratorConfig c;
    c.size = n;
    c.minValue = lo;
    c.maxValue = hi;
    c.distribution = d;
    c.seed = seed;
    return c;
}

std::string distributionName(ArrayDistribution d) {
    switch (d) {
        case ArrayDistribution::Random: return "Random";
        case ArrayDistribution::Sorted: return "Sorted";
        case ArrayDistribution::Reversed: return "Reversed";
        case ArrayDistribution::NearlySorted: return "NearlySorted";
        case ArrayDistribution::ManyDuplicates: return "ManyDuplicates";
        case ArrayDistribution::OrganPipe: return "OrganPipe";
        case ArrayDistribution::AntiQuickSort: return "AntiQuickSort";
    }
    return "Unknown";
}

}  // namespace

// ---------- properties common to all 7 distributions ----------

class AllDistributions : public ::testing::TestWithParam<ArrayDistribution> {};

TEST_P(AllDistributions, SizeRangeAndOriginalIndex) {
    const auto items = ArrayGenerator::generate(makeConfig(GetParam()));
    ASSERT_EQ(items.size(), 1000u);
    for (std::size_t i = 0; i < items.size(); ++i) {
        EXPECT_EQ(items[i].originalIndex, static_cast<int>(i));
        EXPECT_GE(items[i].value, -500);
        EXPECT_LE(items[i].value, 500);
    }
}

TEST_P(AllDistributions, ReproducibleBySeed) {
    const auto a = ArrayGenerator::generateValues(makeConfig(GetParam()));
    const auto b = ArrayGenerator::generateValues(makeConfig(GetParam()));
    EXPECT_EQ(a, b);
}

TEST_P(AllDistributions, ContainsNegativeNumbers) {
    const auto v = ArrayGenerator::generateValues(makeConfig(GetParam(), 200, -100, 100));
    EXPECT_TRUE(std::any_of(v.begin(), v.end(), [](int x) { return x < 0; }));
}

TEST_P(AllDistributions, EmptyAndSingleElement) {
    EXPECT_TRUE(ArrayGenerator::generate(makeConfig(GetParam(), 0)).empty());
    const auto one = ArrayGenerator::generate(makeConfig(GetParam(), 1, 7, 9));
    ASSERT_EQ(one.size(), 1u);
    EXPECT_GE(one[0].value, 7);
    EXPECT_LE(one[0].value, 9);
}

TEST_P(AllDistributions, MinEqualsMaxGivesConstantArray) {
    const auto v = ArrayGenerator::generateValues(makeConfig(GetParam(), 50, -3, -3));
    ASSERT_EQ(v.size(), 50u);
    EXPECT_TRUE(std::all_of(v.begin(), v.end(), [](int x) { return x == -3; }));
}

TEST_P(AllDistributions, FullIntRangeDoesNotOverflow) {
    const auto v = ArrayGenerator::generateValues(makeConfig(GetParam(), 257, INT_MIN, INT_MAX));
    ASSERT_EQ(v.size(), 257u);  // values are int by type; just make sure nothing throws/UB-crashes
}

TEST_P(AllDistributions, OddSizesWork) {
    for (std::size_t n : {2u, 3u, 5u, 7u, 13u}) {
        EXPECT_EQ(ArrayGenerator::generate(makeConfig(GetParam(), n)).size(), n);
    }
}

INSTANTIATE_TEST_SUITE_P(ArrayGenerator, AllDistributions, ::testing::ValuesIn(kAllDistributions),
                         [](const auto& info) { return distributionName(info.param); });

// ---------- distribution-specific shape ----------

TEST(ArrayGenerator, DifferentSeedsGiveDifferentRandomArrays) {
    const auto a = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::Random, 1000, -500, 500, 1));
    const auto b = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::Random, 1000, -500, 500, 2));
    EXPECT_NE(a, b);
}

TEST(ArrayGenerator, SortedIsNonDecreasingAndSpansRange) {
    const auto v = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::Sorted));
    EXPECT_TRUE(std::is_sorted(v.begin(), v.end()));
    EXPECT_EQ(v.front(), -500);
    EXPECT_EQ(v.back(), 500);
}

TEST(ArrayGenerator, ReversedIsNonIncreasing) {
    const auto v = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::Reversed));
    EXPECT_TRUE(std::is_sorted(v.rbegin(), v.rend()));
    EXPECT_EQ(v.front(), 500);
    EXPECT_EQ(v.back(), -500);
}

TEST(ArrayGenerator, NearlySortedIsPermutationOfSortedWithFewDescents) {
    const auto cfg = makeConfig(ArrayDistribution::NearlySorted);
    auto v = ArrayGenerator::generateValues(cfg);
    EXPECT_FALSE(std::is_sorted(v.begin(), v.end()));

    std::size_t descents = 0;
    for (std::size_t i = 1; i < v.size(); ++i) descents += v[i - 1] > v[i] ? 1 : 0;
    EXPECT_LE(descents, v.size() / 10);

    std::sort(v.begin(), v.end());
    EXPECT_EQ(v, ArrayGenerator::generateValues(makeConfig(ArrayDistribution::Sorted)));
}

TEST(ArrayGenerator, NearlySortedZeroFractionIsSorted) {
    auto cfg = makeConfig(ArrayDistribution::NearlySorted);
    cfg.nearlySortedFraction = 0.0;
    const auto v = ArrayGenerator::generateValues(cfg);
    EXPECT_TRUE(std::is_sorted(v.begin(), v.end()));
}

TEST(ArrayGenerator, ManyDuplicatesHasFewDistinctValues) {
    const auto v = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::ManyDuplicates));
    const std::set<int> distinct(v.begin(), v.end());
    EXPECT_LE(distinct.size(), 10u);
    EXPECT_GE(distinct.size(), 2u);

    auto cfg = makeConfig(ArrayDistribution::ManyDuplicates);
    cfg.distinctValues = 3;
    const auto w = ArrayGenerator::generateValues(cfg);
    EXPECT_EQ(std::set<int>(w.begin(), w.end()).size(), 3u);
}

TEST(ArrayGenerator, ManyDuplicatesClampsToRangeSize) {
    auto cfg = makeConfig(ArrayDistribution::ManyDuplicates, 100, 1, 2);
    cfg.distinctValues = 50;
    const auto v = ArrayGenerator::generateValues(cfg);
    EXPECT_LE(std::set<int>(v.begin(), v.end()).size(), 2u);
}

TEST(ArrayGenerator, OrganPipeRisesThenFalls) {
    const auto v = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::OrganPipe, 101));
    const auto peak = static_cast<std::size_t>(std::max_element(v.begin(), v.end()) - v.begin());
    EXPECT_TRUE(std::is_sorted(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(peak) + 1));
    EXPECT_TRUE(std::is_sorted(v.rbegin(), v.rend() - static_cast<std::ptrdiff_t>(peak)));
    EXPECT_EQ(v.front(), v.back());
    EXPECT_EQ(v[peak], 500);
}

TEST(ArrayGenerator, AntiQuickSortMatchesMusserPattern) {
    // n = 8, values 1..8: 1, 5, 3, 7, 2, 4, 6, 8
    const auto v = ArrayGenerator::generateValues(makeConfig(ArrayDistribution::AntiQuickSort, 8, 1, 8));
    EXPECT_EQ(v, (std::vector<int>{1, 5, 3, 7, 2, 4, 6, 8}));
}

TEST(ArrayGenerator, AntiQuickSortIsPermutationForAnySize) {
    for (std::size_t n : {1u, 2u, 3u, 5u, 10u, 1001u}) {
        auto v = ArrayGenerator::generateValues(
            makeConfig(ArrayDistribution::AntiQuickSort, n, 0, static_cast<int>(n) - 1));
        ASSERT_EQ(v.size(), n);
        std::sort(v.begin(), v.end());
        for (std::size_t i = 0; i < n; ++i) EXPECT_EQ(v[i], static_cast<int>(i));
    }
}

TEST(ArrayGenerator, MinGreaterThanMaxThrows) {
    EXPECT_THROW((void)ArrayGenerator::generate(makeConfig(ArrayDistribution::Random, 10, 5, 1)),
                 std::invalid_argument);
}

TEST(ArrayGenerator, ToItemsAssignsOriginalIndex) {
    const std::vector<int> values{3, -1, 3};
    const auto items = ArrayGenerator::toItems(values);
    ASSERT_EQ(items.size(), 3u);
    EXPECT_EQ(items[0], (SortItem{3, 0}));
    EXPECT_EQ(items[1], (SortItem{-1, 1}));
    EXPECT_EQ(items[2], (SortItem{3, 2}));
}

// ---------- parsing ----------

TEST(ArrayParser, MixedSeparatorsAndSigns) {
    const auto r = ArrayGenerator::parse("5, -3; 7\n 12\t0 | +4\r\n-2147483648 2147483647");
    ASSERT_TRUE(r.ok()) << r.error;
    EXPECT_EQ(r.values, (std::vector<int>{5, -3, 7, 12, 0, 4, INT_MIN, INT_MAX}));
}

TEST(ArrayParser, CsvWithQuotesBomCommentsAndEmptyFields) {
    const auto r = ArrayGenerator::parse("\xEF\xBB\xBF# header comment\n\"1\",\" -2 \",,3\n4;5 # tail\n");
    ASSERT_TRUE(r.ok()) << r.error;
    EXPECT_EQ(r.values, (std::vector<int>{1, -2, 3, 4, 5}));
}

TEST(ArrayParser, EmptyInputIsError) {
    EXPECT_FALSE(ArrayGenerator::parse("").ok());
    EXPECT_FALSE(ArrayGenerator::parse("  \n\t , ; ").ok());
    EXPECT_FALSE(ArrayGenerator::parse("# only comment").ok());
}

TEST(ArrayParser, InvalidTokensAreRejectedWithLineNumber) {
    for (const char* bad : {"1 2 abc", "3.5", "1e3", "--4", "+-4", "+", "-", "12x", "\"7"}) {
        const auto r = ArrayGenerator::parse(bad);
        EXPECT_FALSE(r.ok()) << "input: " << bad;
        EXPECT_TRUE(r.values.empty());
    }
    const auto r = ArrayGenerator::parse("1\n2\nfoo");
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.error.find("3"), std::string::npos) << r.error;
}

TEST(ArrayParser, OverflowIsRejected) {
    EXPECT_FALSE(ArrayGenerator::parse("2147483648").ok());
    EXPECT_FALSE(ArrayGenerator::parse("-2147483649").ok());
    EXPECT_FALSE(ArrayGenerator::parse("99999999999999999999").ok());
}

TEST(ArrayParser, MaxCountIsEnforced) {
    EXPECT_TRUE(ArrayGenerator::parse("1 2 3", 3).ok());
    EXPECT_FALSE(ArrayGenerator::parse("1 2 3 4", 3).ok());
}

// ---------- files ----------

class ArrayFileTest : public ::testing::Test {
protected:
    std::filesystem::path dir;

    void SetUp() override {
        dir = std::filesystem::current_path() / "sortlab_test_files";
        std::filesystem::create_directories(dir);
    }
    void TearDown() override {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
    std::filesystem::path writeFile(const std::string& name, const std::string& content) {
        const auto p = dir / name;
        std::ofstream(p, std::ios::binary) << content;
        return p;
    }
};

TEST_F(ArrayFileTest, LoadsTxt) {
    const auto r = ArrayGenerator::loadFromFile(writeFile("data.txt", "10\n-20\n30\n"));
    ASSERT_TRUE(r.ok()) << r.error;
    EXPECT_EQ(r.values, (std::vector<int>{10, -20, 30}));
}

TEST_F(ArrayFileTest, LoadsCsv) {
    const auto r = ArrayGenerator::loadFromFile(writeFile("data.csv", "1,2,3\r\n-4,-5,-6\r\n"));
    ASSERT_TRUE(r.ok()) << r.error;
    EXPECT_EQ(r.values, (std::vector<int>{1, 2, 3, -4, -5, -6}));
}

TEST_F(ArrayFileTest, CyrillicFileName) {
    const auto p = dir / std::filesystem::path(u8"массив.txt");
    std::ofstream(p, std::ios::binary) << "9 -9";
    const auto r2 = ArrayGenerator::loadFromFile(p);
    ASSERT_TRUE(r2.ok()) << r2.error;
    EXPECT_EQ(r2.values, (std::vector<int>{9, -9}));
}

TEST_F(ArrayFileTest, MissingFileIsError) {
    const auto r = ArrayGenerator::loadFromFile(dir / "does_not_exist.txt");
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(r.values.empty());
}

TEST_F(ArrayFileTest, EmptyFileIsError) {
    EXPECT_FALSE(ArrayGenerator::loadFromFile(writeFile("empty.csv", "")).ok());
}
