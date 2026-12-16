#include "core/ArrayGenerator.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>

namespace sortlab {

namespace {

constexpr std::size_t kMaxGeneratedSize = 100'000'000;

// Uniform integer in [lo, hi]. Implemented by hand because
// std::uniform_int_distribution is implementation-defined, and we need
// identical arrays for the same seed with MSVC, GCC and Clang.
std::int64_t uniformInt(std::mt19937_64& rng, std::int64_t lo, std::int64_t hi) {
    const auto span = static_cast<std::uint64_t>(hi - lo) + 1u;  // hi - lo < 2^33 here
    constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t limit = kMax - (kMax % span);  // rejection removes modulo bias
    std::uint64_t x = rng();
    while (x >= limit) {
        x = rng();
    }
    return lo + static_cast<std::int64_t>(x % span);
}

// Maps rank in [0, count) linearly onto [lo, hi].
int scaleRank(std::size_t rank, std::size_t count, int lo, int hi) {
    if (count <= 1) return lo;
    const auto range = static_cast<std::int64_t>(hi) - lo;
    const auto value = static_cast<std::int64_t>(lo) +
                       static_cast<std::int64_t>(rank) * range /
                           static_cast<std::int64_t>(count - 1);
    return static_cast<int>(value);
}

std::vector<int> ramp(std::size_t n, int lo, int hi) {
    std::vector<int> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = scaleRank(i, n, lo, hi);
    return v;
}

// Musser's "median-of-3 killer" permutation of 1..m (m divisible by 4):
// 1, k+1, 3, k+3, ..., k-1, 2k-1, 2, 4, ..., 2k   where k = m / 2.
std::vector<std::size_t> medianOfThreeKiller(std::size_t m) {
    const std::size_t k = m / 2;
    std::vector<std::size_t> seq;
    seq.reserve(m);
    for (std::size_t p = 0; p < k / 2; ++p) {
        seq.push_back(2 * p + 1);
        seq.push_back(k + 2 * p + 1);
    }
    for (std::size_t i = 1; i <= k; ++i) seq.push_back(2 * i);
    return seq;
}

std::string toUtf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return {reinterpret_cast<const char*>(u8.data()), u8.size()};
}

bool isSeparator(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f' ||
           c == ',' || c == ';' || c == '|';
}

// Parses a whole token as int (optional leading '+' or '-').
bool parseInt(std::string_view token, int& out) {
    if (token.size() > 1 && token.front() == '+' && token[1] != '-') token.remove_prefix(1);
    if (token.empty()) return false;
    const char* first = token.data();
    const char* last = token.data() + token.size();
    const auto [ptr, ec] = std::from_chars(first, last, out);
    return ec == std::errc{} && ptr == last;
}

}  // namespace

std::vector<int> ArrayGenerator::generateValues(const GeneratorConfig& config) {
    if (config.minValue > config.maxValue) {
        throw std::invalid_argument("ArrayGenerator: minValue > maxValue");
    }
    if (config.size > kMaxGeneratedSize) {
        throw std::invalid_argument("ArrayGenerator: size is too large");
    }

    const std::size_t n = config.size;
    const int lo = config.minValue;
    const int hi = config.maxValue;
    std::mt19937_64 rng(config.seed);

    switch (config.distribution) {
        case ArrayDistribution::Random: {
            std::vector<int> v(n);
            for (auto& x : v) x = static_cast<int>(uniformInt(rng, lo, hi));
            return v;
        }
        case ArrayDistribution::Sorted:
            return ramp(n, lo, hi);

        case ArrayDistribution::Reversed: {
            auto v = ramp(n, lo, hi);
            std::reverse(v.begin(), v.end());
            return v;
        }
        case ArrayDistribution::NearlySorted: {
            auto v = ramp(n, lo, hi);
            if (n < 2) return v;
            const double fraction = std::clamp(config.nearlySortedFraction, 0.0, 1.0);
            const auto swaps = static_cast<std::size_t>(
                std::llround(static_cast<double>(n) * fraction / 2.0));
            const std::int64_t window = static_cast<std::int64_t>(std::max<std::size_t>(1, n / 50));
            const auto last = static_cast<std::int64_t>(n - 1);
            for (std::size_t s = 0; s < std::max<std::size_t>(fraction > 0.0 ? 1 : 0, swaps); ++s) {
                const std::int64_t i = uniformInt(rng, 0, last - 1);
                const std::int64_t j = std::min(last, i + uniformInt(rng, 1, window));
                std::swap(v[static_cast<std::size_t>(i)], v[static_cast<std::size_t>(j)]);
            }
            return v;
        }
        case ArrayDistribution::ManyDuplicates: {
            std::size_t k = config.distinctValues != 0
                                ? config.distinctValues
                                : std::clamp<std::size_t>(n / 10, 2, 10);
            const auto rangeSize = static_cast<std::uint64_t>(static_cast<std::int64_t>(hi) - lo) + 1u;
            if (k > rangeSize) k = static_cast<std::size_t>(rangeSize);
            std::vector<int> pool(k);
            for (std::size_t t = 0; t < k; ++t) pool[t] = scaleRank(t, k, lo, hi);
            std::vector<int> v(n);
            for (auto& x : v) {
                x = pool[static_cast<std::size_t>(uniformInt(rng, 0, static_cast<std::int64_t>(k) - 1))];
            }
            return v;
        }
        case ArrayDistribution::OrganPipe: {
            // 0, 1, ..., peak, ..., 1, 0 scaled onto [lo, hi].
            const std::size_t levels = (n + 1) / 2;
            std::vector<int> v(n);
            for (std::size_t i = 0; i < n; ++i) {
                const std::size_t t = i < levels ? i : n - 1 - i;
                v[i] = scaleRank(t, levels, lo, hi);
            }
            return v;
        }
        case ArrayDistribution::AntiQuickSort: {
            if (n == 0) return {};
            const std::size_t m = (n + 3) / 4 * 4;
            std::vector<int> v;
            v.reserve(n);
            for (const std::size_t rank : medianOfThreeKiller(m)) {
                if (rank <= n) v.push_back(scaleRank(rank - 1, n, lo, hi));
            }
            return v;
        }
    }
    throw std::invalid_argument("ArrayGenerator: unknown distribution");
}

