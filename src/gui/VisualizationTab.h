#pragma once

#include <memory>
#include <vector>

#include <QElapsedTimer>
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
class AudioEngine;
class VisualCanvas;
class ISortRenderer;
class SpriteRenderer;
class ImageSortRenderer;

namespace sortlab {
class ISortAlgorithm;
}

struct PreviewOptions {
    int tabIndex = 0;         // 0 = Visualization, 1 = Race, 2 = Benchmark, 3 = Learn
    int rendererIndex = 0;
    int spriteIndex = -1;     // -1 = keep default
    int distIndex = -1;       // -1 = keep default
    int size = -1;            // -1 = keep default
    QString algoId;           // empty = keep default
    bool showStability = false;
    bool cppMode = false;
    bool midSwap = false;     // freeze at a Swap event with animation t = 0.5
    double progress = 0.5;
    int raceLayout = 2;       // 0 = 1x2, 1 = 1x4, 2 = 2x2
    int benchSubTab = 0;      // 0 = time, 1 = ops, 2 = speedup, 3 = memory, 4 = tables
    bool benchLogScale = true;
    bool benchRefSlopes = true;
    QString benchPreset;
    QString benchSizes;
    int benchSortCol = -1;
    int learnSubTab = 0;      // 0 = guide, 1 = matrix, 2 = quiz, 3 = guess
};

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

    // Reproducible snapshot state for `SortLab.exe --screenshot`.
    void showPreview(const PreviewOptions& opts);
    void silenceAudio();

    // Selects an investigated algorithm by its stable ASCII id (e.g. "tim", "quick").
    bool selectAlgorithmById(const QString& algoId);
    [[nodiscard]] QString currentAlgorithmId() const;

private slots:
    void onGenerate();
    void onRandomSeed();
    void onRandomData();
    void onManualInput();
    void onLoadFile();
    void onLoadImage();
    void onAlgorithmChanged();
    void onRendererChanged();
    void onPlayPause();
    void onStepForward();
    void onStepBackward();
    void onReset();
    void onTick();
    void onTimelineMoved(int position);
    void onSpeedChanged();
    void onSoundToggled(bool checked);
    void onVolumeChanged(int value);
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
    void updateTimeDisplay();
    void resetStopwatch();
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
    const sortlab::SortEvent* advanceForward(bool animate, int swapMs, int writeMs);
    bool retreatBackward(bool animate, int swapMs, int writeMs);
    void refreshActivity();
    void playEventSound(const sortlab::SortEvent* ev);
    void updateSoundUi();
    [[nodiscard]] double stepsPerSecond() const;

    // data
    std::vector<sortlab::SortItem> initial_;
    sortlab::EventLog log_;
    sortlab::SortMetrics metrics_;
    double pureAlgoMs_ = 0.0;
    int minValue_ = 0;
    int maxValue_ = 0;
    bool bannerDismissed_ = false;
    bool updatingUi_ = false;
    bool playing_ = false;
    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    QTimer timer_;
    QTimer stopwatchTimer_;
    QElapsedTimer playClock_;
    qint64 accumulatedPlayMs_ = 0;

    // renderers (strategies)
    std::unique_ptr<ISortRenderer> barRenderer_;
    std::unique_ptr<SpriteRenderer> spriteRenderer_;
    std::unique_ptr<ISortRenderer> scatterRenderer_;
    std::unique_ptr<ImageSortRenderer> imageRenderer_;
    AudioEngine* audio_ = nullptr;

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
    QPushButton* loadImageBtn_ = nullptr;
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
    QToolButton* soundBtn_ = nullptr;
    QSlider* volumeSlider_ = nullptr;
    QLabel* volumeLabel_ = nullptr;
    QToolButton* xrayToggle_ = nullptr;
    QLabel* compareValue_ = nullptr;
    QLabel* swapValue_ = nullptr;
    QLabel* accessValue_ = nullptr;
    QLabel* memoryValue_ = nullptr;
    QLabel* timeValue_ = nullptr;
    QLabel* algoTimeSub_ = nullptr;

    // x-ray
    QSplitter* splitter_ = nullptr;
    QWidget* xrayPanel_ = nullptr;
    QLabel* xrayTitle_ = nullptr;
    QPushButton* pseudoBtn_ = nullptr;
    QPushButton* cppBtn_ = nullptr;
    QButtonGroup* codeGroup_ = nullptr;
    QPlainTextEdit* codeView_ = nullptr;
    QLabel* legendLabel_ = nullptr;
    int xrayWidth_ = 360;
};
