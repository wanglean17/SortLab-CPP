#include "RaceWidget.h"

#include <algorithm>
#include <cmath>
#include <exception>

#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "VisualCanvas.h"
#include "core/ArrayGenerator.h"
#include "core/algorithms/AlgorithmRegistry.h"
#include "renderers/BarRenderer.h"

using namespace sortlab;

namespace {

constexpr int kMinRaceSize = 10;
constexpr int kMaxRaceSize = 150;
constexpr int kEventsLookback = 24;

QString qs(std::string_view sv) {
    return QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size()));
}

bool isMajorEvent(const SortEvent& e) noexcept {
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

int timerIntervalFor(double rate) { return rate <= 60.0 ? std::max(1, qRound(1000.0 / rate)) : 16; }
int stepsPerTickFor(double rate) { return rate <= 60.0 ? 1 : std::max(1, qRound(rate * 0.016)); }

int findAlgoIndex(std::string_view id, int fallback) {
    const auto algos = AlgorithmRegistry::investigated();
    for (std::size_t i = 0; i < algos.size(); ++i) {
        if (algos[i]->id() == id) return static_cast<int>(i);
    }
    return std::clamp(fallback, 0, std::max(0, static_cast<int>(algos.size()) - 1));
}

QString placeText(int place) {
    switch (place) {
        case 1: return QStringLiteral("1-е место");
        case 2: return QStringLiteral("2-е место");
        case 3: return QStringLiteral("3-е место");
        case 4: return QStringLiteral("4-е место");
        default: return {};
    }
}

}  // namespace

RaceWidget::RaceWidget(QWidget* parent)
    : QWidget(parent), barRenderer_(std::make_unique<BarRenderer>()) {
    buildUi();

    connect(&timer_, &QTimer::timeout, this, &RaceWidget::onTick);
    applyGridLayout();
    onGenerate();
}

RaceWidget::~RaceWidget() = default;

void RaceWidget::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(8);

    root->addWidget(buildToolbar());

    auto* gridHost = new QWidget(this);
    grid_ = new QGridLayout(gridHost);
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setSpacing(8);

    for (int i = 0; i < kMaxLanes; ++i) {
        buildLaneCard(i);
    }

    root->addWidget(gridHost, 1);
}

