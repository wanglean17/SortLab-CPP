#include "renderers/ISortRenderer.h"

#include <algorithm>

ElementState classifyElement(const RenderContext& ctx, int index) {
    const auto& s = *ctx.state;
    if (index == s.pivot) return ElementState::Pivot;
    if (index == s.activeA || index == s.activeB) {
        if (ctx.activity == Activity::Compare) return ElementState::Compare;
        if (ctx.activity == Activity::Swap) return ElementState::Swap;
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
