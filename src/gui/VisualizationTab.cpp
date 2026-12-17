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
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextOption>
#include <QToolButton>
#include <QVBoxLayout>

#include "AudioEngine.h"
#include "VisualCanvas.h"
#include "core/ArrayGenerator.h"
#include "core/algorithms/AlgorithmRegistry.h"
#include "renderers/BarRenderer.h"
#include "renderers/ImageSortRenderer.h"
#include "renderers/ScatterSpectrumRenderer.h"
#include "renderers/SpriteRenderer.h"

using namespace sortlab;

namespace {

constexpr int kMaxElements = 300;
constexpr int kMinElements = 5;
constexpr int kSpriteSoftLimit = 25;
constexpr int kEventsPerStepWindow = 24;  // how far back we look for the last Compare/Swap/Write
constexpr int kStepSwapAnimMs = 260;
constexpr int kStepWriteAnimMs = 200;
constexpr int kPlaySwapAnimMs = 250;
constexpr int kPlayWriteAnimMs = 175;
constexpr double kFullAnimMaxRate = 15.0;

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
    if (bytes < 1024 * 1024) {
        return QStringLiteral("%1 КиБ").arg(static_cast<double>(bytes) / 1024.0, 0, 'f', 1);
    }
    return QStringLiteral("%1 МиБ").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 2);
}

QString formatPlaybackTime(qint64 ms) {
    const double sec = static_cast<double>(std::max<qint64>(0, ms)) / 1000.0;
    if (sec < 60.0) {
        return QStringLiteral("%1 с").arg(sec, 0, 'f', 1);
    }
    const int mins = static_cast<int>(sec) / 60;
    const double rem = sec - mins * 60.0;
    return QStringLiteral("%1:%2").arg(mins).arg(rem, 4, 'f', 1, QLatin1Char('0'));
}

QString formatAlgoTime(double ms) {
    if (ms < 0.01) {
        return QStringLiteral("алг.: %1 мс").arg(ms, 0, 'f', 3);
    }
    if (ms < 10.0) {
        return QStringLiteral("алг.: %1 мс").arg(ms, 0, 'f', 2);
    }
    return QStringLiteral("алг.: %1 мс").arg(ms, 0, 'f', 1);
}

QFrame* makeMetricCard(const QString& title, QLabel** valueOut, QWidget* parent,
                       QLabel** subOut = nullptr) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("metricCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(10, 7, 10, 7);
    lay->setSpacing(1);
    auto* t = new QLabel(title, card);
    t->setObjectName(QStringLiteral("metricTitle"));
    auto* v = new QLabel(QStringLiteral("0"), card);
    v->setObjectName(QStringLiteral("metricValue"));
    lay->addWidget(t);
    lay->addWidget(v);
    if (subOut != nullptr) {
        auto* sub = new QLabel(card);
        sub->setObjectName(QStringLiteral("metricSub"));
        lay->addWidget(sub);
        *subOut = sub;
    } else {
        lay->addStretch(1);
    }
    *valueOut = v;
    return card;
}

}  // namespace