QWidget* RaceWidget::buildToolbar() {
    auto* bar = new QFrame(this);
    bar->setObjectName(QStringLiteral("raceToolbar"));
    auto* vlay = new QVBoxLayout(bar);
    vlay->setContentsMargins(10, 8, 10, 8);
    vlay->setSpacing(6);

    // Row 1: Grid layout + Shared array parameters.
    auto* row1 = new QHBoxLayout;
    row1->setSpacing(8);

    row1->addWidget(new QLabel(QStringLiteral("Сетка:"), bar));
    layoutGroup_ = new QButtonGroup(bar);
    layoutGroup_->setExclusive(true);
    const struct {
        RaceLayout mode;
        const char* label;
    } layouts[] = {
        {RaceLayout::Grid1x2, "1×2"},
        {RaceLayout::Grid1x4, "1×4"},
        {RaceLayout::Grid2x2, "2×2"},
    };
    for (const auto& item : layouts) {
        auto* btn = new QPushButton(QString::fromUtf8(item.label), bar);
        btn->setCheckable(true);
        btn->setMinimumWidth(46);
        btn->setChecked(item.mode == layout_);
        layoutGroup_->addButton(btn, static_cast<int>(item.mode));
        row1->addWidget(btn);
    }

    row1->addSpacing(6);
    row1->addWidget(new QLabel(QStringLiteral("Размер n:"), bar));
    sizeSpin_ = new QSpinBox(bar);
    sizeSpin_->setRange(kMinRaceSize, kMaxRaceSize);
    sizeSpin_->setValue(40);
    sizeSpin_->setFixedWidth(74);
    row1->addWidget(sizeSpin_);

    row1->addWidget(new QLabel(QStringLiteral("Распределение:"), bar));
    distCombo_ = new QComboBox(bar);
    for (ArrayDistribution d : kAllDistributions) {
        distCombo_->addItem(distributionName(d), static_cast<int>(d));
    }
    distCombo_->setMinimumContentsLength(14);
    distCombo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    row1->addWidget(distCombo_, 1);

    row1->addWidget(new QLabel(QStringLiteral("Мин:"), bar));
    minSpin_ = new QSpinBox(bar);
    minSpin_->setRange(-100000, 100000);
    minSpin_->setValue(-25);
    minSpin_->setFixedWidth(78);
    row1->addWidget(minSpin_);

    row1->addWidget(new QLabel(QStringLiteral("Макс:"), bar));
    maxSpin_ = new QSpinBox(bar);
    maxSpin_->setRange(-100000, 100000);
    maxSpin_->setValue(75);
    maxSpin_->setFixedWidth(78);
    row1->addWidget(maxSpin_);

    row1->addWidget(new QLabel(QStringLiteral("Seed:"), bar));
    seedSpin_ = new QSpinBox(bar);
    seedSpin_->setRange(0, 2147483647);
    seedSpin_->setValue(42);
    seedSpin_->setFixedWidth(86);
    row1->addWidget(seedSpin_);

    auto* diceBtn = new QToolButton(bar);
    diceBtn->setObjectName(QStringLiteral("iconBtn"));
    diceBtn->setIcon(QIcon(QStringLiteral(":/icons/dice.svg")));
    diceBtn->setIconSize(QSize(16, 16));
    diceBtn->setFixedSize(28, 28);
    diceBtn->setToolTip(QStringLiteral("Случайный seed"));
    row1->addWidget(diceBtn);

    auto* genBtn = new QPushButton(QStringLiteral("Сгенерировать"), bar);
    genBtn->setProperty("accent", true);
    row1->addWidget(genBtn);
    vlay->addLayout(row1);

    // Row 2: Playback controls + Speed + Race status.
    auto* row2 = new QHBoxLayout;
    row2->setSpacing(8);

    playBtn_ = new QPushButton(QStringLiteral("Старт"), bar);
    playBtn_->setProperty("accent", true);
    playBtn_->setMinimumWidth(88);
    stepBtn_ = new QPushButton(QStringLiteral("Шаг вперёд ▶"), bar);
    resetBtn_ = new QPushButton(QStringLiteral("Сброс"), bar);

    speedSlider_ = new QSlider(Qt::Horizontal, bar);
    speedSlider_->setRange(0, 100);
    speedSlider_->setValue(55);
    speedSlider_->setMinimumWidth(140);
    speedSlider_->setMaximumWidth(260);
    speedLabel_ = new QLabel(bar);
    speedLabel_->setMinimumWidth(92);

    summaryLabel_ = new QLabel(QStringLiteral("Готово к старту"), bar);
    summaryLabel_->setObjectName(QStringLiteral("hint"));
    summaryLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    row2->addWidget(playBtn_);
    row2->addWidget(stepBtn_);
    row2->addWidget(resetBtn_);
    row2->addSpacing(10);
    row2->addWidget(new QLabel(QStringLiteral("Скорость:"), bar));
    row2->addWidget(speedSlider_, 1);
    row2->addWidget(speedLabel_);
    row2->addStretch(1);
    row2->addWidget(summaryLabel_);
    vlay->addLayout(row2);

    connect(layoutGroup_, &QButtonGroup::idClicked, this, &RaceWidget::onLayoutChanged);
    connect(genBtn, &QPushButton::clicked, this, &RaceWidget::onGenerate);
    connect(diceBtn, &QToolButton::clicked, this, &RaceWidget::onRandomSeed);
    connect(playBtn_, &QPushButton::clicked, this, &RaceWidget::onPlayPause);
    connect(stepBtn_, &QPushButton::clicked, this, &RaceWidget::onStepForward);
    connect(resetBtn_, &QPushButton::clicked, this, &RaceWidget::onReset);
    connect(speedSlider_, &QSlider::valueChanged, this, &RaceWidget::onSpeedChanged);
    onSpeedChanged();
    return bar;
}

