#include "renderers/BarRenderer.h"

#include <algorithm>
#include <cmath>

#include <QFont>

void BarRenderer::paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) {
    const auto& items = ctx.state->items;
    const int n = static_cast<int>(items.size());
    if (n == 0) return;
    const ThemePalette& pal = *ctx.palette;

    const double lo = std::min(0, ctx.minValue);
    double hi = std::max(0, ctx.maxValue);
    if (hi <= lo) hi = lo + 1.0;

    const double plotWidth = std::max(10.0, area.width() - 20.0);
    const double slot = plotWidth / n;
    const bool gap = slot >= 5.0;
    const double barW = gap ? slot - std::min(3.0, slot * 0.2) : std::max(1.0, slot);

    const bool valueLabels = slot >= 20.0;
    const bool showBadges = n <= 35 && slot >= 18.0;
    const bool stabilityLabels = ctx.showStability && slot >= 16.0;

    // Strictly separated vertical zones so negative bar labels NEVER overlap the stability strip.
    const double topMargin = (valueLabels ? 16.0 : 4.0) + (showBadges ? 19.0 : 0.0) + 4.0;
    const double negLabelZone = (ctx.minValue < 0 && valueLabels) ? 16.0 : 0.0;
    const double stabilityGap = ctx.showStability ? 10.0 : 0.0;
    const double stabilityTickH = 5.0;
    const double stabilityLabelH = stabilityLabels ? 14.0 : 0.0;
    const double stabilityZone =
        ctx.showStability ? (stabilityTickH + (stabilityLabels ? 2.0 + stabilityLabelH : 0.0) + 6.0)
                          : 8.0;

    const QRectF plot =
        area.adjusted(10.0, topMargin, -10.0, -(negLabelZone + stabilityGap + stabilityZone));
    if (plot.height() < 12.0) return;

    auto yOf = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
    const double zeroY = yOf(0.0);

    painter.setRenderHint(QPainter::Antialiasing, slot >= 4.0);

    QFont labelFont = painter.font();
    labelFont.setPixelSize(static_cast<int>(std::clamp(slot * 0.40, 8.0, 12.0)));
    painter.setFont(labelFont);

    const double tickY = plot.bottom() + negLabelZone + stabilityGap;
    if (ctx.showStability) {
        painter.setPen(QPen(withAlpha(pal.border, 140), 1.0));
        painter.drawLine(QPointF(plot.left(), tickY - 5.0), QPointF(plot.right(), tickY - 5.0));
    }

    for (int i = 0; i < n; ++i) {
        const auto& item = items[static_cast<std::size_t>(i)];
        const double slotLeft = plot.left() + i * slot;
        const double cx = slotLeft + slot / 2.0;
        const double x = slotLeft + (slot - barW) / 2.0;
        const double y = yOf(item.value);
        const QRectF bar(x, std::min(y, zeroY), barW, std::max(1.0, std::abs(zeroY - y)));
        const ElementState st = classifyElement(ctx, i);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colorFor(st, pal));
        painter.drawRoundedRect(bar, gap ? 2.0 : 0.0, gap ? 2.0 : 0.0);

        if (valueLabels) {
            painter.setPen(pal.text);
            if (item.value >= 0) {
                painter.drawText(QRectF(slotLeft, bar.top() - 15.0, slot, 14.0), Qt::AlignCenter,
                                 QString::number(item.value));
            } else {
                painter.drawText(QRectF(slotLeft, bar.bottom() + 2.0, slot, 14.0), Qt::AlignCenter,
                                 QString::number(item.value));
            }
        }

        if (showBadges) {
            QString badgeText;
            QColor badgeColor;
            if (operationBadgeFor(ctx, i, &badgeText, &badgeColor)) {
                double badgeBottom =
                    item.value >= 0 ? (bar.top() - (valueLabels ? 17.0 : 4.0)) : (zeroY - 4.0);
                badgeBottom = std::max(badgeBottom, area.top() + 17.0);
                drawOperationBadge(painter, cx, badgeBottom, std::max(slot + 6.0, 26.0), badgeText,
                                   badgeColor, pal);
            }
        }

        if (ctx.showStability) {
            // Colored tick = identity of the element (hue by originalIndex); equal values must
            // keep the same order of ticks after a stable sort.
            const float hue = static_cast<float>(item.originalIndex % 64) / 64.0f;
            const QColor tick =
                QColor::fromHsvF(hue, 0.65f, pal.mode == ThemeMode::Dark ? 0.95f : 0.85f);
            painter.setPen(Qt::NoPen);
            painter.setBrush(tick);
            painter.drawRoundedRect(QRectF(x, tickY, barW, stabilityTickH), 1.5, 1.5);
            if (stabilityLabels) {
                painter.setPen(pal.textMuted);
                painter.drawText(QRectF(slotLeft, tickY + stabilityTickH + 2.0, slot, stabilityLabelH),
                                 Qt::AlignCenter, QString::number(item.originalIndex));
            }
        }
    }

    // Zero line (drawn over the bars so negative values are easy to read).
    if (ctx.minValue < 0) {
        painter.setPen(QPen(pal.textMuted, 1.2, Qt::DashLine));
        painter.drawLine(QPointF(plot.left(), zeroY), QPointF(plot.right(), zeroY));
    }
}
