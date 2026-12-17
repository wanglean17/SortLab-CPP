#pragma once

#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>

#include "renderers/ISortRenderer.h"

namespace sortlab {
class EventLog;
}

// Draws the current EventLog frame through the selected ISortRenderer strategy.
class VisualCanvas : public QWidget {
    Q_OBJECT

public:
    explicit VisualCanvas(QWidget* parent = nullptr);

    void setThemePalette(const ThemePalette& palette);
    void setRenderer(ISortRenderer* renderer);  // not owned
    void setLog(const sortlab::EventLog* log) { log_ = log; update(); }
    void setValueRange(int minValue, int maxValue);
    void setShowStability(bool on);
    void setActivity(Activity activity) { activity_ = activity; }

    // Smooth swap flight (ignored when the renderer has no swap animation).
    void startSwapAnimation(int a, int b, int durationMs);
    void stopAnimation();

    [[nodiscard]] QSize minimumSizeHint() const override { return {360, 240}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    ISortRenderer* renderer_ = nullptr;
    const sortlab::EventLog* log_ = nullptr;
    int minValue_ = 0;
    int maxValue_ = 0;
    bool showStability_ = false;
    Activity activity_ = Activity::None;
    SwapAnimation animation_;
    QVariantAnimation* animator_ = nullptr;
};
