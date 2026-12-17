#include "renderers/SpriteRenderer.h"

#include <algorithm>
#include <cmath>

#include <QFont>
#include <QPainterPath>
#include <QRadialGradient>

namespace {

constexpr double kAspect = 100.0 / 120.0;  // all sprites share the viewBox 100x120
constexpr double kSpriteMinScale = 0.70;   // gentle value scaling (70%..100%)
constexpr double kPi = 3.14159265358979323846;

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

// Two-peak ease-out bounce curve (0 -> peak -> settle -> mini-hop -> 0) for Write/shift events.
double easeOutBounceHop(double t) {
    t = std::clamp(t, 0.0, 1.0);
    if (t < 0.65) {
        return std::sin((t / 0.65) * kPi);
    }
    return std::sin(((t - 0.65) / 0.35) * kPi) * 0.32;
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
    const bool dark = pal.mode == ThemeMode::Dark;
    QSvgRenderer& svg = svg_[static_cast<std::size_t>(current_)];

    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF zone = area.adjusted(10.0, 6.0, -10.0, -6.0);
    if (zone.width() < 20.0 || zone.height() < 40.0) return;

    const double slot = zone.width() / n;
    const bool showLabels = slot >= 14.0;
    const bool showBadges = n <= 35 && slot >= 18.0;
    const bool showStabilityLabels = ctx.showStability && slot >= 16.0;

    // Separate bottom zone for stability badges so nothing ever overlaps pedestals.
    const double stabilityZoneH = ctx.showStability ? 28.0 : 4.0;
    const double baseY = zone.bottom() - stabilityZoneH;
    const double topHeadroom = (showLabels ? 18.0 : 4.0) + (showBadges ? 18.0 : 0.0) + 10.0;
    const double usableH = std::max(40.0, baseY - (zone.top() + topHeadroom));

    // Keep SVG aspect ratio intact while letting pedestals + sprites fill ~70% of canvas height.
    const double maxSpriteW = std::min(slot * 0.88, usableH * 0.30 * kAspect);
    const double maxSpriteH = maxSpriteW / kAspect;
    const double maxTotalH = usableH * 0.82;
    const double minPedH = std::max(14.0, usableH * 0.08);
    const double maxPedH = std::max(minPedH + 12.0, maxTotalH - maxSpriteH);

    const double range = static_cast<double>(ctx.maxValue) - ctx.minValue;
    auto normOf = [&](double value) {
        return range > 0.0 ? std::clamp((value - ctx.minValue) / range, 0.0, 1.0) : 1.0;
    };
    auto pedestalHeight = [&](double value) {
        return minPedH + (maxPedH - minPedH) * normOf(value);
    };
    auto spriteHeight = [&](int value) {
        return maxSpriteH * (kSpriteMinScale + (1.0 - kSpriteMinScale) * normOf(value));
    };
    auto centerX = [&](int index) { return zone.left() + (index + 0.5) * slot; };

    const double pedW = std::clamp(slot * 0.68, 6.0, std::max(6.0, slot - 4.0));
    const double pedRadius = std::min(6.0, pedW * 0.30);

    const bool swapAnimating = ctx.animation.active();
    const bool writeAnimating = ctx.writeAnimation.active();
    const double swapP = swapAnimating ? smoothstep(ctx.animation.t) : 1.0;
    auto isFlying = [&](int i) {
        return swapAnimating && (i == ctx.animation.a || i == ctx.animation.b);
    };

    // Subtle floor line separating pedestals from the stability badge row.
    painter.setPen(QPen(withAlpha(pal.border, 150), 1.0));
    painter.drawLine(QPointF(zone.left(), baseY + 1.0), QPointF(zone.right(), baseY + 1.0));

    // Zero-level dashed line when array contains negative values.
    if (ctx.minValue < 0) {
        const double zeroH = pedestalHeight(0.0);
        const double zeroY = baseY - zeroH;
        painter.setPen(QPen(withAlpha(pal.negative, dark ? 115 : 135), 1.1, Qt::DashLine));
        painter.drawLine(QPointF(zone.left(), zeroY), QPointF(zone.right(), zeroY));

        QFont zf = painter.font();
        zf.setPixelSize(10);
        zf.setBold(true);
        painter.setFont(zf);
        painter.setPen(withAlpha(pal.negative, 200));
        painter.drawText(QRectF(zone.left() + 2.0, zeroY - 14.0, 16.0, 13.0),
                         Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("0"));
    }

    auto pedestalColorFor = [&](int index, int value) {
        const ElementState st = classifyElement(ctx, index);
        if (st == ElementState::Compare || st == ElementState::Swap ||
            st == ElementState::Pivot || st == ElementState::Sorted) {
            return colorFor(st, pal);
        }
        if (value < 0) return pal.negative;
        return st == ElementState::InRange ? pal.inRange : pal.normal;
    };

    auto drawHalo = [&](double cx, double cy, double rx, double ry, const QColor& color,
                        double strength) {
        const double r = std::max(rx, ry);
        QRadialGradient grad(QPointF(cx, cy), r);
        grad.setColorAt(0.0, withAlpha(color, static_cast<int>(135.0 * strength)));
        grad.setColorAt(0.55, withAlpha(color, static_cast<int>(55.0 * strength)));
        grad.setColorAt(1.0, withAlpha(color, 0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(grad);
        painter.drawEllipse(QPointF(cx, cy), r, r);
    };

    auto drawSprite = [&](double cx, double footY, double h) {
        const double w = h * kAspect;
        svg.render(&painter, QRectF(cx - w / 2.0, footY - h, w, h));
    };

    auto drawValueLabel = [&](double cx, double topY, int value) {
        if (!showLabels) return;
        QFont f = painter.font();
        f.setPixelSize(static_cast<int>(std::clamp(slot * 0.38, 9.0, 13.0)));
        f.setBold(true);
        painter.setFont(f);
        painter.setPen(value < 0 ? pal.negative : pal.text);
        const QString text = value > 0 ? QStringLiteral("+%1").arg(value) : QString::number(value);
        painter.drawText(QRectF(cx - slot / 2.0 - 4.0, topY - 16.0, slot + 8.0, 15.0),
                         Qt::AlignCenter, text);
    };

    // 1) Translucent vertical pedestals + stability badges in the bottom zone.
    for (int i = 0; i < n; ++i) {
        const auto& item = items[static_cast<std::size_t>(i)];
        double pedH = pedestalHeight(item.value);

        // Smoothly morph pedestal heights under the two swapping slots.
        if (isFlying(i)) {
            const int otherIdx = (i == ctx.animation.a) ? ctx.animation.b : ctx.animation.a;
            if (otherIdx >= 0 && otherIdx < n) {
                const double oldH = pedestalHeight(items[static_cast<std::size_t>(otherIdx)].value);
                pedH = oldH + (pedH - oldH) * swapP;
            }
        }

        const double cx = centerX(i);
        const double pedTop = baseY - pedH;
        const QRectF pedRect(cx - pedW / 2.0, pedTop, pedW, pedH);
        const QColor c = pedestalColorFor(i, item.value);
        const ElementState st = classifyElement(ctx, i);
        const bool isActiveState = (st == ElementState::Compare || st == ElementState::Swap ||
                                    st == ElementState::Pivot || st == ElementState::Sorted);
        const bool isWriteTarget = writeAnimating && i == ctx.writeAnimation.index;

        int fillAlpha = isActiveState ? (dark ? 115 : 92) : (dark ? 78 : 58);
        if (isWriteTarget) {
            fillAlpha = std::min(210, fillAlpha + static_cast<int>(90.0 * (1.0 - ctx.writeAnimation.t)));
        }

        painter.setPen(QPen(withAlpha(c, isActiveState ? 210 : 140), isActiveState ? 1.4 : 1.0));
        painter.setBrush(withAlpha(c, fillAlpha));
        painter.drawRoundedRect(pedRect, pedRadius, pedRadius);

        // Crisp top platform cap where the sprite stands.
        const QRectF capRect(pedRect.left() + 0.5, pedRect.top(), pedRect.width() - 1.0,
                             std::min(4.0, pedRect.height()));
        painter.setPen(Qt::NoPen);
        painter.setBrush(withAlpha(c, isActiveState ? 240 : 185));
        painter.drawRoundedRect(capRect, pedRadius * 0.6, pedRadius * 0.6);

        // Stability badge cleanly placed below the floor line.
        if (ctx.showStability) {
            const float hue = static_cast<float>(item.originalIndex % 64) / 64.0f;
            const QColor badgeCol =
                QColor::fromHsvF(hue, 0.65f, dark ? 0.88f : 0.78f);
            if (showStabilityLabels) {
                const double bw = std::clamp(slot - 4.0, 16.0, 32.0);
                const double bh = 17.0;
                const QRectF badgeRect(cx - bw / 2.0, baseY + 6.0, bw, bh);
                painter.setPen(QPen(badgeCol, 1.0));
                painter.setBrush(withAlpha(badgeCol, dark ? 75 : 52));
                painter.drawRoundedRect(badgeRect, 4.0, 4.0);

                QFont bf = painter.font();
                bf.setPixelSize(10);
                bf.setBold(true);
                painter.setFont(bf);
                painter.setPen(dark ? pal.text : badgeCol.darker(150));
                painter.drawText(badgeRect, Qt::AlignCenter, QString::number(item.originalIndex));
            } else {
                const QRectF barRect(cx - pedW / 2.0, baseY + 8.0, pedW, 6.0);
                painter.setPen(Qt::NoPen);
                painter.setBrush(badgeCol);
                painter.drawRoundedRect(barRect, 2.0, 2.0);
            }
        }
    }

    // 2) Resting sprites (with optional ease-out bounce on Write events).
    for (int i = 0; i < n; ++i) {
        if (isFlying(i)) continue;
        const int value = items[static_cast<std::size_t>(i)].value;
        const double cx = centerX(i);
        const double h = spriteHeight(value);
        double footY = baseY - pedestalHeight(value);

        if (writeAnimating && i == ctx.writeAnimation.index) {
            const double hop = easeOutBounceHop(ctx.writeAnimation.t);
            const double bounceH = std::clamp(usableH * 0.16, 18.0, 44.0);
            footY -= hop * bounceH;
            drawHalo(cx, footY - h * 0.5, h * 0.75, h * 0.75, pal.swap,
                     0.85 * (1.0 - ctx.writeAnimation.t * 0.5));
        }

        drawSprite(cx, footY, h);
        drawValueLabel(cx, footY - h, value);

        if (showBadges) {
            QString badgeText;
            QColor badgeColor;
            if (operationBadgeFor(ctx, i, &badgeText, &badgeColor)) {
                const double badgeBottom =
                    std::max(area.top() + 17.0, footY - h - (showLabels ? 18.0 : 4.0));
                drawOperationBadge(painter, cx, badgeBottom, std::max(slot + 6.0, 26.0), badgeText,
                                   badgeColor, pal);
            }
        }
    }

    // 3) Flying pair on Swap: counter-directional parabolic arcs + glowing halos + trajectory trails.
    if (swapAnimating) {
        const int idxA = ctx.animation.a;
        const int idxB = ctx.animation.b;
        const int ends[2] = {idxA, idxB};
        const double highArc = std::clamp(usableH * 0.28, 36.0, 96.0);
        const double lowArc = std::clamp(usableH * 0.13, 18.0, 46.0);

        for (int k = 0; k < 2; ++k) {
            const int to = ends[k];
            const int from = ends[1 - k];
            if (to < 0 || to >= n || from < 0 || from >= n) continue;

            const int value = items[static_cast<std::size_t>(to)].value;
            const double h = spriteHeight(value);
            const double startX = centerX(from);
            const double endX = centerX(to);
            const double footBase = baseY - pedestalHeight(value);

            // k == 0 flies along the higher upward arc; k == 1 takes the lower counter-arc.
            const bool upperArc = (k == 0);
            const bool canDipDown = (footBase + lowArc <= baseY - 2.0);
            const double signedArc = upperArc ? -highArc : (canDipDown ? lowArc : -lowArc * 0.45);

            // Dashed parabolic flight trail so the counter-arcs read immediately.
            QPainterPath trail;
            const double midY = footBase - h * 0.5;
            trail.moveTo(startX, midY);
            trail.quadTo((startX + endX) / 2.0, midY + 2.0 * signedArc, endX, midY);
            painter.setPen(QPen(withAlpha(pal.swap, dark ? 140 : 160), 1.5, Qt::DashLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(trail);

            const double cx = startX + (endX - startX) * swapP;
            const double minFootY =
                area.top() + h + (showLabels ? 18.0 : 4.0) + (showBadges ? 18.0 : 0.0) + 2.0;
            const double footY =
                std::max(minFootY, footBase + 4.0 * signedArc * swapP * (1.0 - swapP));

            drawHalo(cx, footY - h * 0.5, h * 0.85, h * 0.85, pal.swap, 1.0);
            drawSprite(cx, footY, h);
            drawValueLabel(cx, footY - h, value);

            if (showBadges) {
                const double badgeBottom =
                    std::max(area.top() + 17.0, footY - h - (showLabels ? 18.0 : 4.0));
                drawOperationBadge(painter, cx, badgeBottom, std::max(slot + 6.0, 26.0),
                                   QStringLiteral("↔"), pal.swap, pal);
            }
        }
    }
}
