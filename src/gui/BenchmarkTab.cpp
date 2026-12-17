#include "BenchmarkTab.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <map>
#include <random>
#include <set>
#include <unordered_map>

#include <QBuffer>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMetaObject>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include "charts/ChartWidget.h"
#include "core/algorithms/AlgorithmRegistry.h"

namespace {

class NumericTableItem final : public QTableWidgetItem {
public:
    NumericTableItem(const QString& text, double sortKey) : QTableWidgetItem(text) {
        setData(Qt::UserRole, sortKey);
    }

    bool operator<(const QTableWidgetItem& other) const override {
        const QVariant a = data(Qt::UserRole);
        const QVariant b = other.data(Qt::UserRole);
        if (a.isValid() && b.isValid()) {
            return a.toDouble() < b.toDouble();
        }
        return QTableWidgetItem::operator<(other);
    }
};

QString distributionLabelRu(sortlab::ArrayDistribution dist) {
    switch (dist) {
        case sortlab::ArrayDistribution::Random:
            return QStringLiteral("Случайный");
        case sortlab::ArrayDistribution::Sorted:
            return QStringLiteral("Отсортированный");
        case sortlab::ArrayDistribution::Reversed:
            return QStringLiteral("Обратный порядок");
        case sortlab::ArrayDistribution::NearlySorted:
            return QStringLiteral("Почти отсортированный");
        case sortlab::ArrayDistribution::ManyDuplicates:
            return QStringLiteral("Много дубликатов");
        case sortlab::ArrayDistribution::OrganPipe:
            return QStringLiteral("Органная труба");
        case sortlab::ArrayDistribution::AntiQuickSort:
            return QStringLiteral("Антиквиксорт (Musser)");
    }
    return QStringLiteral("Случайный");
}

QString statusLabelRu(sortlab::BenchmarkStatus status) {
    switch (status) {
        case sortlab::BenchmarkStatus::Ok:
            return QStringLiteral("OK");
        case sortlab::BenchmarkStatus::TimedOut:
            return QStringLiteral("TimedOut");
        case sortlab::BenchmarkStatus::SkippedAfterTimeout:
            return QStringLiteral("SkippedAfterTimeout");
        case sortlab::BenchmarkStatus::Cancelled:
            return QStringLiteral("Cancelled");
    }
    return QStringLiteral("OK");
}

QString formatIntGrouped(std::uint64_t value) {
    QString s = QString::number(value);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) {
        s.insert(i, QChar(0x00A0));
    }
    return s;
}

QString formatBytesHuman(std::size_t bytes) {
    if (bytes >= 1024u * 1024u) {
        return QStringLiteral("%1 MiB")
            .arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 2);
    }
    if (bytes >= 1024u) {
        return QStringLiteral("%1 KiB").arg(static_cast<double>(bytes) / 1024.0, 0, 'f', 1);
    }
    return QStringLiteral("%1 B").arg(bytes);
}

QString formatTimeMs(double microseconds) {
    const double ms = microseconds / 1000.0;
    if (ms < 0.01) return QStringLiteral("%1").arg(ms, 0, 'f', 4);
    if (ms < 10.0) return QStringLiteral("%1").arg(ms, 0, 'f', 3);
    return QStringLiteral("%1").arg(ms, 0, 'f', 2);
}

QString formatR2(double r2) {
    if (!std::isfinite(r2)) return QStringLiteral("-");
    return QStringLiteral("%1").arg(r2, 0, 'f', 4);
}

std::string encodePixmapToBase64Png(const QPixmap& pix) {
    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    pix.toImage().save(&buffer, "PNG");
    const auto* raw = reinterpret_cast<const std::uint8_t*>(pngBytes.constData());
    return sortlab::ReportExporter::encodeBase64(
        std::span<const std::uint8_t>(raw, static_cast<std::size_t>(pngBytes.size())));
}

QPushButton* makeChipButton(const QString& text, QWidget* parent) {
    auto* btn = new QPushButton(text, parent);
    btn->setObjectName(QStringLiteral("chipBtn"));
    return btn;
}

void configureBalancedTableColumns(QTableWidget* table, const std::vector<int>& minWidths) {
    auto* hh = table->horizontalHeader();
    hh->setHighlightSections(false);
    hh->setStretchLastSection(false);
    hh->setMinimumSectionSize(54);
    hh->setSectionResizeMode(QHeaderView::Interactive);
    hh->setSectionResizeMode(0, QHeaderView::Stretch);

    QFont headerFont = table->font();
    headerFont.setBold(true);
    const QFontMetrics fm(headerFont);

    for (int col = 1; col < table->columnCount(); ++col) {
        const auto* item = table->horizontalHeaderItem(col);
        const QString title = (item != nullptr) ? item->text() : QString();
        const int minPreset =
            (static_cast<std::size_t>(col) < minWidths.size()) ? minWidths[static_cast<std::size_t>(col)] : 80;
        // 8px left padding + 20px right padding + sort indicator clearance
        const int headerNeed = fm.horizontalAdvance(title) + 32;
        table->setColumnWidth(col, std::max(minPreset, headerNeed));
    }
}

}  // namespace

BenchmarkTab::BenchmarkTab(QWidget* parent) : QWidget(parent) {
    buildUi();

    connect(&watcher_, &QFutureWatcher<sortlab::BenchmarkReport>::finished, this,
            &BenchmarkTab::onBenchmarkFinished);

    // Sensible default preset: quick set of representative algorithms.
    applyAlgorithmPreset({"bubble", "insertion", "merge", "quick", "heap", "tim", "std_sort"});
    onValidateInputs();
    updateControlsState();
}

BenchmarkTab::~BenchmarkTab() {
    cancelAndWait();
}

void BenchmarkTab::cancelAndWait() {
    cancelFlag_.store(true, std::memory_order_relaxed);
    if (watcher_.isRunning()) {
        watcher_.waitForFinished();
    }
    running_ = false;
}

void BenchmarkTab::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    timeChart_->setThemePalette(palette);
    opsChart_->setThemePalette(palette);
    speedupChart_->setThemePalette(palette);
    memoryChart_->setThemePalette(palette);
    if (lastReport_.has_value()) {
        rebuildCharts();
        populateSummaryTable();
    }
}

void BenchmarkTab::buildUi() {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(10);

    root->addWidget(buildConfigPanel());
    root->addWidget(buildResultsPanel(), 1);
}

QWidget* BenchmarkTab::buildConfigPanel() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(324);

    auto* container = new QWidget(scroll);
    container->setMaximumWidth(308);
    auto* lay = new QVBoxLayout(container);
    lay->setContentsMargins(0, 0, 6, 0);
    lay->setSpacing(7);

#ifndef NDEBUG
    auto* debugFrame = new QFrame(container);
    debugFrame->setObjectName(QStringLiteral("debugNotice"));
    auto* dbgLay = new QVBoxLayout(debugFrame);
    dbgLay->setContentsMargins(8, 6, 8, 6);
    auto* dbgLbl = new QLabel(
        QStringLiteral("Сборка Debug: операции и Big-O точны, а для честных замеров времени используйте Release."),
        debugFrame);
    dbgLbl->setWordWrap(true);
    dbgLay->addWidget(dbgLbl);
    lay->addWidget(debugFrame);
