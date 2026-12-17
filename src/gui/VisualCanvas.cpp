#include "VisualCanvas.h"

#include <QEasingCurve>
#include <QPainter>

#include "core/EventLog.h"

VisualCanvas::VisualCanvas(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    animator_ = new QVariantAnimation(this);
    animator_->setStartValue(0.0);
    animator_->setEndValue(1.0);
    animator_->setEasingCurve(QEasingCurve::Linear);
    connect(animator_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        animation_.t = v.toDouble();
        update();
    });
    connect(animator_, &QVariantAnimation::finished, this, [this] {
        animation_ = {};
        update();
    });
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

void VisualCanvas::startSwapAnimation(int a, int b, int durationMs) {
    if (renderer_ == nullptr || !renderer_->supportsSwapAnimation() || durationMs < 30) {
        stopAnimation();
        return;
    }
    animator_->stop();
    animation_ = {a, b, 0.0};
    animator_->setDuration(durationMs);
    animator_->start();
}

void VisualCanvas::stopAnimation() {
    if (animator_->state() == QAbstractAnimation::Running) animator_->stop();
    animation_ = {};
    update();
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
    RenderContext ctx;
    ctx.state = &log_->state();
    ctx.palette = &palette_;
    ctx.minValue = minValue_;
    ctx.maxValue = maxValue_;
    ctx.showStability = showStability_;
    ctx.activity = activity_;
    ctx.animation = animation_;
    renderer_->paint(p, r, ctx);
    p.restore();
}
