#include "VisualizationTab.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <filesystem>

#include <QAbstractItemView>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

#include "VisualCanvas.h"
#include "core/ArrayGenerator.h"
#include "core/algorithms/AlgorithmRegistry.h"
#include "renderers/BarRenderer.h"
#include "renderers/ScatterSpectrumRenderer.h"
#include "renderers/SpriteRenderer.h"

using namespace sortlab;

namespace {

constexpr int kMaxElements = 300;
constexpr int kMinElements = 5;
constexpr int kSpriteSoftLimit = 25;
constexpr int kEventsPerStepWindow = 24;  // how far back we look for the last Compare/Swap

QString qs(std::string_view sv) {
    return QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size()));
}

bool isMajor(const SortEvent& e) {
    return e.type == SortEventType::Compare || e.type == SortEventType::Swap ||
           e.type == SortEventType::Write;
}

QString distributionName(ArrayDistribution d) {
    switch (d) {
        case ArrayDistribution::Random: return QStringLiteral("Случайный");
        case ArrayDistribution::Sorted: return QStringLiteral("Отсортированный");
        case ArrayDistribution::Reversed: return QStringLiteral("Обратный");
        case ArrayDistribution::NearlySorted: return QStringLiteral("Почти отсортированный");
        case ArrayDistribution::ManyDuplicates: return QStringLiteral("Много дубликатов");
        case ArrayDistribution::OrganPipe: return QStringLiteral("«Органная труба»");
        case ArrayDistribution::AntiQuickSort: return QStringLiteral("Антиквиксорт (Musser)");
    }
    return {};
}

QString formatBytes(std::size_t bytes) {
    if (bytes < 1024) return QStringLiteral("%1 Б").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 КиБ").arg(static_cast<double>(bytes) / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 МиБ").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 2);
}

QFrame* makeMetricCard(const QString& title, QLabel** valueOut, QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("metricCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(12, 8, 12, 8);
    lay->setSpacing(0);
    auto* t = new QLabel(title, card);
    t->setObjectName(QStringLiteral("metricTitle"));
    auto* v = new QLabel(QStringLiteral("0"), card);
    v->setObjectName(QStringLiteral("metricValue"));
    lay->addWidget(t);
    lay->addWidget(v);
    *valueOut = v;
    return card;
}

}  // namespace

VisualizationTab::VisualizationTab(QWidget* parent)
    : QWidget(parent),
      barRenderer_(std::make_unique<BarRenderer>()),
      spriteRenderer_(std::make_unique<SpriteRenderer>()),
      scatterRenderer_(std::make_unique<ScatterSpectrumRenderer>()) {
    buildUi();

    connect(&timer_, &QTimer::timeout, this, &VisualizationTab::onTick);
    canvas_->setLog(&log_);

    onRendererChanged();
    onGenerate();
    updateLegend();
}

VisualizationTab::~VisualizationTab() = default;

// ---------------------------------------------------------------------------------------------
// UI construction
// ---------------------------------------------------------------------------------------------

void VisualizationTab::buildUi() {
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);

    splitter_ = new QSplitter(Qt::Horizontal, this);
    splitter_->setChildrenCollapsible(true);

    auto* scroll = new QScrollArea(splitter_);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumWidth(290);
    scroll->setWidget(buildParamsPanel());

    splitter_->addWidget(scroll);
    splitter_->addWidget(buildCenterPanel());
    splitter_->addWidget(buildXrayPanel());
    splitter_->setCollapsible(0, false);
    splitter_->setCollapsible(1, false);
    splitter_->setCollapsible(2, true);
    splitter_->setStretchFactor(0, 0);
    splitter_->setStretchFactor(1, 1);
    splitter_->setStretchFactor(2, 0);
    splitter_->setSizes({320, 740, xrayWidth_});
    root->addWidget(splitter_);

    connect(splitter_, &QSplitter::splitterMoved, this, [this] {
        const bool open = splitter_->sizes().value(2) > 0;
        if (open) xrayWidth_ = splitter_->sizes().value(2);
        QSignalBlocker b(xrayToggle_);
        xrayToggle_->setChecked(open);
    });
}

