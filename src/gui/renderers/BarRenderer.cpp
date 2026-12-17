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

    const double stabilityRow = ctx.showStability ? 18.0 : 0.0;
    const QRectF plot = area.adjusted(10, 22, -10, -22 - stabilityRow);
    const double slot = plot.width() / n;
    const bool gap = slot >= 5.0;
    const double barW = gap ? slot - std::min(3.0, slot * 0.2) : std::max(1.0, slot);
    auto yOf = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
    const double zeroY = yOf(0.0);

    painter.setRenderHint(QPainter::Antialiasing, slot >= 4.0);

    QFont labelFont = painter.font();
    labelFont.setPixelSize(static_cast<int>(std::clamp(slot * 0.42, 8.0, 12.0)));
    painter.setFont(labelFont);
    const bool valueLabels = slot >= 20.0;
    const bool stabilityLabels = ctx.showStability && slot >= 16.0;

    for (int i = 0; i < n; ++i) {
        const auto& item = items[static_cast<std::size_t>(i)];
        const double x = plot.left() + i * slot + (slot - barW) / 2.0;
        const double y = yOf(item.value);
        const QRectF bar(x, std::min(y, zeroY), barW, std::max(1.0, std::abs(zeroY - y)));
        const ElementState st = classifyElement(ctx, i);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colorFor(st, pal));
        painter.drawRoundedRect(bar, gap ? 2.0 : 0.0, gap ? 2.0 : 0.0);

        if (valueLabels) {
            painter.setPen(pal.text);
            const QRectF textRect(plot.left() + i * slot, 0, slot, 14);
            if (item.value >= 0) {
                painter.drawText(QRectF(textRect.left(), bar.top() - 15, slot, 14), Qt::AlignCenter,
                                 QString::number(item.value));
            } else {
                painter.drawText(QRectF(textRect.left(), bar.bottom() + 1, slot, 14), Qt::AlignCenter,
                                 QString::number(item.value));
            }
        }

        if (ctx.showStability) {
            // Colored tick = identity of the element (hue by originalIndex); equal values must
            // keep the same order of ticks after a stable sort.
            const float hue = static_cast<float>(item.originalIndex % 64) / 64.0f;
            const QColor tick = QColor::fromHsvF(hue, 0.65f, pal.mode == ThemeMode::Dark ? 0.95f : 0.85f);
            const double tickY = plot.bottom() + 6.0;
            painter.setPen(Qt::NoPen);
            painter.setBrush(tick);
            painter.drawRoundedRect(QRectF(x, tickY, barW, 5.0), 1.5, 1.5);
            if (stabilityLabels) {
                painter.setPen(pal.textMuted);
                painter.drawText(QRectF(plot.left() + i * slot, tickY + 5.0, slot, 12.0), Qt::AlignCenter,
                                 QString::number(item.originalIndex));
            }
        }
    }

    // Zero line (drawn over the bars so negative values are easy to read).
    if (ctx.minValue < 0) {
        painter.setPen(QPen(pal.textMuted, 1.2, Qt::DashLine));
        painter.drawLine(QPointF(plot.left(), zeroY), QPointF(plot.right(), zeroY));
    }
}
