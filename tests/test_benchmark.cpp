#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "benchmark/BenchmarkEngine.h"
#include "benchmark/ComplexityFitter.h"
#include "benchmark/ReportExporter.h"

using namespace sortlab;

// ---------- ComplexityFitter tests ----------

TEST(ComplexityFitter, RecognizesSyntheticLinearData) {
    std::vector<EmpiricalPoint> pts;
    for (double n : {100.0, 500.0, 1000.0, 2500.0, 5000.0, 10000.0}) {
        pts.push_back({n, 3.2 * n});
    }
    const FitResult fit = ComplexityFitter::fit(pts);
    ASSERT_TRUE(fit.valid);
    EXPECT_EQ(fit.bestModel, ComplexityModel::Linear);
    EXPECT_GT(fit.linear.rSquared, 0.999);
    EXPECT_NEAR(fit.linear.coefficient, 3.2, 1e-6);
}

TEST(ComplexityFitter, RecognizesSyntheticLinearithmicData) {
    std::vector<EmpiricalPoint> pts;
    for (double n : {200.0, 1000.0, 5000.0, 20000.0, 80000.0, 200000.0}) {
        pts.push_back({n, 0.45 * n * std::log2(n)});
    }
    const FitResult fit = ComplexityFitter::fit(pts);
    ASSERT_TRUE(fit.valid);
    EXPECT_EQ(fit.bestModel, ComplexityModel::Linearithmic);
    EXPECT_GT(fit.linearithmic.rSquared, 0.999);
    EXPECT_NEAR(fit.linearithmic.coefficient, 0.45, 1e-6);
}

TEST(ComplexityFitter, RecognizesSyntheticQuadraticData) {
    std::vector<EmpiricalPoint> pts;
    for (double n : {100.0, 300.0, 600.0, 1000.0, 2000.0, 4000.0}) {
        pts.push_back({n, 0.012 * n * n});
    }
    const FitResult fit = ComplexityFitter::fit(pts);
    ASSERT_TRUE(fit.valid);
    EXPECT_EQ(fit.bestModel, ComplexityModel::Quadratic);
    EXPECT_GT(fit.quadratic.rSquared, 0.999);
    EXPECT_NEAR(fit.quadratic.coefficient, 0.012, 1e-6);
}

TEST(ComplexityFitter, RejectsInsufficientPoints) {
    const std::vector<EmpiricalPoint> single = {{100.0, 10.0}};
    EXPECT_FALSE(ComplexityFitter::fit(single).valid);
    EXPECT_FALSE(ComplexityFitter::fit({}).valid);
}

// ---------- BenchmarkEngine tests ----------

TEST(BenchmarkEngine, RunsIndependentCopiesAndComputesFits) {
    BenchmarkConfig cfg;
    cfg.algorithmIds = {"merge", "quick", "tim", "shell", "intro"};
    cfg.sizes = {200, 600, 1200};
    cfg.distribution = ArrayDistribution::Random;
    cfg.seed = 12345;
    cfg.timeoutMs = 5000;

    CancelFlag cancel{false};
    std::size_t progressCalls = 0;
    const BenchmarkReport report = BenchmarkEngine::run(
        cfg, cancel, [&](const BenchmarkProgress& p) {
            ++progressCalls;
            EXPECT_EQ(p.totalSteps, 15u);
            EXPECT_LE(p.completedSteps, p.totalSteps);
        });

    EXPECT_FALSE(report.cancelled);
    EXPECT_EQ(progressCalls, 15u);
    ASSERT_EQ(report.rows.size(), 15u);
    for (const BenchmarkRow& row : report.rows) {
        EXPECT_EQ(row.status, BenchmarkStatus::Ok) << row.algorithmId;
        EXPECT_TRUE(row.metrics.isSorted) << row.algorithmId;
        EXPECT_GT(row.metrics.comparisons, 0u) << row.algorithmId;
    }
    EXPECT_EQ(report.complexityFits.size(), 5u);
    for (const AlgorithmComplexitySummary& summary : report.complexityFits) {
        EXPECT_TRUE(summary.timeFit.valid) << summary.algorithmId;
        EXPECT_TRUE(summary.opsFit.valid) << summary.algorithmId;
    }
}

TEST(BenchmarkEngine, RespectsCancelFlagBeforeAndDuringRun) {
    BenchmarkConfig cfg;
    cfg.algorithmIds = {"merge", "quick", "tim"};
    cfg.sizes = {500, 1000};
    cfg.timeoutMs = 5000;

    // 1. Pre-cancelled
    {
        CancelFlag cancel{true};
        const BenchmarkReport report = BenchmarkEngine::run(cfg, cancel);
        EXPECT_TRUE(report.cancelled);
        EXPECT_TRUE(report.rows.empty());
    }

    // 2. Cancelled mid-run via progress callback
    {
        CancelFlag cancel{false};
        const BenchmarkReport report = BenchmarkEngine::run(
            cfg, cancel, [&](const BenchmarkProgress& p) {
                if (p.completedSteps >= 2) {
                    cancel.store(true, std::memory_order_relaxed);
                }
            });
        EXPECT_TRUE(report.cancelled);
        EXPECT_EQ(report.rows.size(), 2u);
    }
}

