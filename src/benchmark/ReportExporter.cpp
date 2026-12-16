#include "benchmark/ReportExporter.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <thread>

namespace sortlab {

namespace {

std::string formatUtcNow() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &tt);
#else
    gmtime_r(&tt, &utc);
#endif
    std::ostringstream oss;
    oss << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

std::string detectOsString() {
#if defined(_WIN64)
    return "Windows (x64)";
#elif defined(_WIN32)
    return "Windows (x86)";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown OS";
#endif
}

std::string detectCompilerString() {
    std::ostringstream oss;
#if defined(_MSC_VER)
    oss << "MSVC " << (_MSC_VER / 100) << '.' << (_MSC_VER % 100);
#elif defined(__clang__)
    oss << "Clang " << __clang_major__ << '.' << __clang_minor__ << '.' << __clang_patchlevel__;
#elif defined(__GNUC__)
    oss << "GCC " << __GNUC__ << '.' << __GNUC_MINOR__ << '.' << __GNUC_PATCHLEVEL__;
#else
    oss << "Unknown Compiler";
#endif
    return oss.str();
}

std::string csvEscape(std::string_view s) {
    bool needsQuotes = false;
    for (char c : s) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) return std::string(s);

    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (char c : s) {
        if (c == '"') out.push_back('"');
        out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::string htmlEscape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            case '\'':
                out += "&#39;";
                break;
            default:
                out.push_back(c);
                break;
        }
    }
    return out;
}

std::string formatBytes(std::size_t bytes) {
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

std::string formatTimeMs(double microseconds) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3) << (microseconds / 1000.0);
    return oss.str();
}

bool writeTextFile(const std::filesystem::path& path, const std::string& content,
                   std::string* error) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        if (error != nullptr) {
            *error = "Failed to open file for writing: " + path.string();
        }
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out.good()) {
        if (error != nullptr) {
            *error = "Failed while writing file: " + path.string();
        }
        return false;
    }
    return true;
}

std::string_view statusBadgeClass(BenchmarkStatus status) noexcept {
    switch (status) {
        case BenchmarkStatus::Ok:
            return "badge-ok";
        case BenchmarkStatus::TimedOut:
            return "badge-warn";
        case BenchmarkStatus::Cancelled:
            return "badge-err";
        case BenchmarkStatus::SkippedAfterTimeout:
            return "badge-muted";
    }
    return "badge-ok";
}

}  // namespace

EnvironmentInfo ReportExporter::detectEnvironment() {
    EnvironmentInfo info{};
    info.os = detectOsString();
    info.compiler = detectCompilerString();
    const unsigned int cores = std::thread::hardware_concurrency();
    info.logicalCores = cores > 0 ? cores : 1u;
    info.timestampUtc = formatUtcNow();
    return info;
}

std::string ReportExporter::encodeBase64(std::span<const std::uint8_t> bytes) {
    static constexpr char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((bytes.size() + 2) / 3) * 4);

    std::size_t i = 0;
    while (i + 2 < bytes.size()) {
        const std::uint32_t triple = (static_cast<std::uint32_t>(bytes[i]) << 16u) |
                                     (static_cast<std::uint32_t>(bytes[i + 1]) << 8u) |
                                     static_cast<std::uint32_t>(bytes[i + 2]);
        out.push_back(kTable[(triple >> 18u) & 0x3Fu]);
        out.push_back(kTable[(triple >> 12u) & 0x3Fu]);
        out.push_back(kTable[(triple >> 6u) & 0x3Fu]);
        out.push_back(kTable[triple & 0x3Fu]);
        i += 3;
    }

    const std::size_t rem = bytes.size() - i;
    if (rem == 1) {
        const std::uint32_t v = static_cast<std::uint32_t>(bytes[i]) << 16u;
        out.push_back(kTable[(v >> 18u) & 0x3Fu]);
        out.push_back(kTable[(v >> 12u) & 0x3Fu]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2) {
        const std::uint32_t v = (static_cast<std::uint32_t>(bytes[i]) << 16u) |
                                (static_cast<std::uint32_t>(bytes[i + 1]) << 8u);
        out.push_back(kTable[(v >> 18u) & 0x3Fu]);
        out.push_back(kTable[(v >> 12u) & 0x3Fu]);
        out.push_back(kTable[(v >> 6u) & 0x3Fu]);
        out.push_back('=');
    }
    return out;
}

