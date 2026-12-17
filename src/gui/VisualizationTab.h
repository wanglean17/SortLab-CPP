#pragma once

#include <memory>
#include <vector>

#include <QString>
#include <QTimer>
#include <QWidget>

#include "Theme.h"
#include "core/EventLog.h"
#include "core/SortTypes.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QFrame;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QSplitter;
class QToolButton;
class VisualCanvas;
class ISortRenderer;
class SpriteRenderer;

namespace sortlab {
class ISortAlgorithm;
}

// "Визуализация" tab: parameters | canvas + Time Machine player + counters | X-ray panel.
class VisualizationTab : public QWidget {
    Q_OBJECT

public:
    explicit VisualizationTab(QWidget* parent = nullptr);
    ~VisualizationTab() override;

    void setThemePalette(const ThemePalette& palette);

    // Headless self-check used by `SortLab.exe --smoke-test`: records every algorithm,
    // verifies the result, walks the whole EventLog back and renders all strategies.
    [[nodiscard]] bool selfCheck(QString* error);

    // Reproducible snapshot state: pick a renderer and jump to a fraction of the recording.
    void showPreview(int rendererIndex, double progress);

private slots:
    void onGenerate();
    void onManualInput();
    void onLoadFile();
    void onAlgorithmChanged();
    void onRendererChanged();
    void onPlayPause();
    void onStepForward();
    void onStepBackward();
    void onReset();
    void onTick();
    void onTimelineMoved(int position);
    void onSpeedChanged();
    void onCodeModeChanged();
    void onToggleXray(bool visible);

private:
    void buildUi();
    QWidget* buildParamsPanel();
    QWidget* buildCenterPanel();
    QWidget* buildXrayPanel();

    void setItemsFromValues(const std::vector<int>& values);
    void rebuildRecording();
    void refresh();
    void updateCounters();
    void setCodeText();
    void highlightCodeLine();
    void updateLegend();
    void updateBanner();
    void updateContextRows();
    void updateTimelineRange();
    void updateButtons();
    void setPlaying(bool playing);
    [[nodiscard]] sortlab::ISortAlgorithm* currentAlgorithm() const;
    [[nodiscard]] ISortRenderer* currentRenderer() const;

    // Player primitives (group events so that one tick = one visible step).
    bool advanceForward(bool animate, int animationMs);
    bool retreatBackward(bool animate, int animationMs);
    void refreshActivity();
    [[nodiscard]] double stepsPerSecond() const;

    // data
    std::vector<sortlab::SortItem> initial_;
    sortlab::EventLog log_;
    sortlab::SortMetrics metrics_;
    int minValue_ = 0;
    int maxValue_ = 0;
    bool bannerDismissed_ = false;
    bool updatingUi_ = false;
    bool playing_ = false;
    int lastCodeMode_ = 0;
    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    QTimer timer_;

    // renderers (strategies)
    std::unique_ptr<ISortRenderer> barRenderer_;
    std::unique_ptr<SpriteRenderer> spriteRenderer_;
    std::unique_ptr<ISortRenderer> scatterRenderer_;

    // parameters
    QComboBox* algoCombo_ = nullptr;
    QComboBox* pivotCombo_ = nullptr;
    QComboBox* gapCombo_ = nullptr;
    QLabel* algoInfo_ = nullptr;
    QFormLayout* algoForm_ = nullptr;
    QComboBox* distCombo_ = nullptr;
    QSpinBox* sizeSpin_ = nullptr;
    QSpinBox* minSpin_ = nullptr;
    QSpinBox* maxSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QComboBox* rendererCombo_ = nullptr;
    QComboBox* spriteCombo_ = nullptr;
    QCheckBox* stabilityCheck_ = nullptr;
    QFormLayout* viewForm_ = nullptr;

    // center
    QFrame* banner_ = nullptr;
    QLabel* bannerLabel_ = nullptr;
    VisualCanvas* canvas_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QPushButton* backBtn_ = nullptr;
    QPushButton* forwardBtn_ = nullptr;
    QPushButton* resetBtn_ = nullptr;
    QSlider* timeline_ = nullptr;
    QLabel* stepLabel_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QToolButton* xrayToggle_ = nullptr;
    QLabel* compareValue_ = nullptr;
    QLabel* swapValue_ = nullptr;
    QLabel* accessValue_ = nullptr;
    QLabel* memoryValue_ = nullptr;

    // x-ray
    QSplitter* splitter_ = nullptr;
    QWidget* xrayPanel_ = nullptr;
    QLabel* xrayTitle_ = nullptr;
    QPushButton* pseudoBtn_ = nullptr;
    QPushButton* cppBtn_ = nullptr;
    QButtonGroup* codeGroup_ = nullptr;
    QPlainTextEdit* codeView_ = nullptr;
    QLabel* legendLabel_ = nullptr;
    int xrayWidth_ = 330;
};
