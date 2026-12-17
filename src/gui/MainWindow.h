#pragma once

#include <QMainWindow>

#include "Theme.h"

class QComboBox;
class QTabWidget;
class VisualizationTab;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    void applyTheme(ThemeMode mode);
    [[nodiscard]] ThemeMode themeMode() const noexcept { return mode_; }

    // `SortLab.exe --smoke-test`: full headless check of the visualizer pipeline.
    [[nodiscard]] bool runSelfCheck(QString* error);

    // `SortLab.exe --screenshot`: puts the visualizer into a reproducible state for a snapshot.
    void showPreview(int rendererIndex, double progress);

private:
    QTabWidget* tabs_ = nullptr;
    QComboBox* themeCombo_ = nullptr;
    VisualizationTab* visualization_ = nullptr;
    ThemeMode mode_ = ThemeMode::Dark;
};