#endif

    // 1. Algorithms group
    auto* algoGroup = new QGroupBox(QStringLiteral("Алгоритмы (15 + 2 STL)"), container);
    auto* algoLay = new QVBoxLayout(algoGroup);
    algoLay->setSpacing(6);

    auto* presetGrid = new QGridLayout();
    presetGrid->setSpacing(4);
    auto* fastPresetBtn = makeChipButton(QStringLiteral("Быстрый набор"), algoGroup);
    auto* nlognPresetBtn = makeChipButton(QStringLiteral("O(n log n) и гибриды"), algoGroup);
    auto* killerPresetBtn = makeChipButton(QStringLiteral("Антиквиксорт: Quick vs Intro vs std::sort"), algoGroup);
    auto* allBtn = makeChipButton(QStringLiteral("Все 17"), algoGroup);
    auto* noneBtn = makeChipButton(QStringLiteral("Снять все"), algoGroup);

    presetGrid->addWidget(fastPresetBtn, 0, 0);
    presetGrid->addWidget(nlognPresetBtn, 0, 1);
    presetGrid->addWidget(killerPresetBtn, 1, 0, 1, 2);
    presetGrid->addWidget(allBtn, 2, 0);
    presetGrid->addWidget(noneBtn, 2, 1);
    algoLay->addLayout(presetGrid);

    auto* listFrame = new QFrame(algoGroup);
    listFrame->setObjectName(QStringLiteral("algoScrollBox"));
    auto* listFrameLay = new QVBoxLayout(listFrame);
    listFrameLay->setContentsMargins(2, 2, 2, 2);

    auto* algoScroll = new QScrollArea(listFrame);
    algoScroll->setWidgetResizable(true);
    algoScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    algoScroll->setMinimumHeight(140);
    algoScroll->setMaximumHeight(180);

    auto* algoListWidget = new QWidget(algoScroll);
    auto* checkLay = new QVBoxLayout(algoListWidget);
    checkLay->setContentsMargins(6, 4, 6, 4);
    checkLay->setSpacing(3);

    bool baselineDividerAdded = false;
    for (sortlab::ISortAlgorithm* algo : sortlab::AlgorithmRegistry::all()) {
        if (algo->isBaseline() && !baselineDividerAdded) {
            baselineDividerAdded = true;
            auto* sep = new QLabel(QStringLiteral("Эталоны C++ STL:"), algoListWidget);
            sep->setObjectName(QStringLiteral("metricTitle"));
            checkLay->addSpacing(3);
            checkLay->addWidget(sep);
        }
        const QString fullName =
            QString::fromUtf8(algo->name().data(), static_cast<int>(algo->name().size()));
        QString label = fullName;
        if (algo->id() == "parallel_merge") {
            label = QStringLiteral("Параллельная слиянием (PMerge)");
        } else if (algo->id() == "cocktail") {
            label = QStringLiteral("Шейкерная (Cocktail Sort)");
        }
        if (algo->isBaseline() && !label.contains(QStringLiteral("Эталон"))) {
            label += QStringLiteral("  [Эталон]");
        }
        auto* cb = new QCheckBox(label, algoListWidget);
        cb->setToolTip(QStringLiteral("%1\nID: %2 | Среднее: %3 | Память: %4")
                           .arg(fullName,
                                QString::fromUtf8(algo->id().data(), static_cast<int>(algo->id().size())),
                                QString::fromUtf8(algo->theoreticalComplexity().average.data(),
                                                  static_cast<int>(algo->theoreticalComplexity().average.size())),
                                QString::fromUtf8(algo->theoreticalComplexity().memory.data(),
                                                  static_cast<int>(algo->theoreticalComplexity().memory.size()))));
        connect(cb, &QCheckBox::toggled, this, &BenchmarkTab::onValidateInputs);
        checkLay->addWidget(cb);
        algoChecks_.push_back(AlgoCheckEntry{std::string(algo->id()), cb});
    }
    checkLay->addStretch(1);
    algoScroll->setWidget(algoListWidget);
    listFrameLay->addWidget(algoScroll);
    algoLay->addWidget(listFrame);
    lay->addWidget(algoGroup);

    connect(fastPresetBtn, &QPushButton::clicked, this, [this] {
        applyAlgorithmPreset({"bubble", "insertion", "merge", "quick", "heap", "tim", "std_sort"});
    });
    connect(nlognPresetBtn, &QPushButton::clicked, this, [this] {
        applyAlgorithmPreset({"merge", "quick", "heap", "shell", "intro", "tim", "parallel_merge",
                              "std_sort", "std_stable_sort"});
    });
    connect(killerPresetBtn, &QPushButton::clicked, this, [this] {
        applyAlgorithmPreset({"quick", "intro", "std_sort"});
        const int idx = distCombo_->findData(static_cast<int>(sortlab::ArrayDistribution::AntiQuickSort));
        if (idx >= 0) distCombo_->setCurrentIndex(idx);
    });
    connect(allBtn, &QPushButton::clicked, this, [this] {
        std::vector<std::string> ids;
        for (const auto& entry : algoChecks_) ids.push_back(entry.id);
        applyAlgorithmPreset(ids);
    });
    connect(noneBtn, &QPushButton::clicked, this, [this] { applyAlgorithmPreset({}); });

    // 2. Sizes & data group
    auto* dataGroup = new QGroupBox(QStringLiteral("Размеры и данные"), container);
    auto* dataLay = new QVBoxLayout(dataGroup);
    dataLay->setSpacing(6);

    auto* sizesLbl = new QLabel(QStringLiteral("Размеры n (через запятую):"), dataGroup);
    sizesLbl->setObjectName(QStringLiteral("metricTitle"));
    dataLay->addWidget(sizesLbl);

    sizesEdit_ = new QLineEdit(QStringLiteral("500, 1000, 2000, 5000, 10000"), dataGroup);
    sizesEdit_->setPlaceholderText(QStringLiteral("Например: 500, 1000, 2000, 5000, 10000"));
    connect(sizesEdit_, &QLineEdit::textChanged, this, &BenchmarkTab::onValidateInputs);
    dataLay->addWidget(sizesEdit_);

    sizesErrorLabel_ = new QLabel(dataGroup);
    sizesErrorLabel_->setObjectName(QStringLiteral("errorHint"));
    sizesErrorLabel_->setWordWrap(true);
    sizesErrorLabel_->hide();
    dataLay->addWidget(sizesErrorLabel_);

    auto* sizePresetsRow = new QHBoxLayout();
    sizePresetsRow->setSpacing(4);
    auto* smallSzBtn = makeChipButton(QStringLiteral("Малые"), dataGroup);
    auto* stdSzBtn = makeChipButton(QStringLiteral("Стандарт"), dataGroup);
    auto* largeSzBtn = makeChipButton(QStringLiteral("Крупные"), dataGroup);
    sizePresetsRow->addWidget(smallSzBtn);
    sizePresetsRow->addWidget(stdSzBtn);
    sizePresetsRow->addWidget(largeSzBtn);
    dataLay->addLayout(sizePresetsRow);

    connect(smallSzBtn, &QPushButton::clicked, this, [this] {
        sizesEdit_->setText(QStringLiteral("100, 250, 500, 1000, 2000"));
    });
    connect(stdSzBtn, &QPushButton::clicked, this, [this] {
        sizesEdit_->setText(QStringLiteral("500, 1000, 2000, 5000, 10000"));
    });
    connect(largeSzBtn, &QPushButton::clicked, this, [this] {
        sizesEdit_->setText(QStringLiteral("2000, 5000, 10000, 25000, 50000"));
    });

    auto* dataForm = new QFormLayout();
    dataForm->setSpacing(5);
    dataForm->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    distCombo_ = new QComboBox(dataGroup);
    for (sortlab::ArrayDistribution d : sortlab::kAllDistributions) {
        distCombo_->addItem(distributionLabelRu(d), static_cast<int>(d));
    }
    dataForm->addRow(QStringLiteral("Распред.:"), distCombo_);

    auto* rangeRow = new QHBoxLayout();
    rangeRow->setSpacing(4);
    minSpin_ = new QSpinBox(dataGroup);
    minSpin_->setRange(-1000000, 1000000);
    minSpin_->setValue(-100000);
    minSpin_->setMinimumWidth(70);
    maxSpin_ = new QSpinBox(dataGroup);
    maxSpin_->setRange(-1000000, 1000000);
    maxSpin_->setValue(100000);
    maxSpin_->setMinimumWidth(70);
    rangeRow->addWidget(minSpin_, 1);
    rangeRow->addWidget(new QLabel(QStringLiteral(".."), dataGroup));
    rangeRow->addWidget(maxSpin_, 1);
    dataForm->addRow(QStringLiteral("Диапазон:"), rangeRow);

    auto* seedRow = new QHBoxLayout();
    seedRow->setSpacing(4);
    seedSpin_ = new QSpinBox(dataGroup);
    seedSpin_->setRange(0, 999999999);
    seedSpin_->setValue(42);
    auto* diceBtn = new QToolButton(dataGroup);
    diceBtn->setObjectName(QStringLiteral("iconBtn"));
    diceBtn->setIcon(QIcon(QStringLiteral(":/icons/dice.svg")));
    diceBtn->setToolTip(QStringLiteral("Случайный seed"));
    connect(diceBtn, &QToolButton::clicked, this, &BenchmarkTab::onRandomSeed);
    seedRow->addWidget(seedSpin_, 1);
    seedRow->addWidget(diceBtn);
    dataForm->addRow(QStringLiteral("Seed:"), seedRow);

    dataLay->addLayout(dataForm);
    lay->addWidget(dataGroup);

    // 3. Execution group
    auto* execGroup = new QGroupBox(QStringLiteral("Параметры запуска"), container);
    auto* execLay = new QVBoxLayout(execGroup);
    execLay->setSpacing(6);

    auto* execForm = new QFormLayout();
    execForm->setSpacing(5);
    execForm->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    threadsCombo_ = new QComboBox(execGroup);
    for (int t : {1, 2, 4, 8}) {
        threadsCombo_->addItem(QStringLiteral("%1").arg(t), t);
    }
    threadsCombo_->setCurrentIndex(2);  // 4 threads
    execForm->addRow(QStringLiteral("Потоки (PMerge):"), threadsCombo_);

    timeoutSpin_ = new QSpinBox(execGroup);
    timeoutSpin_->setRange(0, 60000);
    timeoutSpin_->setSingleStep(500);
    timeoutSpin_->setValue(3000);
    timeoutSpin_->setSuffix(QStringLiteral(" мс"));
    timeoutSpin_->setSpecialValueText(QStringLiteral("Без лимита"));
    execForm->addRow(QStringLiteral("Таймаут:"), timeoutSpin_);

    execLay->addLayout(execForm);

    speedupCheck_ = new QCheckBox(QStringLiteral("Запустить Speedup (1 / 2 / 4 / 8 потоков)"), execGroup);
    speedupCheck_->setChecked(true);
    speedupCheck_->setToolTip(
        QStringLiteral("Проверит ускорение Parallel Merge Sort на максимальном n из списка размеров."));
    execLay->addWidget(speedupCheck_);
    lay->addWidget(execGroup);

    lay->addStretch(1);
    scroll->setWidget(container);
    return scroll;
}

