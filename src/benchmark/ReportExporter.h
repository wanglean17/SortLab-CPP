#pragma once
// CSV and self-contained HTML report exporter with environment metadata,
// Big-O fitting summary, speedup table, and base64 PNG chart embedding.
// Pure C++20 + STL: no Qt here.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "benchmark/BenchmarkEngine.h"

namespace sortlab {

struct EnvironmentInfo {
    std::string os;
    std::string compiler;
    unsigned int logicalCores = 1;
    std::string timestampUtc;
};

struct EmbeddedChart {
    std::string title;
    std::string pngBase64;  // raw base64 payload (without "data:image/png;base64,")
};

class ReportExporter {
public:
    [[nodiscard]] static EnvironmentInfo detectEnvironment();
    [[nodiscard]] static std::string encodeBase64(std::span<const std::uint8_t> bytes);

    [[nodiscard]] static std::string toCsv(const BenchmarkReport& report);
    [[nodiscard]] static std::string toHtml(const BenchmarkReport& report,
                                            std::span<const EmbeddedChart> charts = {});

    static bool writeCsv(const std::filesystem::path& path, const BenchmarkReport& report,
                         std::string* error = nullptr);
    static bool writeHtml(const std::filesystem::path& path, const BenchmarkReport& report,
                          std::span<const EmbeddedChart> charts = {},
                          std::string* error = nullptr);
};

}  // namespace sortlab
