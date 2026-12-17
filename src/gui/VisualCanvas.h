#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWidget>

#include "renderers/ISortRenderer.h"

namespace sortlab {
class EventLog;
}

// Draws the current EventLog frame through the selected ISortRenderer strategy,
// plus a translucent action-explanation pill at the top of the canvas.
class VisualCanvas : public QWidget {
    Q_OBJECT

public:
    explicit VisualCanvas(QWidget* parent = nullptr);

    void setThemePalette(const ThemePalette& palette);
    void setRenderer(ISortRenderer* renderer);  // not owned
    void setLog(const sortlab::EventLog* log) { log_ = log; update(); }
    void setValueRange(int minValue, int maxValue);
    void setShowStability(bool on);
    void setCompactMode(bool compact);
    void setActivity(Activity activity) { activity_ = activity; }
    void setStatusBanner(const QString& text, const QColor& markerColor);

    // Smooth ~60 FPS animations (ignored when the renderer has no swap/write animation).
    void startSwapAnimation(int a, int b, int durationMs);
    void startWriteAnimation(int index, int durationMs);
    // Freeze a swap animation at fraction `t` (0..1) for deterministic screenshot capture.
    void setSwapAnimationPreview(int a, int b, double t);
    void stopAnimation();

    [[nodiscard]] QSize minimumSizeHint() const override {
        return compact_ ? QSize{160, 110} : QSize{360, 260};
    }

protected:
    void paintEvent(QPaintEvent* event) override;

private slots:
    void onAnimationTick();

private:
    void paintStatusBanner(QPainter& painter, const QRectF& canvasRect) const;

    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    ISortRenderer* renderer_ = nullptr;
    const sortlab::EventLog* log_ = nullptr;
    int minValue_ = 0;
    int maxValue_ = 0;
    bool showStability_ = false;
    bool compact_ = false;
    Activity activity_ = Activity::None;
    QString statusText_ = QStringLiteral("Готово к запуску");
    QColor statusColor_ = palette_.normal;

    SwapAnimation swapAnim_;
    WriteAnimation writeAnim_;
    QTimer animTimer_;
    QElapsedTimer animClock_;
    int animDurationMs_ = 250;
};
