#pragma once

#include <QMainWindow>

#include "Theme.h"
#include "VisualizationTab.h"

class BenchmarkTab;
class LearnTab;
class QCloseEvent;
class QComboBox;
class QDialog;
class QPushButton;
class QTabWidget;
class RaceWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    void applyTheme(ThemeMode mode);
    [[nodiscard]] ThemeMode themeMode() const noexcept { return mode_; }

    // `SortLab.exe --smoke-test`: full headless check of all 4 tabs and dialogs.
    [[nodiscard]] bool runSelfCheck(QString* error);

    // `SortLab.exe --screenshot`: puts the window into a reproducible state for a snapshot.
    void showPreview(const PreviewOptions& opts);

    // `SortLab.exe --screenshot ... --tab about`: renders the About dialog into a PNG.
    [[nodiscard]] bool saveAboutScreenshot(const QString& path);

public slots:
    void showAboutDialog();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    [[nodiscard]] QDialog* createAboutDialog();

    QTabWidget* tabs_ = nullptr;
    QComboBox* themeCombo_ = nullptr;
    QPushButton* aboutBtn_ = nullptr;
    VisualizationTab* visualization_ = nullptr;
    RaceWidget* race_ = nullptr;
    BenchmarkTab* benchmark_ = nullptr;
    LearnTab* learn_ = nullptr;
    ThemeMode mode_ = ThemeMode::Dark;
};