QWidget* BenchmarkTab::buildResultsPanel() {
    auto* panel = new QWidget(this);
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    // Top Action & Progress Bar
    auto* topBar = new QFrame(panel);
    topBar->setObjectName(QStringLiteral("benchToolbar"));
    auto* topLay = new QVBoxLayout(topBar);
    topLay->setContentsMargins(10, 8, 10, 8);
    topLay->setSpacing(6);

    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);

    runBtn_ = new QPushButton(QStringLiteral("Запустить бенчмарк"), topBar);
    runBtn_->setProperty("accent", true);
    connect(runBtn_, &QPushButton::clicked, this, &BenchmarkTab::onRunBenchmark);

    cancelBtn_ = new QPushButton(QStringLiteral("Отмена"), topBar);
    cancelBtn_->setEnabled(false);
    connect(cancelBtn_, &QPushButton::clicked, this, &BenchmarkTab::onCancelBenchmark);

    progressBar_ = new QProgressBar(topBar);
    progressBar_->setObjectName(QStringLiteral("benchProgress"));
    progressBar_->setRange(0, 100);
    progressBar_->setValue(0);
    progressBar_->setFormat(QStringLiteral("%p%"));

    exportCsvBtn_ = new QPushButton(QStringLiteral("Экспорт CSV"), topBar);
    exportCsvBtn_->setEnabled(false);
    connect(exportCsvBtn_, &QPushButton::clicked, this, &BenchmarkTab::onExportCsv);

    exportHtmlBtn_ = new QPushButton(QStringLiteral("Экспорт HTML"), topBar);
    exportHtmlBtn_->setEnabled(false);
    connect(exportHtmlBtn_, &QPushButton::clicked, this, &BenchmarkTab::onExportHtml);

    btnRow->addWidget(runBtn_);
    btnRow->addWidget(cancelBtn_);
    btnRow->addWidget(progressBar_, 1);
    btnRow->addWidget(exportCsvBtn_);
    btnRow->addWidget(exportHtmlBtn_);
    topLay->addLayout(btnRow);

    statusLabel_ = new QLabel(QStringLiteral("Выберите алгоритмы и нажмите «Запустить бенчмарк»."), topBar);
    statusLabel_->setObjectName(QStringLiteral("hint"));
    topLay->addWidget(statusLabel_);

    lay->addWidget(topBar);

    // Results sub-tabs
    resultTabs_ = new QTabWidget(panel);

    // Sub-tab 0: Time vs n
    {
        auto* page = new QWidget(resultTabs_);
        auto* pLay = new QVBoxLayout(page);
        pLay->setContentsMargins(6, 6, 6, 6);
        pLay->setSpacing(6);

        auto* bar = new QFrame(page);
        bar->setObjectName(QStringLiteral("benchChartBar"));
        auto* bLay = new QHBoxLayout(bar);
        bLay->setContentsMargins(8, 4, 8, 4);
        bLay->setSpacing(8);
        bLay->addWidget(new QLabel(QStringLiteral("Шкала:"), bar));

        timeLinearBtn_ = makeChipButton(QStringLiteral("Линейная"), bar);
        timeLogBtn_ = makeChipButton(QStringLiteral("Log-Log"), bar);
        timeLinearBtn_->setCheckable(true);
        timeLogBtn_->setCheckable(true);
        timeLogBtn_->setChecked(true);
        timeScaleGroup_ = new QButtonGroup(bar);
        timeScaleGroup_->setExclusive(true);
        timeScaleGroup_->addButton(timeLinearBtn_, 0);
        timeScaleGroup_->addButton(timeLogBtn_, 1);

        timeRefSlopesCheck_ =
            new QCheckBox(QStringLiteral("Опорные наклоны O(n), O(n log n), O(n²)"), bar);
        timeRefSlopesCheck_->setChecked(true);

        bLay->addWidget(timeLinearBtn_);
        bLay->addWidget(timeLogBtn_);
        bLay->addSpacing(10);
        bLay->addWidget(timeRefSlopesCheck_);
        bLay->addStretch(1);

        connect(timeScaleGroup_, &QButtonGroup::idClicked, this, &BenchmarkTab::onChartOptionsChanged);
        connect(timeRefSlopesCheck_, &QCheckBox::toggled, this, &BenchmarkTab::onChartOptionsChanged);

        timeChart_ = new ChartWidget(page);
        timeChart_->setTitle(QStringLiteral("Время выполнения от размера массива n"));
        timeChart_->setXAxis(QStringLiteral("Размер массива n"), ChartAxisFormat::Integer);
        timeChart_->setYAxis(QStringLiteral("Время"), ChartAxisFormat::Milliseconds);
        timeChart_->setScaleMode(ChartScaleMode::LogLog);
        timeChart_->setShowReferenceSlopes(true);

        pLay->addWidget(bar);
        pLay->addWidget(timeChart_, 1);
        resultTabs_->addTab(page, QStringLiteral("Время от n"));
    }

    // Sub-tab 1: Operations vs n
    {
        auto* page = new QWidget(resultTabs_);
        auto* pLay = new QVBoxLayout(page);
        pLay->setContentsMargins(6, 6, 6, 6);
        pLay->setSpacing(6);

        auto* bar = new QFrame(page);
        bar->setObjectName(QStringLiteral("benchChartBar"));
        auto* bLay = new QHBoxLayout(bar);
        bLay->setContentsMargins(8, 4, 8, 4);
        bLay->setSpacing(8);

        bLay->addWidget(new QLabel(QStringLiteral("Метрика:"), bar));
        opsMetricCombo_ = new QComboBox(bar);
        opsMetricCombo_->addItem(QStringLiteral("Сравнения + обращения"), 0);
        opsMetricCombo_->addItem(QStringLiteral("Сравнения"), 1);
        opsMetricCombo_->addItem(QStringLiteral("Обращения к массиву"), 2);

        bLay->addWidget(opsMetricCombo_);
        bLay->addSpacing(8);
        bLay->addWidget(new QLabel(QStringLiteral("Шкала:"), bar));

        opsLinearBtn_ = makeChipButton(QStringLiteral("Линейная"), bar);
        opsLogBtn_ = makeChipButton(QStringLiteral("Log-Log"), bar);
        opsLinearBtn_->setCheckable(true);
        opsLogBtn_->setCheckable(true);
        opsLogBtn_->setChecked(true);
        opsScaleGroup_ = new QButtonGroup(bar);
        opsScaleGroup_->setExclusive(true);
        opsScaleGroup_->addButton(opsLinearBtn_, 0);
        opsScaleGroup_->addButton(opsLogBtn_, 1);

        opsRefSlopesCheck_ =
            new QCheckBox(QStringLiteral("Опорные наклоны O(n), O(n log n), O(n²)"), bar);
        opsRefSlopesCheck_->setChecked(true);

        bLay->addWidget(opsLinearBtn_);
        bLay->addWidget(opsLogBtn_);
        bLay->addSpacing(8);
        bLay->addWidget(opsRefSlopesCheck_);
        bLay->addStretch(1);

        connect(opsMetricCombo_, &QComboBox::currentIndexChanged, this,
                &BenchmarkTab::onChartOptionsChanged);
        connect(opsScaleGroup_, &QButtonGroup::idClicked, this, &BenchmarkTab::onChartOptionsChanged);
        connect(opsRefSlopesCheck_, &QCheckBox::toggled, this, &BenchmarkTab::onChartOptionsChanged);

        opsChart_ = new ChartWidget(page);
        opsChart_->setTitle(QStringLiteral("Операции от размера массива n"));
        opsChart_->setXAxis(QStringLiteral("Размер массива n"), ChartAxisFormat::Integer);
        opsChart_->setYAxis(QStringLiteral("Операции"), ChartAxisFormat::Operations);
        opsChart_->setScaleMode(ChartScaleMode::LogLog);
        opsChart_->setShowReferenceSlopes(true);

        pLay->addWidget(bar);
        pLay->addWidget(opsChart_, 1);
        resultTabs_->addTab(page, QStringLiteral("Операции от n"));
    }

    // Sub-tab 2: Parallel Merge Sort Speedup
    {
        auto* page = new QWidget(resultTabs_);
        auto* pLay = new QVBoxLayout(page);
        pLay->setContentsMargins(6, 6, 6, 6);
        pLay->setSpacing(6);

        auto* bar = new QFrame(page);
        bar->setObjectName(QStringLiteral("benchChartBar"));
        auto* bLay = new QHBoxLayout(bar);
        bLay->setContentsMargins(8, 5, 8, 5);
        speedupSummaryLabel_ = new QLabel(
            QStringLiteral("Включите «Запустить Speedup (1 / 2 / 4 / 8 потоков)» и выполните бенчмарк."),
            bar);
        speedupSummaryLabel_->setObjectName(QStringLiteral("hint"));
        bLay->addWidget(speedupSummaryLabel_);

        speedupChart_ = new ChartWidget(page);
        speedupChart_->setTitle(QStringLiteral("Ускорение Parallel Merge Sort: S(p) = T(1) / T(p)"));
        speedupChart_->setXAxis(QStringLiteral("Количество потоков p"), ChartAxisFormat::Integer);
        speedupChart_->setYAxis(QStringLiteral("Ускорение S(p)"), ChartAxisFormat::Speedup);
        speedupChart_->setSecondaryYAxis(QStringLiteral("Эффективность E(p)"), ChartAxisFormat::Percent);
        speedupChart_->setExplicitXTicks({1.0, 2.0, 4.0, 8.0});
        speedupChart_->setScaleMode(ChartScaleMode::Linear);
        speedupChart_->setEmptyMessage(
            QStringLiteral("Эксперимент ускорения не запускался.\nОтметьте чекбокс «Запустить Speedup» и запустите бенчмарк."));

        pLay->addWidget(bar);
        pLay->addWidget(speedupChart_, 1);
        resultTabs_->addTab(page, QStringLiteral("Ускорение (Speedup)"));
    }

    // Sub-tab 3: Peak extra memory
    {
        auto* page = new QWidget(resultTabs_);
        auto* pLay = new QVBoxLayout(page);
        pLay->setContentsMargins(6, 6, 6, 6);
        pLay->setSpacing(6);

        auto* bar = new QFrame(page);
        bar->setObjectName(QStringLiteral("benchChartBar"));
        auto* bLay = new QHBoxLayout(bar);
        bLay->setContentsMargins(8, 4, 8, 4);
        bLay->setSpacing(8);
        bLay->addWidget(new QLabel(QStringLiteral("Шкала:"), bar));

        memLinearBtn_ = makeChipButton(QStringLiteral("Линейная"), bar);
        memLogBtn_ = makeChipButton(QStringLiteral("Log-Log"), bar);
        memLinearBtn_->setCheckable(true);
        memLogBtn_->setCheckable(true);
        memLinearBtn_->setChecked(true);
        memScaleGroup_ = new QButtonGroup(bar);
        memScaleGroup_->setExclusive(true);
        memScaleGroup_->addButton(memLinearBtn_, 0);
        memScaleGroup_->addButton(memLogBtn_, 1);

        bLay->addWidget(memLinearBtn_);
        bLay->addWidget(memLogBtn_);
        bLay->addSpacing(10);
        auto* memHint = new QLabel(
            QStringLiteral("In-place алгоритмы (Quick, Heap, Shell) используют 0 B буферной памяти."),
            bar);
        memHint->setObjectName(QStringLiteral("hint"));
        bLay->addWidget(memHint);
        bLay->addStretch(1);

        connect(memScaleGroup_, &QButtonGroup::idClicked, this, &BenchmarkTab::onChartOptionsChanged);

        memoryChart_ = new ChartWidget(page);
        memoryChart_->setTitle(QStringLiteral("Пиковая дополнительная память от размера n"));
        memoryChart_->setXAxis(QStringLiteral("Размер массива n"), ChartAxisFormat::Integer);
        memoryChart_->setYAxis(QStringLiteral("Пик памяти"), ChartAxisFormat::Bytes);
        memoryChart_->setScaleMode(ChartScaleMode::Linear);
        memoryChart_->setShowReferenceSlopes(false);

        pLay->addWidget(bar);
        pLay->addWidget(memoryChart_, 1);
        resultTabs_->addTab(page, QStringLiteral("Пиковая память"));
    }

    // Sub-tab 4: Tables (Summary + Big-O Complexity Fitter)
    {
        auto* page = new QWidget(resultTabs_);
        auto* pLay = new QVBoxLayout(page);
        pLay->setContentsMargins(6, 6, 6, 6);

        auto* splitter = new QSplitter(Qt::Vertical, page);

        auto* topWrap = new QWidget(splitter);
        auto* topWrapLay = new QVBoxLayout(topWrap);
        topWrapLay->setContentsMargins(0, 0, 0, 2);
        topWrapLay->setSpacing(4);
        auto* sumTitle = new QLabel(QStringLiteral("Сводная таблица результатов"), topWrap);
        sumTitle->setObjectName(QStringLiteral("sectionTitle"));
        topWrapLay->addWidget(sumTitle);

        summaryTable_ = new QTableWidget(0, 9, topWrap);
        summaryTable_->setHorizontalHeaderLabels({
            QStringLiteral("Алгоритм"),
            QStringLiteral("n"),
            QStringLiteral("Время (мс)"),
            QStringLiteral("Сравнения"),
            QStringLiteral("Обмены"),
            QStringLiteral("Обращения"),
            QStringLiteral("Пик памяти"),
            QStringLiteral("Устойчив"),
            QStringLiteral("Статус"),
        });
        summaryTable_->setAlternatingRowColors(true);
        summaryTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
        summaryTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        summaryTable_->setSortingEnabled(true);
        summaryTable_->verticalHeader()->setVisible(false);
        summaryTable_->verticalHeader()->setDefaultSectionSize(26);
        configureBalancedTableColumns(summaryTable_, {0, 58, 92, 96, 80, 96, 98, 84, 74});
        topWrapLay->addWidget(summaryTable_, 1);

        auto* botWrap = new QWidget(splitter);
        auto* botWrapLay = new QVBoxLayout(botWrap);
        botWrapLay->setContentsMargins(0, 4, 0, 0);
        botWrapLay->setSpacing(4);
        auto* fitTitle = new QLabel(
            QStringLiteral("Аппроксимация эмпирической сложности Big-O (МНК, R²)"), botWrap);
        fitTitle->setObjectName(QStringLiteral("sectionTitle"));
        botWrapLay->addWidget(fitTitle);

        complexityTable_ = new QTableWidget(0, 8, botWrap);
        complexityTable_->setHorizontalHeaderLabels({
            QStringLiteral("Алгоритм"),
            QStringLiteral("Модель (время)"),
            QStringLiteral("R² (время)"),
            QStringLiteral("R² O(n)"),
            QStringLiteral("R² O(n log n)"),
            QStringLiteral("R² O(n²)"),
            QStringLiteral("Модель (опер.)"),
            QStringLiteral("R² (опер.)"),
        });
        complexityTable_->setAlternatingRowColors(true);
        complexityTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
        complexityTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        complexityTable_->setSortingEnabled(true);
        complexityTable_->verticalHeader()->setVisible(false);
        complexityTable_->verticalHeader()->setDefaultSectionSize(26);
        configureBalancedTableColumns(complexityTable_, {0, 114, 92, 80, 104, 82, 112, 90});
        botWrapLay->addWidget(complexityTable_, 1);

        splitter->addWidget(topWrap);
        splitter->addWidget(botWrap);
        splitter->setStretchFactor(0, 3);
        splitter->setStretchFactor(1, 2);

        pLay->addWidget(splitter);
        resultTabs_->addTab(page, QStringLiteral("Таблицы и Big-O"));
    }

    lay->addWidget(resultTabs_, 1);
    return panel;
}

