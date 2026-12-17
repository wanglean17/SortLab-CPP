// sortlab_cli — консольный бенчмаркер SortLab (чистый C++20, без Qt).

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "benchmark/BenchmarkEngine.h"
#include "benchmark/ReportExporter.h"
#include "core/algorithms/AlgorithmRegistry.h"

namespace {

using namespace sortlab;

void printHelp() {
    std::cout
        << "sortlab_cli v1.0.1 — консольный бенчмаркер алгоритмов сортировки SortLab\n\n"
        << "Использование:\n"
        << "  sortlab_cli [опции]\n\n"
        << "Опции:\n"
        << "  --help, -h               Показать эту справку\n"
        << "  --version, -v            Вывести версию программы\n"
        << "  --list                   Вывести список всех доступных алгоритмов\n"
        << "  --algos <id1,id2,...>    Список алгоритмов (или 'all' с STL-эталонами;\n"
        << "                           по умолчанию: все 15 исследуемых алгоритмов)\n"
        << "  --sizes <n1,n2,...>      Размеры массивов через запятую (по умолчанию: 1000,5000,10000)\n"
        << "  --dist <name>            Распределение: random, sorted, reversed, nearly_sorted,\n"
        << "                           many_duplicates, organ_pipe, anti_quicksort (по умолчанию: random)\n"
        << "  --seed <uint64>          Seed генератора (по умолчанию: 42)\n"
        << "  --threads <int>          Число потоков для Parallel Merge Sort (по умолчанию: 4)\n"
        << "  --timeout <ms>           Таймаут на один алгоритм в мс, 0 = без лимита (по умолчанию: 3000)\n"
        << "  --speedup [size]         Запустить speedup-эксперимент (1, 2, 4, 8 потоков)\n"
        << "  --csv <path>             Сохранить отчёт в CSV\n"
        << "  --html <path>            Сохранить самодостаточный HTML-отчёт\n";
}

std::string_view categoryName(AlgorithmCategory cat) noexcept {
    switch (cat) {
        case AlgorithmCategory::Quadratic:
            return "Quadratic";
        case AlgorithmCategory::Logarithmic:
            return "Logarithmic";
        case AlgorithmCategory::NonComparison:
            return "NonComparison";
        case AlgorithmCategory::Hybrid:
            return "Hybrid";
        case AlgorithmCategory::Baseline:
            return "Baseline";
    }
    return "Other";
}

void printAlgorithmList() {
    std::cout << std::left << std::setw(18) << "ID" << std::setw(15) << "Category"
              << std::setw(9) << "Stable" << std::setw(12) << "Avg" << "Name\n";
    std::cout << std::string(84, '-') << '\n';
    for (ISortAlgorithm* algo : AlgorithmRegistry::all()) {
        std::cout << std::left << std::setw(18) << algo->id() << std::setw(15)
                  << categoryName(algo->category()) << std::setw(9)
                  << (algo->isStableByTheory() ? "yes" : "no") << std::setw(12)
                  << algo->theoreticalComplexity().average << algo->name() << '\n';
    }
}

std::vector<std::string> splitComma(std::string_view input) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= input.size()) {
        const std::size_t comma = input.find(',', start);
        const std::size_t end = (comma == std::string_view::npos) ? input.size() : comma;
        std::string_view token = input.substr(start, end - start);
        while (!token.empty() && token.front() == ' ') token.remove_prefix(1);
        while (!token.empty() && token.back() == ' ') token.remove_suffix(1);
        if (!token.empty()) {
            parts.emplace_back(token);
        }
        if (comma == std::string_view::npos) break;
        start = comma + 1;
    }
    return parts;
}

template <class IntT>
std::optional<IntT> parseInteger(std::string_view s) {
    IntT value{};
    const char* begin = s.data();
    const char* end = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return std::nullopt;
    }
    return value;
}

std::string formatBytesShort(std::size_t bytes) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    if (bytes >= 1024u * 1024u) {
        oss << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MiB";
    } else if (bytes >= 1024u) {
        oss << (static_cast<double>(bytes) / 1024.0) << " KiB";
    } else {
        oss << bytes << " B";
    }
    return oss.str();
}

