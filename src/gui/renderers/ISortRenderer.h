#pragma once
// Strategy pattern: every renderer draws one frame of the sorting state.

#include <QColor>
#include <QPainter>
#include <QRectF>
#include <QString>

#include "Theme.h"
#include "core/EventLog.h"

enum class ElementState { Normal, InRange, Compare, Swap, Pivot, Sorted };

// What the last "major" event was; decides how activeA/activeB are tinted.
enum class Activity { None, Compare, Swap };

// A swap in flight (sprite renderer only). t runs 0..1.
struct SwapAnimation {
    int a = -1;
    int b = -1;
    double t = 1.0;
    [[nodiscard]] bool active() const noexcept { return a >= 0 && b >= 0 && t < 1.0; }
};

struct RenderContext {
    const sortlab::VisualState* state = nullptr;
    const ThemePalette* palette = nullptr;
    int minValue = 0;  // value range of the whole array (constant during a sort)
    int maxValue = 0;
    bool showStability = false;
    Activity activity = Activity::None;
    SwapAnimation animation;
};

class ISortRenderer {
public:
    virtual ~ISortRenderer() = default;

    [[nodiscard]] virtual QString displayName() const = 0;
    [[nodiscard]] virtual bool supportsSwapAnimation() const { return false; }
    virtual void paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) = 0;
};

// Shared helpers.
[[nodiscard]] ElementState classifyElement(const RenderContext& ctx, int index);
[[nodiscard]] QColor colorFor(ElementState state, const ThemePalette& palette);
[[nodiscard]] QColor withAlpha(QColor color, int alpha);
// Spectrum color: low values violet/blue ... high values red.
[[nodiscard]] QColor spectrumColor(double normalized, bool darkTheme);