VisualizationTab::VisualizationTab(QWidget* parent)
    : QWidget(parent),
      barRenderer_(std::make_unique<BarRenderer>()),
      spriteRenderer_(std::make_unique<SpriteRenderer>()),
      scatterRenderer_(std::make_unique<ScatterSpectrumRenderer>()),
      imageRenderer_(std::make_unique<ImageSortRenderer>()),
      audio_(new AudioEngine(this)) {
    buildUi();

    connect(&timer_, &QTimer::timeout, this, &VisualizationTab::onTick);
    stopwatchTimer_.setInterval(100);
    connect(&stopwatchTimer_, &QTimer::timeout, this, &VisualizationTab::updateTimeDisplay);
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
    splitter_->setSizes({310, 710, xrayWidth_});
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

    auto* seedRow = new QWidget(dataBox);
    auto* seedRowLay = new QHBoxLayout(seedRow);
    seedRowLay->setContentsMargins(0, 0, 0, 0);
    seedRowLay->setSpacing(4);
    seedSpin_ = new QSpinBox(seedRow);
    seedSpin_->setRange(0, 2147483647);
    seedSpin_->setValue(42);
    const QIcon diceIcon(QStringLiteral(":/icons/dice.svg"));
    auto* randomSeedBtn = new QToolButton(seedRow);
    randomSeedBtn->setObjectName(QStringLiteral("iconBtn"));
    randomSeedBtn->setIcon(diceIcon);
    randomSeedBtn->setIconSize(QSize(16, 16));
    randomSeedBtn->setFixedSize(28, 28);
    randomSeedBtn->setToolTip(QStringLiteral("Случайный seed"));
    seedRowLay->addWidget(seedSpin_, 1);
    seedRowLay->addWidget(randomSeedBtn);

    dataForm->addRow(QStringLiteral("Распределение"), distCombo_);
    dataForm->addRow(QStringLiteral("Размер n"), sizeSpin_);
    dataForm->addRow(QStringLiteral("Минимум"), minSpin_);
    dataForm->addRow(QStringLiteral("Максимум"), maxSpin_);
    dataForm->addRow(QStringLiteral("Seed"), seedRow);
    dataLay->addLayout(dataForm);

    auto* genBtn = new QPushButton(QStringLiteral("Сгенерировать"), dataBox);
    genBtn->setProperty("accent", true);
    auto* randomDataBtn = new QPushButton(diceIcon, QStringLiteral("Случайные данные"), dataBox);
    randomDataBtn->setIconSize(QSize(15, 15));
    randomDataBtn->setToolTip(QStringLiteral("Случайно выбрать распределение, размер, диапазон и seed"));
    auto* manualBtn = new QPushButton(QStringLiteral("Ручной ввод…"), dataBox);
    auto* loadBtn = new QPushButton(QStringLiteral("Загрузить TXT/CSV…"), dataBox);
    dataLay->addWidget(genBtn);
    dataLay->addWidget(randomDataBtn);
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
    rendererCombo_->addItem(imageRenderer_->displayName());
    spriteCombo_ = new QComboBox(viewBox);
    for (int i = 0; i < SpriteRenderer::SpriteCount; ++i) {
        spriteCombo_->addItem(SpriteRenderer::spriteName(i));
    }
    loadImageBtn_ = new QPushButton(QStringLiteral("Загрузить изображение…"), viewBox);
    loadImageBtn_->setToolTip(QStringLiteral("Текущее изображение: %1").arg(imageRenderer_->imageTitle()));
    stabilityCheck_ = new QCheckBox(QStringLiteral("Показать устойчивость"), viewBox);
    stabilityCheck_->setToolTip(QStringLiteral("Цветная метка и номер originalIndex под каждым элементом"));
    viewForm_->addRow(QStringLiteral("Вид"), rendererCombo_);
    viewForm_->addRow(QStringLiteral("Спрайт"), spriteCombo_);
    viewForm_->addRow(loadImageBtn_);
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
    connect(randomSeedBtn, &QToolButton::clicked, this, &VisualizationTab::onRandomSeed);
    connect(randomDataBtn, &QPushButton::clicked, this, &VisualizationTab::onRandomData);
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
    connect(loadImageBtn_, &QPushButton::clicked, this, &VisualizationTab::onLoadImage);
    connect(stabilityCheck_, &QCheckBox::toggled, this, [this](bool on) {
        const int idx = rendererCombo_->currentIndex();
        canvas_->setShowStability((idx == 0 || idx == 1 || idx == 3) && on);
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
    row3->setSpacing(8);
    speedSlider_ = new QSlider(Qt::Horizontal, player);
    speedSlider_->setRange(0, 100);
    speedSlider_->setValue(50);
    speedSlider_->setMaximumWidth(220);
    speedLabel_ = new QLabel(player);
    speedLabel_->setMinimumWidth(88);

    soundBtn_ = new QToolButton(player);
    soundBtn_->setCheckable(true);
    soundBtn_->setChecked(false);
    soundBtn_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    soundBtn_->setIconSize(QSize(15, 15));
    soundBtn_->setText(QStringLiteral("Звук"));

    volumeSlider_ = new QSlider(Qt::Horizontal, player);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(45);
    volumeSlider_->setMinimumWidth(76);
    volumeSlider_->setMaximumWidth(104);
    volumeSlider_->setToolTip(QStringLiteral("Громкость сонификации"));
    volumeLabel_ = new QLabel(QStringLiteral("45%"), player);
    volumeLabel_->setObjectName(QStringLiteral("hint"));
    volumeLabel_->setMinimumWidth(34);
    volumeLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    row3->addWidget(new QLabel(QStringLiteral("Скорость"), player));
    row3->addWidget(speedSlider_, 1);
    row3->addWidget(speedLabel_);
    row3->addSpacing(8);
    row3->addWidget(soundBtn_);
    row3->addWidget(volumeSlider_);
    row3->addWidget(volumeLabel_);
    playerLay->addLayout(row3);
    lay->addWidget(player);

    // Live counters (5 cards: Comparisons, Swaps, Array Accesses, Peak Memory, Time).
    auto* metrics = new QHBoxLayout;
    metrics->setSpacing(6);
    metrics->addWidget(makeMetricCard(QStringLiteral("Сравнения"), &compareValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Перестановки"), &swapValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Обращения"), &accessValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Доп. память"), &memoryValue_, panel));
    metrics->addWidget(makeMetricCard(QStringLiteral("Время"), &timeValue_, panel, &algoTimeSub_));
    lay->addLayout(metrics);
    accessValue_->setToolTip(QStringLiteral("Оценка обращений к массиву: 2·сравнения + 4·обмены + записи"));
    timeValue_->setToolTip(QStringLiteral("Время воспроизведения визуализации (снизу — чистый расчёт алгоритма)"));

    connect(playBtn_, &QPushButton::clicked, this, &VisualizationTab::onPlayPause);
    connect(forwardBtn_, &QPushButton::clicked, this, &VisualizationTab::onStepForward);
    connect(backBtn_, &QPushButton::clicked, this, &VisualizationTab::onStepBackward);
    connect(resetBtn_, &QPushButton::clicked, this, &VisualizationTab::onReset);
    connect(timeline_, &QSlider::valueChanged, this, &VisualizationTab::onTimelineMoved);
    connect(speedSlider_, &QSlider::valueChanged, this, &VisualizationTab::onSpeedChanged);
    connect(soundBtn_, &QToolButton::toggled, this, &VisualizationTab::onSoundToggled);
    connect(volumeSlider_, &QSlider::valueChanged, this, &VisualizationTab::onVolumeChanged);
    connect(xrayToggle_, &QToolButton::toggled, this, &VisualizationTab::onToggleXray);
    onSpeedChanged();
    updateSoundUi();
    return panel;
}

QWidget* VisualizationTab::buildXrayPanel() {
    auto* panel = new QFrame;
    panel->setObjectName(QStringLiteral("xrayPanel"));
    panel->setMinimumWidth(260);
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
    codeView_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    codeView_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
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
    refreshActivity();
    highlightCodeLine();
    canvas_->update();
}

bool VisualizationTab::selectAlgorithmById(const QString& algoId) {
    if (algoId.isEmpty()) return false;
    setPlaying(false);
    const auto algos = AlgorithmRegistry::investigated();
    for (std::size_t i = 0; i < algos.size(); ++i) {
        if (qs(algos[i]->id()) == algoId) {
            algoCombo_->setCurrentIndex(static_cast<int>(i));
            return true;
        }
    }
    return false;
}

QString VisualizationTab::currentAlgorithmId() const {
    const ISortAlgorithm* algo = currentAlgorithm();
    return algo != nullptr ? qs(algo->id()) : QString();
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
    imageRenderer_->setReferenceItems(initial_);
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

void VisualizationTab::onRandomSeed() {
    seedSpin_->setValue(QRandomGenerator::global()->bounded(1, 1'000'000));
    onGenerate();
}

void VisualizationTab::onRandomData() {
    auto* rng = QRandomGenerator::global();
    const int distIdx = rng->bounded(distCombo_->count());
    const int viewIdx = rendererCombo_->currentIndex();
    const int n = (viewIdx == 1) ? rng->bounded(10, 21)
                                 : (viewIdx == 3 ? rng->bounded(24, 65) : rng->bounded(10, 41));

    int minVal = 0;
    int maxVal = 60;
    if (rng->bounded(100) < 65) {
        minVal = -rng->bounded(10, 61);
        maxVal = rng->bounded(20, 91);
    } else {
        minVal = rng->bounded(0, 16);
        maxVal = rng->bounded(40, 101);
    }
    const int seed = rng->bounded(1, 1'000'000);

    {
        QSignalBlocker b1(distCombo_);
        QSignalBlocker b2(sizeSpin_);
        QSignalBlocker b3(minSpin_);
        QSignalBlocker b4(maxSpin_);
        QSignalBlocker b5(seedSpin_);
        distCombo_->setCurrentIndex(distIdx);
        sizeSpin_->setValue(n);
        minSpin_->setValue(minVal);
        maxSpin_->setValue(maxVal);
        seedSpin_->setValue(seed);
    }
    onGenerate();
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

void VisualizationTab::onLoadImage() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Загрузить изображение для сортировки"), QString(),
        QStringLiteral("Изображения (*.png *.jpg *.jpeg *.bmp *.webp);;Все файлы (*)"));
    if (path.isEmpty()) return;
    QString err;
    if (!imageRenderer_->loadImage(path, &err)) {
        QMessageBox::warning(this, QStringLiteral("Загрузка изображения"), err);
        return;
    }
    loadImageBtn_->setToolTip(QStringLiteral("Текущее изображение: %1").arg(imageRenderer_->imageTitle()));
    canvas_->update();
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
        case 3: return imageRenderer_.get();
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
    resetStopwatch();
    canvas_->stopAnimation();
    ISortAlgorithm* algo = currentAlgorithm();
    if (algo == nullptr || initial_.empty()) {
        log_.clear();
        pureAlgoMs_ = 0.0;
        refresh();
        return;
    }
    SortConfig cfg;
    cfg.pivot = static_cast<PivotStrategy>(pivotCombo_->currentData().toInt());
    cfg.gaps = static_cast<GapSequence>(gapCombo_->currentData().toInt());
    cfg.seed = static_cast<std::uint64_t>(seedSpin_->value());

    // Measure pure algorithm calculation time without visual event recording overhead.
    {
        std::vector<SortItem> benchCopy = initial_;
        SortMetrics benchMetrics;
        CancelFlag noCancel{false};
        algo->runBenchmark(benchCopy, cfg, benchMetrics, noCancel);
        pureAlgoMs_ = benchMetrics.elapsedMicroseconds / 1000.0;
    }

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
    viewForm_->setRowVisible(loadImageBtn_, idx == 3);
    const bool supportsStability = (idx == 0 || idx == 1 || idx == 3);
    stabilityCheck_->setEnabled(supportsStability);
    stabilityCheck_->setToolTip(
        supportsStability
            ? QStringLiteral("Цветная метка и номер originalIndex под каждым элементом")
            : QStringLiteral("Доступно для столбцов, спрайтов и сортировки изображения"));
    canvas_->setShowStability(supportsStability && stabilityCheck_->isChecked());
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
// Player ("Time Machine") & Stopwatch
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

void VisualizationTab::onSoundToggled(bool checked) {
    audio_->setEnabled(checked);
    updateSoundUi();
}

void VisualizationTab::onVolumeChanged(int value) {
    const int clamped = std::clamp(value, 0, 100);
    audio_->setVolume(static_cast<double>(clamped) / 100.0);
    volumeLabel_->setText(QStringLiteral("%1%").arg(clamped));
}

void VisualizationTab::updateSoundUi() {
    const bool supported = AudioEngine::isCompiledWithMultimedia();
    const bool available = audio_->isAvailable();
    const bool enabled = audio_->isEnabled();
    {
        QSignalBlocker b(soundBtn_);
        soundBtn_->setChecked(enabled);
    }
    soundBtn_->setEnabled(supported && available);
    volumeSlider_->setEnabled(supported && available);
    soundBtn_->setIcon(QIcon(enabled ? QStringLiteral(":/icons/volume-on.svg")
                                     : QStringLiteral(":/icons/volume-off.svg")));
    soundBtn_->setToolTip(audio_->statusTooltip());
}

void VisualizationTab::silenceAudio() {
    if (audio_ != nullptr) audio_->silence();
}

void VisualizationTab::playEventSound(const SortEvent* ev) {
    if (ev == nullptr || audio_ == nullptr || !audio_->isEnabled()) return;
    const auto& items = log_.state().items;
    auto validIdx = [&](int idx) { return idx >= 0 && static_cast<std::size_t>(idx) < items.size(); };
    if (ev->type == SortEventType::Compare && validIdx(ev->a)) {
        audio_->playValue(items[static_cast<std::size_t>(ev->a)].value, minValue_, maxValue_, false);
    } else if (ev->type == SortEventType::Swap && validIdx(ev->a)) {
        audio_->playValue(items[static_cast<std::size_t>(ev->a)].value, minValue_, maxValue_, true);
    } else if (ev->type == SortEventType::Write) {
        audio_->playValue(ev->item.value, minValue_, maxValue_, true);
    }
}

void VisualizationTab::resetStopwatch() {
    accumulatedPlayMs_ = 0;
    playClock_.invalidate();
    stopwatchTimer_.stop();
    updateTimeDisplay();
}

void VisualizationTab::updateTimeDisplay() {
    if (timeValue_ == nullptr || algoTimeSub_ == nullptr) return;
    qint64 totalMs = accumulatedPlayMs_;
    if (playing_ && playClock_.isValid()) {
        totalMs += playClock_.elapsed();
    }
    timeValue_->setText(formatPlaybackTime(totalMs));
    algoTimeSub_->setText(formatAlgoTime(pureAlgoMs_));
}

void VisualizationTab::setPlaying(bool playing) {
    if (playing_ == playing) {
        if (!playing) {
            timer_.stop();
            stopwatchTimer_.stop();
        }
        playBtn_->setText(playing ? QStringLiteral("Пауза") : QStringLiteral("Старт"));
        updateButtons();
        return;
    }

    playing_ = playing;
    if (playing) {
        playClock_.start();
        stopwatchTimer_.start();
        timer_.start(timerIntervalFor(stepsPerSecond()));
    } else {
        if (playClock_.isValid()) {
            accumulatedPlayMs_ += playClock_.elapsed();
            playClock_.invalidate();
        }
        stopwatchTimer_.stop();
        timer_.stop();
        silenceAudio();
    }
    playBtn_->setText(playing ? QStringLiteral("Пауза") : QStringLiteral("Старт"));
    updateTimeDisplay();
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

const SortEvent* VisualizationTab::advanceForward(bool animate, int swapMs, int writeMs) {
    if (log_.atEnd()) return nullptr;
    const SortEvent* major = nullptr;
    while (!log_.atEnd()) {
        log_.stepForward();
        const SortEvent* e = log_.lastApplied();
        if (isMajor(*e)) {
            major = e;
            break;
        }
    }
    if (animate && major != nullptr) {
        if (major->type == SortEventType::Swap) {
            canvas_->startSwapAnimation(major->a, major->b, swapMs);
        } else if (major->type == SortEventType::Write) {
            canvas_->startWriteAnimation(major->a, writeMs);
        }
    }
    return major;
}

bool VisualizationTab::retreatBackward(bool animate, int swapMs, int writeMs) {
    if (log_.atStart()) return false;
    log_.stepBackward();
    const SortEvent reverted = log_.events()[log_.cursor()];
    while (!log_.atStart() && !isMajor(log_.events()[log_.cursor() - 1])) log_.stepBackward();
    if (animate) {
        if (reverted.type == SortEventType::Swap) {
            canvas_->startSwapAnimation(reverted.a, reverted.b, swapMs);
        } else if (reverted.type == SortEventType::Write) {
            canvas_->startWriteAnimation(reverted.a, writeMs);
        }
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
        resetStopwatch();
        log_.rewind();
        canvas_->stopAnimation();
        refresh();
    }
    setPlaying(true);
}

void VisualizationTab::onTick() {
    const double rate = stepsPerSecond();
    const int baseInterval = timerIntervalFor(rate);
    const int steps = stepsPerTickFor(rate);

    const bool fullAnim = (steps == 1 && rate <= kFullAnimMaxRate);
    const int swapMs =
        fullAnim ? kPlaySwapAnimMs : std::max(25, qRound(kPlaySwapAnimMs * kFullAnimMaxRate / rate));
    const int writeMs =
        fullAnim ? kPlayWriteAnimMs : std::max(25, qRound(kPlayWriteAnimMs * kFullAnimMaxRate / rate));

    const SortEvent* lastMajor = nullptr;
    for (int i = 0; i < steps; ++i) {
        const SortEvent* ev = advanceForward(steps == 1, swapMs, writeMs);
        if (ev == nullptr) break;
        lastMajor = ev;
    }

    // In sprite mode at readable speeds (<= 15 steps/s), let the parabolic swap arc or
    // write bounce finish cleanly before firing the next step.
    if (playing_ && steps == 1 && fullAnim && currentRenderer()->supportsSwapAnimation()) {
        int nextInterval = baseInterval;
        if (lastMajor != nullptr && lastMajor->type == SortEventType::Swap) {
            nextInterval = std::max(baseInterval, swapMs + 15);
        } else if (lastMajor != nullptr && lastMajor->type == SortEventType::Write) {
            nextInterval = std::max(baseInterval, writeMs + 10);
        }
        if (timer_.interval() != nextInterval) {
            timer_.setInterval(nextInterval);
        }
    } else if (playing_ && timer_.interval() != baseInterval) {
        timer_.setInterval(baseInterval);
    }

    playEventSound(lastMajor);
    refresh();
    if (log_.atEnd()) setPlaying(false);
}

void VisualizationTab::onStepForward() {
    setPlaying(false);
    const SortEvent* ev = advanceForward(true, kStepSwapAnimMs, kStepWriteAnimMs);
    playEventSound(ev);
    refresh();
}

void VisualizationTab::onStepBackward() {
    setPlaying(false);
    if (retreatBackward(true, kStepSwapAnimMs, kStepWriteAnimMs)) {
        playEventSound(log_.lastApplied());
    }
    refresh();
}

void VisualizationTab::onReset() {
    setPlaying(false);
    resetStopwatch();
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
// Refresh (status banner, counters, timeline, X-ray)
// ---------------------------------------------------------------------------------------------

void VisualizationTab::refreshActivity() {
    if (log_.empty() || log_.atStart()) {
        canvas_->setActivity(Activity::None);
        canvas_->setStatusBanner(QStringLiteral("Готово к запуску"), palette_.normal);
        return;
    }
    if (log_.atEnd()) {
        canvas_->setActivity(Activity::None);
        canvas_->setStatusBanner(QStringLiteral("Массив отсортирован"), palette_.sorted);
        return;
    }

    const auto events = log_.events();
    const std::size_t cursor = log_.cursor();
    const auto& items = log_.state().items;
    const auto validIdx = [&](int idx) {
        return idx >= 0 && static_cast<std::size_t>(idx) < items.size();
    };

    Activity activity = Activity::None;
    for (std::size_t k = 0; k < static_cast<std::size_t>(kEventsPerStepWindow) && k < cursor; ++k) {
        const SortEvent& e = events[cursor - 1 - k];
        if (e.type == SortEventType::Compare) {
            activity = Activity::Compare;
            break;
        }
        if (e.type == SortEventType::Swap) {
            activity = Activity::Swap;
            break;
        }
        if (e.type == SortEventType::Write) {
            activity = Activity::Write;
            break;
        }
    }
    canvas_->setActivity(activity);

    // Find the nearest informative event at or before cursor - 1 for the top status banner.
    QString statusText = QStringLiteral("Шаг алгоритма");
    QColor statusColor = palette_.inRange;
    for (std::size_t k = 0; k < static_cast<std::size_t>(kEventsPerStepWindow) && k < cursor; ++k) {
        const SortEvent& e = events[cursor - 1 - k];
        if (e.type == SortEventType::Compare && validIdx(e.a) && validIdx(e.b)) {
            statusText = QStringLiteral("Сравнение: A[%1] (%2) и A[%3] (%4)")
                             .arg(e.a)
                             .arg(items[static_cast<std::size_t>(e.a)].value)
                             .arg(e.b)
                             .arg(items[static_cast<std::size_t>(e.b)].value);
            statusColor = palette_.compare;
            break;
        }
        if (e.type == SortEventType::Swap && validIdx(e.a) && validIdx(e.b)) {
            statusText = QStringLiteral("Обмен: A[%1] (%2) ↔ A[%3] (%4)")
                             .arg(e.a)
                             .arg(items[static_cast<std::size_t>(e.a)].value)
                             .arg(e.b)
                             .arg(items[static_cast<std::size_t>(e.b)].value);
            statusColor = palette_.swap;
            break;
        }
        if (e.type == SortEventType::Write && validIdx(e.a)) {
            statusText = QStringLiteral("Запись / сдвиг: A[%1] ← %2").arg(e.a).arg(e.item.value);
            statusColor = palette_.swap;
            break;
        }
        if (e.type == SortEventType::SetPivot && validIdx(e.a)) {
            statusText = QStringLiteral("Опорный элемент (pivot): A[%1] = %2")
                             .arg(e.a)
                             .arg(items[static_cast<std::size_t>(e.a)].value);
            statusColor = palette_.pivot;
            break;
        }
        if (e.type == SortEventType::MarkSorted && validIdx(e.a)) {
            statusText = QStringLiteral("Зафиксирован на месте: A[%1] = %2")
                             .arg(e.a)
                             .arg(items[static_cast<std::size_t>(e.a)].value);
            statusColor = palette_.sorted;
            break;
        }
    }
    canvas_->setStatusBanner(statusText, statusColor);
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
    updateTimeDisplay();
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
    codeView_->setToolTip(QString());
}

void VisualizationTab::highlightCodeLine() {
    QList<QTextEdit::ExtraSelection> selections;
    const ISortAlgorithm* algo = currentAlgorithm();
    const int line = log_.state().line;
    if (algo != nullptr && line >= 0) {
        const int target =
            (codeGroup_->checkedId() == 1) ? algo->mapPseudocodeToCppLine(line) : line;
        if (target >= 0) {
            const QTextBlock block = codeView_->document()->findBlockByNumber(target);
            if (block.isValid()) {
                QTextEdit::ExtraSelection sel;
                QColor bg = palette_.accent;
                bg.setAlpha(palette_.mode == ThemeMode::Dark ? 110 : 70);
                sel.format.setBackground(bg);
                sel.format.setProperty(QTextFormat::FullWidthSelection, true);
                QTextCursor selCursor(block);
                selCursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                sel.cursor = selCursor;
                selections.append(sel);
                codeView_->setExtraSelections(selections);
                QTextCursor c(block);
                QSignalBlocker blocker(codeView_);
                codeView_->setTextCursor(c);
                codeView_->ensureCursorVisible();
                return;
            }
        }
    }
    codeView_->setExtraSelections(selections);
}

void VisualizationTab::showPreview(const PreviewOptions& opts) {
    if (!opts.algoId.isEmpty()) {
        const auto algos = AlgorithmRegistry::investigated();
        for (std::size_t i = 0; i < algos.size(); ++i) {
            if (qs(algos[i]->id()) == opts.algoId) {
                algoCombo_->setCurrentIndex(static_cast<int>(i));
                break;
            }
        }
    }
    bool needRegen = false;
    if (opts.distIndex >= 0 && opts.distIndex < distCombo_->count()) {
        distCombo_->setCurrentIndex(opts.distIndex);
        needRegen = true;
    }
    if (opts.size >= kMinElements && opts.size <= kMaxElements) {
        sizeSpin_->setValue(opts.size);
        needRegen = true;
    }
    if (needRegen) {
        onGenerate();
    }
    rendererCombo_->setCurrentIndex(std::clamp(opts.rendererIndex, 0, rendererCombo_->count() - 1));
    if (opts.spriteIndex >= 0 && opts.spriteIndex < spriteCombo_->count()) {
        spriteCombo_->setCurrentIndex(opts.spriteIndex);
    }
    stabilityCheck_->setChecked(opts.showStability);
    if (opts.cppMode) {
        cppBtn_->setChecked(true);
        onCodeModeChanged();
    } else {
        pseudoBtn_->setChecked(true);
        onCodeModeChanged();
    }

    const double p = std::clamp(opts.progress, 0.0, 1.0);
    std::size_t targetCursor = static_cast<std::size_t>(p * static_cast<double>(log_.size()));
    if (opts.midSwap && !log_.empty()) {
        const auto events = log_.events();
        // Find the first Swap event at or after targetCursor (or search backwards if none after).
        std::size_t swapPos = events.size();
        for (std::size_t i = targetCursor; i < events.size(); ++i) {
            if (events[i].type == SortEventType::Swap) {
                swapPos = i + 1;
                break;
            }
        }
        if (swapPos == events.size()) {
            for (std::size_t i = std::min(targetCursor, events.size()); i > 0; --i) {
                if (events[i - 1].type == SortEventType::Swap) {
                    swapPos = i;
                    break;
                }
            }
        }
        if (swapPos < events.size()) {
            targetCursor = swapPos;
        }
    }

    log_.seek(targetCursor);
    refresh();
    if (opts.midSwap) {
        const SortEvent* last = log_.lastApplied();
        if (last != nullptr && last->type == SortEventType::Swap) {
            canvas_->setSwapAnimationPreview(last->a, last->b, 0.5);
        }
    }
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

    // Draw every strategy once (also covers SVG loading from Qt resources & ImageSortRenderer).
    if (!spriteRenderer_->allSpritesValid()) return fail(QStringLiteral("SVG-спрайты не загружены из ресурсов"));
    if (!imageRenderer_->hasValidImage()) return fail(QStringLiteral("ImageSortRenderer: нет тестового изображения"));
    const int savedRenderer = rendererCombo_->currentIndex();
    if (!log_.empty()) {
        log_.seek(log_.size() / 2);
        for (int i = 0; i < rendererCombo_->count(); ++i) {
            rendererCombo_->setCurrentIndex(i);
            if (canvas_->grab().isNull()) return fail(QStringLiteral("рендерер %1 не отрисовался").arg(i));
        }
        // Explicitly test ImageSortRenderer with duplicates, negative values and stability strip.
        {
            const int savedSize = sizeSpin_->value();
            const int savedDist = distCombo_->currentIndex();
            const bool savedStab = stabilityCheck_->isChecked();
            distCombo_->setCurrentIndex(4);  // ManyDuplicates
            sizeSpin_->setValue(32);
            onGenerate();
            rendererCombo_->setCurrentIndex(3);
            stabilityCheck_->setChecked(true);
            if (!log_.empty()) log_.seek(log_.size() / 2);
            refresh();
            if (canvas_->grab().isNull()) {
                return fail(QStringLiteral("ImageSortRenderer не отрисовался с дубликатами и устойчивостью"));
            }
            stabilityCheck_->setChecked(savedStab);
            distCombo_->setCurrentIndex(savedDist);
            sizeSpin_->setValue(savedSize);
            onGenerate();
        }
        log_.rewind();
    }
    rendererCombo_->setCurrentIndex(savedRenderer);
    refresh();

    // AudioEngine safe initialization in Mute mode + pure PCM synthesis check.
    {
        AudioEngine probe;
        if (probe.isEnabled()) return fail(QStringLiteral("AudioEngine должен стартовать в режиме Mute"));
        probe.setVolume(0.5);
        probe.playValue(10, -25, 75, true);  // Must remain silent and never crash in Mute mode.
        const QByteArray pcm = AudioEngine::synthesizePulsePcm(440.0, 44100, 40, 0.6, true);
        if (pcm.isEmpty()) return fail(QStringLiteral("AudioEngine: пустой PCM-буфер"));
    }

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
