#include "VisualCanvas.h"

#include <algorithm>

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>

#include "core/EventLog.h"

namespace {

constexpr double kTopBannerZone = 36.0;
constexpr int kAnimFrameMs = 16;  // ~60 FPS

}  // namespace

VisualCanvas::VisualCanvas(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    animTimer_.setTimerType(Qt::PreciseTimer);
    animTimer_.setInterval(kAnimFrameMs);
    connect(&animTimer_, &QTimer::timeout, this, &VisualCanvas::onAnimationTick);
}

void VisualCanvas::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    update();
}

void VisualCanvas::setRenderer(ISortRenderer* renderer) {
    stopAnimation();
    renderer_ = renderer;
    update();
}

void VisualCanvas::setValueRange(int minValue, int maxValue) {
    minValue_ = minValue;
    maxValue_ = maxValue;
    update();
}

void VisualCanvas::setShowStability(bool on) {
    showStability_ = on;
    update();
}

void VisualCanvas::setCompactMode(bool compact) {
    compact_ = compact;
    setMinimumHeight(compact ? 110 : 240);
    updateGeometry();
    update();
}

void VisualCanvas::setStatusBanner(const QString& text, const QColor& markerColor) {
    statusText_ = text;
    statusColor_ = markerColor;
}

void VisualCanvas::startSwapAnimation(int a, int b, int durationMs) {
    if (renderer_ == nullptr || !renderer_->supportsSwapAnimation() || durationMs < 20) {
        stopAnimation();
        return;
    }
    animTimer_.stop();
    writeAnim_ = {};
    swapAnim_ = {a, b, 0.0};
    animDurationMs_ = durationMs;
    animClock_.start();
    animTimer_.start();
    update();
}

void VisualCanvas::startWriteAnimation(int index, int durationMs) {
    if (renderer_ == nullptr || !renderer_->supportsSwapAnimation() || durationMs < 20) {
        stopAnimation();
        return;
    }
    animTimer_.stop();
    swapAnim_ = {};
    writeAnim_ = {index, 0.0};
    animDurationMs_ = durationMs;
    animClock_.start();
    animTimer_.start();
    update();
}

void VisualCanvas::setSwapAnimationPreview(int a, int b, double t) {
    animTimer_.stop();
    writeAnim_ = {};
    swapAnim_ = {a, b, std::clamp(t, 0.0, 0.999)};
    update();
}

void VisualCanvas::stopAnimation() {
    animTimer_.stop();
    swapAnim_ = {};
    writeAnim_ = {};
    update();
}

void VisualCanvas::onAnimationTick() {
    const double t = std::clamp(static_cast<double>(animClock_.elapsed()) / animDurationMs_,
                                0.0, 1.0);
    if (swapAnim_.a >= 0) {
        swapAnim_.t = t;
    } else if (writeAnim_.index >= 0) {
        writeAnim_.t = t;
    }
    if (t >= 1.0) {
        animTimer_.stop();
        swapAnim_ = {};
        writeAnim_ = {};
    }
    update();
}

void VisualCanvas::paintStatusBanner(QPainter& painter, const QRectF& canvasRect) const {
    if (statusText_.isEmpty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QFont f = painter.font();
    f.setPixelSize(12);
    f.setWeight(QFont::Medium);
    painter.setFont(f);

    const QFontMetricsF fm(f);
    const double maxPillW = std::max(80.0, canvasRect.width() - 24.0);
    const double dotSpace = 20.0;
    const double hPad = 14.0;
    const QString shown = fm.elidedText(statusText_, Qt::ElideRight,
                                        std::max(40.0, maxPillW - dotSpace - hPad * 2.0));
    const double pillW = std::min(maxPillW, fm.horizontalAdvance(shown) + dotSpace + hPad * 2.0);
    const double pillH = 24.0;
    const double pillX = canvasRect.center().x() - pillW / 2.0;
    const double pillY = canvasRect.top() + 7.0;
    const QRectF pill(pillX, pillY, pillW, pillH);

    const bool dark = palette_.mode == ThemeMode::Dark;
    painter.setBrush(withAlpha(palette_.base, dark ? 218 : 235));
    painter.setPen(QPen(withAlpha(statusColor_, dark ? 150 : 170), 1.1));
    painter.drawRoundedRect(pill, pillH / 2.0, pillH / 2.0);

    // Colored legend dot on the left.
    const QPointF dotCenter(pill.left() + 14.0, pill.center().y());
    painter.setPen(Qt::NoPen);
    painter.setBrush(withAlpha(statusColor_, 60));
    painter.drawEllipse(dotCenter, 6.2, 6.2);
    painter.setBrush(statusColor_);
    painter.drawEllipse(dotCenter, 4.0, 4.0);

    // Action description text.
    const QRectF textRect(pill.left() + 26.0, pill.top(), pill.width() - 36.0, pill.height());
    painter.setPen(palette_.text);
    painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, shown);
    painter.restore();
}

void VisualCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(palette_.border, 1.0));
    p.setBrush(palette_.surface);
    p.drawRoundedRect(r, 8, 8);

    if (renderer_ == nullptr || log_ == nullptr) return;
    p.save();
    p.setClipRect(r.adjusted(1, 1, -1, -1));

    const double topZone = compact_ ? 4.0 : kTopBannerZone;
    const QRectF contentArea = r.adjusted(0.0, topZone, 0.0, 0.0);
    RenderContext ctx;
    ctx.state = &log_->state();
    ctx.palette = &palette_;
    ctx.minValue = minValue_;
    ctx.maxValue = maxValue_;
    ctx.showStability = showStability_;
    ctx.activity = activity_;
    ctx.animation = swapAnim_;
    ctx.writeAnimation = writeAnim_;
    renderer_->paint(p, contentArea, ctx);

    if (!compact_) {
        paintStatusBanner(p, r);
    }
    p.restore();
}