QWidget* VisualizationTab::buildParamsPanel() {
    auto* panel = new QWidget;
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(0, 0, 6, 0);
    lay->setSpacing(10);

    // --- Algorithm ---
    auto* algoBox = new QGroupBox(QStringLiteral("Алгоритм"), panel);
    algoForm_ = new QFormLayout(algoBox);
    algoCombo_ = new QComboBox(algoBox);
    const auto algos = AlgorithmRegistry::investigated();
    for (std::size_t i = 0; i < algos.size(); ++i) {
        algoCombo_->addItem(qs(algos[i]->name()), static_cast<int>(i));
    }
    pivotCombo_ = new QComboBox(algoBox);
    pivotCombo_->addItem(QStringLiteral("Первый элемент"), static_cast<int>(PivotStrategy::First));
    pivotCombo_->addItem(QStringLiteral("Последний элемент"), static_cast<int>(PivotStrategy::Last));
    pivotCombo_->addItem(QStringLiteral("Случайный"), static_cast<int>(PivotStrategy::Random));
    pivotCombo_->addItem(QStringLiteral("Медиана из трёх"), static_cast<int>(PivotStrategy::MedianOfThree));
    pivotCombo_->setCurrentIndex(3);
    gapCombo_ = new QComboBox(algoBox);
    gapCombo_->addItem(QStringLiteral("Шелл (n/2, n/4, …)"), static_cast<int>(GapSequence::Shell));
    gapCombo_->addItem(QStringLiteral("Кнут (3h+1)"), static_cast<int>(GapSequence::Knuth));
    gapCombo_->addItem(QStringLiteral("Циура"), static_cast<int>(GapSequence::Ciura));
    gapCombo_->setCurrentIndex(2);
    algoInfo_ = new QLabel(algoBox);
    algoInfo_->setObjectName(QStringLiteral("hint"));
    algoInfo_->setWordWrap(true);
    algoForm_->addRow(QStringLiteral("Алгоритм"), algoCombo_);
    algoForm_->addRow(QStringLiteral("Опорный элемент"), pivotCombo_);
    algoForm_->addRow(QStringLiteral("Шаги (gap)"), gapCombo_);
    algoForm_->addRow(algoInfo_);
    lay->addWidget(algoBox);

    // --- Data ---
    auto* dataBox = new QGroupBox(QStringLiteral("Данные"), panel);
    auto* dataLay = new QVBoxLayout(dataBox);
    auto* dataForm = new QFormLayout;
    distCombo_ = new QComboBox(dataBox);
    for (ArrayDistribution d : kAllDistributions) {
        distCombo_->addItem(distributionName(d), static_cast<int>(d));
    }
    sizeSpin_ = new QSpinBox(dataBox);
    sizeSpin_->setRange(kMinElements, kMaxElements);
    sizeSpin_->setValue(20);
    minSpin_ = new QSpinBox(dataBox);
    minSpin_->setRange(-100000, 100000);
    minSpin_->setValue(-25);
    maxSpin_ = new QSpinBox(dataBox);
    maxSpin_->setRange(-100000, 100000);
    maxSpin_->setValue(75);
    seedSpin_ = new QSpinBox(dataBox);
    seedSpin_->setRange(0, 2147483647);
    seedSpin_->setValue(42);
    dataForm->addRow(QStringLiteral("Распределение"), distCombo_);
    dataForm->addRow(QStringLiteral("Размер n"), sizeSpin_);
    dataForm->addRow(QStringLiteral("Минимум"), minSpin_);
    dataForm->addRow(QStringLiteral("Максимум"), maxSpin_);
    dataForm->addRow(QStringLiteral("Seed"), seedSpin_);
    dataLay->addLayout(dataForm);
    auto* genBtn = new QPushButton(QStringLiteral("Сгенерировать"), dataBox);
    genBtn->setProperty("accent", true);
    auto* manualBtn = new QPushButton(QStringLiteral("Ручной ввод…"), dataBox);
    auto* loadBtn = new QPushButton(QStringLiteral("Загрузить TXT/CSV…"), dataBox);
    dataLay->addWidget(genBtn);
    dataLay->addWidget(manualBtn);
    dataLay->addWidget(loadBtn);
    lay->addWidget(dataBox);

    // --- View ---
    auto* viewBox = new QGroupBox(QStringLiteral("Отображение"), panel);
    viewForm_ = new QFormLayout(viewBox);
    rendererCombo_ = new QComboBox(viewBox);
    rendererCombo_->addItem(barRenderer_->displayName());
    rendererCombo_->addItem(spriteRenderer_->displayName());
    rendererCombo_->addItem(scatterRenderer_->displayName());
    spriteCombo_ = new QComboBox(viewBox);
    for (int i = 0; i < SpriteRenderer::SpriteCount; ++i) {
        spriteCombo_->addItem(SpriteRenderer::spriteName(i));
    }
    stabilityCheck_ = new QCheckBox(QStringLiteral("Показать устойчивость"), viewBox);
    stabilityCheck_->setToolTip(QStringLiteral("Цветная метка и номер originalIndex под каждым столбцом"));
    viewForm_->addRow(QStringLiteral("Вид"), rendererCombo_);
    viewForm_->addRow(QStringLiteral("Спрайт"), spriteCombo_);
    viewForm_->addRow(stabilityCheck_);
    lay->addWidget(viewBox);
    lay->addStretch(1);

    for (QComboBox* c : panel->findChildren<QComboBox*>()) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(10);
    }
    for (QFormLayout* f : {algoForm_, dataForm, viewForm_}) {
        f->setRowWrapPolicy(QFormLayout::WrapLongRows);
    }

    connect(genBtn, &QPushButton::clicked, this, &VisualizationTab::onGenerate);
    connect(manualBtn, &QPushButton::clicked, this, &VisualizationTab::onManualInput);
    connect(loadBtn, &QPushButton::clicked, this, &VisualizationTab::onLoadFile);
    connect(algoCombo_, &QComboBox::currentIndexChanged, this, &VisualizationTab::onAlgorithmChanged);
    connect(pivotCombo_, &QComboBox::currentIndexChanged, this, [this] { rebuildRecording(); });
    connect(gapCombo_, &QComboBox::currentIndexChanged, this, [this] { rebuildRecording(); });
    connect(rendererCombo_, &QComboBox::currentIndexChanged, this, &VisualizationTab::onRendererChanged);
    connect(spriteCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        spriteRenderer_->setSprite(index);
        canvas_->update();
    });
    connect(stabilityCheck_, &QCheckBox::toggled, this, [this](bool on) {
        canvas_->setShowStability(on);
    });
    return panel;
}