void RaceWidget::buildLaneCard(int index) {
    Lane& lane = lanes_[static_cast<std::size_t>(index)];
    lane.card = new QFrame(this);
    lane.card->setObjectName(QStringLiteral("raceCard"));

    auto* lay = new QVBoxLayout(lane.card);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(6);

    // Header: algorithm picker + finish place badge.
    auto* head = new QHBoxLayout;
    head->setSpacing(6);
    lane.algoCombo = new QComboBox(lane.card);
    lane.algoCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    lane.algoCombo->setMinimumContentsLength(10);

    const auto algos = AlgorithmRegistry::investigated();
    for (std::size_t i = 0; i < algos.size(); ++i) {
        lane.algoCombo->addItem(qs(algos[i]->name()), static_cast<int>(i));
    }
    constexpr std::string_view kDefaultIds[kMaxLanes] = {"bubble", "insertion", "merge", "quick"};
    lane.algoCombo->setCurrentIndex(findAlgoIndex(kDefaultIds[index], index));

    lane.placeBadge = new QLabel(lane.card);
    lane.placeBadge->setAlignment(Qt::AlignCenter);
    lane.placeBadge->setMinimumWidth(78);
    lane.placeBadge->hide();

    head->addWidget(lane.algoCombo, 1);
    head->addWidget(lane.placeBadge);
    lay->addLayout(head);

    // Visual canvas reusing BarRenderer in compact mode.
    lane.canvas = new VisualCanvas(lane.card);
    lane.canvas->setCompactMode(true);
    lane.canvas->setRenderer(barRenderer_.get());
    lane.canvas->setLog(&lane.log);
    lane.canvas->setThemePalette(palette_);
    lay->addWidget(lane.canvas, 1);

    // Progress bar.
    lane.progress = new QProgressBar(lane.card);
    lane.progress->setRange(0, 1000);
    lane.progress->setValue(0);
    lane.progress->setTextVisible(false);
    lay->addWidget(lane.progress);

    // Compact counters footer.
    auto* foot = new QHBoxLayout;
    foot->setSpacing(10);
    lane.compareLabel = new QLabel(QStringLiteral("Сравн.: 0"), lane.card);
    lane.compareLabel->setObjectName(QStringLiteral("hint"));
    lane.swapLabel = new QLabel(QStringLiteral("Перест.: 0"), lane.card);
    lane.swapLabel->setObjectName(QStringLiteral("hint"));
    lane.stepLabel = new QLabel(QStringLiteral("Шаг: 0 / 0"), lane.card);
    lane.stepLabel->setObjectName(QStringLiteral("hint"));
    lane.stepLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    foot->addWidget(lane.compareLabel);
    foot->addWidget(lane.swapLabel);
    foot->addStretch(1);
    foot->addWidget(lane.stepLabel);
    lay->addLayout(foot);

    connect(lane.algoCombo, &QComboBox::currentIndexChanged, this,
            [this, index](int) { onLaneAlgorithmChanged(index); });
}

void RaceWidget::applyGridLayout() {
    while (grid_->count() > 0) {
        grid_->takeAt(0);
    }
    for (int r = 0; r < 2; ++r) grid_->setRowStretch(r, 0);
    for (int c = 0; c < 4; ++c) grid_->setColumnStretch(c, 0);

    const int active = activeLaneCount();
    for (int i = 0; i < kMaxLanes; ++i) {
        lanes_[static_cast<std::size_t>(i)].card->setVisible(i < active);
    }

    switch (layout_) {
        case RaceLayout::Grid1x2:
            grid_->addWidget(lanes_[0].card, 0, 0);
            grid_->addWidget(lanes_[1].card, 0, 1);
            grid_->setRowStretch(0, 1);
            grid_->setColumnStretch(0, 1);
            grid_->setColumnStretch(1, 1);
            break;
        case RaceLayout::Grid1x4:
            for (int i = 0; i < 4; ++i) {
                grid_->addWidget(lanes_[static_cast<std::size_t>(i)].card, 0, i);
                grid_->setColumnStretch(i, 1);
            }
            grid_->setRowStretch(0, 1);
            break;
        case RaceLayout::Grid2x2:
            grid_->addWidget(lanes_[0].card, 0, 0);
            grid_->addWidget(lanes_[1].card, 0, 1);
            grid_->addWidget(lanes_[2].card, 1, 0);
            grid_->addWidget(lanes_[3].card, 1, 1);
            grid_->setRowStretch(0, 1);
            grid_->setRowStretch(1, 1);
            grid_->setColumnStretch(0, 1);
            grid_->setColumnStretch(1, 1);
            break;
    }
}