std::string ReportExporter::toCsv(const BenchmarkReport& report) {
    const EnvironmentInfo env = detectEnvironment();
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);

    oss << "# SortLab Benchmark Report\n";
    oss << "# timestamp_utc=" << env.timestampUtc << "\n";
    oss << "# os=" << env.os << "\n";
    oss << "# compiler=" << env.compiler << "\n";
    oss << "# logical_cores=" << env.logicalCores << "\n";
    oss << "# distribution=" << distributionName(report.config.distribution) << "\n";
    oss << "# seed=" << report.config.seed << "\n";
    oss << "# timeout_ms=" << report.config.timeoutMs << "\n";
    oss << "# threads=" << report.config.sortConfig.threadCount << "\n";

    oss << "algorithm_id,algorithm_name,size,status,elapsed_us,comparisons,swaps,array_accesses,"
           "peak_extra_bytes,is_sorted,is_stable\n";

    for (const BenchmarkRow& row : report.rows) {
        oss << csvEscape(row.algorithmId) << ',' << csvEscape(row.algorithmName) << ','
            << row.size << ',' << benchmarkStatusName(row.status) << ','
            << row.metrics.elapsedMicroseconds << ',' << row.metrics.comparisons << ','
            << row.metrics.swaps << ',' << row.metrics.arrayAccesses << ','
            << row.metrics.peakExtraBytes << ',' << (row.metrics.isSorted ? "true" : "false")
            << ',' << (row.metrics.isStable ? "true" : "false") << '\n';
    }

    if (report.speedup.has_value() && !report.speedup->points.empty()) {
        const SpeedupReport& sp = *report.speedup;
        oss << "\n# Parallel Merge Sort Speedup Experiment (size=" << sp.size
            << ", distribution=" << distributionName(sp.distribution) << ", seed=" << sp.seed
            << ")\n";
        oss << "threads,status,elapsed_us,speedup,efficiency,peak_extra_bytes\n";
        for (const SpeedupPoint& p : sp.points) {
            oss << p.threads << ',' << benchmarkStatusName(p.status) << ','
                << p.elapsedMicroseconds << ',' << p.speedup << ',' << p.efficiency << ','
                << p.metrics.peakExtraBytes << '\n';
        }
    }

    return oss.str();
}

