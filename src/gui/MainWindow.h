#pragma once

#include <QMainWindow>

#include "Theme.h"
#include "VisualizationTab.h"

class BenchmarkTab;
class QComboBox;
class QTabWidget;
class RaceWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    void applyTheme(ThemeMode mode);
    [[nodiscard]] ThemeMode themeMode() const noexcept { return mode_; }

    // `SortLab.exe --smoke-test`: full headless check of the visualizer pipeline.
    [[nodiscard]] bool runSelfCheck(QString* error);

    // `SortLab.exe --screenshot`: puts the visualizer into a reproducible state for a snapshot.
    void showPreview(const PreviewOptions& opts);

private:
    QTabWidget* tabs_ = nullptr;
    QComboBox* themeCombo_ = nullptr;
    VisualizationTab* visualization_ = nullptr;
    RaceWidget* race_ = nullptr;
    BenchmarkTab* benchmark_ = nullptr;
    ThemeMode mode_ = ThemeMode::Dark;
};
