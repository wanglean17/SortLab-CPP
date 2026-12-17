#include "MainWindow.h"

#include <memory>

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>

#include "BenchmarkTab.h"
#include "LearnTab.h"
#include "RaceWidget.h"
#include "VisualizationTab.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("SortLab v1.0.1 — лаборатория алгоритмов сортировки"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon.svg")));

    tabs_ = new QTabWidget(this);
    visualization_ = new VisualizationTab(tabs_);
    race_ = new RaceWidget(tabs_);
    benchmark_ = new BenchmarkTab(tabs_);
    learn_ = new LearnTab(tabs_);

    tabs_->addTab(visualization_, QStringLiteral("Визуализация"));
    tabs_->addTab(race_, QStringLiteral("Гонка алгоритмов"));
    tabs_->addTab(benchmark_, QStringLiteral("Бенчмаркинг"));
    tabs_->addTab(learn_, QStringLiteral("Обучение"));

    tabs_->setTabToolTip(
        0, QStringLiteral("Пошаговая визуализация с машиной времени O(1), рентгеном кода и сонификацией"));
    tabs_->setTabToolTip(
        1, QStringLiteral("Синхронное сравнение 2–4 алгоритмов на идентичных входных данных"));
    tabs_->setTabToolTip(
        2, QStringLiteral("Асинхронные замеры времени, операций, памяти, МНК Big-O и экспорт CSV/HTML"));
    tabs_->setTabToolTip(
        3, QStringLiteral("Справочник по 17 алгоритмам, сравнительная матрица и мини-тест для самопроверки"));

    // Theme switch & About button in the tab bar corner.
    auto* corner = new QWidget(tabs_);
    auto* cornerLay = new QHBoxLayout(corner);
    cornerLay->setContentsMargins(0, 0, 4, 4);
    cornerLay->setSpacing(6);
    cornerLay->addWidget(new QLabel(QStringLiteral("Тема:"), corner));
    themeCombo_ = new QComboBox(corner);
    themeCombo_->addItem(QStringLiteral("Светлая"), static_cast<int>(ThemeMode::Light));
    themeCombo_->addItem(QStringLiteral("Тёмная"), static_cast<int>(ThemeMode::Dark));
    themeCombo_->setToolTip(QStringLiteral("Переключить светлую / тёмную тему интерфейса"));
    cornerLay->addWidget(themeCombo_);

    aboutBtn_ = new QPushButton(QStringLiteral("О программе"), corner);
    aboutBtn_->setToolTip(QStringLiteral("Сведения о SortLab v1.0.1 и авторах проекта (F1)"));
    connect(aboutBtn_, &QPushButton::clicked, this, &MainWindow::showAboutDialog);
    cornerLay->addWidget(aboutBtn_);

    tabs_->setCornerWidget(corner, Qt::TopRightCorner);

    auto* helpShortcut = new QShortcut(QKeySequence::HelpContents, this);
    connect(helpShortcut, &QShortcut::activated, this, &MainWindow::showAboutDialog);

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
        if (index != 3) learn_->pauseGuess();
    });
    connect(learn_, &LearnTab::openInVisualizerRequested, this, [this](const QString& algoId) {
        if (visualization_->selectAlgorithmById(algoId)) {
            tabs_->setCurrentWidget(visualization_);
        }
    });

    resize(1280, 780);
    setMinimumSize(980, 620);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    visualization_->silenceAudio();
    race_->pauseRace();
    learn_->pauseGuess();
    benchmark_->cancelAndWait();
    QMainWindow::closeEvent(event);
}

void MainWindow::applyTheme(ThemeMode mode) {
    mode_ = mode;
    const ThemePalette palette = Theme::paletteFor(mode);
    QApplication::setPalette(Theme::makeQPalette(palette));
    qApp->setStyleSheet(Theme::makeStyleSheet(palette));
    visualization_->setThemePalette(palette);
    race_->setThemePalette(palette);
    benchmark_->setThemePalette(palette);
    learn_->setThemePalette(palette);

    const int idx = themeCombo_->findData(static_cast<int>(mode));
    if (idx >= 0 && idx != themeCombo_->currentIndex()) {
        QSignalBlocker b(themeCombo_);
        themeCombo_->setCurrentIndex(idx);
    }
}

