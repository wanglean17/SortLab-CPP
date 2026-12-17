#include "renderers/SpriteRenderer.h"

#include <algorithm>
#include <cmath>

#include <QFont>
#include <QPainterPath>

namespace {

constexpr double kAspect = 100.0 / 120.0;  // all sprites share the viewBox 100x120
constexpr double kMinScale = 0.35;         // sprite size at min value (fraction of the maximum)

constexpr const char* kSpritePaths[] = {
    ":/sprites/cone.svg",
    ":/sprites/penguin.svg",
    ":/sprites/matryoshka.svg",
    ":/sprites/book.svg",
};

double smoothstep(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

}  // namespace

SpriteRenderer::SpriteRenderer() {
    for (int i = 0; i < SpriteCount; ++i) {
        svg_[static_cast<std::size_t>(i)].load(QString::fromLatin1(kSpritePaths[i]));
    }
}

QString SpriteRenderer::spriteName(int sprite) {
    switch (sprite) {
        case Cone: return QStringLiteral("Конус");
        case Penguin: return QStringLiteral("Пингвин");
        case Matryoshka: return QStringLiteral("Матрёшка");
        case Book: return QStringLiteral("Книга");
        default: return {};
    }
}

void SpriteRenderer::setSprite(int sprite) {
    current_ = std::clamp(sprite, 0, static_cast<int>(SpriteCount) - 1);
}

void SpriteRenderer::paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) {
    const auto& items = ctx.state->items;
    const int n = static_cast<int>(items.size());
    if (n == 0) return;
    const ThemePalette& pal = *ctx.palette;
    QSvgRenderer& svg = svg_[static_cast<std::size_t>(current_)];

    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF zone = area.adjusted(10, 8, -10, -8);
    const double slot = zone.width() / n;
    const bool hasNegative = ctx.minValue < 0;
    const double pedestalH = std::clamp(slot * 0.28, 5.0, 14.0);
    const double waterH = hasNegative ? zone.height() * 0.14 : 0.0;
    const double surfaceY = zone.bottom() - pedestalH / 2.0 - waterH;  // baseline of non-negative values
    const double sunkY = zone.bottom() - pedestalH / 2.0;              // baseline of negative values
    const double labelH = slot >= 14.0 ? 18.0 : 4.0;
    const double maxH = std::max(10.0, std::min(surfaceY - zone.top() - labelH, slot * 0.94 / kAspect));

    const double range = static_cast<double>(ctx.maxValue) - ctx.minValue;
    auto spriteHeight = [&](int value) {
        const double norm = range > 0.0 ? (value - ctx.minValue) / range : 1.0;
        return maxH * (kMinScale + (1.0 - kMinScale) * norm);
    };
    auto centerX = [&](int index) { return zone.left() + (index + 0.5) * slot; };
    auto baselineOf = [&](int value) { return value < 0 ? sunkY : surfaceY; };

    // 1) Pedestals / halos tinted with the element state.
    for (int i = 0; i < n; ++i) {
        const int value = items[static_cast<std::size_t>(i)].value;
        const ElementState st = classifyElement(ctx, i);
        QColor c = colorFor(st, pal);
        if (st == ElementState::Normal && value < 0) c = pal.negative;
        const double cx = centerX(i);
        const double by = baselineOf(value);
        const double rx = slot * 0.46;
        if (st != ElementState::Normal && st != ElementState::InRange) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(withAlpha(c, 70));
            painter.drawEllipse(QPointF(cx, by), rx * 1.18, pedestalH * 1.0);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(c);
        painter.drawEllipse(QPointF(cx, by), rx, pedestalH / 2.0);
    }

    auto drawSprite = [&](double cx, double baseY, double h) {
        const double w = h * kAspect;
        svg.render(&painter, QRectF(cx - w / 2.0, baseY - h, w, h));
    };
    auto drawLabel = [&](double cx, double topY, int value) {
        if (slot < 14.0) return;
        QFont f = painter.font();
        f.setPixelSize(static_cast<int>(std::clamp(slot * 0.4, 8.0, 13.0)));
        f.setBold(true);
        painter.setFont(f);
        painter.setPen(value < 0 ? pal.negative : pal.text);
        const QString text = value > 0 ? QStringLiteral("+%1").arg(value) : QString::number(value);
        painter.drawText(QRectF(cx - slot / 2.0 - 2, topY - 16, slot + 4, 15), Qt::AlignCenter, text);
    };

    const bool animating = ctx.animation.active();
    auto isFlying = [&](int i) { return animating && (i == ctx.animation.a || i == ctx.animation.b); };

    // 2) Resting sprites.
    for (int i = 0; i < n; ++i) {
        if (isFlying(i)) continue;
        const int value = items[static_cast<std::size_t>(i)].value;
        const double h = spriteHeight(value);
        const double by = baselineOf(value);
        drawSprite(centerX(i), by, h);
        drawLabel(centerX(i), by - h, value);
    }

    // 3) Water line for negative values (translucent layer over the sunken sprites).
    if (hasNegative) {
        const double top = surfaceY;
        QPainterPath water;
        water.moveTo(zone.left(), zone.bottom() + 6.0);
        water.lineTo(zone.left(), top);
        const double waveW = std::max(18.0, slot);
        for (double x = zone.left(); x < zone.right(); x += 2.0) {
            water.lineTo(x, top + std::sin((x - zone.left()) / waveW * 3.14159265 * 2.0) * 1.8);
        }
        water.lineTo(zone.right(), top);
        water.lineTo(zone.right(), zone.bottom() + 6.0);
        water.closeSubpath();
        painter.setPen(Qt::NoPen);
        painter.setBrush(withAlpha(pal.water, 58));
        painter.drawPath(water);
        painter.setPen(QPen(withAlpha(pal.water, 190), 1.6));
        painter.setBrush(Qt::NoBrush);
        QPainterPath line;
        line.moveTo(zone.left(), top);
        for (double x = zone.left(); x < zone.right(); x += 2.0) {
            line.lineTo(x, top + std::sin((x - zone.left()) / waveW * 3.14159265 * 2.0) * 1.8);
        }
        painter.drawPath(line);
    }

    // 4) Flying pair: parabolic arc, the lower-index element flies higher.
    if (animating) {
        const double t = smoothstep(ctx.animation.t);
        const int ends[2] = {ctx.animation.a, ctx.animation.b};
        for (int k = 0; k < 2; ++k) {
            const int to = ends[k];
            const int from = ends[1 - k];
            if (to < 0 || to >= n) continue;
            const int value = items[static_cast<std::size_t>(to)].value;
            const double h = spriteHeight(value);
            const double arc = maxH * (k == 0 ? 0.85 : 0.4);
            const double cx = centerX(from) + (centerX(to) - centerX(from)) * t;
            const double by = baselineOf(value) - 4.0 * arc * t * (1.0 - t);
            drawSprite(cx, by, h);
            drawLabel(cx, by - h, value);
        }
    }
}