std::vector<SortItem> ArrayGenerator::generate(const GeneratorConfig& config) {
    const auto values = generateValues(config);
    return toItems(values);
}

std::vector<SortItem> ArrayGenerator::toItems(std::span<const int> values) {
    std::vector<SortItem> items(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        items[i] = SortItem{values[i], static_cast<int>(i)};
    }
    return items;
}

ParseResult ArrayGenerator::parse(std::string_view text, std::size_t maxCount) {
    ParseResult result;
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);  // UTF-8 BOM

    std::size_t line = 1;
    std::size_t pos = 0;
    const auto fail = [&](std::string message) {
        result.values.clear();
        result.error = "Строка " + std::to_string(line) + ": " + std::move(message);
        return result;
    };

    while (pos < text.size()) {
        const char c = text[pos];
        if (c == '\n') {
            ++line;
            ++pos;
            continue;
        }
        if (isSeparator(c)) {
            ++pos;
            continue;
        }
        if (c == '#') {  // comment until end of line
            while (pos < text.size() && text[pos] != '\n') ++pos;
            continue;
        }

        std::string_view token;
        if (c == '"') {
            const std::size_t close = text.find('"', pos + 1);
            if (close == std::string_view::npos) return fail("незакрытая кавычка");
            token = text.substr(pos + 1, close - pos - 1);
            while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) token.remove_prefix(1);
            while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) token.remove_suffix(1);
            pos = close + 1;
            if (pos < text.size() && !isSeparator(text[pos])) {
                return fail("лишние символы после кавычки");
            }
        } else {
            const std::size_t start = pos;
            while (pos < text.size() && !isSeparator(text[pos])) ++pos;
            token = text.substr(start, pos - start);
        }

        int value = 0;
        if (!parseInt(token, value)) {
            std::string shown(token.substr(0, 32));
            // Distinguish overflow from garbage for a clearer message.
            std::string_view digits = token;
            if (!digits.empty() && (digits.front() == '-' || digits.front() == '+')) digits.remove_prefix(1);
            const bool allDigits = !digits.empty() &&
                std::all_of(digits.begin(), digits.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
            if (allDigits) return fail("число вне диапазона int: '" + shown + "'");
            return fail("не целое число: '" + shown + "'");
        }
        if (result.values.size() >= maxCount) {
            return fail("слишком много чисел (максимум " + std::to_string(maxCount) + ")");
        }
        result.values.push_back(value);
    }

    if (result.values.empty()) {
        result.error = "Входные данные не содержат чисел";
    }
    return result;
}

ParseResult ArrayGenerator::loadFromFile(const std::filesystem::path& path, std::size_t maxCount) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        ParseResult result;
        result.error = "Не удалось открыть файл: " + toUtf8(path);
        return result;
    }
    const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) {
        ParseResult result;
        result.error = "Ошибка чтения файла: " + toUtf8(path);
        return result;
    }
    return parse(content, maxCount);
}

}  // namespace sortlab
