#pragma once
// "Гонка алгоритмов" (Split-Screen): synchronous side-by-side comparison of 2 or 4
// sorting algorithms running on identical independent copies of the same array.

#include <array>
#include <memory>
#include <vector>

#include <QTimer>
#include <QWidget>

#include "Theme.h"
#include "core/EventLog.h"
#include "core/SortTypes.h"

class QButtonGroup;
class QComboBox;
class QFrame;
class QGridLayout;
class QLabel;
class QProgressBar;
class QPushButton;
class QSlider;
class QSpinBox;
class VisualCanvas;
class BarRenderer;

namespace sortlab {
class ISortAlgorithm;
}

enum class RaceLayout {
    Grid1x2 = 0,
    Grid1x4 = 1,
    Grid2x2 = 2,
};

class RaceWidget : public QWidget {
    Q_OBJECT

public:
    explicit RaceWidget(QWidget* parent = nullptr);
    ~RaceWidget() override;

    void setThemePalette(const ThemePalette& palette);
    void pauseRace();

    // Headless self-check used by `SortLab.exe --smoke-test`.
    [[nodiscard]] bool selfCheck(QString* error);

    // Deterministic preview state for `SortLab.exe --screenshot --tab race`.
    void showPreview(RaceLayout layout, double progressFraction);

private slots:
    void onLayoutChanged(int layoutId);
    void onGenerate();
    void onRandomSeed();
    void onPlayPause();
    void onStepForward();
    void onReset();
    void onSpeedChanged();
    void onTick();
    void onLaneAlgorithmChanged(int laneIndex);

private:
    static constexpr int kMaxLanes = 4;

    struct Lane {
        QFrame* card = nullptr;
        QComboBox* algoCombo = nullptr;
        QLabel* placeBadge = nullptr;
        VisualCanvas* canvas = nullptr;
        QProgressBar* progress = nullptr;
        QLabel* compareLabel = nullptr;
        QLabel* swapLabel = nullptr;
        QLabel* stepLabel = nullptr;

        sortlab::EventLog log;
        std::size_t totalMajorSteps = 0;
        std::size_t majorStepsDone = 0;
        int finishPlace = 0;  // 0 = not finished, 1..4 = finish order
    };

    void buildUi();
    QWidget* buildToolbar();
    void buildLaneCard(int index);
    void applyGridLayout();

    void rebuildAllLanes();
    void recordLane(int index);
    void rewindAllLanes();
    bool advanceLaneMajorStep(Lane& lane);
    void refreshLane(Lane& lane);
    void updatePlaceBadgeStyle(Lane& lane);
    void refreshAllLanes();
    void updateSummary();
    void updateControls();
    void setPlaying(bool playing);

    [[nodiscard]] int activeLaneCount() const noexcept;
    [[nodiscard]] bool allActiveFinished() const noexcept;
    [[nodiscard]] double stepsPerSecond() const;
    [[nodiscard]] sortlab::ISortAlgorithm* algorithmForLane(int index) const;

    std::vector<sortlab::SortItem> initial_;
    int minValue_ = 0;
    int maxValue_ = 0;
    RaceLayout layout_ = RaceLayout::Grid2x2;
    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    bool playing_ = false;
    int finishedCount_ = 0;
    QTimer timer_;

    std::unique_ptr<BarRenderer> barRenderer_;
    std::array<Lane, kMaxLanes> lanes_{};

    // Toolbar controls
    QButtonGroup* layoutGroup_ = nullptr;
    QComboBox* distCombo_ = nullptr;
    QSpinBox* sizeSpin_ = nullptr;
    QSpinBox* minSpin_ = nullptr;
    QSpinBox* maxSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QPushButton* stepBtn_ = nullptr;
    QPushButton* resetBtn_ = nullptr;
    QSlider* speedSlider_ = nullptr;
    QLabel* speedLabel_ = nullptr;
    QLabel* summaryLabel_ = nullptr;

    QGridLayout* grid_ = nullptr;
};