QWidget* VisualizationTab::buildCenterPanel() {
    auto* panel = new QWidget;
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    // Soft-limit banner (sprites with n > 25).
    banner_ = new QFrame(panel);
    banner_->setObjectName(QStringLiteral("banner"));
    auto* bannerLay = new QHBoxLayout(banner_);
    bannerLay->setContentsMargins(12, 6, 8, 6);
    bannerLabel_ = new QLabel(banner_);
    bannerLabel_->setWordWrap(true);
    auto* toBars = new QPushButton(QStringLiteral("Переключить на столбцы"), banner_);
    auto* hideBtn = new QPushButton(QStringLiteral("Скрыть"), banner_);
    bannerLay->addWidget(bannerLabel_, 1);
    bannerLay->addWidget(toBars);
    bannerLay->addWidget(hideBtn);
    banner_->hide();
    lay->addWidget(banner_);
    connect(toBars, &QPushButton::clicked, this, [this] { rendererCombo_->setCurrentIndex(0); });
    connect(hideBtn, &QPushButton::clicked, this, [this] {
        bannerDismissed_ = true;
        updateBanner();
    });

    canvas_ = new VisualCanvas(panel);
    lay->addWidget(canvas_, 1);

    // Time machine player.
    auto* player = new QFrame(panel);
    player->setObjectName(QStringLiteral("playerBar"));
    auto* playerLay = new QVBoxLayout(player);
    playerLay->setContentsMargins(10, 8, 10, 8);
    playerLay->setSpacing(6);

    auto* row1 = new QHBoxLayout;
    playBtn_ = new QPushButton(QStringLiteral("Старт"), player);
    playBtn_->setProperty("accent", true);
    playBtn_->setMinimumWidth(84);
    backBtn_ = new QPushButton(QStringLiteral("◀ Шаг назад"), player);
    forwardBtn_ = new QPushButton(QStringLiteral("Шаг вперёд ▶"), player);
    resetBtn_ = new QPushButton(QStringLiteral("Сброс"), player);
    xrayToggle_ = new QToolButton(player);
    xrayToggle_->setText(QStringLiteral("Рентген"));
    xrayToggle_->setCheckable(true);
    xrayToggle_->setChecked(true);
    xrayToggle_->setToolTip(QStringLiteral("Показать / скрыть панель «Рентген»"));
    row1->addWidget(playBtn_);
    row1->addWidget(backBtn_);
    row1->addWidget(forwardBtn_);
    row1->addWidget(resetBtn_);
    row1->addStretch(1);
    row1->addWidget(xrayToggle_);
    playerLay->addLayout(row1);

    auto* row2 = new QHBoxLayout;
    timeline_ = new QSlider(Qt::Horizontal, player);
    timeline_->setRange(0, 0);
    stepLabel_ = new QLabel(QStringLiteral("0 / 0"), player);
    stepLabel_->setMinimumWidth(96);
    stepLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row2->addWidget(new QLabel(QStringLiteral("Машина времени"), player));
    row2->addWidget(timeline_, 1);
    row2->addWidget(stepLabel_);
    playerLay->addLayout(row2);

    auto* row3 = new QHBoxLayout;
    speedSlider_ = new QSlider(Qt::Horizontal, player);
    speedSlider_->setRange(0, 100);
    speedSlider_->setValue(50);
    speedSlider_->setMaximumWidth(260);
    speedLabel_ = new QLabel(player);
    speedLabel_->setMinimumWidth(110);
    row3->addWidget(new QLabel(QStringLiteral("Скорость"), player));
    row3->addWidget(speedSlider_);
    row3->addWidget(speedLabel_);
    row3->addStretch(1);
    playerLay->addLayout(row3);
    lay->addWidget(player);

    // Live counters.
    auto* metrics = new QHBoxLayout;
    metrics->setSpacing(8);
    metrics->addWidget(makeMetricCard(QStringLiteral("Сравнения"), &compareValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Перестановки"), &swapValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Обращения к массиву"), &accessValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Пик. доп. память"), &memoryValue_, panel));
    lay->addLayout(metrics);
    accessValue_->setToolTip(QStringLiteral("Оценка по записанным событиям: 2·сравнения + 4·обмены + записи"));

    connect(playBtn_, &QPushButton::clicked, this, &VisualizationTab::onPlayPause);
    connect(forwardBtn_, &QPushButton::clicked, this, &VisualizationTab::onStepForward);
    connect(backBtn_, &QPushButton::clicked, this, &VisualizationTab::onStepBackward);
    connect(resetBtn_, &QPushButton::clicked, this, &VisualizationTab::onReset);
    connect(timeline_, &QSlider::valueChanged, this, &VisualizationTab::onTimelineMoved);
    connect(speedSlider_, &QSlider::valueChanged, this, &VisualizationTab::onSpeedChanged);
    connect(xrayToggle_, &QToolButton::toggled, this, &VisualizationTab::onToggleXray);
    onSpeedChanged();
    return panel;
}

QWidget* VisualizationTab::buildXrayPanel() {
    auto* panel = new QFrame;
    panel->setObjectName(QStringLiteral("xrayPanel"));
    panel->setMinimumWidth(240);
    xrayPanel_ = panel;
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    xrayTitle_ = new QLabel(QStringLiteral("Рентген"), panel);
    xrayTitle_->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 14px;"));
    lay->addWidget(xrayTitle_);

    auto* modeRow = new QHBoxLayout;
    pseudoBtn_ = new QPushButton(QStringLiteral("Псевдокод"), panel);
    cppBtn_ = new QPushButton(QStringLiteral("Код C++"), panel);
    for (QPushButton* b : {pseudoBtn_, cppBtn_}) {
        b->setCheckable(true);
        modeRow->addWidget(b);
    }
    pseudoBtn_->setChecked(true);
    codeGroup_ = new QButtonGroup(panel);
    codeGroup_->setExclusive(true);
    codeGroup_->addButton(pseudoBtn_, 0);
    codeGroup_->addButton(cppBtn_, 1);
    lay->addLayout(modeRow);

    codeView_ = new QPlainTextEdit(panel);
    codeView_->setObjectName(QStringLiteral("codeView"));
    codeView_->setReadOnly(true);
    codeView_->setLineWrapMode(QPlainTextEdit::NoWrap);
    lay->addWidget(codeView_, 1);

    auto* legendTitle = new QLabel(QStringLiteral("Легенда цветов"), panel);
    legendTitle->setStyleSheet(QStringLiteral("font-weight: 600;"));
    legendLabel_ = new QLabel(panel);
    legendLabel_->setTextFormat(Qt::RichText);
    lay->addWidget(legendTitle);
    lay->addWidget(legendLabel_);

    connect(codeGroup_, &QButtonGroup::idClicked, this, [this](int) { onCodeModeChanged(); });
    return panel;
}

// ---------------------------------------------------------------------------------------------
// Theme
// ---------------------------------------------------------------------------------------------

void VisualizationTab::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    canvas_->setThemePalette(palette);
    updateLegend();
    highlightCodeLine();
}