void BenchmarkTab::applyAlgorithmPreset(const std::vector<std::string>& ids) {
    const std::set<std::string> set(ids.begin(), ids.end());
    for (const AlgoCheckEntry& entry : algoChecks_) {
        entry.box->setChecked(set.contains(entry.id));
    }
    onValidateInputs();
}

bool BenchmarkTab::parseSizes(std::vector<std::size_t>& outSizes, QString* error) const {
    outSizes.clear();
    const QString text = sizesEdit_->text().trimmed();
    if (text.isEmpty()) {
        if (error) *error = QStringLiteral("Укажите хотя бы один размер n.");
        return false;
    }

    const QStringList parts =
        text.split(QRegularExpression(QStringLiteral("[,;\\s]+")), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        if (error) *error = QStringLiteral("Укажите хотя бы один размер n.");
        return false;
    }

    for (const QString& token : parts) {
        bool ok = false;
        const qulonglong val = token.toULongLong(&ok);
        if (!ok || val < 2 || val > 5000000) {
            if (error) {
                *error = QStringLiteral("Некорректный размер «%1» (допустимо 2 .. 5 000 000).")
                             .arg(token);
            }
            return false;
        }
        outSizes.push_back(static_cast<std::size_t>(val));
    }
    std::sort(outSizes.begin(), outSizes.end());
    outSizes.erase(std::unique(outSizes.begin(), outSizes.end()), outSizes.end());
    return true;
}

std::vector<std::string> BenchmarkTab::selectedAlgorithmIds() const {
    std::vector<std::string> ids;
    for (const AlgoCheckEntry& entry : algoChecks_) {
        if (entry.box->isChecked()) {
            ids.push_back(entry.id);
        }
    }
    return ids;
}

