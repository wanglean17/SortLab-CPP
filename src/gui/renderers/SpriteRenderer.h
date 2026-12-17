#pragma once

#include <array>

#include <QSvgRenderer>

#include "renderers/ISortRenderer.h"

// SVG sprites standing on translucent value-scaled vertical pedestals, with zero-line indicator
// for negative numbers, stability badges below pedestals, parabolic Swap flight, and Write bounce.
class SpriteRenderer final : public ISortRenderer {
public:
    enum Sprite { Cone = 0, Penguin, Matryoshka, Book, SpriteCount };

    SpriteRenderer();

    [[nodiscard]] static QString spriteName(int sprite);
    void setSprite(int sprite);
    [[nodiscard]] int sprite() const noexcept { return current_; }
    [[nodiscard]] bool allSpritesValid() const {
        for (const QSvgRenderer& r : svg_) {
            if (!r.isValid()) return false;
        }
        return true;
    }

    [[nodiscard]] QString displayName() const override { return QStringLiteral("SVG-спрайты"); }
    [[nodiscard]] bool supportsSwapAnimation() const override { return true; }
    void paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) override;

private:
    std::array<QSvgRenderer, SpriteCount> svg_;
    int current_ = Cone;
};