void VisualizationTab::updateLegend() {
    struct Row {
        QColor color;
        QString text;
    };
    const Row rows[] = {
        {palette_.compare, QStringLiteral("Сравнение")},
        {palette_.swap, QStringLiteral("Обмен / запись")},
        {palette_.pivot, QStringLiteral("Опорный элемент (pivot)")},
        {palette_.inRange, QStringLiteral("Активный подмассив")},
        {palette_.sorted, QStringLiteral("Зафиксирован на месте")},
        {palette_.normal, QStringLiteral("Не обработан")},
    };
    QString html;
    for (const Row& r : rows) {
        html += QStringLiteral("<span style='color:%1; font-size:15px;'>■</span>&nbsp;%2<br>")
                    .arg(r.color.name(), r.text);
    }
    legendLabel_->setText(html);
}

// ---------------------------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------------------------

void VisualizationTab::setItemsFromValues(const std::vector<int>& values) {
    initial_ = ArrayGenerator::toItems(values);
    const auto [mn, mx] = std::minmax_element(values.begin(), values.end());
    minValue_ = values.empty() ? 0 : *mn;
    maxValue_ = values.empty() ? 0 : *mx;
    canvas_->setValueRange(minValue_, maxValue_);

    QSignalBlocker b(sizeSpin_);
    sizeSpin_->setValue(std::clamp(static_cast<int>(values.size()), kMinElements, kMaxElements));
    rebuildRecording();
}