int BenchmarkTab::colorIndexForAlgorithm(const std::string& id) const {
    int idx = 0;
    for (sortlab::ISortAlgorithm* algo : sortlab::AlgorithmRegistry::all()) {
        if (algo->id() == id) return idx;
        ++idx;
    }
    return 0;
}

void BenchmarkTab::onValidateInputs() {
    std::vector<std::size_t> sizes;
    QString err;
    const bool sizesOk = parseSizes(sizes, &err);
    const bool algosOk = !selectedAlgorithmIds().empty();

    if (!sizesOk) {
        sizesErrorLabel_->setText(err);
        sizesErrorLabel_->show();
    } else if (!algosOk) {
        sizesErrorLabel_->setText(QStringLiteral("Выберите хотя бы один алгоритм."));
        sizesErrorLabel_->show();
    } else {
        sizesErrorLabel_->hide();
    }
    updateControlsState();
}

void BenchmarkTab::onRandomSeed() {
    std::random_device rd;
    seedSpin_->setValue(static_cast<int>(rd() % 1000000u));
}

void BenchmarkTab::updateControlsState() {
    std::vector<std::size_t> sizes;
    const bool valid = parseSizes(sizes, nullptr) && !selectedAlgorithmIds().empty();
    runBtn_->setEnabled(!running_ && valid);
    cancelBtn_->setEnabled(running_);
    const bool hasReport = lastReport_.has_value() && !lastReport_->rows.empty();
    exportCsvBtn_->setEnabled(!running_ && hasReport);
    exportHtmlBtn_->setEnabled(!running_ && hasReport);
    timeRefSlopesCheck_->setEnabled(timeLogBtn_->isChecked());
    opsRefSlopesCheck_->setEnabled(opsLogBtn_->isChecked());
}

void BenchmarkTab::onRunBenchmark() {
    if (running_) return;

    std::vector<std::size_t> sizes;
    QString err;
    if (!parseSizes(sizes, &err)) {
        sizesErrorLabel_->setText(err);
        sizesErrorLabel_->show();
        return;
    }
    const std::vector<std::string> algos = selectedAlgorithmIds();
    if (algos.empty()) {
        sizesErrorLabel_->setText(QStringLiteral("Выберите хотя бы один алгоритм."));
        sizesErrorLabel_->show();
        return;
    }

    sortlab::BenchmarkConfig cfg{};
    cfg.algorithmIds = algos;
    cfg.sizes = sizes;
    cfg.distribution = static_cast<sortlab::ArrayDistribution>(distCombo_->currentData().toInt());
    cfg.seed = static_cast<std::uint64_t>(seedSpin_->value());
    cfg.minValue = std::min(minSpin_->value(), maxSpin_->value());
    cfg.maxValue = std::max(minSpin_->value(), maxSpin_->value());
    cfg.sortConfig.seed = cfg.seed;
    cfg.sortConfig.threadCount = threadsCombo_->currentData().toInt();
    cfg.timeoutMs = timeoutSpin_->value();

    const bool runSpeedup = speedupCheck_->isChecked();
    const std::size_t speedupSize = sizes.back();
    const std::size_t totalSteps = algos.size() * sizes.size() + (runSpeedup ? 1u : 0u);

    cancelFlag_.store(false, std::memory_order_relaxed);
    running_ = true;
    runTimer_.restart();

    progressBar_->setProperty("finished", false);
    progressBar_->style()->unpolish(progressBar_);
    progressBar_->style()->polish(progressBar_);
    progressBar_->setRange(0, static_cast<int>(std::max<std::size_t>(1, totalSteps)));
    progressBar_->setValue(0);
    statusLabel_->setText(QStringLiteral("Подготовка и запуск бенчмарка (%1 алгоритмов, %2 размеров)…")
                              .arg(algos.size())
                              .arg(sizes.size()));
    updateControlsState();

    QPointer<BenchmarkTab> self(this);
    auto future = QtConcurrent::run([this, self, cfg, runSpeedup, speedupSize, totalSteps]() {
        sortlab::BenchmarkReport report = sortlab::BenchmarkEngine::run(
            cfg, cancelFlag_, [self, totalSteps](const sortlab::BenchmarkProgress& p) {
                const QString algoId = QString::fromStdString(p.currentAlgorithmId);
                const int done = static_cast<int>(p.completedSteps);
                const std::size_t curSize = p.currentSize;
                QMetaObject::invokeMethod(
                    self,
                    [self, algoId, done, totalSteps, curSize]() {
                        if (!self) return;
                        self->progressBar_->setValue(done);
                        self->statusLabel_->setText(
                            QStringLiteral("Сейчас: %1, n = %2 (%3 / %4)…")
                                .arg(algoId)
                                .arg(curSize)
                                .arg(done)
                                .arg(totalSteps));
                    },
                    Qt::QueuedConnection);
            });

        if (runSpeedup && !report.cancelled && !cancelFlag_.load(std::memory_order_relaxed)) {
            QMetaObject::invokeMethod(
                self,
                [self, speedupSize]() {
                    if (!self) return;
                    self->statusLabel_->setText(
                        QStringLiteral("Ускорение Parallel Merge Sort (1/2/4/8 потоков, n = %1)…")
                            .arg(speedupSize));
                },
                Qt::QueuedConnection);

            report.speedup = sortlab::BenchmarkEngine::runSpeedupExperiment(
                speedupSize, cfg.distribution, cfg.seed, cfg.timeoutMs, cancelFlag_, {1, 2, 4, 8},
                cfg.minValue, cfg.maxValue);
        }
        return report;
    });

    watcher_.setFuture(future);
}

void BenchmarkTab::onCancelBenchmark() {
    if (!running_) return;
    cancelFlag_.store(true, std::memory_order_relaxed);
    cancelBtn_->setEnabled(false);
    statusLabel_->setText(QStringLiteral("Отмена бенчмарка… ожидание завершения текущего шага."));
}

void BenchmarkTab::onBenchmarkFinished() {
    running_ = false;
    const double elapsedSec = static_cast<double>(runTimer_.elapsed()) / 1000.0;
    sortlab::BenchmarkReport report = watcher_.result();
    applyReport(std::move(report), elapsedSec);
}

void BenchmarkTab::applyReport(sortlab::BenchmarkReport report, double elapsedSeconds) {
    lastReport_ = std::move(report);

    progressBar_->setRange(0, 100);
    progressBar_->setValue(lastReport_->cancelled ? progressBar_->value() : 100);
    progressBar_->setProperty("finished", !lastReport_->cancelled);
    progressBar_->style()->unpolish(progressBar_);
    progressBar_->style()->polish(progressBar_);

    int okCount = 0;
    int timeoutCount = 0;
    for (const sortlab::BenchmarkRow& row : lastReport_->rows) {
        if (row.status == sortlab::BenchmarkStatus::Ok) ++okCount;
        if (row.status == sortlab::BenchmarkStatus::TimedOut) ++timeoutCount;
    }

    if (lastReport_->cancelled) {
        statusLabel_->setText(
            QStringLiteral("Отменено пользователем: сохранено %1 успешных замеров (%2 с).")
                .arg(okCount)
                .arg(elapsedSeconds, 0, 'f', 2));
    } else {
        QString msg = QStringLiteral("Готово: %1 замеров (%2 OK) за %3 с | %4")
                          .arg(lastReport_->rows.size())
                          .arg(okCount)
                          .arg(elapsedSeconds, 0, 'f', 2)
                          .arg(distributionLabelRu(lastReport_->config.distribution));
        if (timeoutCount > 0) {
            msg += QStringLiteral(" | Таймаутов: %1").arg(timeoutCount);
        }
        statusLabel_->setText(msg);
    }

    populateSummaryTable();
    populateComplexityTable();
    rebuildCharts();
    updateControlsState();
}

