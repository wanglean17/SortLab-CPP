#pragma once
// "Бенчмаркинг" tab: experiment configuration, asynchronous BenchmarkEngine runner,
// interactive QPainter charts (Linear/Log-Log, Speedup, Memory), Big-O tables,
// and self-contained CSV/HTML report export.

#include <optional>
#include <string>
#include <vector>

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QWidget>

#include "Theme.h"
#include "benchmark/BenchmarkEngine.h"
#include "benchmark/ReportExporter.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class ChartWidget;

struct BenchmarkPreviewOptions {
    int subTab = 0;         // 0 = Time, 1 = Ops, 2 = Speedup, 3 = Memory, 4 = Tables
    bool logScale = true;
    bool refSlopes = true;
    QString preset;         // "" = default, "inplace" = quick/intro/std_sort
    QString sizesText;      // "" = default, or custom comma-separated sizes
    int sortColumn = -1;    // >= 0 = sort summaryTable_ descending by this column
};

class BenchmarkTab : public QWidget {
    Q_OBJECT

public:
    explicit BenchmarkTab(QWidget* parent = nullptr);
    ~BenchmarkTab() override;

    void setThemePalette(const ThemePalette& palette);
    void cancelAndWait();

    // Headless self-check for `SortLab.exe --smoke-test`.
    [[nodiscard]] bool selfCheck(QString* error);

    // Deterministic preview state for `SortLab.exe --screenshot --tab bench`.
    void showPreview(const BenchmarkPreviewOptions& opts);

private slots:
    void onRunBenchmark();
    void onCancelBenchmark();
    void onBenchmarkFinished();
    void onRandomSeed();
    void onValidateInputs();
    void onExportCsv();
    void onExportHtml();
    void onChartOptionsChanged();

private:
    struct AlgoCheckEntry {
        std::string id;
        QCheckBox* box = nullptr;
    };

    void buildUi();
    QWidget* buildConfigPanel();
    QWidget* buildResultsPanel();

    void applyAlgorithmPreset(const std::vector<std::string>& ids);
    void applyReport(sortlab::BenchmarkReport report, double elapsedSeconds);
    void populateSummaryTable();
    void populateComplexityTable();
    void rebuildCharts();
    void rebuildTimeChart();
    void rebuildOpsChart();
    void rebuildSpeedupChart();
    void rebuildMemoryChart();
    void updateControlsState();

    [[nodiscard]] bool parseSizes(std::vector<std::size_t>& outSizes, QString* error) const;
    [[nodiscard]] std::vector<std::string> selectedAlgorithmIds() const;
    [[nodiscard]] std::vector<sortlab::EmbeddedChart> renderChartsForHtml() const;
    [[nodiscard]] int colorIndexForAlgorithm(const std::string& id) const;

    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    sortlab::CancelFlag cancelFlag_{false};
    QFutureWatcher<sortlab::BenchmarkReport> watcher_;
    QElapsedTimer runTimer_;
    std::optional<sortlab::BenchmarkReport> lastReport_;
    bool running_ = false;

    // Config controls
    std::vector<AlgoCheckEntry> algoChecks_;
    QLineEdit* sizesEdit_ = nullptr;
    QLabel* sizesErrorLabel_ = nullptr;
    QComboBox* distCombo_ = nullptr;
    QSpinBox* minSpin_ = nullptr;
    QSpinBox* maxSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QComboBox* threadsCombo_ = nullptr;
    QSpinBox* timeoutSpin_ = nullptr;
    QCheckBox* speedupCheck_ = nullptr;

    // Top action bar
    QPushButton* runBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
    QProgressBar* progressBar_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* exportCsvBtn_ = nullptr;
    QPushButton* exportHtmlBtn_ = nullptr;

    // Results sub-tabs
    QTabWidget* resultTabs_ = nullptr;

    // Time chart
    QButtonGroup* timeScaleGroup_ = nullptr;
    QPushButton* timeLinearBtn_ = nullptr;
    QPushButton* timeLogBtn_ = nullptr;
    QCheckBox* timeRefSlopesCheck_ = nullptr;
    ChartWidget* timeChart_ = nullptr;

    // Ops chart
    QComboBox* opsMetricCombo_ = nullptr;
    QButtonGroup* opsScaleGroup_ = nullptr;
    QPushButton* opsLinearBtn_ = nullptr;
    QPushButton* opsLogBtn_ = nullptr;
    QCheckBox* opsRefSlopesCheck_ = nullptr;
    ChartWidget* opsChart_ = nullptr;

    // Speedup chart
    QLabel* speedupSummaryLabel_ = nullptr;
    ChartWidget* speedupChart_ = nullptr;

    // Memory chart
    QButtonGroup* memScaleGroup_ = nullptr;
    QPushButton* memLinearBtn_ = nullptr;
    QPushButton* memLogBtn_ = nullptr;
    ChartWidget* memoryChart_ = nullptr;

    // Tables
    QTableWidget* summaryTable_ = nullptr;
    QTableWidget* complexityTable_ = nullptr;
};