void VisualizationTab::onGenerate() {
    if (minSpin_->value() > maxSpin_->value()) {
        const int lo = maxSpin_->value();
        maxSpin_->setValue(minSpin_->value());
        minSpin_->setValue(lo);
    }
    GeneratorConfig cfg;
    cfg.size = static_cast<std::size_t>(sizeSpin_->value());
    cfg.minValue = minSpin_->value();
    cfg.maxValue = maxSpin_->value();
    cfg.distribution = static_cast<ArrayDistribution>(distCombo_->currentData().toInt());
    cfg.seed = static_cast<std::uint64_t>(seedSpin_->value());
    try {
        setItemsFromValues(ArrayGenerator::generateValues(cfg));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Генерация"), QString::fromUtf8(e.what()));
    }
}

void VisualizationTab::onManualInput() {
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Ручной ввод массива"));
    dlg.resize(460, 320);
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(QStringLiteral("Целые числа через пробел, запятую, «;» или перевод строки "
                                           "(от 1 до %1 элементов, допустимы отрицательные).")
                                .arg(kMaxElements),
                            &dlg);
    hint->setWordWrap(true);
    hint->setObjectName(QStringLiteral("hint"));
    auto* edit = new QPlainTextEdit(&dlg);
    QStringList current;
    for (const SortItem& it : initial_) current << QString::number(it.value);
    edit->setPlainText(current.join(QStringLiteral(", ")));
    auto* error = new QLabel(&dlg);
    error->setStyleSheet(QStringLiteral("color: %1;").arg(palette_.swap.name()));
    error->setWordWrap(true);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Применить"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    lay->addWidget(hint);
    lay->addWidget(edit, 1);
    lay->addWidget(error);
    lay->addWidget(box);

    std::vector<int> result;
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(box, &QDialogButtonBox::accepted, &dlg, [&] {
        const ParseResult r = ArrayGenerator::parse(edit->toPlainText().toStdString(), kMaxElements);
        if (!r.ok()) {
            error->setText(QString::fromStdString(r.error));
            return;
        }
        result = r.values;
        dlg.accept();
    });
    if (dlg.exec() == QDialog::Accepted && !result.empty()) setItemsFromValues(result);
}

void VisualizationTab::onLoadFile() {
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить массив"), QString(),
                                                      QStringLiteral("Текст и CSV (*.txt *.csv);;Все файлы (*)"));
    if (path.isEmpty()) return;
    const ParseResult r = ArrayGenerator::loadFromFile(std::filesystem::path(path.toStdWString()), kMaxElements);
    if (!r.ok()) {
        QMessageBox::warning(this, QStringLiteral("Загрузка файла"), QString::fromStdString(r.error));
        return;
    }
    setItemsFromValues(r.values);
}

// ---------------------------------------------------------------------------------------------
// Recording
// ---------------------------------------------------------------------------------------------

ISortAlgorithm* VisualizationTab::currentAlgorithm() const {
    const auto algos = AlgorithmRegistry::investigated();
    const auto idx = static_cast<std::size_t>(std::max(0, algoCombo_->currentData().toInt()));
    return idx < algos.size() ? algos[idx] : nullptr;
}

ISortRenderer* VisualizationTab::currentRenderer() const {
    switch (rendererCombo_->currentIndex()) {
        case 1: return spriteRenderer_.get();
        case 2: return scatterRenderer_.get();
        default: return barRenderer_.get();
    }
}

void VisualizationTab::updateContextRows() {
    const ISortAlgorithm* algo = currentAlgorithm();
    const std::string_view id = algo != nullptr ? algo->id() : std::string_view{};
    algoForm_->setRowVisible(pivotCombo_, id == "quick");
    algoForm_->setRowVisible(gapCombo_, id == "shell");
    if (algo == nullptr) return;
    const ComplexityInfo c = algo->theoreticalComplexity();
    algoInfo_->setText(QStringLiteral("Лучший: %1 · средний: %2 · худший: %3\nПамять: %4 · %5")
                           .arg(qs(c.best), qs(c.average), qs(c.worst), qs(c.memory),
                                algo->isStableByTheory() ? QStringLiteral("устойчивая")
                                                         : QStringLiteral("неустойчивая")));
}

void VisualizationTab::onAlgorithmChanged() {
    updateContextRows();
    setCodeText();
    rebuildRecording();
}

void VisualizationTab::rebuildRecording() {
    setPlaying(false);
    canvas_->stopAnimation();
    ISortAlgorithm* algo = currentAlgorithm();
    if (algo == nullptr || initial_.empty()) {
        log_.clear();
        refresh();
        return;
    }
    SortConfig cfg;
    cfg.pivot = static_cast<PivotStrategy>(pivotCombo_->currentData().toInt());
    cfg.gaps = static_cast<GapSequence>(gapCombo_->currentData().toInt());
    cfg.seed = static_cast<std::uint64_t>(seedSpin_->value());

    std::vector<SortItem> work = initial_;
    metrics_.reset();
    log_.begin(work);
    algo->runVisual(work, cfg, log_, metrics_);
    log_.rewind();

    updateContextRows();
    if (codeView_->toPlainText().isEmpty()) setCodeText();
    updateTimelineRange();
    updateBanner();
    refresh();
}