TEST(BenchmarkEngine, EnforcesTimeoutAndSkipsLargerSizes) {
    BenchmarkConfig cfg;
    cfg.algorithmIds = {"bubble", "intro"};
    cfg.sizes = {40000, 80000};
    cfg.distribution = ArrayDistribution::Reversed;
    cfg.seed = 42;
    cfg.timeoutMs = 20;  // Bubble on 40k reversed (~800M ops) will reliably exceed 20 ms

    CancelFlag cancel{false};
    const BenchmarkReport report = BenchmarkEngine::run(cfg, cancel);

    EXPECT_FALSE(report.cancelled);
    ASSERT_EQ(report.rows.size(), 4u);

    // Sizes are processed in ascending order: 40000 then 80000.
    // Row 0: bubble @ 40000 -> TimedOut
    // Row 2: bubble @ 80000 -> SkippedAfterTimeout
    EXPECT_EQ(report.rows[0].algorithmId, "bubble");
    EXPECT_EQ(report.rows[0].status, BenchmarkStatus::TimedOut);
    EXPECT_EQ(report.rows[2].algorithmId, "bubble");
    EXPECT_EQ(report.rows[2].status, BenchmarkStatus::SkippedAfterTimeout);
}

TEST(BenchmarkEngine, SpeedupExperimentRunsAcrossThreadCounts) {
    CancelFlag cancel{false};
    const SpeedupReport sp = BenchmarkEngine::runSpeedupExperiment(
        8000, ArrayDistribution::Random, 42, 5000, cancel, {1, 2, 4, 8});

    ASSERT_EQ(sp.points.size(), 4u);
    EXPECT_EQ(sp.points[0].threads, 1);
    EXPECT_NEAR(sp.points[0].speedup, 1.0, 1e-6);
    for (const SpeedupPoint& p : sp.points) {
        EXPECT_EQ(p.status, BenchmarkStatus::Ok) << "threads=" << p.threads;
        EXPECT_TRUE(p.metrics.isSorted) << "threads=" << p.threads;
        EXPECT_TRUE(p.metrics.isStable) << "threads=" << p.threads;
        EXPECT_GT(p.speedup, 0.0) << "threads=" << p.threads;
    }
}

// ---------- ReportExporter tests ----------

TEST(ReportExporter, EncodesBase64Correctly) {
    const auto encodeStr = [](std::string_view s) {
        std::vector<std::uint8_t> bytes(s.begin(), s.end());
        return ReportExporter::encodeBase64(bytes);
    };
    EXPECT_EQ(encodeStr(""), "");
    EXPECT_EQ(encodeStr("f"), "Zg==");
    EXPECT_EQ(encodeStr("fo"), "Zm8=");
    EXPECT_EQ(encodeStr("foo"), "Zm9v");
    EXPECT_EQ(encodeStr("foobar"), "Zm9vYmFy");
}

TEST(ReportExporter, ExportsValidCsvAndSelfContainedHtmlWithEmbeddedChart) {
    BenchmarkConfig cfg;
    cfg.algorithmIds = {"merge", "tim"};
    cfg.sizes = {200, 500};
    cfg.distribution = ArrayDistribution::NearlySorted;
    cfg.seed = 99;
    cfg.timeoutMs = 5000;

    CancelFlag cancel{false};
    BenchmarkReport report = BenchmarkEngine::run(cfg, cancel);
    report.speedup = BenchmarkEngine::runSpeedupExperiment(
        2500, cfg.distribution, cfg.seed, cfg.timeoutMs, cancel, {1, 2});

    const std::string csv = ReportExporter::toCsv(report);
    EXPECT_NE(csv.find("# seed=99"), std::string::npos);
    EXPECT_NE(csv.find("# distribution=nearly_sorted"), std::string::npos);
    EXPECT_NE(csv.find("algorithm_id,algorithm_name,size,status"), std::string::npos);
    EXPECT_NE(csv.find("merge,"), std::string::npos);
    EXPECT_NE(csv.find("tim,"), std::string::npos);
    EXPECT_NE(csv.find("threads,status,elapsed_us,speedup"), std::string::npos);

    const std::vector<std::uint8_t> fakePng = {0x89, 0x50, 0x4E, 0x47};
    const EmbeddedChart chart{"Time vs N", ReportExporter::encodeBase64(fakePng)};
    const std::vector<EmbeddedChart> charts = {chart};
    const std::string html = ReportExporter::toHtml(report, charts);

    EXPECT_NE(html.find("<!DOCTYPE html>"), std::string::npos);
    EXPECT_NE(html.find("<style>"), std::string::npos);
    EXPECT_NE(html.find("nearly_sorted"), std::string::npos);
    EXPECT_NE(html.find("data:image/png;base64," + chart.pngBase64), std::string::npos);
    EXPECT_NE(html.find("Parallel Merge Sort"), std::string::npos);

    // Verify file writing & clean up temporary files.
    const auto tmpDir = std::filesystem::temp_directory_path();
    const auto csvPath = tmpDir / "sortlab_unit_test_report.csv";
    const auto htmlPath = tmpDir / "sortlab_unit_test_report.html";
    std::string err;
    ASSERT_TRUE(ReportExporter::writeCsv(csvPath, report, &err)) << err;
    ASSERT_TRUE(ReportExporter::writeHtml(htmlPath, report, charts, &err)) << err;
    EXPECT_TRUE(std::filesystem::exists(csvPath));
    EXPECT_TRUE(std::filesystem::exists(htmlPath));
    std::filesystem::remove(csvPath);
    std::filesystem::remove(htmlPath);
}