void printSummaryTable(const BenchmarkReport& report) {
    std::cout << "\n=== SortLab Benchmark (dist=" << distributionName(report.config.distribution)
              << ", seed=" << report.config.seed << ", timeout=" << report.config.timeoutMs
              << "ms, threads=" << report.config.sortConfig.threadCount << ") ===\n\n";

    std::cout << std::left << std::setw(18) << "Algorithm" << std::right << std::setw(9) << "Size"
              << std::setw(12) << "Time (ms)" << std::setw(14) << "Comparisons" << std::setw(12)
              << "Swaps" << std::setw(14) << "Accesses" << std::setw(12) << "Peak Mem"
              << "  Status\n";
    std::cout << std::string(103, '-') << '\n';

    std::cout << std::fixed << std::setprecision(3);
    for (const BenchmarkRow& row : report.rows) {
        std::cout << std::left << std::setw(18) << row.algorithmId << std::right << std::setw(9)
                  << row.size;
        if (row.status == BenchmarkStatus::Ok) {
            std::cout << std::setw(12) << (row.metrics.elapsedMicroseconds / 1000.0);
        } else {
            std::cout << std::setw(12) << "-";
        }
        std::cout << std::setw(14) << row.metrics.comparisons << std::setw(12) << row.metrics.swaps
                  << std::setw(14) << row.metrics.arrayAccesses << std::setw(12)
                  << formatBytesShort(row.metrics.peakExtraBytes) << "  "
                  << benchmarkStatusName(row.status) << '\n';
    }

    if (!report.complexityFits.empty()) {
        std::cout << "\n=== Empirical Big-O Fit (OLS, R^2) ===\n\n";
        std::cout << std::left << std::setw(18) << "Algorithm" << std::setw(14) << "Time Model"
                  << std::right << std::setw(10) << "R^2 time" << "   " << std::left
                  << std::setw(14) << "Ops Model" << std::right << std::setw(10) << "R^2 ops"
                  << '\n';
        std::cout << std::string(70, '-') << '\n';
        std::cout << std::fixed << std::setprecision(4);
        for (const AlgorithmComplexitySummary& fit : report.complexityFits) {
            std::cout << std::left << std::setw(18) << fit.algorithmId;
            if (fit.timeFit.valid) {
                std::cout << std::setw(14) << fit.timeFit.best().label << std::right << std::setw(10)
                          << fit.timeFit.best().rSquared;
            } else {
                std::cout << std::setw(14) << "-" << std::right << std::setw(10) << "-";
            }
            std::cout << "   ";
            if (fit.opsFit.valid) {
                std::cout << std::left << std::setw(14) << fit.opsFit.best().label << std::right
                          << std::setw(10) << fit.opsFit.best().rSquared;
            } else {
                std::cout << std::left << std::setw(14) << "-" << std::right << std::setw(10)
                          << "-";
            }
            std::cout << '\n';
        }
    }

    if (report.speedup.has_value() && !report.speedup->points.empty()) {
        const SpeedupReport& sp = *report.speedup;
        std::cout << "\n=== Parallel Merge Sort Speedup (n=" << sp.size << ") ===\n\n";
        std::cout << std::right << std::setw(9) << "Threads" << std::setw(12) << "Time (ms)"
                  << std::setw(12) << "Speedup" << std::setw(14) << "Efficiency"
                  << "  Status\n";
        std::cout << std::string(58, '-') << '\n';
        std::cout << std::fixed << std::setprecision(3);
        for (const SpeedupPoint& p : sp.points) {
            std::cout << std::right << std::setw(9) << p.threads << std::setw(12)
                      << (p.elapsedMicroseconds / 1000.0) << std::setw(11) << p.speedup << 'x'
                      << std::setw(13) << (p.efficiency * 100.0) << "%  "
                      << benchmarkStatusName(p.status) << '\n';
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    BenchmarkConfig config{};
    bool runSpeedup = false;
    std::optional<std::size_t> speedupSize;
    std::optional<std::filesystem::path> csvPath;
    std::optional<std::filesystem::path> htmlPath;

    auto requireValue = [&](int& idx, std::string_view flag) -> std::optional<std::string_view> {
        if (idx + 1 >= argc) {
            std::cerr << "Ошибка: опция " << flag << " требует аргумент.\n";
            return std::nullopt;
        }
        return std::string_view(argv[++idx]);
    };

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        }
        if (arg == "--version" || arg == "-v") {
            std::cout << "sortlab_cli v1.0.1\n";
            return 0;
        }
        if (arg == "--list") {
            printAlgorithmList();
            return 0;
        }
        if (arg == "--algos") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            if (*val == "all") {
                config.algorithmIds.clear();
                for (ISortAlgorithm* algo : AlgorithmRegistry::all()) {
                    config.algorithmIds.emplace_back(algo->id());
                }
            } else {
                const auto ids = splitComma(*val);
                if (ids.empty()) {
                    std::cerr << "Ошибка: пустой список алгоритмов для --algos.\n";
                    return 1;
                }
                for (const std::string& id : ids) {
                    if (AlgorithmRegistry::findById(id) == nullptr) {
                        std::cerr << "Ошибка: неизвестный алгоритм '" << id
                                  << "'. Используйте --list.\n";
                        return 1;
                    }
                }
                config.algorithmIds = ids;
            }
        } else if (arg == "--sizes") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            const auto parts = splitComma(*val);
            if (parts.empty()) {
                std::cerr << "Ошибка: пустой список размеров для --sizes.\n";
                return 1;
            }
            config.sizes.clear();
            for (const std::string& p : parts) {
                auto parsed = parseInteger<std::size_t>(p);
                if (!parsed) {
                    std::cerr << "Ошибка: некорректный размер '" << p << "'.\n";
                    return 1;
                }
                config.sizes.push_back(*parsed);
            }
        } else if (arg == "--dist") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            auto dist = parseDistributionName(*val);
            if (!dist) {
                std::cerr << "Ошибка: неизвестное распределение '" << *val << "'.\n";
                return 1;
            }
            config.distribution = *dist;
        } else if (arg == "--seed") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            auto seed = parseInteger<std::uint64_t>(*val);
            if (!seed) {
                std::cerr << "Ошибка: некорректный seed '" << *val << "'.\n";
                return 1;
            }
            config.seed = *seed;
            config.sortConfig.seed = *seed;
        } else if (arg == "--threads") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            auto threads = parseInteger<int>(*val);
            if (!threads || *threads < 1 || *threads > 64) {
                std::cerr << "Ошибка: --threads должно быть целым числом в [1..64].\n";
                return 1;
            }
            config.sortConfig.threadCount = *threads;
        } else if (arg == "--timeout") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            auto timeout = parseInteger<int>(*val);
            if (!timeout || *timeout < 0) {
                std::cerr << "Ошибка: --timeout должно быть целым числом >= 0.\n";
                return 1;
            }
            config.timeoutMs = *timeout;
        } else if (arg == "--speedup") {
            runSpeedup = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                if (auto sz = parseInteger<std::size_t>(argv[i + 1])) {
                    speedupSize = *sz;
                    ++i;
                }
            }
        } else if (arg == "--csv") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            csvPath = std::filesystem::path(*val);
        } else if (arg == "--html") {
            auto val = requireValue(i, arg);
            if (!val) return 1;
            htmlPath = std::filesystem::path(*val);
        } else {
            std::cerr << "Ошибка: неизвестная опция '" << arg << "'. Используйте --help.\n";
            return 1;
        }
    }

    CancelFlag cancel{false};
    BenchmarkReport report = BenchmarkEngine::run(config, cancel);

    if (runSpeedup) {
        std::size_t sz = 50000;
        if (speedupSize.has_value()) {
            sz = *speedupSize;
        } else if (!report.config.sizes.empty()) {
            sz = report.config.sizes.back();
        }
        report.speedup = BenchmarkEngine::runSpeedupExperiment(
            sz, config.distribution, config.seed, config.timeoutMs, cancel);
    }

    printSummaryTable(report);

    if (csvPath.has_value()) {
        std::string err;
        if (!ReportExporter::writeCsv(*csvPath, report, &err)) {
            std::cerr << "Ошибка записи CSV: " << err << '\n';
            return 1;
        }
        std::cout << "\nCSV-отчёт сохранён: " << csvPath->string() << '\n';
    }

    if (htmlPath.has_value()) {
        std::string err;
        if (!ReportExporter::writeHtml(*htmlPath, report, {}, &err)) {
            std::cerr << "Ошибка записи HTML: " << err << '\n';
            return 1;
        }
        std::cout << "HTML-отчёт сохранён: " << htmlPath->string() << '\n';
    }

    return 0;
}