void VisualizationTab::updateTimelineRange() {
    QSignalBlocker b(timeline_);
    timeline_->setRange(0, static_cast<int>(log_.size()));
    timeline_->setValue(0);
}

// ---------------------------------------------------------------------------------------------
// Renderer strategy
// ---------------------------------------------------------------------------------------------

void VisualizationTab::onRendererChanged() {
    const int idx = rendererCombo_->currentIndex();
    canvas_->setRenderer(currentRenderer());
    viewForm_->setRowVisible(spriteCombo_, idx == 1);
    stabilityCheck_->setEnabled(idx == 0);
    stabilityCheck_->setToolTip(idx == 0 ? QStringLiteral("Цветная метка и номер originalIndex под каждым столбцом")
                                         : QStringLiteral("Доступно только для вида «Столбцы»"));
    canvas_->setShowStability(idx == 0 && stabilityCheck_->isChecked());
    if (idx == 1) bannerDismissed_ = false;
    updateBanner();
    refresh();
}

void VisualizationTab::updateBanner() {
    const int n = static_cast<int>(initial_.size());
    const bool show = rendererCombo_->currentIndex() == 1 && n > kSpriteSoftLimit && !bannerDismissed_;
    bannerLabel_->setText(QStringLiteral("Элементов: %1. Спрайты лучше читаются при n ≤ %2 — "
                                         "для больших массивов удобнее столбцы.")
                              .arg(n)
                              .arg(kSpriteSoftLimit));
    banner_->setVisible(show);
}

// ---------------------------------------------------------------------------------------------
// Player ("Time Machine")
// ---------------------------------------------------------------------------------------------

double VisualizationTab::stepsPerSecond() const {
    return std::pow(2.0, speedSlider_->value() / 10.0);  // 1 .. 1024 visible steps per second
}

namespace {

int timerIntervalFor(double rate) { return rate <= 60.0 ? std::max(1, qRound(1000.0 / rate)) : 16; }
int stepsPerTickFor(double rate) { return rate <= 60.0 ? 1 : std::max(1, qRound(rate * 0.016)); }

}  // namespace

void VisualizationTab::onSpeedChanged() {
    const double rate = stepsPerSecond();
    speedLabel_->setText(QStringLiteral("%1 шаг./с").arg(rate, 0, 'f', rate < 10 ? 1 : 0));
    if (timer_.isActive()) timer_.setInterval(timerIntervalFor(rate));
}

void VisualizationTab::setPlaying(bool playing) {
    playing_ = playing;
    if (playing) {
        timer_.start(timerIntervalFor(stepsPerSecond()));
    } else {
        timer_.stop();
    }
    playBtn_->setText(playing ? QStringLiteral("Пауза") : QStringLiteral("Старт"));
    updateButtons();
}

void VisualizationTab::updateButtons() {
    const bool has = !log_.empty();
    playBtn_->setEnabled(has);
    forwardBtn_->setEnabled(has && !log_.atEnd());
    backBtn_->setEnabled(has && !log_.atStart());
    resetBtn_->setEnabled(has && !log_.atStart());
    timeline_->setEnabled(has);
}

bool VisualizationTab::advanceForward(bool animate, int animationMs) {
    if (log_.atEnd()) return false;
    const SortEvent* major = nullptr;
    while (!log_.atEnd()) {
        log_.stepForward();
        const SortEvent* e = log_.lastApplied();
        if (isMajor(*e)) {
            major = e;
            break;
        }
    }
    if (animate && major != nullptr && major->type == SortEventType::Swap) {
        canvas_->startSwapAnimation(major->a, major->b, animationMs);
    }
    return true;
}

bool VisualizationTab::retreatBackward(bool animate, int animationMs) {
    if (log_.atStart()) return false;
    log_.stepBackward();
    const SortEvent reverted = log_.events()[log_.cursor()];
    while (!log_.atStart() && !isMajor(log_.events()[log_.cursor() - 1])) log_.stepBackward();
    if (animate && reverted.type == SortEventType::Swap) {
        canvas_->startSwapAnimation(reverted.a, reverted.b, animationMs);
    }
    return true;
}

void VisualizationTab::onPlayPause() {
    if (playing_) {
        setPlaying(false);
        return;
    }
    if (log_.empty()) return;
    if (log_.atEnd()) {
        log_.rewind();
        canvas_->stopAnimation();
        refresh();
    }
    setPlaying(true);
}