QDialog* MainWindow::createAboutDialog() {
    auto* dlg = new QDialog(this);
    dlg->setWindowTitle(QStringLiteral("О программе — SortLab v1.0.1"));
    dlg->setWindowIcon(windowIcon());
    dlg->setMinimumWidth(520);
    dlg->setMaximumWidth(580);

    const ThemePalette pal = Theme::paletteFor(mode_);

    auto* root = new QVBoxLayout(dlg);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    // Header row: icon + title + version
    auto* headRow = new QHBoxLayout();
    headRow->setSpacing(14);
    auto* iconLbl = new QLabel(dlg);
    iconLbl->setPixmap(QIcon(QStringLiteral(":/icons/app-icon.svg")).pixmap(52, 52));
    iconLbl->setFixedSize(56, 56);
    headRow->addWidget(iconLbl);

    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    auto* appTitle = new QLabel(QStringLiteral("SortLab v1.0.1"), dlg);
    QFont tf = appTitle->font();
    tf.setPointSize(16);
    tf.setBold(true);
    appTitle->setFont(tf);
    auto* appSub = new QLabel(
        QStringLiteral("Интерактивная лаборатория алгоритмов сортировки: визуализация, бенчмаркинг и обучение"),
        dlg);
    appSub->setObjectName(QStringLiteral("hint"));
    appSub->setWordWrap(true);
    titleCol->addWidget(appTitle);
    titleCol->addWidget(appSub);
    headRow->addLayout(titleCol, 1);
    root->addLayout(headRow);

    // Capabilities card
    auto* featCard = new QFrame(dlg);
    featCard->setObjectName(QStringLiteral("aboutCard"));
    auto* featLay = new QVBoxLayout(featCard);
    featLay->setContentsMargins(14, 10, 14, 10);
    auto* featLbl = new QLabel(featCard);
    featLbl->setWordWrap(true);
    featLbl->setTextFormat(Qt::RichText);
    featLbl->setText(
        QStringLiteral(
            "<div style='line-height:1.42;'>"
            "<p style='color:%1; font-weight:700; font-size:11px; margin-top:0px; margin-bottom:8px;'>"
            "КЛЮЧЕВЫЕ ВОЗМОЖНОСТИ</p>"
            "• <b>Визуализация:</b> 15 алгоритмов, обратимый EventLog за O(1), 4 режима рендера "
            "(столбцы, SVG-спрайты, спектр, Image Sort), рентген псевдокода/C++ и PCM-сонификация.<br>"
            "• <b>Гонка алгоритмов:</b> синхронное сравнение 2 или 4 алгоритмов на идентичном массиве.<br>"
            "• <b>Бенчмаркинг:</b> 15 алгоритмов + 2 эталона STL, графики QPainter (Linear / Log-Log / Speedup / Memory), "
            "МНК-аппроксимация Big-O (R²), экспорт в CSV и самодостаточный HTML.<br>"
            "• <b>Обучение и CLI:</b> подробный справочник, сравнительная матрица, мини-тест и утилита <code>sortlab_cli</code>."
            "</div>")
            .arg(pal.accent.name()));
    featLay->addWidget(featLbl);
    root->addWidget(featCard);

    // Tech stack card
    auto* stackCard = new QFrame(dlg);
    stackCard->setObjectName(QStringLiteral("aboutCard"));
    auto* stackLay = new QVBoxLayout(stackCard);
    stackLay->setContentsMargins(14, 10, 14, 10);
    auto* stackLbl = new QLabel(stackCard);
    stackLbl->setWordWrap(true);
    stackLbl->setTextFormat(Qt::RichText);
    stackLbl->setText(
        QStringLiteral(
            "<div style='line-height:1.42;'>"
            "<p style='color:%1; font-weight:700; font-size:11px; margin-top:0px; margin-bottom:8px;'>"
            "ТЕХНОЛОГИЧЕСКИЙ СТЕК</p>"
            "<b>C++20</b> (x64 MSVC, /W4, /utf-8, изолированное ядро без Qt)  •  "
            "<b>Qt 6.12.1</b> (Widgets, Svg, Concurrent, Multimedia)  •  "
            "<b>CMake &amp; Ninja</b>  •  <b>GoogleTest v1.15.2</b>"
            "</div>")
            .arg(pal.sorted.name()));
    stackLay->addWidget(stackLbl);
    root->addWidget(stackCard);

    // Team roles card
    auto* teamCard = new QFrame(dlg);
    teamCard->setObjectName(QStringLiteral("aboutCard"));
    auto* teamLay = new QVBoxLayout(teamCard);
    teamLay->setContentsMargins(14, 10, 14, 10);
    auto* teamLbl = new QLabel(teamCard);
    teamLbl->setWordWrap(true);
    teamLbl->setTextFormat(Qt::RichText);
    teamLbl->setText(
        QStringLiteral(
            "<div style='line-height:1.48;'>"
            "<p style='color:%1; font-weight:700; font-size:11px; margin-top:0px; margin-bottom:8px;'>"
            "КОМАНДА РАЗРАБОТЧИКОВ</p>"
            "• <b>М. Рзаев</b> — архитектура и бенчмаркинг<br>"
            "• <b>К. Балакин</b> — ядро, алгоритмы и тесты<br>"
            "• <b>Е. Авдошин</b> — GUI, визуализация и UX"
            "</div>")
            .arg(pal.accent.name()));
    teamLay->addWidget(teamLbl);
    root->addWidget(teamCard);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    auto* closeBtn = new QPushButton(QStringLiteral("Закрыть"), dlg);
    closeBtn->setProperty("accent", true);
    closeBtn->setDefault(true);
    connect(closeBtn, &QPushButton::clicked, dlg, &QDialog::accept);
    btnRow->addWidget(closeBtn);
    root->addLayout(btnRow);

    return dlg;
}

