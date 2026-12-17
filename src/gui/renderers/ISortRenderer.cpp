#include "renderers/ISortRenderer.h"

#include <algorithm>

#include <QFont>
#include <QFontMetricsF>

ElementState classifyElement(const RenderContext& ctx, int index) {
    const auto& s = *ctx.state;
    if (index == s.pivot) return ElementState::Pivot;
    if (index == s.activeA || index == s.activeB) {
        if (ctx.activity == Activity::Compare) return ElementState::Compare;
        if (ctx.activity == Activity::Swap || ctx.activity == Activity::Write) {
            return ElementState::Swap;
        }
    }
    if (index >= 0 && static_cast<std::size_t>(index) < s.sorted.size() &&
        s.sorted[static_cast<std::size_t>(index)] != 0) {
        return ElementState::Sorted;
    }
    if (s.rangeLo >= 0 && index >= s.rangeLo && index <= s.rangeHi) return ElementState::InRange;
    return ElementState::Normal;
}

QColor colorFor(ElementState state, const ThemePalette& p) {
    switch (state) {
        case ElementState::Normal: return p.normal;
        case ElementState::InRange: return p.inRange;
        case ElementState::Compare: return p.compare;
        case ElementState::Swap: return p.swap;
        case ElementState::Pivot: return p.pivot;
        case ElementState::Sorted: return p.sorted;
    }
    return p.normal;
}

QColor withAlpha(QColor color, int alpha) {
    color.setAlpha(std::clamp(alpha, 0, 255));
    return color;
}

QColor spectrumColor(double normalized, bool darkTheme) {
    const auto t = static_cast<float>(std::clamp(normalized, 0.0, 1.0));
    return QColor::fromHsvF((1.0f - t) * 0.78f, 0.72f, darkTheme ? 0.95f : 0.88f);
}

bool operationBadgeFor(const RenderContext& ctx, int index, QString* textOut, QColor* colorOut) {
    if (ctx.state == nullptr || ctx.palette == nullptr) return false;
    const auto& s = *ctx.state;
    const ThemePalette& pal = *ctx.palette;

    if (index == s.pivot && s.pivot >= 0) {
        if (textOut != nullptr) *textOut = QStringLiteral("pivot");
        if (colorOut != nullptr) *colorOut = pal.pivot;
        return true;
    }
    if (index == s.activeA || index == s.activeB) {
        switch (ctx.activity) {
            case Activity::Compare:
                if (textOut != nullptr) *textOut = QStringLiteral("cmp");
                if (colorOut != nullptr) *colorOut = pal.compare;
                return true;
            case Activity::Swap:
                if (textOut != nullptr) *textOut = QStringLiteral("↔");
                if (colorOut != nullptr) *colorOut = pal.swap;
                return true;
            case Activity::Write:
                if (textOut != nullptr) *textOut = QStringLiteral("←");
                if (colorOut != nullptr) *colorOut = pal.swap;
                return true;
            case Activity::None:
                break;
        }
    }
    return false;
}

void drawOperationBadge(QPainter& painter, double cx, double bottomY, double maxWidth,
                        const QString& text, const QColor& color, const ThemePalette& palette) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QFont f = painter.font();
    f.setPixelSize(10);
    f.setBold(true);
    painter.setFont(f);

    QString label = text;
    const QFontMetricsF fm(f);
    if (label == QStringLiteral("pivot") && fm.horizontalAdvance(label) + 8.0 > maxWidth) {
        label = QStringLiteral("piv");
    }
    if (label.size() > 1 && fm.horizontalAdvance(label) + 6.0 > maxWidth) {
        label = label.left(1);
    }

    const double textW = fm.horizontalAdvance(label);
    const double pillW = std::clamp(textW + 8.0, 16.0, std::max(16.0, maxWidth));
    const double pillH = 15.0;
    const QRectF pill(cx - pillW / 2.0, bottomY - pillH, pillW, pillH);

    const bool dark = palette.mode == ThemeMode::Dark;
    painter.setBrush(withAlpha(color, dark ? 52 : 36));
    painter.setPen(QPen(color, 1.1));
    painter.drawRoundedRect(pill, 4.0, 4.0);

    painter.setPen(dark ? color.lighter(115) : color.darker(135));
    painter.drawText(pill, Qt::AlignCenter, label);
    painter.restore();
}