void VisualizationTab::onTick() {
    const double rate = stepsPerSecond();
    const int interval = timerIntervalFor(rate);
    const int steps = stepsPerTickFor(rate);
    for (int i = 0; i < steps; ++i) {
        if (!advanceForward(steps == 1, static_cast<int>(interval * 0.9))) break;
    }
    refresh();
    if (log_.atEnd()) setPlaying(false);
}

void VisualizationTab::onStepForward() {
    setPlaying(false);
    advanceForward(true, 350);
    refresh();
}

void VisualizationTab::onStepBackward() {
    setPlaying(false);
    retreatBackward(true, 350);
    refresh();
}

void VisualizationTab::onReset() {
    setPlaying(false);
    canvas_->stopAnimation();
    log_.rewind();
    refresh();
}

void VisualizationTab::onTimelineMoved(int position) {
    if (updatingUi_) return;
    setPlaying(false);
    canvas_->stopAnimation();
    log_.seek(static_cast<std::size_t>(position));
    refresh();
}

void VisualizationTab::onToggleXray(bool visible) {
    QList<int> sizes = splitter_->sizes();
    if (sizes.size() < 3) return;
    if (visible) {
        const int w = std::max(xrayWidth_, 260);
        sizes[1] = std::max(200, sizes[1] - w);
        sizes[2] = w;
    } else {
        if (sizes[2] > 0) xrayWidth_ = sizes[2];
        sizes[1] += sizes[2];
        sizes[2] = 0;
    }
    splitter_->setSizes(sizes);
}

// ---------------------------------------------------------------------------------------------
// Refresh (counters, timeline, X-ray)
// ---------------------------------------------------------------------------------------------

void VisualizationTab::refreshActivity() {
    Activity a = Activity::None;
    const auto events = log_.events();
    const std::size_t cursor = log_.cursor();
    for (std::size_t k = 0; k < static_cast<std::size_t>(kEventsPerStepWindow) && k < cursor; ++k) {
        const SortEvent& e = events[cursor - 1 - k];
        if (e.type == SortEventType::Compare) {
            a = Activity::Compare;
            break;
        }
        if (e.type == SortEventType::Swap || e.type == SortEventType::Write) {
            a = Activity::Swap;
            break;
        }
    }
    canvas_->setActivity(a);
}

void VisualizationTab::refresh() {
    refreshActivity();
    {
        updatingUi_ = true;
        QSignalBlocker b(timeline_);
        timeline_->setValue(static_cast<int>(log_.cursor()));
        updatingUi_ = false;
    }
    stepLabel_->setText(QStringLiteral("%1 / %2").arg(log_.cursor()).arg(log_.size()));
    updateCounters();
    highlightCodeLine();
    updateButtons();
    canvas_->update();
}

void VisualizationTab::updateCounters() {
    const VisualState& s = log_.state();
    compareValue_->setText(QString::number(s.comparisons));
    swapValue_->setText(QString::number(s.swaps));
    accessValue_->setText(QStringLiteral("≈ %1").arg(2 * s.comparisons + 4 * s.swaps + s.writes));
    memoryValue_->setText(formatBytes(metrics_.peakExtraBytes));
}

// ---------------------------------------------------------------------------------------------
// X-ray panel
// ---------------------------------------------------------------------------------------------

void VisualizationTab::onCodeModeChanged() {
    setCodeText();
    highlightCodeLine();
}

void VisualizationTab::setCodeText() {
    const ISortAlgorithm* algo = currentAlgorithm();
    if (algo == nullptr) return;
    xrayTitle_->setText(QStringLiteral("Рентген · %1").arg(qs(algo->name())));
    const bool cpp = codeGroup_->checkedId() == 1;
    const QString raw = qs(cpp ? algo->cppSnippet() : algo->pseudocode());
    const QStringList lines = raw.split(QLatin1Char('\n'));
    QString numbered;
    for (int i = 0; i < lines.size(); ++i) {
        numbered += QStringLiteral("%1  %2").arg(i + 1, 2).arg(lines[i]);
        if (i + 1 < lines.size()) numbered += QLatin1Char('\n');
    }
    codeView_->setPlainText(numbered);
    codeView_->setToolTip(cpp ? QStringLiteral("Подсветка в режиме C++ — приблизительная: события "
                                               "HighlightLine привязаны к строкам псевдокода")
                              : QString());
}