void BenchmarkTab::populateSummaryTable() {
    summaryTable_->setSortingEnabled(false);
    summaryTable_->setRowCount(0);
    if (!lastReport_.has_value()) {
        summaryTable_->setSortingEnabled(true);
        return;
    }

    const auto& rows = lastReport_->rows;
    summaryTable_->setRowCount(static_cast<int>(rows.size()));

    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
        const sortlab::BenchmarkRow& row = rows[static_cast<std::size_t>(r)];
        const bool isOk = (row.status == sortlab::BenchmarkStatus::Ok);
        const auto* algo = sortlab::AlgorithmRegistry::findById(row.algorithmId);
        const bool isBaseline = (algo != nullptr && algo->isBaseline());

        QString algoText = QString::fromStdString(row.algorithmName);
        if (isBaseline && !algoText.contains(QStringLiteral("Эталон"))) {
            algoText += QStringLiteral(" [Эталон]");
        }
        auto* algoItem = new QTableWidgetItem(algoText);
        if (isBaseline) {
            QFont f = algoItem->font();
            f.setBold(true);
            algoItem->setFont(f);
        }

        auto* nItem =
            new NumericTableItem(formatIntGrouped(row.size), static_cast<double>(row.size));
        nItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* timeItem = new NumericTableItem(
            isOk ? formatTimeMs(row.metrics.elapsedMicroseconds) : QStringLiteral("-"),
            isOk ? row.metrics.elapsedMicroseconds : 1e30);
        timeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* compItem = new NumericTableItem(
            formatIntGrouped(row.metrics.comparisons),
            static_cast<double>(row.metrics.comparisons));
        compItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* swapItem = new NumericTableItem(formatIntGrouped(row.metrics.swaps),
                                              static_cast<double>(row.metrics.swaps));
        swapItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* accItem = new NumericTableItem(formatIntGrouped(row.metrics.arrayAccesses),
                                             static_cast<double>(row.metrics.arrayAccesses));
        accItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* memItem = new NumericTableItem(formatBytesHuman(row.metrics.peakExtraBytes),
                                             static_cast<double>(row.metrics.peakExtraBytes));
        memItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        auto* stabItem = new QTableWidgetItem(
            isOk ? (row.metrics.isStable ? QStringLiteral("Да") : QStringLiteral("Нет"))
                 : QStringLiteral("-"));
        stabItem->setTextAlignment(Qt::AlignCenter);
        if (isOk) {
            stabItem->setForeground(row.metrics.isStable ? palette_.sorted : palette_.textMuted);
        }

        auto* statusItem = new QTableWidgetItem(statusLabelRu(row.status));
        statusItem->setTextAlignment(Qt::AlignCenter);
        QFont sf = statusItem->font();
        sf.setBold(true);
        statusItem->setFont(sf);
        switch (row.status) {
            case sortlab::BenchmarkStatus::Ok:
                statusItem->setForeground(palette_.sorted);
                break;
            case sortlab::BenchmarkStatus::TimedOut:
                statusItem->setForeground(palette_.compare);
                break;
            case sortlab::BenchmarkStatus::Cancelled:
                statusItem->setForeground(palette_.swap);
                break;
            case sortlab::BenchmarkStatus::SkippedAfterTimeout:
                statusItem->setForeground(palette_.textMuted);
                break;
        }

        summaryTable_->setItem(r, 0, algoItem);
        summaryTable_->setItem(r, 1, nItem);
        summaryTable_->setItem(r, 2, timeItem);
        summaryTable_->setItem(r, 3, compItem);
        summaryTable_->setItem(r, 4, swapItem);
        summaryTable_->setItem(r, 5, accItem);
        summaryTable_->setItem(r, 6, memItem);
        summaryTable_->setItem(r, 7, stabItem);
        summaryTable_->setItem(r, 8, statusItem);
    }

    summaryTable_->setSortingEnabled(true);
}

void BenchmarkTab::populateComplexityTable() {
    complexityTable_->setSortingEnabled(false);
    complexityTable_->setRowCount(0);
    if (!lastReport_.has_value()) {
        complexityTable_->setSortingEnabled(true);
        return;
    }

    const auto& fits = lastReport_->complexityFits;
    complexityTable_->setRowCount(static_cast<int>(fits.size()));

    for (int r = 0; r < static_cast<int>(fits.size()); ++r) {
        const sortlab::AlgorithmComplexitySummary& fit = fits[static_cast<std::size_t>(r)];

        auto* algoItem = new QTableWidgetItem(QString::fromStdString(fit.algorithmName));

        const bool tOk = fit.timeFit.valid;
        auto* bestTimeItem = new QTableWidgetItem(
            tOk ? QString::fromStdString(fit.timeFit.best().label) : QStringLiteral("-"));
        bestTimeItem->setTextAlignment(Qt::AlignCenter);
        if (tOk) {
            QFont bf = bestTimeItem->font();
            bf.setBold(true);
            bestTimeItem->setFont(bf);
            bestTimeItem->setForeground(palette_.accent);
        }

        auto makeR2 = [](bool valid, double val) {
            auto* item = new NumericTableItem(valid ? formatR2(val) : QStringLiteral("-"),
                                              valid ? val : -1e9);
            item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            return item;
        };

        const bool oOk = fit.opsFit.valid;
        auto* bestOpsItem = new QTableWidgetItem(
            oOk ? QString::fromStdString(fit.opsFit.best().label) : QStringLiteral("-"));
        bestOpsItem->setTextAlignment(Qt::AlignCenter);
        if (oOk) {
            QFont bf = bestOpsItem->font();
            bf.setBold(true);
            bestOpsItem->setFont(bf);
            bestOpsItem->setForeground(palette_.sorted);
        }

        complexityTable_->setItem(r, 0, algoItem);
        complexityTable_->setItem(r, 1, bestTimeItem);
        complexityTable_->setItem(r, 2, makeR2(tOk, fit.timeFit.best().rSquared));
        complexityTable_->setItem(r, 3, makeR2(tOk, fit.timeFit.linear.rSquared));
        complexityTable_->setItem(r, 4, makeR2(tOk, fit.timeFit.linearithmic.rSquared));
        complexityTable_->setItem(r, 5, makeR2(tOk, fit.timeFit.quadratic.rSquared));
        complexityTable_->setItem(r, 6, bestOpsItem);
        complexityTable_->setItem(r, 7, makeR2(oOk, fit.opsFit.best().rSquared));
    }

    complexityTable_->setSortingEnabled(true);
}

void BenchmarkTab::onChartOptionsChanged() {
    timeChart_->setScaleMode(timeLogBtn_->isChecked() ? ChartScaleMode::LogLog
                                                      : ChartScaleMode::Linear);
    timeChart_->setShowReferenceSlopes(timeRefSlopesCheck_->isChecked());

    opsChart_->setScaleMode(opsLogBtn_->isChecked() ? ChartScaleMode::LogLog
                                                    : ChartScaleMode::Linear);
    opsChart_->setShowReferenceSlopes(opsRefSlopesCheck_->isChecked());

    memoryChart_->setScaleMode(memLogBtn_->isChecked() ? ChartScaleMode::LogLog
                                                       : ChartScaleMode::Linear);

    updateControlsState();
    if (lastReport_.has_value()) {
        rebuildOpsChart();
    }
}

void BenchmarkTab::rebuildCharts() {
    rebuildTimeChart();
    rebuildOpsChart();
    rebuildSpeedupChart();
    rebuildMemoryChart();
}

void BenchmarkTab::rebuildTimeChart() {
    if (!lastReport_.has_value()) {
        timeChart_->clear();
        return;
    }

    std::unordered_map<std::string, std::string> fitLabels;
    for (const auto& f : lastReport_->complexityFits) {
        if (f.timeFit.valid) {
            fitLabels[f.algorithmId] =
                f.timeFit.best().label + " (R²=" + formatR2(f.timeFit.best().rSquared).toStdString() + ")";
        }
    }

    std::map<std::string, ChartSeries> byAlgo;
    std::vector<std::string> order;
    for (const sortlab::BenchmarkRow& row : lastReport_->rows) {
        if (row.status != sortlab::BenchmarkStatus::Ok) continue;
        auto it = byAlgo.find(row.algorithmId);
        if (it == byAlgo.end()) {
            order.push_back(row.algorithmId);
            const auto* algo = sortlab::AlgorithmRegistry::findById(row.algorithmId);
            ChartSeries s;
            s.id = QString::fromStdString(row.algorithmId);
            s.name = QString::fromStdString(row.algorithmName);
            s.color = ChartWidget::seriesColor(colorIndexForAlgorithm(row.algorithmId), palette_.mode);
            s.dashed = (algo != nullptr && algo->isBaseline());
            s.penWidth = s.dashed ? 2.4 : 2.2;
            it = byAlgo.emplace(row.algorithmId, std::move(s)).first;
        }
        ChartPoint pt;
        pt.x = static_cast<double>(row.size);
        pt.y = std::max(0.0001, row.metrics.elapsedMicroseconds / 1000.0);
        if (auto fitIt = fitLabels.find(row.algorithmId); fitIt != fitLabels.end()) {
            pt.note = QStringLiteral("Аппрокс.: %1").arg(QString::fromStdString(fitIt->second));
        }
        it->second.points.push_back(std::move(pt));
    }

    std::vector<ChartSeries> series;
    series.reserve(order.size());
    for (const std::string& id : order) {
        series.push_back(std::move(byAlgo[id]));
    }
    timeChart_->setSubtitle(
        QStringLiteral("Распределение: %1 | Seed: %2 | Шкала: %3")
            .arg(distributionLabelRu(lastReport_->config.distribution))
            .arg(lastReport_->config.seed)
            .arg(timeLogBtn_->isChecked() ? QStringLiteral("Log-Log") : QStringLiteral("Линейная")));
    timeChart_->setSeries(std::move(series));
}

