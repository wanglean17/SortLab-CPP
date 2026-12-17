#pragma once

#include "renderers/ISortRenderer.h"

// Scatter plot (index -> value) with a color-spectrum strip underneath;
// readable for large arrays (up to 300 elements).
class ScatterSpectrumRenderer final : public ISortRenderer {
public:
    [[nodiscard]] QString displayName() const override { return QStringLiteral("Точки / спектр"); }
    void paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) override;
};
