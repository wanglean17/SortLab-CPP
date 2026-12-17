#pragma once

#include "renderers/ISortRenderer.h"

// Classic vertical bars; negative values grow down from the zero line.
class BarRenderer final : public ISortRenderer {
public:
    [[nodiscard]] QString displayName() const override { return QStringLiteral("Столбцы"); }
    void paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) override;
};