void BenchmarkTab::rebuildOpsChart() {
    if (!lastReport_.has_value()) {
        opsChart_->clear();
        return;
    }

    const int metricKind = opsMetricCombo_->currentData().toInt();
    QString yTitle = QStringLiteral("Сравнения + обращения");
    if (metricKind == 1) yTitle = QStringLiteral("Сравнения");
    if (metricKind == 2) yTitle = QStringLiteral("Обращения к массиву");
    opsChart_->setYAxis(yTitle, ChartAxisFormat::Operations);
    opsChart_->setTitle(QStringLiteral("%1 от размера массива n").arg(yTitle));

    std::map<std::string, ChartSeries> byAlgo;
    std::vector<std::string> order;
    for (const sortlab::BenchmarkRow& row : lastReport_->rows) {
        if (row.status != sortlab::BenchmarkStatus::Ok) continue;
        std::uint64_t val = row.metrics.comparisons + row.metrics.arrayAccesses;
        if (metricKind == 1) val = row.metrics.comparisons;
        if (metricKind == 2) val = row.metrics.arrayAccesses;

        auto it = byAlgo.find(row.algorithmId);
        if (it == byAlgo.end()) {
            order.push_back(row.algorithmId);
            const auto* algo = sortlab::AlgorithmRegistry::findById(row.algorithmId);
            ChartSeries s;
            s.id = QString::fromStdString(row.algorithmId);
            s.name = QString::fromStdString(row.algorithmName);
            s.color = ChartWidget::seriesColor(colorIndexForAlgorithm(row.algorithmId), palette_.mode);
            s.dashed = (algo != nullptr && algo->isBaseline());
            it = byAlgo.emplace(row.algorithmId, std::move(s)).first;
        }
        ChartPoint pt;
        pt.x = static_cast<double>(row.size);
        pt.y = static_cast<double>(val);
        pt.note = QStringLiteral("Сравн.: %1 | Обмены: %2 | Обращ.: %3")
                      .arg(formatIntGrouped(row.metrics.comparisons),
                           formatIntGrouped(row.metrics.swaps),
                           formatIntGrouped(row.metrics.arrayAccesses));
        it->second.points.push_back(std::move(pt));
    }

    std::vector<ChartSeries> series;
    series.reserve(order.size());
    for (const std::string& id : order) {
        series.push_back(std::move(byAlgo[id]));
    }
    opsChart_->setSubtitle(
        QStringLiteral("Распределение: %1 | Seed: %2")
            .arg(distributionLabelRu(lastReport_->config.distribution))
            .arg(lastReport_->config.seed));
    opsChart_->setSeries(std::move(series));
}

void BenchmarkTab::rebuildSpeedupChart() {
    if (!lastReport_.has_value() || !lastReport_->speedup.has_value() ||
        lastReport_->speedup->points.empty()) {
        speedupChart_->clear();
        speedupSummaryLabel_->setText(
            QStringLiteral("Эксперимент ускорения не запускался. Отметьте чекбокс «Запустить Speedup»."));
        return;
    }

    const sortlab::SpeedupReport& sp = *lastReport_->speedup;
    ChartSeries ideal;
    ideal.id = QStringLiteral("ideal");
    ideal.name = QStringLiteral("Идеальное линейное ускорение S(p) = p");
    ideal.color = palette_.textMuted;
    ideal.dashed = true;
    ideal.isReference = true;
    ideal.penWidth = 1.6;

    ChartSeries actual;
    actual.id = QStringLiteral("speedup");
    actual.name = QStringLiteral("Реальное ускорение S(p) = T(1) / T(p)");
    actual.color = palette_.accent;
    actual.penWidth = 2.6;

    ChartSeries eff;
    eff.id = QStringLiteral("efficiency");
    eff.name = QStringLiteral("Эффективность E(p) = S(p) / p (%)");
    eff.color = palette_.sorted;
    eff.dashed = true;
    eff.secondaryY = true;
    eff.penWidth = 2.1;

    std::vector<double> xTicks;
    double t1Ms = 0.0;
    double bestS = 0.0;
    int bestP = 1;

    for (const sortlab::SpeedupPoint& pt : sp.points) {
        xTicks.push_back(static_cast<double>(pt.threads));
        ideal.points.push_back(ChartPoint{static_cast<double>(pt.threads),
                                          static_cast<double>(pt.threads), {}, {}});
        if (pt.status != sortlab::BenchmarkStatus::Ok) continue;

        if (pt.threads == 1) t1Ms = pt.elapsedMicroseconds / 1000.0;
        if (pt.speedup > bestS) {
            bestS = pt.speedup;
            bestP = pt.threads;
        }
        const double effPct = pt.efficiency * 100.0;
        const QString note = QStringLiteral("Время: %1 мс | E(p) = %2%")
                                 .arg(formatTimeMs(pt.elapsedMicroseconds))
                                 .arg(effPct, 0, 'f', 1);

        actual.points.push_back(ChartPoint{
            static_cast<double>(pt.threads),
            pt.speedup,
            note,
            QStringLiteral("%1× (%2%)").arg(pt.speedup, 0, 'f', 2).arg(effPct, 0, 'f', 0),
        });
        eff.points.push_back(ChartPoint{
            static_cast<double>(pt.threads),
            effPct,
            QStringLiteral("S(%1) = %2× | Время: %3 мс")
                .arg(pt.threads)
                .arg(pt.speedup, 0, 'f', 2)
                .arg(formatTimeMs(pt.elapsedMicroseconds)),
            {},
        });
    }

    speedupChart_->setExplicitXTicks(std::move(xTicks));
    speedupChart_->setSubtitle(
        QStringLiteral("n = %1 | Распределение: %2 | T(1) = %3 мс | Макс. S(%4) = %5×")
            .arg(formatIntGrouped(sp.size), distributionLabelRu(sp.distribution),
                 QString::number(t1Ms, 'f', 2))
            .arg(bestP)
            .arg(bestS, 0, 'f', 2));
    speedupSummaryLabel_->setText(
        QStringLiteral("Parallel Merge Sort (n = %1): базовое время T(1) = %2 мс, пиковое ускорение S(%3) = %4×.")
            .arg(formatIntGrouped(sp.size), QString::number(t1Ms, 'f', 2))
            .arg(bestP)
            .arg(bestS, 0, 'f', 2));

    std::vector<ChartSeries> series;
    series.push_back(std::move(ideal));
    series.push_back(std::move(actual));
    series.push_back(std::move(eff));
    speedupChart_->setSeries(std::move(series));
}

void BenchmarkTab::rebuildMemoryChart() {
    if (!lastReport_.has_value()) {
        memoryChart_->clear();
        return;
    }

    std::map<std::string, ChartSeries> byAlgo;
    std::vector<std::string> order;
    for (const sortlab::BenchmarkRow& row : lastReport_->rows) {
        if (row.status != sortlab::BenchmarkStatus::Ok) continue;
        auto it = byAlgo.find(row.algorithmId);
        if (it == byAlgo.end()) {
            order.push_back(row.algorithmId);
            const auto* algo = sortlab::AlgorithmRegistry::findById(row.algorithmId);
            ChartSeries s;
            s.id = QString::fromStdString(row.algorithmId);
            s.name = QString::fromStdString(row.algorithmName);
            s.color = ChartWidget::seriesColor(colorIndexForAlgorithm(row.algorithmId), palette_.mode);
            s.dashed = (algo != nullptr && algo->isBaseline());
            it = byAlgo.emplace(row.algorithmId, std::move(s)).first;
        }
        ChartPoint pt;
        pt.x = static_cast<double>(row.size);
        pt.y = static_cast<double>(row.metrics.peakExtraBytes);
        pt.note = QStringLiteral("Точно: %1 B").arg(formatIntGrouped(row.metrics.peakExtraBytes));
        it->second.points.push_back(std::move(pt));
    }

    std::vector<ChartSeries> series;
    series.reserve(order.size());
    for (const std::string& id : order) {
        series.push_back(std::move(byAlgo[id]));
    }
    memoryChart_->setSubtitle(
        QStringLiteral("Отслеживаемые динамические буферы (MemoryTracker) | Распределение: %1")
            .arg(distributionLabelRu(lastReport_->config.distribution)));
    memoryChart_->setSeries(std::move(series));
}

std::vector<sortlab::EmbeddedChart> BenchmarkTab::renderChartsForHtml() const {
    // ReportExporter::toHtml uses a dark Slate palette (#0f172a / #1e293b);
    // rendering offscreen charts with the Dark theme makes them blend seamlessly.
    const ThemePalette darkPal = Theme::paletteFor(ThemeMode::Dark);
    const QSize sz(960, 460);
    std::vector<sortlab::EmbeddedChart> out;

    if (timeChart_->hasData()) {
        out.push_back(sortlab::EmbeddedChart{
            "Время выполнения от размера массива n",
            encodePixmapToBase64Png(timeChart_->renderToPixmap(sz, 2.0, &darkPal)),
        });
    }
    if (opsChart_->hasData()) {
        out.push_back(sortlab::EmbeddedChart{
            "Операции от размера массива n",
            encodePixmapToBase64Png(opsChart_->renderToPixmap(sz, 2.0, &darkPal)),
        });
    }
    if (speedupChart_->hasData()) {
        out.push_back(sortlab::EmbeddedChart{
            "Ускорение Parallel Merge Sort S(p) и эффективность E(p)",
            encodePixmapToBase64Png(speedupChart_->renderToPixmap(sz, 2.0, &darkPal)),
        });
    }
    if (memoryChart_->hasData()) {
        out.push_back(sortlab::EmbeddedChart{
            "Пиковая дополнительная память от размера n",
            encodePixmapToBase64Png(memoryChart_->renderToPixmap(sz, 2.0, &darkPal)),
        });
    }
    return out;
}

