#pragma once
// Reproducible test-array generation and parsing of user-supplied arrays.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/SortTypes.h"

namespace sortlab {

struct GeneratorConfig {
    std::size_t size = 100;
    int minValue = 1;
    int maxValue = 100;
    ArrayDistribution distribution = ArrayDistribution::Random;
    std::uint64_t seed = 42;
    // NearlySorted: share of elements displaced by local swaps (0..1).
    double nearlySortedFraction = 0.05;
    // ManyDuplicates: number of distinct values (0 = auto: clamp(size / 10, 2, 10)).
    std::size_t distinctValues = 0;
};

struct ParseResult {
    std::vector<int> values;
    std::string error;  // empty on success (UTF-8, user-facing)

    [[nodiscard]] bool ok() const noexcept { return error.empty(); }
};

class ArrayGenerator {
public:
    // Same config (incl. seed) -> identical output on every platform:
    // uses std::mt19937_64 with our own range mapping and shuffle.
    // Throws std::invalid_argument if minValue > maxValue.
    [[nodiscard]] static std::vector<int> generateValues(const GeneratorConfig& config);
    [[nodiscard]] static std::vector<SortItem> generate(const GeneratorConfig& config);

    // Wraps values into SortItems with originalIndex = position.
    [[nodiscard]] static std::vector<SortItem> toItems(std::span<const int> values);

    // Parses integers separated by whitespace, ',', ';' or '|'.
    // Accepts optional sign, a UTF-8 BOM, double-quoted CSV fields and
    // comment lines starting with '#'. Fails on any other token, on int
    // overflow, on empty input or when more than maxCount numbers are given.
    [[nodiscard]] static ParseResult parse(std::string_view text,
                                           std::size_t maxCount = kDefaultMaxCount);

    // Reads a TXT/CSV file and parses it with parse().
    [[nodiscard]] static ParseResult loadFromFile(const std::filesystem::path& path,
                                                  std::size_t maxCount = kDefaultMaxCount);

    static constexpr std::size_t kDefaultMaxCount = 10'000'000;
};

}  // namespace sortlab