void RaceWidget::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    for (Lane& lane : lanes_) {
        if (lane.canvas != nullptr) {
            lane.canvas->setThemePalette(palette);
        }
        updatePlaceBadgeStyle(lane);
    }
}

void RaceWidget::pauseRace() { setPlaying(false); }

int RaceWidget::activeLaneCount() const noexcept {
    return layout_ == RaceLayout::Grid1x2 ? 2 : 4;
}

bool RaceWidget::allActiveFinished() const noexcept {
    const int n = activeLaneCount();
    for (int i = 0; i < n; ++i) {
        if (!lanes_[static_cast<std::size_t>(i)].log.atEnd()) return false;
    }
    return true;
}

double RaceWidget::stepsPerSecond() const {
    return std::pow(2.0, speedSlider_->value() / 10.0);  // 1 .. 1024 steps/s
}

ISortAlgorithm* RaceWidget::algorithmForLane(int index) const {
    const auto algos = AlgorithmRegistry::investigated();
    const auto idx = static_cast<std::size_t>(
        std::max(0, lanes_[static_cast<std::size_t>(index)].algoCombo->currentData().toInt()));
    return idx < algos.size() ? algos[idx] : nullptr;
}

void RaceWidget::onLayoutChanged(int layoutId) {
    setPlaying(false);
    layout_ = static_cast<RaceLayout>(std::clamp(layoutId, 0, 2));
    applyGridLayout();
    rebuildAllLanes();
}

void RaceWidget::onGenerate() {
    setPlaying(false);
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
        const std::vector<int> values = ArrayGenerator::generateValues(cfg);
        initial_ = ArrayGenerator::toItems(values);
        const auto [mn, mx] = std::minmax_element(values.begin(), values.end());
        minValue_ = values.empty() ? 0 : *mn;
        maxValue_ = values.empty() ? 0 : *mx;
        for (Lane& lane : lanes_) {
            lane.canvas->setValueRange(minValue_, maxValue_);
        }
        rebuildAllLanes();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Генерация"), QString::fromUtf8(e.what()));
    }
}

void RaceWidget::onRandomSeed() {
    seedSpin_->setValue(QRandomGenerator::global()->bounded(1, 1'000'000));
    onGenerate();
}

void RaceWidget::onLaneAlgorithmChanged(int index) {
    setPlaying(false);
    recordLane(index);
    rewindAllLanes();
    refreshAllLanes();
}

void RaceWidget::rebuildAllLanes() {
    const int active = activeLaneCount();
    for (int i = 0; i < active; ++i) {
        recordLane(i);
    }
    rewindAllLanes();
    refreshAllLanes();
}

void RaceWidget::recordLane(int index) {
    Lane& lane = lanes_[static_cast<std::size_t>(index)];
    ISortAlgorithm* algo = algorithmForLane(index);
    if (algo == nullptr || initial_.empty()) {
        lane.log.clear();
        lane.totalMajorSteps = 0;
        lane.majorStepsDone = 0;
        lane.finishPlace = 0;
        return;
    }

    // Identical independent copy of the source array for this lane.
    std::vector<SortItem> work = initial_;
    SortConfig cfg;
    cfg.seed = static_cast<std::uint64_t>(seedSpin_->value());
    SortMetrics metrics;
    lane.log.begin(work);
    algo->runVisual(work, cfg, lane.log, metrics);
    lane.log.rewind();

    std::size_t majors = 0;
    for (const SortEvent& e : lane.log.events()) {
        if (isMajorEvent(e)) ++majors;
    }
    lane.totalMajorSteps = majors;
    lane.majorStepsDone = 0;
    lane.finishPlace = 0;
}

void RaceWidget::rewindAllLanes() {
    finishedCount_ = 0;
    const int active = activeLaneCount();
    for (int i = 0; i < active; ++i) {
        Lane& lane = lanes_[static_cast<std::size_t>(i)];
        lane.log.rewind();
        lane.majorStepsDone = 0;
        lane.finishPlace = 0;
    }
}

