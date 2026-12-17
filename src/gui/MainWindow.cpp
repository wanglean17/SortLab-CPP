#include "MainWindow.h"

#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSettings>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>

#include "BenchmarkTab.h"
#include "RaceWidget.h"
#include "VisualizationTab.h"

namespace {

QWidget* makeStubTab(const QString& title, const QString& hint, QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* lay = new QVBoxLayout(page);
    lay->addStretch(1);
    auto* t = new QLabel(title, page);
    t->setObjectName(QStringLiteral("stubTitle"));
    t->setAlignment(Qt::AlignCenter);
    auto* h = new QLabel(hint, page);
    h->setObjectName(QStringLiteral("hint"));
    h->setAlignment(Qt::AlignCenter);
    lay->addWidget(t);
    lay->addWidget(h);
    lay->addStretch(1);
    return page;
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("SortLab — лаборатория алгоритмов сортировки"));

    tabs_ = new QTabWidget(this);
    visualization_ = new VisualizationTab(tabs_);
    race_ = new RaceWidget(tabs_);
    benchmark_ = new BenchmarkTab(tabs_);
    tabs_->addTab(visualization_, QStringLiteral("Визуализация"));
    tabs_->addTab(race_, QStringLiteral("Гонка алгоритмов"));
    tabs_->addTab(benchmark_, QStringLiteral("Бенчмаркинг"));
    tabs_->addTab(makeStubTab(QStringLiteral("Обучение"),
                              QStringLiteral("Будет реализовано на Этапе 7"), tabs_),
                  QStringLiteral("Обучение"));

    // Theme switch in the tab bar corner.
    auto* corner = new QWidget(tabs_);
    auto* cornerLay = new QHBoxLayout(corner);
    cornerLay->setContentsMargins(0, 0, 4, 4);
    cornerLay->addWidget(new QLabel(QStringLiteral("Тема:"), corner));
    themeCombo_ = new QComboBox(corner);
    themeCombo_->addItem(QStringLiteral("Светлая"), static_cast<int>(ThemeMode::Light));
    themeCombo_->addItem(QStringLiteral("Тёмная"), static_cast<int>(ThemeMode::Dark));
    cornerLay->addWidget(themeCombo_);
    tabs_->setCornerWidget(corner, Qt::TopRightCorner);

    auto* central = new QWidget(this);
    auto* lay = new QVBoxLayout(central);
    lay->setContentsMargins(10, 8, 10, 10);
    lay->addWidget(tabs_);
    setCentralWidget(central);

    const QSettings settings(QStringLiteral("SortLab"), QStringLiteral("SortLab"));
    const auto saved = static_cast<ThemeMode>(
        settings.value(QStringLiteral("theme"), static_cast<int>(ThemeMode::Dark)).toInt());
    applyTheme(saved == ThemeMode::Light ? ThemeMode::Light : ThemeMode::Dark);

    connect(themeCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        const auto mode = static_cast<ThemeMode>(themeCombo_->currentData().toInt());
        applyTheme(mode);
        QSettings s(QStringLiteral("SortLab"), QStringLiteral("SortLab"));
        s.setValue(QStringLiteral("theme"), static_cast<int>(mode));
    });
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index != 0) visualization_->silenceAudio();
        if (index != 1) race_->pauseRace();
    });

    resize(1280, 780);
    setMinimumSize(980, 620);
}

void MainWindow::applyTheme(ThemeMode mode) {
    mode_ = mode;
    const ThemePalette palette = Theme::paletteFor(mode);
    QApplication::setPalette(Theme::makeQPalette(palette));
    qApp->setStyleSheet(Theme::makeStyleSheet(palette));
    visualization_->setThemePalette(palette);
    race_->setThemePalette(palette);
    benchmark_->setThemePalette(palette);

    const int idx = themeCombo_->findData(static_cast<int>(mode));
    if (idx >= 0 && idx != themeCombo_->currentIndex()) {
        QSignalBlocker b(themeCombo_);
        themeCombo_->setCurrentIndex(idx);
    }
}

bool MainWindow::runSelfCheck(QString* error) {
    if (!visualization_->selfCheck(error)) return false;
    if (!race_->selfCheck(error)) return false;
    if (!benchmark_->selfCheck(error)) return false;
    return true;
}

void MainWindow::showPreview(const PreviewOptions& opts) {
    if (opts.tabIndex == 1) {
        tabs_->setCurrentWidget(race_);
        race_->showPreview(static_cast<RaceLayout>(opts.raceLayout), opts.progress);
    } else if (opts.tabIndex == 2) {
        tabs_->setCurrentWidget(benchmark_);
        BenchmarkPreviewOptions bOpts;
        bOpts.subTab = opts.benchSubTab;
        bOpts.logScale = opts.benchLogScale;
        bOpts.refSlopes = opts.benchRefSlopes;
        benchmark_->showPreview(bOpts);
    } else {
        tabs_->setCurrentWidget(visualization_);
        visualization_->showPreview(opts);
    }
}