void BenchmarkTab::onExportCsv() {
    if (!lastReport_.has_value()) return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить отчёт CSV"), QStringLiteral("sortlab_benchmark.csv"),
        QStringLiteral("CSV (*.csv);;Все файлы (*)"));
    if (path.isEmpty()) return;

    std::string err;
    const std::filesystem::path fsPath = std::filesystem::path(path.toStdU16String());
    if (!sortlab::ReportExporter::writeCsv(fsPath, *lastReport_, &err)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка экспорта CSV"),
                             QString::fromStdString(err));
        return;
    }
    statusLabel_->setText(QStringLiteral("CSV-отчёт сохранён: %1").arg(QDir::toNativeSeparators(path)));
}

void BenchmarkTab::onExportHtml() {
    if (!lastReport_.has_value()) return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Сохранить HTML-отчёт"), QStringLiteral("sortlab_benchmark.html"),
        QStringLiteral("HTML (*.html);;Все файлы (*)"));
    if (path.isEmpty()) return;

    const std::vector<sortlab::EmbeddedChart> charts = renderChartsForHtml();
    std::string err;
    const std::filesystem::path fsPath = std::filesystem::path(path.toStdU16String());
    if (!sortlab::ReportExporter::writeHtml(fsPath, *lastReport_, charts, &err)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка экспорта HTML"),
                             QString::fromStdString(err));
        return;
    }
    statusLabel_->setText(QStringLiteral("HTML-отчёт (%1 встроенных PNG-графиков) сохранён: %2")
                              .arg(charts.size())
                              .arg(QDir::toNativeSeparators(path)));
}

bool BenchmarkTab::selfCheck(QString* error) {
    auto fail = [error](const QString& msg) {
        if (error) *error = msg;
        return false;
    };

    // Short deterministic benchmark on small n + speedup
    sortlab::BenchmarkConfig cfg{};
    cfg.algorithmIds = {"merge", "quick", "std_sort"};
    cfg.sizes = {100, 200};
    cfg.distribution = sortlab::ArrayDistribution::Random;
    cfg.seed = 42;
    cfg.minValue = -500;
    cfg.maxValue = 500;
    cfg.sortConfig.seed = 42;
    cfg.sortConfig.threadCount = 2;
    cfg.timeoutMs = 3000;

    sortlab::CancelFlag cancel{false};
    sortlab::BenchmarkReport report = sortlab::BenchmarkEngine::run(cfg, cancel);
    if (report.rows.size() != 6u) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: expected 6 rows, got %1")
                        .arg(report.rows.size()));
    }
    for (const auto& row : report.rows) {
        if (row.status != sortlab::BenchmarkStatus::Ok || !row.metrics.isSorted) {
            return fail(QStringLiteral("BenchmarkTab selfCheck: failed row for %1")
                            .arg(QString::fromStdString(row.algorithmId)));
        }
    }
    if (report.complexityFits.size() != 3u) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: expected 3 complexity fits"));
    }

    report.speedup = sortlab::BenchmarkEngine::runSpeedupExperiment(
        200, cfg.distribution, cfg.seed, cfg.timeoutMs, cancel, {1, 2, 4}, cfg.minValue,
        cfg.maxValue);
    if (!report.speedup.has_value() || report.speedup->points.size() != 3u) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: speedup experiment returned empty points"));
    }

    applyReport(std::move(report), 0.01);

    if (summaryTable_->rowCount() != 6 || complexityTable_->rowCount() != 3) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: tables not populated"));
    }

    // Verify offscreen rendering of all 4 charts into non-empty QPixmap
    const QSize testSize(640, 360);
    const std::array<std::pair<const char*, ChartWidget*>, 4> charts = {{
        {"timeChart", timeChart_},
        {"opsChart", opsChart_},
        {"speedupChart", speedupChart_},
        {"memoryChart", memoryChart_},
    }};
    for (const auto& [name, chart] : charts) {
        const QPixmap pix = chart->renderToPixmap(testSize, 2.0);
        if (pix.isNull() || pix.width() < 640 || pix.height() < 360) {
            return fail(QStringLiteral("BenchmarkTab selfCheck: %1 offscreen render failed")
                            .arg(QString::fromLatin1(name)));
        }
    }

    // Verify HTML report generation with embedded base64 PNG charts + temp file write & cleanup
    const std::vector<sortlab::EmbeddedChart> embedded = renderChartsForHtml();
    if (embedded.size() != 4u) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: expected 4 embedded charts, got %1")
                        .arg(embedded.size()));
    }
    for (const auto& ch : embedded) {
        if (ch.pngBase64.size() < 100u) {
            return fail(QStringLiteral("BenchmarkTab selfCheck: embedded PNG payload too small"));
        }
    }

    const std::string html = sortlab::ReportExporter::toHtml(*lastReport_, embedded);
    if (html.find("data:image/png;base64,") == std::string::npos) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: HTML missing base64 PNG charts"));
    }

    const std::filesystem::path tmpPath =
        std::filesystem::temp_directory_path() / "sortlab_smoke_report.html";
    std::string writeErr;
    const bool written = sortlab::ReportExporter::writeHtml(tmpPath, *lastReport_, embedded, &writeErr);
    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);
    if (!written) {
        return fail(QStringLiteral("BenchmarkTab selfCheck: writeHtml failed: %1")
                        .arg(QString::fromStdString(writeErr)));
    }
    return true;
}

void BenchmarkTab::showPreview(const BenchmarkPreviewOptions& opts) {
    std::vector<std::string> algos = {"bubble", "insertion", "merge", "quick", "tim", "std_sort"};
    if (opts.preset == QStringLiteral("inplace")) {
        algos = {"quick", "intro", "std_sort"};
    } else if (opts.preset == QStringLiteral("all")) {
        algos.clear();
        for (const auto& e : algoChecks_) algos.push_back(e.id);
    }
    applyAlgorithmPreset(algos);

    const QString szText =
        opts.sizesText.isEmpty() ? QStringLiteral("500, 1000, 2000, 4000") : opts.sizesText;
    sizesEdit_->setText(szText);
    std::vector<std::size_t> sizes;
    if (!parseSizes(sizes, nullptr)) {
        sizes = {500, 1000, 2000, 4000};
    }
    speedupCheck_->setChecked(true);

    sortlab::BenchmarkConfig cfg{};
    cfg.algorithmIds = algos;
    cfg.sizes = sizes;
    cfg.distribution = sortlab::ArrayDistribution::Random;
    cfg.seed = 42;
    cfg.minValue = -10000;
    cfg.maxValue = 10000;
    cfg.sortConfig.seed = 42;
    cfg.sortConfig.threadCount = 4;
    cfg.timeoutMs = 3000;

    sortlab::CancelFlag cancel{false};
    QElapsedTimer t;
    t.start();
    sortlab::BenchmarkReport report = sortlab::BenchmarkEngine::run(cfg, cancel);
    report.speedup = sortlab::BenchmarkEngine::runSpeedupExperiment(
        20000, cfg.distribution, cfg.seed, cfg.timeoutMs, cancel, {1, 2, 4, 8}, cfg.minValue,
        cfg.maxValue);
    const double sec = static_cast<double>(t.elapsed()) / 1000.0;

    timeLogBtn_->setChecked(opts.logScale);
    timeLinearBtn_->setChecked(!opts.logScale);
    timeRefSlopesCheck_->setChecked(opts.refSlopes);

    opsLogBtn_->setChecked(opts.logScale);
    opsLinearBtn_->setChecked(!opts.logScale);
    opsRefSlopesCheck_->setChecked(opts.refSlopes);

    onChartOptionsChanged();
    applyReport(std::move(report), sec);

    if (opts.sortColumn >= 0 && opts.sortColumn < summaryTable_->columnCount()) {
        summaryTable_->sortItems(opts.sortColumn, Qt::DescendingOrder);
    }
    if (opts.preset == QStringLiteral("inplace") || opts.preset == QStringLiteral("all")) {
        // Scroll the algorithm checklist to the bottom so PMerge & STL baselines are visible.
        for (auto* sa : findChildren<QScrollArea*>()) {
            if (sa->parentWidget() != nullptr &&
                sa->parentWidget()->objectName() == QStringLiteral("algoScrollBox")) {
                if (!algoChecks_.empty()) {
                    sa->ensureWidgetVisible(algoChecks_.back().box);
                }
            }
        }
    }

    const int tabIdx = std::clamp(opts.subTab, 0, resultTabs_->count() - 1);
    resultTabs_->setCurrentIndex(tabIdx);
}