std::string ReportExporter::toHtml(const BenchmarkReport& report,
                                   std::span<const EmbeddedChart> charts) {
    const EnvironmentInfo env = detectEnvironment();
    std::ostringstream oss;

    oss << "<!DOCTYPE html>\n"
        << "<html lang=\"ru\">\n"
        << "<head>\n"
        << "<meta charset=\"UTF-8\">\n"
        << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        << "<title>SortLab — Benchmark Report</title>\n"
        << "<style>\n"
        << ":root { --bg:#0f172a; --card:#1e293b; --border:#334155; --text:#e2e8f0; "
           "--muted:#94a3b8; --accent:#38bdf8; --ok:#22c55e; --warn:#f59e0b; --err:#ef4444; }\n"
        << "body { margin:0; padding:24px; background:var(--bg); color:var(--text); "
           "font-family:system-ui,-apple-system,'Segoe UI',Roboto,sans-serif; line-height:1.5; }\n"
        << ".container { max-width:1200px; margin:0 auto; }\n"
        << "h1 { margin:0 0 8px 0; font-size:1.75rem; color:#f8fafc; }\n"
        << "h2 { margin:28px 0 12px 0; font-size:1.25rem; color:var(--accent); "
           "border-bottom:1px solid var(--border); padding-bottom:6px; }\n"
        << ".meta-grid { display:grid; grid-template-columns:repeat(auto-fit,minmax(200px,1fr)); "
           "gap:12px; margin:16px 0 24px 0; }\n"
        << ".meta-card { background:var(--card); border:1px solid var(--border); "
           "border-radius:8px; padding:12px 14px; }\n"
        << ".meta-label { font-size:0.75rem; text-transform:uppercase; color:var(--muted); "
           "letter-spacing:0.04em; }\n"
        << ".meta-value { font-size:0.95rem; font-weight:600; margin-top:2px; }\n"
        << "table { width:100%; border-collapse:collapse; background:var(--card); "
           "border-radius:8px; overflow:hidden; margin-bottom:16px; font-size:0.9rem; }\n"
        << "th, td { padding:10px 12px; border-bottom:1px solid var(--border); text-align:left; }\n"
        << "th { background:#0b1220; color:#cbd5e1; font-weight:600; }\n"
        << "td.num, th.num { text-align:right; font-variant-numeric:tabular-nums; }\n"
        << "tr:hover td { background:rgba(56,189,248,0.06); }\n"
        << ".badge { display:inline-block; padding:2px 8px; border-radius:999px; "
           "font-size:0.75rem; font-weight:600; }\n"
        << ".badge-ok { background:rgba(34,197,94,0.18); color:#86efac; }\n"
        << ".badge-warn { background:rgba(245,158,11,0.18); color:#fcd34d; }\n"
        << ".badge-err { background:rgba(239,68,68,0.18); color:#fca5a5; }\n"
        << ".badge-muted { background:rgba(148,163,184,0.18); color:#cbd5e1; }\n"
        << ".chart-card { background:var(--card); border:1px solid var(--border); "
           "border-radius:8px; padding:16px; margin-bottom:16px; }\n"
        << ".chart-card img { max-width:100%; height:auto; display:block; margin-top:8px; "
           "border-radius:4px; }\n"
        << "footer { margin-top:32px; font-size:0.8rem; color:var(--muted); text-align:center; }\n"
        << "</style>\n"
        << "</head>\n"
        << "<body>\n"
        << "<div class=\"container\">\n"
        << "<h1>SortLab — Отчёт сравнительного бенчмарка</h1>\n";

    // Environment & config metadata cards
    oss << "<div class=\"meta-grid\">\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">ОС</div><div class=\"meta-value\">"
        << htmlEscape(env.os) << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Компилятор</div><div class=\"meta-value\">"
        << htmlEscape(env.compiler) << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Логических ядер</div><div class=\"meta-value\">"
        << env.logicalCores << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Распределение</div><div class=\"meta-value\">"
        << htmlEscape(distributionName(report.config.distribution)) << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Seed</div><div class=\"meta-value\">"
        << report.config.seed << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Таймаут / Потоки</div><div class=\"meta-value\">"
        << report.config.timeoutMs << " ms / " << report.config.sortConfig.threadCount
        << "</div></div>\n"
        << "<div class=\"meta-card\"><div class=\"meta-label\">Время (UTC)</div><div class=\"meta-value\">"
        << htmlEscape(env.timestampUtc) << "</div></div>\n"
        << "</div>\n";

    // Summary table
    oss << "<h2>Сводная таблица результатов</h2>\n"
        << "<table>\n<thead><tr>"
        << "<th>Алгоритм</th><th class=\"num\">Размер (n)</th><th class=\"num\">Время (ms)</th>"
        << "<th class=\"num\">Сравнения</th><th class=\"num\">Обмены</th>"
        << "<th class=\"num\">Обращения</th><th class=\"num\">Пик памяти</th>"
        << "<th>Устойчивость</th><th>Статус</th>"
        << "</tr></thead>\n<tbody>\n";

    for (const BenchmarkRow& row : report.rows) {
        oss << "<tr>"
            << "<td><strong>" << htmlEscape(row.algorithmName) << "</strong> <span style=\"color:var(--muted)\">("
            << htmlEscape(row.algorithmId) << ")</span></td>"
            << "<td class=\"num\">" << row.size << "</td>"
            << "<td class=\"num\">"
            << (row.status == BenchmarkStatus::Ok ? formatTimeMs(row.metrics.elapsedMicroseconds)
                                                  : "-")
            << "</td>"
            << "<td class=\"num\">" << row.metrics.comparisons << "</td>"
            << "<td class=\"num\">" << row.metrics.swaps << "</td>"
            << "<td class=\"num\">" << row.metrics.arrayAccesses << "</td>"
            << "<td class=\"num\">" << formatBytes(row.metrics.peakExtraBytes) << "</td>"
            << "<td>"
            << (row.status == BenchmarkStatus::Ok ? (row.metrics.isStable ? "Да" : "Нет") : "-")
            << "</td>"
            << "<td><span class=\"badge " << statusBadgeClass(row.status) << "\">"
            << htmlEscape(benchmarkStatusName(row.status)) << "</span></td>"
            << "</tr>\n";
    }
    oss << "</tbody>\n</table>\n";

    // Big-O Complexity Fitting table
    if (!report.complexityFits.empty()) {
        oss << "<h2>Аппроксимация эмпирической сложности (МНК, R²)</h2>\n"
            << "<table>\n<thead><tr>"
            << "<th>Алгоритм</th><th>Лучшая модель (время)</th><th class=\"num\">R² (время)</th>"
            << "<th class=\"num\">R² O(n)</th><th class=\"num\">R² O(n log n)</th>"
            << "<th class=\"num\">R² O(n²)</th><th>Модель (операции)</th><th class=\"num\">R² (опер.)</th>"
            << "</tr></thead>\n<tbody>\n";

        oss << std::fixed << std::setprecision(4);
        for (const AlgorithmComplexitySummary& fit : report.complexityFits) {
            oss << "<tr><td>" << htmlEscape(fit.algorithmName) << "</td>";
            if (fit.timeFit.valid) {
                oss << "<td><strong>" << htmlEscape(fit.timeFit.best().label) << "</strong></td>"
                    << "<td class=\"num\">" << fit.timeFit.best().rSquared << "</td>"
                    << "<td class=\"num\">" << fit.timeFit.linear.rSquared << "</td>"
                    << "<td class=\"num\">" << fit.timeFit.linearithmic.rSquared << "</td>"
                    << "<td class=\"num\">" << fit.timeFit.quadratic.rSquared << "</td>";
            } else {
                oss << "<td>-</td><td class=\"num\">-</td><td class=\"num\">-</td>"
                    << "<td class=\"num\">-</td><td class=\"num\">-</td>";
            }
            if (fit.opsFit.valid) {
                oss << "<td>" << htmlEscape(fit.opsFit.best().label) << "</td>"
                    << "<td class=\"num\">" << fit.opsFit.best().rSquared << "</td>";
            } else {
                oss << "<td>-</td><td class=\"num\">-</td>";
            }
            oss << "</tr>\n";
        }
        oss << "</tbody>\n</table>\n";
    }

    // Speedup experiment table
    if (report.speedup.has_value() && !report.speedup->points.empty()) {
        const SpeedupReport& sp = *report.speedup;
        oss << "<h2>Ускорение Parallel Merge Sort (n = " << sp.size << ")</h2>\n"
            << "<table>\n<thead><tr>"
            << "<th class=\"num\">Потоки (p)</th><th class=\"num\">Время (ms)</th>"
            << "<th class=\"num\">Ускорение S(p)</th><th class=\"num\">Эффективность E(p)</th>"
            << "<th class=\"num\">Пик памяти</th><th>Статус</th>"
            << "</tr></thead>\n<tbody>\n";

        oss << std::fixed << std::setprecision(3);
        for (const SpeedupPoint& p : sp.points) {
            oss << "<tr>"
                << "<td class=\"num\">" << p.threads << "</td>"
                << "<td class=\"num\">" << formatTimeMs(p.elapsedMicroseconds) << "</td>"
                << "<td class=\"num\">" << p.speedup << "x</td>"
                << "<td class=\"num\">" << (p.efficiency * 100.0) << "%</td>"
                << "<td class=\"num\">" << formatBytes(p.metrics.peakExtraBytes) << "</td>"
                << "<td><span class=\"badge " << statusBadgeClass(p.status) << "\">"
                << htmlEscape(benchmarkStatusName(p.status)) << "</span></td>"
                << "</tr>\n";
        }
        oss << "</tbody>\n</table>\n";
    }

    // Embedded PNG charts
    if (!charts.empty()) {
        oss << "<h2>Графики</h2>\n";
        for (const EmbeddedChart& chart : charts) {
            oss << "<div class=\"chart-card\">"
                << "<div><strong>" << htmlEscape(chart.title) << "</strong></div>"
                << "<img src=\"data:image/png;base64," << chart.pngBase64 << "\" alt=\""
                << htmlEscape(chart.title) << "\">"
                << "</div>\n";
        }
    }

    oss << "<footer>Generated by SortLab C++20 Benchmark Engine</footer>\n"
        << "</div>\n</body>\n</html>\n";
    return oss.str();
}

bool ReportExporter::writeCsv(const std::filesystem::path& path, const BenchmarkReport& report,
                              std::string* error) {
    return writeTextFile(path, toCsv(report), error);
}

bool ReportExporter::writeHtml(const std::filesystem::path& path, const BenchmarkReport& report,
                               std::span<const EmbeddedChart> charts, std::string* error) {
    return writeTextFile(path, toHtml(report, charts), error);
}

}  // namespace sortlab