bool RaceWidget::advanceLaneMajorStep(Lane& lane) {
    if (lane.log.atEnd()) return false;
    while (!lane.log.atEnd()) {
        lane.log.stepForward();
        const SortEvent* e = lane.log.lastApplied();
        if (e != nullptr && isMajorEvent(*e)) {
            ++lane.majorStepsDone;
            break;
        }
    }
    // Consume trailing metadata events (MarkSorted / HighlightLine) right after the final major
    // step so an algorithm finishes cleanly on the exact step it completes sorting.
    while (!lane.log.atEnd()) {
        const SortEvent& next = lane.log.events()[lane.log.cursor()];
        if (isMajorEvent(next)) break;
        lane.log.stepForward();
    }
    if (lane.log.atEnd() && lane.finishPlace == 0) {
        lane.finishPlace = ++finishedCount_;
    }
    return true;
}

void RaceWidget::updatePlaceBadgeStyle(Lane& lane) {
    if (lane.placeBadge == nullptr) return;
    if (lane.finishPlace <= 0) {
        lane.placeBadge->hide();
        return;
    }

    const bool dark = palette_.mode == ThemeMode::Dark;
    QColor accentColor;
    switch (lane.finishPlace) {
        case 1: accentColor = palette_.compare; break;  // gold/amber
        case 2: accentColor = palette_.sorted; break;   // emerald
        case 3: accentColor = palette_.accent; break;   // indigo
        default: accentColor = palette_.textMuted; break;
    }
    const QColor bg = withAlpha(accentColor, dark ? 52 : 34);
    const QColor fg = dark ? accentColor.lighter(120) : accentColor.darker(135);

    lane.placeBadge->setText(placeText(lane.finishPlace));
    lane.placeBadge->setStyleSheet(
        QStringLiteral("QLabel { background: rgba(%1,%2,%3,%4); color: %5; "
                       "border: 1px solid %6; border-radius: 10px; padding: 2px 8px; "
                       "font-size: 11px; font-weight: 700; }")
            .arg(bg.red())
            .arg(bg.green())
            .arg(bg.blue())
            .arg(bg.alpha())
            .arg(fg.name(), accentColor.name()));
    lane.placeBadge->show();
}

void RaceWidget::refreshLane(Lane& lane) {
    Activity act = Activity::None;
    if (!lane.log.atStart() && !lane.log.atEnd()) {
        const auto events = lane.log.events();
        const std::size_t cursor = lane.log.cursor();
        for (std::size_t k = 0; k < static_cast<std::size_t>(kEventsLookback) && k < cursor; ++k) {
            const SortEvent& e = events[cursor - 1 - k];
            if (e.type == SortEventType::Compare) {
                act = Activity::Compare;
                break;
            }
            if (e.type == SortEventType::Swap) {
                act = Activity::Swap;
                break;
            }
            if (e.type == SortEventType::Write) {
                act = Activity::Write;
                break;
            }
        }
    }
    lane.canvas->setActivity(act);
    lane.canvas->update();

    const VisualState& s = lane.log.state();
    lane.compareLabel->setText(QStringLiteral("Сравн.: %1").arg(s.comparisons));
    lane.swapLabel->setText(QStringLiteral("Перест.: %1").arg(s.swaps));

    const std::size_t totalSteps = lane.totalMajorSteps > 0 ? lane.totalMajorSteps : lane.log.size();
    const std::size_t curStep =
        lane.totalMajorSteps > 0 ? std::min(lane.majorStepsDone, lane.totalMajorSteps)
                                 : lane.log.cursor();
    lane.stepLabel->setText(QStringLiteral("Шаг: %1 / %2").arg(curStep).arg(totalSteps));

    const int pct =
        (lane.log.empty() || lane.log.atEnd())
            ? (lane.log.empty() ? 0 : 1000)
            : static_cast<int>(std::clamp(
                  static_cast<double>(lane.log.cursor()) / static_cast<double>(lane.log.size()) * 1000.0,
                  0.0, 1000.0));
    lane.progress->setValue(pct);

    const bool finished = !lane.log.empty() && lane.log.atEnd();
    if (lane.progress->property("finished").toBool() != finished) {
        lane.progress->setProperty("finished", finished);
        lane.progress->style()->unpolish(lane.progress);
        lane.progress->style()->polish(lane.progress);
    }

    updatePlaceBadgeStyle(lane);
}