void MainWindow::showAboutDialog() {
    std::unique_ptr<QDialog> dlg(createAboutDialog());
    dlg->exec();
}

bool MainWindow::saveAboutScreenshot(const QString& path) {
    std::unique_ptr<QDialog> dlg(createAboutDialog());
    dlg->adjustSize();
    return dlg->grab().save(path);
}

bool MainWindow::runSelfCheck(QString* error) {
    if (!visualization_->selfCheck(error)) return false;
    if (!race_->selfCheck(error)) return false;
    if (!benchmark_->selfCheck(error)) return false;
    if (!learn_->selfCheck(error)) return false;

    // Verify cross-tab jump: LearnTab -> "Открыть в Визуализации" -> selects algorithm on Tab 0
    tabs_->setCurrentWidget(learn_);
    if (!learn_->selectAlgorithmInGuide(QStringLiteral("tim"))) {
        if (error != nullptr) *error = QStringLiteral("LearnTab: не удалось выбрать алгоритм tim");
        return false;
    }
    learn_->triggerOpenInVisualizer();
    if (tabs_->currentWidget() != visualization_ ||
        visualization_->currentAlgorithmId() != QStringLiteral("tim")) {
        if (error != nullptr) {
            *error = QStringLiteral("MainWindow: кнопка «Открыть в Визуализации» не выбрала tim");
        }
        return false;
    }

    // Verify About dialog construction & rendering without blocking modal exec()
    {
        std::unique_ptr<QDialog> about(createAboutDialog());
        about->adjustSize();
        if (about->grab().isNull()) {
            if (error != nullptr) *error = QStringLiteral("MainWindow: диалог «О программе» не отрисовался");
            return false;
        }
    }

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
        bOpts.preset = opts.benchPreset;
        bOpts.sizesText = opts.benchSizes;
        bOpts.sortColumn = opts.benchSortCol;
        benchmark_->showPreview(bOpts);
    } else if (opts.tabIndex == 3) {
        tabs_->setCurrentWidget(learn_);
        LearnPreviewOptions lOpts;
        lOpts.subTab = opts.learnSubTab;
        lOpts.algoId = opts.algoId;
        learn_->showPreview(lOpts);
    } else {
        tabs_->setCurrentWidget(visualization_);
        visualization_->showPreview(opts);
    }
}
