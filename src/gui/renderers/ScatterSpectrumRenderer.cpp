#include "renderers/ScatterSpectrumRenderer.h"

#include <algorithm>

void ScatterSpectrumRenderer::paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) {
    const auto& items = ctx.state->items;
    const int n = static_cast<int>(items.size());
    if (n == 0) return;
    const ThemePalette& pal = *ctx.palette;
    const bool dark = pal.mode == ThemeMode::Dark;

    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF inner = area.adjusted(10.0, 8.0, -10.0, -10.0);
    const double stripH = std::clamp(inner.height() * 0.16, 16.0, 44.0);
    const QRectF plot(inner.left(), inner.top(), inner.width(), inner.height() - stripH - 10.0);
    const QRectF strip(inner.left(), inner.bottom() - stripH, inner.width(), stripH);

    const double lo = ctx.minValue;
    const double span = std::max(1.0, static_cast<double>(ctx.maxValue) - ctx.minValue);
    const double slot = inner.width() / n;
    const double radius = std::clamp(slot * 0.36, 2.0, 7.0);
    const bool showBadges = n <= 35 && slot >= 18.0;

    // Plot frame + zero line when negative values exist.
    painter.setPen(QPen(pal.border, 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(plot, 4, 4);
    const double padY = radius + (showBadges ? 18.0 : 2.0);
    auto yOf = [&](double v) {
        return plot.bottom() - radius - 2.0 - (v - lo) / span * std::max(1.0, plot.height() - padY - radius - 2.0);
    };
    if (ctx.minValue < 0 && ctx.maxValue > 0) {
        painter.setPen(QPen(pal.textMuted, 1.0, Qt::DashLine));
        painter.drawLine(QPointF(plot.left(), yOf(0)), QPointF(plot.right(), yOf(0)));
    }

    // Points: normal elements wear their spectrum color, active ones their state color.
    for (int pass = 0; pass < 2; ++pass) {  // active elements on top
        for (int i = 0; i < n; ++i) {
            const ElementState st = classifyElement(ctx, i);
            const bool highlight = st == ElementState::Compare || st == ElementState::Swap ||
                                   st == ElementState::Pivot;
            if ((pass == 0) == highlight) continue;
            const int v = items[static_cast<std::size_t>(i)].value;
            const QPointF c(inner.left() + (i + 0.5) * slot, yOf(v));
            const QColor spec = spectrumColor((v - lo) / span, dark);
            if (highlight) {
                const QColor sc = colorFor(st, pal);
                painter.setPen(QPen(pal.text, 1.4));
                painter.setBrush(sc);
                painter.drawEllipse(c, radius + 2.5, radius + 2.5);
                if (showBadges) {
                    QString badgeText;
                    QColor badgeColor;
                    if (operationBadgeFor(ctx, i, &badgeText, &badgeColor)) {
                        const double badgeBottom = std::max(plot.top() + 17.0, c.y() - radius - 5.0);
                        drawOperationBadge(painter, c.x(), badgeBottom, std::max(slot + 6.0, 26.0),
                                           badgeText, badgeColor, pal);
                    }
                }
            } else {
                painter.setPen(st == ElementState::Sorted ? QPen(pal.sorted, 1.6) : Qt::NoPen);
                painter.setBrush(spec);
                painter.drawEllipse(c, radius, radius);
            }
        }
    }

    // Spectrum strip.
    for (int i = 0; i < n; ++i) {
        const int v = items[static_cast<std::size_t>(i)].value;
        const double x0 = inner.left() + i * slot;
        const double w = std::max(1.0, slot + (slot < 3.0 ? 0.6 : -0.5));
        painter.setPen(Qt::NoPen);
        painter.setBrush(spectrumColor((v - lo) / span, dark));
        painter.drawRect(QRectF(x0, strip.top(), w, strip.height()));
        const ElementState st = classifyElement(ctx, i);
        if (st == ElementState::Compare || st == ElementState::Swap || st == ElementState::Pivot) {
            painter.setBrush(colorFor(st, pal));
            painter.drawRect(QRectF(x0, strip.top() - 6.0, w, 4.0));
        }
    }
}