void RaceWidget::refreshAllLanes() {
    const int active = activeLaneCount();
    for (int i = 0; i < active; ++i) {
        refreshLane(lanes_[static_cast<std::size_t>(i)]);
    }
    updateSummary();
    updateControls();
}

void RaceWidget::updateSummary() {
    const int active = activeLaneCount();
    if (finishedCount_ == 0) {
        bool anyMoved = false;
        for (int i = 0; i < active; ++i) {
            if (!lanes_[static_cast<std::size_t>(i)].log.atStart()) {
                anyMoved = true;
                break;
            }
        }
        summaryLabel_->setText(anyMoved ? QStringLiteral("Гонка идёт · n = %1").arg(initial_.size())
                                        : QStringLiteral("Готово к старту · n = %1").arg(initial_.size()));
    } else if (finishedCount_ >= active) {
        summaryLabel_->setText(QStringLiteral("Гонка завершена (%1 / %1)").arg(active));
    } else {
        summaryLabel_->setText(
            QStringLiteral("Финишировали: %1 / %2").arg(finishedCount_).arg(active));
    }
}

void RaceWidget::updateControls() {
    const bool hasData = !initial_.empty();
    const bool allDone = allActiveFinished();
    bool anyMoved = false;
    const int active = activeLaneCount();
    for (int i = 0; i < active; ++i) {
        if (!lanes_[static_cast<std::size_t>(i)].log.atStart()) {
            anyMoved = true;
            break;
        }
    }
    playBtn_->setEnabled(hasData);
    stepBtn_->setEnabled(hasData && !allDone);
    resetBtn_->setEnabled(hasData && anyMoved);
}

void RaceWidget::setPlaying(bool playing) {
    playing_ = playing;
    if (playing_) {
        timer_.start(timerIntervalFor(stepsPerSecond()));
    } else {
        timer_.stop();
    }
    playBtn_->setText(playing_ ? QStringLiteral("Пауза") : QStringLiteral("Старт"));
    updateControls();
}

void RaceWidget::onSpeedChanged() {
    const double rate = stepsPerSecond();
    speedLabel_->setText(QStringLiteral("%1 шаг./с").arg(rate, 0, 'f', rate < 10.0 ? 1 : 0));
    if (timer_.isActive()) {
        timer_.setInterval(timerIntervalFor(rate));
    }
}

void RaceWidget::onPlayPause() {
    if (playing_) {
        setPlaying(false);
        return;
    }
    if (initial_.empty()) return;
    if (allActiveFinished()) {
        rewindAllLanes();
        refreshAllLanes();
    }
    setPlaying(true);
}

void RaceWidget::onStepForward() {
    setPlaying(false);
    const int active = activeLaneCount();
    for (int i = 0; i < active; ++i) {
        advanceLaneMajorStep(lanes_[static_cast<std::size_t>(i)]);
    }
    refreshAllLanes();
}

void RaceWidget::onReset() {
    setPlaying(false);
    rewindAllLanes();
    refreshAllLanes();
}

void RaceWidget::onTick() {
    const int steps = stepsPerTickFor(stepsPerSecond());
    const int active = activeLaneCount();
    for (int s = 0; s < steps; ++s) {
        bool progressed = false;
        for (int i = 0; i < active; ++i) {
            if (advanceLaneMajorStep(lanes_[static_cast<std::size_t>(i)])) {
                progressed = true;
            }
        }
        if (!progressed) break;
    }
    refreshAllLanes();
    if (allActiveFinished()) {
        setPlaying(false);
    }
}