void VisualizationTab::highlightCodeLine() {
    QList<QTextEdit::ExtraSelection> selections;
    const ISortAlgorithm* algo = currentAlgorithm();
    const int line = log_.state().line;
    if (algo != nullptr && line >= 0) {
        int target = line;
        if (codeGroup_->checkedId() == 1) {
            const int pseudoLines = qs(algo->pseudocode()).count(QLatin1Char('\n')) + 1;
            const int cppLines = codeView_->document()->blockCount();
            target = pseudoLines <= 1 ? 0 : qRound(static_cast<double>(line) * (cppLines - 1) / (pseudoLines - 1));
        }
        const QTextBlock block = codeView_->document()->findBlockByNumber(target);
        if (block.isValid()) {
            QTextEdit::ExtraSelection sel;
            QColor bg = palette_.accent;
            bg.setAlpha(palette_.mode == ThemeMode::Dark ? 110 : 70);
            sel.format.setBackground(bg);
            sel.format.setProperty(QTextFormat::FullWidthSelection, true);
            sel.cursor = QTextCursor(block);
            selections.append(sel);
            codeView_->setExtraSelections(selections);
            QTextCursor c(block);
            QSignalBlocker blocker(codeView_);
            codeView_->setTextCursor(c);
            codeView_->ensureCursorVisible();
            return;
        }
    }
    codeView_->setExtraSelections(selections);
}

void VisualizationTab::showPreview(int rendererIndex, double progress) {
    rendererCombo_->setCurrentIndex(std::clamp(rendererIndex, 0, rendererCombo_->count() - 1));
    const double p = std::clamp(progress, 0.0, 1.0);
    log_.seek(static_cast<std::size_t>(p * static_cast<double>(log_.size())));
    refresh();
}

// ---------------------------------------------------------------------------------------------
// Self-check (--smoke-test)
// ---------------------------------------------------------------------------------------------

bool VisualizationTab::selfCheck(QString* error) {
    auto fail = [&](const QString& msg) {
        if (error != nullptr) *error = msg;
        return false;
    };

    GeneratorConfig cfg;
    cfg.size = 64;
    cfg.minValue = -25;
    cfg.maxValue = 75;
    cfg.seed = 7;
    for (ISortAlgorithm* algo : AlgorithmRegistry::investigated()) {
        const std::vector<SortItem> initial = ArrayGenerator::generate(cfg);
        std::vector<SortItem> work = initial;
        EventLog log;
        SortMetrics metrics;
        log.begin(work);
        algo->runVisual(work, SortConfig{}, log, metrics);
        const QString name = qs(algo->name());
        if (!std::is_sorted(work.begin(), work.end(),
                            [](const SortItem& a, const SortItem& b) { return a.value < b.value; })) {
            return fail(QStringLiteral("%1: результат не отсортирован").arg(name));
        }
        log.rewind();
        log.seek(log.size());
        if (log.state().items != work) return fail(QStringLiteral("%1: воспроизведение не совпало").arg(name));
        while (log.stepBackward()) {
        }
        if (log.state().items != initial) return fail(QStringLiteral("%1: шаг назад не восстановил массив").arg(name));
    }

    // Draw every strategy once (also covers SVG loading from the Qt resources).
    if (!spriteRenderer_->allSpritesValid()) return fail(QStringLiteral("SVG-спрайты не загружены из ресурсов"));
    const int savedRenderer = rendererCombo_->currentIndex();
    if (!log_.empty()) {
        log_.seek(log_.size() / 2);
        for (int i = 0; i < rendererCombo_->count(); ++i) {
            rendererCombo_->setCurrentIndex(i);
            if (canvas_->grab().isNull()) return fail(QStringLiteral("рендерер %1 не отрисовался").arg(i));
        }
        log_.rewind();
    }
    rendererCombo_->setCurrentIndex(savedRenderer);
    refresh();

    // Player round trip: N steps forward, N steps back must restore the initial array.
    if (!log_.empty()) {
        onReset();
        for (int i = 0; i < 7; ++i) onStepForward();
        if (log_.cursor() == 0) return fail(QStringLiteral("«Шаг вперёд» не сдвинул курсор"));
        for (int i = 0; i < 7; ++i) onStepBackward();
        if (!log_.atStart() || log_.state().items != initial_) {
            return fail(QStringLiteral("«Шаг назад» не вернул исходный массив"));
        }
        timeline_->setValue(static_cast<int>(log_.size()));  // drag the timeline to the end
        if (!log_.atEnd()) return fail(QStringLiteral("ползунок таймлайна не перемотал запись"));
        onReset();
    }

    // Soft limit banner: visible only for sprites with n > 25 and never forces a renderer switch.
    {
        const int savedSize = sizeSpin_->value();
        sizeSpin_->setValue(kSpriteSoftLimit + 15);
        onGenerate();
        rendererCombo_->setCurrentIndex(1);
        if (banner_->isHidden()) return fail(QStringLiteral("баннер при n > 25 не показан"));
        if (rendererCombo_->currentIndex() != 1) return fail(QStringLiteral("баннер сбросил выбор вида"));
        rendererCombo_->setCurrentIndex(0);
        if (!banner_->isHidden()) return fail(QStringLiteral("баннер виден в режиме столбцов"));
        sizeSpin_->setValue(savedSize);
        onGenerate();
        rendererCombo_->setCurrentIndex(savedRenderer);
    }
    return true;
}