void RaceWidget::showPreview(RaceLayout layout, double progressFraction) {
    setPlaying(false);
    if (auto* btn = layoutGroup_->button(static_cast<int>(layout))) {
        QSignalBlocker b(layoutGroup_);
        btn->setChecked(true);
    }
    layout_ = layout;
    applyGridLayout();
    {
        QSignalBlocker b1(sizeSpin_);
        QSignalBlocker b2(distCombo_);
        QSignalBlocker b3(seedSpin_);
        sizeSpin_->setValue(42);
        distCombo_->setCurrentIndex(0);
        seedSpin_->setValue(42);
    }
    onGenerate();

    const int active = activeLaneCount();
    std::size_t maxSteps = 0;
    for (int i = 0; i < active; ++i) {
        maxSteps = std::max(maxSteps, lanes_[static_cast<std::size_t>(i)].totalMajorSteps);
    }
    const auto targetSteps = static_cast<std::size_t>(
        std::clamp(progressFraction, 0.0, 1.0) * static_cast<double>(maxSteps));

    for (std::size_t s = 0; s < targetSteps; ++s) {
        bool progressed = false;
        for (int i = 0; i < active; ++i) {
            if (advanceLaneMajorStep(lanes_[static_cast<std::size_t>(i)])) {
                progressed = true;
            }
        }
        if (!progressed) break;
    }
    refreshAllLanes();
}

bool RaceWidget::selfCheck(QString* error) {
    auto fail = [&](const QString& msg) {
        if (error != nullptr) *error = msg;
        return false;
    };

    const RaceLayout savedLayout = layout_;
    const int savedSize = sizeSpin_->value();

    // Test 2x2 race on a compact array.
    onLayoutChanged(static_cast<int>(RaceLayout::Grid2x2));
    sizeSpin_->setValue(24);
    onGenerate();

    if (activeLaneCount() != 4) {
        return fail(QStringLiteral("RaceWidget: сетка 2×2 должна активировать 4 ячейки"));
    }

    // Verify every lane starts with an identical independent copy of initial_.
    for (int i = 0; i < 4; ++i) {
        const Lane& lane = lanes_[static_cast<std::size_t>(i)];
        if (lane.log.state().items != initial_) {
            return fail(QStringLiteral("RaceWidget: ячейка %1 получила отличный исходный массив").arg(i));
        }
    }

    // Run synchronously to completion (bounded guard prevents any infinite loop).
    int guard = 0;
    while (!allActiveFinished() && guard < 20000) {
        for (int i = 0; i < 4; ++i) {
            advanceLaneMajorStep(lanes_[static_cast<std::size_t>(i)]);
        }
        ++guard;
    }
    if (!allActiveFinished()) {
        return fail(QStringLiteral("RaceWidget: гонка не завершилась за отведённое число шагов"));
    }
    refreshAllLanes();

    // Verify all 4 lanes sorted properly and got distinct places 1..4.
    std::array<bool, 4> seenPlace{false, false, false, false};
    for (int i = 0; i < 4; ++i) {
        const Lane& lane = lanes_[static_cast<std::size_t>(i)];
        const auto& items = lane.log.state().items;
        if (!std::is_sorted(items.begin(), items.end(),
                            [](const SortItem& a, const SortItem& b) { return a.value < b.value; })) {
            return fail(QStringLiteral("RaceWidget: ячейка %1 не отсортировала массив").arg(i));
        }
        if (lane.finishPlace < 1 || lane.finishPlace > 4 || seenPlace[lane.finishPlace - 1]) {
            return fail(QStringLiteral("RaceWidget: некорректное место финиша в ячейке %1").arg(i));
        }
        seenPlace[lane.finishPlace - 1] = true;
    }

    // Verify layout switching (1x2 and 1x4) and rendering.
    if (grab().isNull()) {
        return fail(QStringLiteral("RaceWidget: не удалось отрисовать сетку 2×2"));
    }
    onLayoutChanged(static_cast<int>(RaceLayout::Grid1x2));
    if (activeLaneCount() != 2) {
        return fail(QStringLiteral("RaceWidget: сетка 1×2 должна активировать 2 ячейки"));
    }
    onLayoutChanged(static_cast<int>(RaceLayout::Grid1x4));
    if (activeLaneCount() != 4) {
        return fail(QStringLiteral("RaceWidget: сетка 1×4 должна активировать 4 ячейки"));
    }

    // Restore initial state.
    sizeSpin_->setValue(savedSize);
    onLayoutChanged(static_cast<int>(savedLayout));
    return true;
}
