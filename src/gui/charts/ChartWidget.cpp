#include "charts/ChartWidget.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace {

constexpr double kMinPositive = 1e-6;

double niceStep(double range, int targetTicks) {
    if (range <= 0.0 || !std::isfinite(range)) return 1.0;
    const double rough = range / std::max(1, targetTicks);
    const double exp10 = std::pow(10.0, std::floor(std::log10(rough)));
    const double frac = rough / exp10;
    double niceFrac = 1.0;
    if (frac <= 1.2) {
        niceFrac = 1.0;
    } else if (frac <= 2.2) {
        niceFrac = 2.0;
    } else if (frac <= 3.0) {
        niceFrac = 2.5;
    } else if (frac <= 5.5) {
        niceFrac = 5.0;
    } else {
        niceFrac = 10.0;
    }
    return niceFrac * exp10;
}

QColor blend(const QColor& a, const QColor& b, double t) {
    const double u = std::clamp(t, 0.0, 1.0);
    return QColor::fromRgbF(a.redF() * (1.0 - u) + b.redF() * u,
                            a.greenF() * (1.0 - u) + b.greenF() * u,
                            a.blueF() * (1.0 - u) + b.blueF() * u,
                            a.alphaF() * (1.0 - u) + b.alphaF() * u);
}

QString formatCompactNumber(double v) {
    const double av = std::abs(v);
    if (av >= 1e9) return QStringLiteral("%1G").arg(v / 1e9, 0, 'f', av >= 1e10 ? 0 : 1);
    if (av >= 1e6) return QStringLiteral("%1M").arg(v / 1e6, 0, 'f', av >= 1e7 ? 0 : 1);
    if (av >= 1e3) return QStringLiteral("%1K").arg(v / 1e3, 0, 'f', av >= 1e4 ? 0 : 1);
    if (av == 0.0) return QStringLiteral("0");
    if (av >= 10.0) return QString::number(std::llround(v));
    if (av >= 1.0) return QString::number(v, 'f', 1);
    return QString::number(v, 'g', 2);
}

}  // namespace

ChartWidget::ChartWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setMinimumSize(420, 260);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ChartWidget::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    update();
}

void ChartWidget::setTitle(const QString& title) {
    title_ = title;
    update();
}

void ChartWidget::setSubtitle(const QString& subtitle) {
    subtitle_ = subtitle;
    update();
}

void ChartWidget::setXAxis(const QString& label, ChartAxisFormat format) {
    xLabel_ = label;
    xFormat_ = format;
    update();
}

void ChartWidget::setYAxis(const QString& label, ChartAxisFormat format) {
    yLabel_ = label;
    yFormat_ = format;
    update();
}

void ChartWidget::setSecondaryYAxis(const QString& label, ChartAxisFormat format) {
    y2Label_ = label;
    y2Format_ = format;
    update();
}

void ChartWidget::setEmptyMessage(const QString& message) {
    emptyMessage_ = message;
    update();
}

void ChartWidget::setExplicitXTicks(std::vector<double> ticks) {
    explicitXTicks_ = std::move(ticks);
    update();
}

void ChartWidget::setScaleMode(ChartScaleMode mode) {
    if (scaleMode_ == mode) return;
    scaleMode_ = mode;
    hoveredSeries_ = -1;
    hoveredPoint_ = -1;
    update();
}

void ChartWidget::setShowReferenceSlopes(bool show) {
    if (showReferenceSlopes_ == show) return;
    showReferenceSlopes_ = show;
    update();
}

void ChartWidget::setSeries(std::vector<ChartSeries> series) {
    series_ = std::move(series);
    hoveredSeries_ = -1;
    hoveredPoint_ = -1;
    update();
}

void ChartWidget::clear() {
    series_.clear();
    hoveredSeries_ = -1;
    hoveredPoint_ = -1;
    lastScreenPoints_.clear();
    update();
}

bool ChartWidget::hasData() const noexcept {
    for (const ChartSeries& s : series_) {
        if (!s.points.empty()) return true;
    }
    return false;
}

QColor ChartWidget::seriesColor(int index, ThemeMode mode) {
    static constexpr std::array<const char*, 17> kDarkColors = {
        "#818CF8",  // indigo
        "#34D399",  // emerald
        "#FBBF24",  // amber
        "#FB7185",  // rose
        "#38BDF8",  // sky
        "#C084FC",  // purple
        "#FB923C",  // orange
        "#2DD4BF",  // teal
        "#A3E635",  // lime
        "#F472B6",  // pink
        "#60A5FA",  // blue
        "#FACC15",  // yellow
        "#4ADE80",  // green
        "#E879F9",  // fuchsia
        "#22D3EE",  // cyan
        "#F8FAFC",  // bright slate (baseline 1)
        "#CBD5E1",  // silver slate (baseline 2)
    };
    static constexpr std::array<const char*, 17> kLightColors = {
        "#4F46E5",  // indigo
        "#059669",  // emerald
        "#D97706",  // amber
        "#E11D48",  // rose
        "#0284C7",  // sky
        "#9333EA",  // purple
        "#EA580C",  // orange
        "#0D9488",  // teal
        "#65A30D",  // lime
        "#DB2777",  // pink
        "#2563EB",  // blue
        "#CA8A04",  // yellow
        "#16A34A",  // green
        "#C026D3",  // fuchsia
        "#0891B2",  // cyan
        "#0F172A",  // deep slate (baseline 1)
        "#475569",  // mid slate (baseline 2)
    };
    const auto& table = (mode == ThemeMode::Dark) ? kDarkColors : kLightColors;
    const std::size_t idx =
        static_cast<std::size_t>((index % static_cast<int>(table.size()) +
                                  static_cast<int>(table.size())) %
                                 static_cast<int>(table.size()));
    return QColor(QString::fromLatin1(table[idx]));
}

QString ChartWidget::formatValue(double value, ChartAxisFormat format, bool compact) {
    if (!std::isfinite(value)) return QStringLiteral("-");
    switch (format) {
        case ChartAxisFormat::Integer:
            if (std::abs(value) < 1000.0 && std::abs(value - std::round(value)) < 1e-6) {
                return QString::number(std::llround(value));
            }
            return compact ? formatCompactNumber(value) : QString::number(std::llround(value));
        case ChartAxisFormat::Milliseconds: {
            if (value == 0.0) return QStringLiteral("0 мс");
            if (value < 0.01) return QStringLiteral("%1 мс").arg(value, 0, 'f', 4);
            if (value < 1.0) return QStringLiteral("%1 мс").arg(value, 0, 'f', 3);
            if (value < 100.0) return QStringLiteral("%1 мс").arg(value, 0, 'f', compact ? 1 : 2);
            if (value < 10000.0) return QStringLiteral("%1 мс").arg(value, 0, 'f', compact ? 0 : 1);
            return QStringLiteral("%1 с").arg(value / 1000.0, 0, 'f', 2);
        }
        case ChartAxisFormat::Operations:
            return compact ? formatCompactNumber(value)
                           : QString::number(std::llround(value));
        case ChartAxisFormat::Bytes: {
            if (value >= 1024.0 * 1024.0) {
                return QStringLiteral("%1 MiB").arg(value / (1024.0 * 1024.0), 0, 'f', 2);
            }
            if (value >= 1024.0) {
                return QStringLiteral("%1 KiB").arg(value / 1024.0, 0, 'f', 1);
            }
            return QStringLiteral("%1 B").arg(std::llround(value));
        }
        case ChartAxisFormat::Speedup:
            return QStringLiteral("%1×").arg(value, 0, 'f', compact ? 1 : 2);
        case ChartAxisFormat::Percent:
            return QStringLiteral("%1%").arg(value, 0, 'f', compact ? 0 : 1);
    }
    return QString::number(value);
}

QPixmap ChartWidget::renderToPixmap(const QSize& logicalSize, double dpr,
                                    const ThemePalette* overridePalette) const {
    const double safeDpr = std::clamp(dpr, 1.0, 3.0);
    const QSize safeSize(std::max(320, logicalSize.width()), std::max(220, logicalSize.height()));
    QPixmap pix(QSize(static_cast<int>(std::round(safeSize.width() * safeDpr)),
                      static_cast<int>(std::round(safeSize.height() * safeDpr))));
    pix.setDevicePixelRatio(safeDpr);
    pix.fill(Qt::transparent);

    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    const ThemePalette& pal = (overridePalette != nullptr) ? *overridePalette : palette_;
    paintChart(painter, QRectF(0.0, 0.0, safeSize.width(), safeSize.height()), pal, false);
    return pix;
}

void ChartWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    paintChart(p, QRectF(rect()), palette_, true);
}

void ChartWidget::mouseMoveEvent(QMouseEvent* event) {
    if (lastScreenPoints_.empty()) {
        if (hoveredSeries_ != -1) {
            hoveredSeries_ = -1;
            hoveredPoint_ = -1;
            update();
        }
        return;
    }

    const QPointF cursor = event->position();
    constexpr double kMaxDistSq = 32.0 * 32.0;
    double bestDistSq = kMaxDistSq;
    int bestSeries = -1;
    int bestPoint = -1;

    for (const ScreenPoint& sp : lastScreenPoints_) {
        const double dx = sp.pos.x() - cursor.x();
        const double dy = sp.pos.y() - cursor.y();
        const double d2 = dx * dx + dy * dy;
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            bestSeries = sp.seriesIndex;
            bestPoint = sp.pointIndex;
        }
    }

    if (bestSeries != hoveredSeries_ || bestPoint != hoveredPoint_) {
        hoveredSeries_ = bestSeries;
        hoveredPoint_ = bestPoint;
        update();
    }
}

void ChartWidget::leaveEvent(QEvent* /*event*/) {
    if (hoveredSeries_ != -1 || hoveredPoint_ != -1) {
        hoveredSeries_ = -1;
        hoveredPoint_ = -1;
        update();
    }
}

ChartWidget::Bounds ChartWidget::computeBounds() const {
    Bounds b;
    double xLo = std::numeric_limits<double>::max();
    double xHi = std::numeric_limits<double>::lowest();
    double yLo = std::numeric_limits<double>::max();
    double yHi = std::numeric_limits<double>::lowest();
    double y2Lo = std::numeric_limits<double>::max();
    double y2Hi = std::numeric_limits<double>::lowest();

    const bool isLog = (scaleMode_ == ChartScaleMode::LogLog);

    for (const ChartSeries& s : series_) {
        for (const ChartPoint& pt : s.points) {
            if (!std::isfinite(pt.x) || !std::isfinite(pt.y)) continue;
            if (isLog && (pt.x <= 0.0 || pt.y <= 0.0)) continue;
            xLo = std::min(xLo, pt.x);
            xHi = std::max(xHi, pt.x);
            if (s.secondaryY) {
                y2Lo = std::min(y2Lo, pt.y);
                y2Hi = std::max(y2Hi, pt.y);
                b.hasSecondary = true;
            } else {
                yLo = std::min(yLo, pt.y);
                yHi = std::max(yHi, pt.y);
                b.hasPrimary = true;
            }
        }
    }

    if (!b.hasPrimary) {
        b.xMin = isLog ? 10.0 : 0.0;
        b.xMax = isLog ? 1000.0 : 100.0;
        b.yMin = isLog ? 1.0 : 0.0;
        b.yMax = isLog ? 100.0 : 10.0;
        return b;
    }

    if (isLog) {
        if (xLo >= xHi) {
            xLo = std::max(kMinPositive, xLo * 0.5);
            xHi = xHi * 2.0;
        }
        if (yLo >= yHi) {
            yLo = std::max(kMinPositive, yLo * 0.5);
            yHi = yHi * 2.0;
        }
        const double logXSpan = std::log10(xHi) - std::log10(xLo);
        const double logYSpan = std::log10(yHi) - std::log10(yLo);
        const double padX = std::max(0.08, logXSpan * 0.06);
        const double padY = std::max(0.12, logYSpan * 0.10);
        b.xMin = std::pow(10.0, std::log10(xLo) - padX);
        b.xMax = std::pow(10.0, std::log10(xHi) + padX);
        b.yMin = std::pow(10.0, std::log10(yLo) - padY);
        b.yMax = std::pow(10.0, std::log10(yHi) + padY);
    } else {
        if (xLo >= xHi) {
            const double delta = std::max(1.0, std::abs(xLo) * 0.2);
            xLo -= delta;
            xHi += delta;
        } else {
            const double pad = (xHi - xLo) * 0.05;
            xLo = std::max(0.0, xLo - pad);
            xHi += pad;
        }
        b.xMin = xLo;
        b.xMax = xHi;

        const double yBaseLo = std::min(0.0, yLo);
        if (yHi <= 0.0 && yLo >= 0.0) {
            b.yMin = 0.0;
            b.yMax = (yFormat_ == ChartAxisFormat::Bytes) ? 1024.0 : 1.0;
        } else {
            const double ySpan = std::max(1e-6, yHi - yBaseLo);
            double step = niceStep(ySpan, 5);
            if (yFormat_ == ChartAxisFormat::Bytes || yFormat_ == ChartAxisFormat::Integer ||
                yFormat_ == ChartAxisFormat::Operations) {
                step = std::max(1.0, std::ceil(step));
            }
            b.yMin = std::floor(yBaseLo / step) * step;
            b.yMax = std::ceil((yHi + ySpan * 0.08) / step) * step;
            if (b.yMax <= b.yMin) b.yMax = b.yMin + 1.0;
        }
    }

    if (b.hasSecondary) {
        b.y2Min = 0.0;
        const double upper = std::max(100.0, y2Hi * 1.12);
        b.y2Max = std::ceil(upper / 20.0) * 20.0;
    }
    return b;
}

ChartWidget::LegendLayout ChartWidget::layoutLegend(const QFontMetricsF& fm, double maxWidth) const {
    LegendLayout lay;
    if (series_.empty()) return lay;

    const double itemHeight = fm.height() + 4.0;
    const double swatchW = 22.0;
    const double hGap = 14.0;
    const double vGap = 4.0;

    double x = 0.0;
    double y = 0.0;
    for (int i = 0; i < static_cast<int>(series_.size()); ++i) {
        const double textW = fm.horizontalAdvance(series_[static_cast<std::size_t>(i)].name);
        const double w = swatchW + 6.0 + textW;
        if (x > 0.0 && x + w > maxWidth) {
            x = 0.0;
            y += itemHeight + vGap;
        }
        lay.items.push_back(LegendLayout::Item{i, QRectF(x, y, w, itemHeight)});
        x += w + hGap;
    }
    lay.totalHeight = y + itemHeight;
    return lay;
}

QRectF ChartWidget::computePlotRect(const QRectF& outer, double legendHeight,
                                    bool hasSecondary) const {
    const double top = outer.top() + (title_.isEmpty() ? 16.0 : (subtitle_.isEmpty() ? 42.0 : 56.0));
    const double left = outer.left() + 74.0;
    const double right = outer.right() - (hasSecondary ? 70.0 : 30.0);
    const double bottom = outer.bottom() - (46.0 + (legendHeight > 0.0 ? legendHeight + 12.0 : 0.0));
    return QRectF(QPointF(left, top), QPointF(std::max(left + 40.0, right), std::max(top + 40.0, bottom)));
}

QPointF ChartWidget::dataToScreen(double x, double y, const QRectF& plotRect, const Bounds& b,
                                  bool secondaryY) const {
    const bool isLog = (scaleMode_ == ChartScaleMode::LogLog) && !secondaryY;
    double tx = 0.0;
    double ty = 0.0;
    if (isLog) {
        const double lxMin = std::log10(std::max(kMinPositive, b.xMin));
        const double lxMax = std::log10(std::max(kMinPositive, b.xMax));
        const double lyMin = std::log10(std::max(kMinPositive, b.yMin));
        const double lyMax = std::log10(std::max(kMinPositive, b.yMax));
        tx = (std::log10(std::max(kMinPositive, x)) - lxMin) / std::max(1e-9, lxMax - lxMin);
        ty = (std::log10(std::max(kMinPositive, y)) - lyMin) / std::max(1e-9, lyMax - lyMin);
    } else {
        tx = (x - b.xMin) / std::max(1e-9, b.xMax - b.xMin);
        const double yMin = secondaryY ? b.y2Min : b.yMin;
        const double yMax = secondaryY ? b.y2Max : b.yMax;
        ty = (y - yMin) / std::max(1e-9, yMax - yMin);
    }
    const double sx = plotRect.left() + tx * plotRect.width();
    const double sy = plotRect.bottom() - ty * plotRect.height();
    return QPointF(sx, sy);
}

std::vector<double> ChartWidget::buildTicks(double lo, double hi, bool logAxis, bool isX) const {
    std::vector<double> ticks;
    if (isX && !explicitXTicks_.empty()) {
        for (double t : explicitXTicks_) {
            if (t >= lo - 1e-9 && t <= hi + 1e-9) ticks.push_back(t);
        }
        if (!ticks.empty()) return ticks;
    }

    if (logAxis) {
        if (isX) {
            std::vector<double> dataX;
            for (const ChartSeries& s : series_) {
                if (s.secondaryY || s.isReference) continue;
                for (const ChartPoint& pt : s.points) {
                    if (std::isfinite(pt.x) && pt.x > 0.0 && pt.x >= lo * 0.999 &&
                        pt.x <= hi * 1.001) {
                        dataX.push_back(pt.x);
                    }
                }
            }
            std::sort(dataX.begin(), dataX.end());
            dataX.erase(std::unique(dataX.begin(), dataX.end(),
                                    [](double a, double b) {
                                        return std::abs(a - b) <= 1e-6 * std::max(1.0, a);
                                    }),
                        dataX.end());
            if (dataX.size() >= 2 && dataX.size() <= 12) {
                return dataX;
            }
        }

        const double lLo = std::log10(std::max(kMinPositive, lo));
        const double lHi = std::log10(std::max(kMinPositive, hi));
        const int expMin = static_cast<int>(std::floor(lLo));
        const int expMax = static_cast<int>(std::ceil(lHi));
        const double spanDecades = lHi - lLo;
        const std::vector<double> mults =
            (spanDecades <= 2.2) ? std::vector<double>{1.0, 2.0, 5.0} : std::vector<double>{1.0};
        for (int e = expMin; e <= expMax; ++e) {
            const double base = std::pow(10.0, e);
            for (double m : mults) {
                const double v = m * base;
                if (v >= lo * 0.999 && v <= hi * 1.001) {
                    ticks.push_back(v);
                }
            }
        }
        if (isX) {
            double xDataMin = std::numeric_limits<double>::max();
            double xDataMax = std::numeric_limits<double>::lowest();
            for (const ChartSeries& s : series_) {
                if (s.secondaryY || s.isReference) continue;
                for (const ChartPoint& pt : s.points) {
                    if (std::isfinite(pt.x) && pt.x > 0.0) {
                        xDataMin = std::min(xDataMin, pt.x);
                        xDataMax = std::max(xDataMax, pt.x);
                    }
                }
            }
            if (xDataMin <= xDataMax) {
                ticks.push_back(xDataMin);
                ticks.push_back(xDataMax);
                std::sort(ticks.begin(), ticks.end());
                ticks.erase(std::unique(ticks.begin(), ticks.end(),
                                        [](double a, double b) {
                                            return std::abs(a - b) <= 1e-6 * std::max(1.0, a);
                                        }),
                            ticks.end());
            }
        }
        if (ticks.size() < 2) {
            ticks = {lo, std::sqrt(lo * hi), hi};
        }
        return ticks;
    }

    if (!isX && yFormat_ == ChartAxisFormat::Bytes && std::abs(lo) < 1e-9 &&
        std::abs(hi - 1024.0) < 1e-6) {
        return {0.0, 256.0, 512.0, 768.0, 1024.0};
    }

    double step = niceStep(hi - lo, isX ? 6 : 5);
    if (!isX && (yFormat_ == ChartAxisFormat::Bytes || yFormat_ == ChartAxisFormat::Integer ||
                 yFormat_ == ChartAxisFormat::Operations)) {
        step = std::max(1.0, std::ceil(step));
    }
    const double start = std::ceil(lo / step - 1e-9) * step;
    for (double v = start; v <= hi + step * 1e-4; v += step) {
        const double clean = (std::abs(v) < step * 1e-9) ? 0.0 : v;
        ticks.push_back(clean);
        if (ticks.size() > 20) break;
    }
    return ticks;
}

void ChartWidget::paintReferenceSlopes(QPainter& p, const QRectF& plotRect, const Bounds& b,
                                       const ThemePalette& pal) const {
    if (scaleMode_ != ChartScaleMode::LogLog || !showReferenceSlopes_ || !b.hasPrimary) return;

    struct RefSpec {
        QString label;
        double yAnchorFrac;
        QColor color;
        int kind;  // 0 = O(n), 1 = O(n log n), 2 = O(n^2)
    };
    const std::array<RefSpec, 3> specs = {{
        {QStringLiteral("O(n)"), 0.24, pal.sorted, 0},
        {QStringLiteral("O(n log n)"), 0.50, pal.inRange, 1},
        {QStringLiteral("O(n²)"), 0.78, pal.compare, 2},
    }};

    const double lxMin = std::log10(std::max(kMinPositive, b.xMin));
    const double lxMax = std::log10(std::max(kMinPositive, b.xMax));
    const double lyMin = std::log10(std::max(kMinPositive, b.yMin));
    const double lyMax = std::log10(std::max(kMinPositive, b.yMax));
    const double xMid = std::pow(10.0, (lxMin + lxMax) * 0.5);

    auto basis = [](int kind, double n) {
        const double safeN = std::max(2.0, n);
        if (kind == 0) return safeN;
        if (kind == 1) return safeN * std::log2(safeN);
        return safeN * safeN;
    };

    QFont refFont = font();
    refFont.setPointSizeF(std::max(8.0, refFont.pointSizeF() - 1.0));
    refFont.setBold(true);
    p.setFont(refFont);
    const QFontMetricsF fm(refFont);

    std::vector<double> placedLabelY;

    p.save();
    p.setClipRect(plotRect.adjusted(1.0, 1.0, -1.0, -1.0));
    for (const RefSpec& spec : specs) {
        const double yAnchor = std::pow(10.0, lyMin + (lyMax - lyMin) * spec.yAnchorFrac);
        const double coeff = yAnchor / basis(spec.kind, xMid);

        QPainterPath path;
        bool started = false;
        QPointF lastVisible;
        bool hasVisible = false;
        constexpr int kSamples = 48;
        for (int i = 0; i <= kSamples; ++i) {
            const double t = static_cast<double>(i) / static_cast<double>(kSamples);
            const double x = std::pow(10.0, lxMin + (lxMax - lxMin) * t);
            const double y = coeff * basis(spec.kind, x);
            const QPointF pt = dataToScreen(x, y, plotRect, b, false);
            if (!started) {
                path.moveTo(pt);
                started = true;
            } else {
                path.lineTo(pt);
            }
            if (plotRect.adjusted(4.0, 10.0, -64.0, -10.0).contains(pt)) {
                lastVisible = pt;
                hasVisible = true;
            }
        }

        QColor lineCol = spec.color;
        lineCol.setAlpha(pal.mode == ThemeMode::Dark ? 125 : 150);
        QPen pen(lineCol, 1.4, Qt::DashLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);

        if (hasVisible) {
            double labelY = lastVisible.y() - 4.0;
            for (double prevY : placedLabelY) {
                if (std::abs(labelY - prevY) < fm.height() + 4.0) {
                    labelY = prevY - (fm.height() + 6.0);
                }
            }
            labelY = std::clamp(labelY, plotRect.top() + fm.height() + 4.0, plotRect.bottom() - 6.0);
            placedLabelY.push_back(labelY);

            const double tw = fm.horizontalAdvance(spec.label);
            const double lx = std::min(plotRect.right() - tw - 10.0, lastVisible.x() + 6.0);
            const QRectF pill(lx - 4.0, labelY - fm.ascent() - 2.0, tw + 8.0, fm.height() + 3.0);
            QColor bg = pal.surface;
            bg.setAlpha(215);
            p.setPen(QPen(lineCol, 1.0));
            p.setBrush(bg);
            p.drawRoundedRect(pill, 4.0, 4.0);
            p.setPen(spec.color);
            p.drawText(QPointF(lx, labelY), spec.label);
        }
    }
    p.restore();
}

void ChartWidget::paintHoverTooltip(QPainter& p, const QRectF& outer, const QRectF& plotRect,
                                    const Bounds& b, const ThemePalette& pal) const {
    if (hoveredSeries_ < 0 || hoveredSeries_ >= static_cast<int>(series_.size())) return;
    const ChartSeries& s = series_[static_cast<std::size_t>(hoveredSeries_)];
    if (hoveredPoint_ < 0 || hoveredPoint_ >= static_cast<int>(s.points.size())) return;

    const ChartPoint& pt = s.points[static_cast<std::size_t>(hoveredPoint_)];
    const QPointF sp = dataToScreen(pt.x, pt.y, plotRect, b, s.secondaryY);

    // Crosshairs
    QColor guideCol = pal.textMuted;
    guideCol.setAlpha(110);
    p.setPen(QPen(guideCol, 1.0, Qt::DotLine));
    p.drawLine(QPointF(sp.x(), plotRect.top()), QPointF(sp.x(), plotRect.bottom()));
    p.drawLine(QPointF(plotRect.left(), sp.y()), QPointF(plotRect.right(), sp.y()));

    // Glowing point highlight
    QColor halo = s.color;
    halo.setAlpha(70);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(sp, 9.0, 9.0);
    p.setPen(QPen(pal.surface, 2.0));
    p.setBrush(s.color);
    p.drawEllipse(sp, 5.0, 5.0);

    // Tooltip text lines
    QStringList lines;
    lines << s.name;
    lines << QStringLiteral("%1: %2")
                 .arg(xLabel_.isEmpty() ? QStringLiteral("x") : xLabel_,
                      formatValue(pt.x, xFormat_, false));
    const QString yTitle = s.secondaryY
                               ? (y2Label_.isEmpty() ? QStringLiteral("y2") : y2Label_)
                               : (yLabel_.isEmpty() ? QStringLiteral("y") : yLabel_);
    lines << QStringLiteral("%1: %2")
                 .arg(yTitle, formatValue(pt.y, s.secondaryY ? y2Format_ : yFormat_, false));
    if (!pt.note.isEmpty()) {
        lines << pt.note;
    }

    QFont tipFont = font();
    tipFont.setPointSizeF(std::max(8.5, tipFont.pointSizeF() - 0.5));
    QFont titleFont = tipFont;
    titleFont.setBold(true);

    const QFontMetricsF fmTitle(titleFont);
    const QFontMetricsF fmBody(tipFont);

    double maxW = fmTitle.horizontalAdvance(lines[0]) + 14.0;
    for (int i = 1; i < lines.size(); ++i) {
        maxW = std::max(maxW, fmBody.horizontalAdvance(lines[i]));
    }
    const double padX = 10.0;
    const double padY = 8.0;
    const double lineH = fmBody.height() + 2.0;
    const double boxW = maxW + padX * 2.0;
    const double boxH = padY * 2.0 + lineH * static_cast<double>(lines.size());

    double bx = sp.x() + 14.0;
    double by = sp.y() - boxH - 10.0;
    if (bx + boxW > outer.right() - 8.0) bx = sp.x() - boxW - 14.0;
    if (bx < outer.left() + 8.0) bx = outer.left() + 8.0;
    if (by < outer.top() + 8.0) by = sp.y() + 14.0;
    if (by + boxH > outer.bottom() - 8.0) by = outer.bottom() - boxH - 8.0;

    const QRectF box(bx, by, boxW, boxH);
    QColor bg = pal.surface;
    bg.setAlpha(244);
    p.setPen(QPen(pal.border, 1.2));
    p.setBrush(bg);
    p.drawRoundedRect(box, 7.0, 7.0);

    // Series color indicator dot + title
    double cy = by + padY + fmTitle.ascent();
    p.setPen(Qt::NoPen);
    p.setBrush(s.color);
    p.drawEllipse(QPointF(bx + padX + 4.0, cy - fmTitle.ascent() * 0.35), 4.0, 4.0);

    p.setFont(titleFont);
    p.setPen(pal.text);
    p.drawText(QPointF(bx + padX + 13.0, cy), lines[0]);

    p.setFont(tipFont);
    p.setPen(pal.textMuted);
    for (int i = 1; i < lines.size(); ++i) {
        cy += lineH;
        p.drawText(QPointF(bx + padX, cy), lines[i]);
    }
}

void ChartWidget::paintChart(QPainter& p, const QRectF& outer, const ThemePalette& pal,
                             bool interactive) const {
    if (interactive) {
        lastScreenPoints_.clear();
    }

    // Card background
    p.setPen(QPen(pal.border, 1.0));
    p.setBrush(pal.surface);
    p.drawRoundedRect(outer.adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);

    // Header title & subtitle
    QFont titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 2.0);
    titleFont.setBold(true);
    if (!title_.isEmpty()) {
        p.setFont(titleFont);
        p.setPen(pal.text);
        p.drawText(QRectF(outer.left() + 16.0, outer.top() + 10.0, outer.width() - 32.0, 24.0),
                   Qt::AlignLeft | Qt::AlignVCenter, title_);
    }
    if (!subtitle_.isEmpty()) {
        QFont subFont = font();
        subFont.setPointSizeF(std::max(8.0, subFont.pointSizeF() - 1.0));
        p.setFont(subFont);
        p.setPen(pal.textMuted);
        p.drawText(QRectF(outer.left() + 16.0, outer.top() + 32.0, outer.width() - 32.0, 18.0),
                   Qt::AlignLeft | Qt::AlignVCenter, subtitle_);
    }

    const Bounds b = computeBounds();
    if (!hasData() || !b.hasPrimary) {
        QFont msgFont = font();
        msgFont.setPointSizeF(msgFont.pointSizeF() + 0.5);
        p.setFont(msgFont);
        p.setPen(pal.textMuted);
        const QString msg = hasData() && scaleMode_ == ChartScaleMode::LogLog
                                ? QStringLiteral("Нет положительных значений для логарифмической шкалы (переключитесь на линейную)")
                                : emptyMessage_;
        p.drawText(outer.adjusted(24.0, 48.0, -24.0, -24.0), Qt::AlignCenter | Qt::TextWordWrap, msg);
        return;
    }

    QFont legendFont = font();
    legendFont.setPointSizeF(std::max(8.0, legendFont.pointSizeF() - 1.0));
    const LegendLayout legend = layoutLegend(QFontMetricsF(legendFont), std::max(120.0, outer.width() - 36.0));
    const QRectF plotRect = computePlotRect(outer, legend.totalHeight, b.hasSecondary);

    // Subtle plot background
    p.setPen(Qt::NoPen);
    p.setBrush(blend(pal.base, pal.surface, 0.35));
    p.drawRoundedRect(plotRect, 4.0, 4.0);

    const bool isLog = (scaleMode_ == ChartScaleMode::LogLog);
    const std::vector<double> xTicks = buildTicks(b.xMin, b.xMax, isLog, true);
    const std::vector<double> yTicks = buildTicks(b.yMin, b.yMax, isLog, false);

    QFont tickFont = font();
    tickFont.setPointSizeF(std::max(8.0, tickFont.pointSizeF() - 1.0));
    p.setFont(tickFont);
    const QFontMetricsF tickFm(tickFont);

    QColor gridCol = pal.border;
    gridCol.setAlpha(pal.mode == ThemeMode::Dark ? 115 : 140);
    const QPen gridPen(gridCol, 1.0);

    // Horizontal gridlines & primary Y ticks
    QString prevYLabel;
    for (double yv : yTicks) {
        const QPointF pt = dataToScreen(b.xMin, yv, plotRect, b, false);
        if (pt.y() < plotRect.top() - 1.0 || pt.y() > plotRect.bottom() + 1.0) continue;
        p.setPen(gridPen);
        p.drawLine(QPointF(plotRect.left(), pt.y()), QPointF(plotRect.right(), pt.y()));

        const QString lbl = formatValue(yv, yFormat_, true);
        if (lbl != prevYLabel) {
            p.setPen(pal.textMuted);
            p.drawText(QRectF(outer.left() + 4.0, pt.y() - tickFm.height() * 0.5,
                              plotRect.left() - outer.left() - 10.0, tickFm.height()),
                       Qt::AlignRight | Qt::AlignVCenter, lbl);
            prevYLabel = lbl;
        }
    }

    // Secondary Y ticks (right axis)
    if (b.hasSecondary) {
        const std::vector<double> y2Ticks = buildTicks(b.y2Min, b.y2Max, false, false);
        for (double y2v : y2Ticks) {
            const QPointF pt = dataToScreen(b.xMax, y2v, plotRect, b, true);
            if (pt.y() < plotRect.top() - 1.0 || pt.y() > plotRect.bottom() + 1.0) continue;
            p.setPen(pal.sorted);
            const QString lbl = formatValue(y2v, y2Format_, true);
            p.drawText(QRectF(plotRect.right() + 8.0, pt.y() - tickFm.height() * 0.5,
                              outer.right() - plotRect.right() - 12.0, tickFm.height()),
                       Qt::AlignLeft | Qt::AlignVCenter, lbl);
        }
    }

    // Vertical gridlines & X ticks (prioritizing the rightmost endpoint label so it isn't dropped)
    double reservedLastLeft = 1e9;
    if (xTicks.size() >= 2) {
        const double lastX = xTicks.back();
        const QPointF lastPt = dataToScreen(lastX, b.yMin, plotRect, b, false);
        if (lastPt.x() >= plotRect.left() - 1.0 && lastPt.x() <= plotRect.right() + 1.0) {
            const double lastTw = tickFm.horizontalAdvance(formatValue(lastX, xFormat_, true));
            const double clampedLeft =
                std::min(outer.right() - lastTw - 6.0, lastPt.x() - lastTw * 0.5);
            reservedLastLeft = clampedLeft - 6.0;
        }
    }

    double lastXLabelRight = -1e9;
    for (std::size_t ti = 0; ti < xTicks.size(); ++ti) {
        const double xv = xTicks[ti];
        const bool isLast = (ti + 1 == xTicks.size());
        const QPointF pt = dataToScreen(xv, b.yMin, plotRect, b, false);
        if (pt.x() < plotRect.left() - 1.0 || pt.x() > plotRect.right() + 1.0) continue;
        p.setPen(gridPen);
        p.drawLine(QPointF(pt.x(), plotRect.top()), QPointF(pt.x(), plotRect.bottom()));

        const QString lbl = formatValue(xv, xFormat_, true);
        const double tw = tickFm.horizontalAdvance(lbl);
        const double boxW = tw + 8.0;
        const double boxLeft =
            std::clamp(pt.x() - boxW * 0.5, outer.left() + 4.0, outer.right() - boxW - 4.0);
        const double textLeft = boxLeft + 4.0;
        const double textRight = textLeft + tw;

        const bool fitsAfterPrev = (textLeft >= lastXLabelRight + 6.0);
        const bool fitsBeforeLast = isLast || (textRight <= reservedLastLeft);
        if (fitsAfterPrev && fitsBeforeLast) {
            p.setPen(pal.textMuted);
            p.drawText(QRectF(boxLeft, plotRect.bottom() + 5.0, boxW, tickFm.height()),
                       Qt::AlignCenter, lbl);
            lastXLabelRight = textRight;
        }
    }

    // Plot border axes
    p.setPen(QPen(pal.border, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(plotRect);

    // Axis titles
    QFont axisFont = tickFont;
    axisFont.setBold(true);
    p.setFont(axisFont);
    p.setPen(pal.text);
    if (!xLabel_.isEmpty()) {
        p.drawText(QRectF(plotRect.left(), plotRect.bottom() + tickFm.height() + 8.0,
                          plotRect.width(), 18.0),
                   Qt::AlignCenter, xLabel_);
    }
    if (!yLabel_.isEmpty()) {
        p.save();
        p.translate(outer.left() + 15.0, plotRect.center().y());
        p.rotate(-90.0);
        p.drawText(QRectF(-plotRect.height() * 0.5, -10.0, plotRect.height(), 20.0),
                   Qt::AlignCenter, yLabel_);
        p.restore();
    }
    if (b.hasSecondary && !y2Label_.isEmpty()) {
        p.save();
        p.translate(outer.right() - 14.0, plotRect.center().y());
        p.rotate(90.0);
        p.setPen(pal.sorted);
        p.drawText(QRectF(-plotRect.height() * 0.5, -10.0, plotRect.height(), 20.0),
                   Qt::AlignCenter, y2Label_);
        p.restore();
    }

    // Big-O reference slopes (Log-Log mode)
    paintReferenceSlopes(p, plotRect, b, pal);

    // Draw series lines and markers
    p.save();
    p.setClipRect(plotRect.adjusted(-2.0, -2.0, 2.0, 2.0));
    QFont pointLabelFont = tickFont;
    pointLabelFont.setBold(true);
    const QFontMetricsF plFm(pointLabelFont);

    for (int si = 0; si < static_cast<int>(series_.size()); ++si) {
        const ChartSeries& s = series_[static_cast<std::size_t>(si)];
        std::vector<QPointF> screenPts;
        std::vector<int> origIdx;
        screenPts.reserve(s.points.size());
        origIdx.reserve(s.points.size());

        for (int pi = 0; pi < static_cast<int>(s.points.size()); ++pi) {
            const ChartPoint& pt = s.points[static_cast<std::size_t>(pi)];
            if (!std::isfinite(pt.x) || !std::isfinite(pt.y)) continue;
            if (isLog && !s.secondaryY && (pt.x <= 0.0 || pt.y <= 0.0)) continue;
            screenPts.push_back(dataToScreen(pt.x, pt.y, plotRect, b, s.secondaryY));
            origIdx.push_back(pi);
        }
        if (screenPts.empty()) continue;

        const bool isDimmed = interactive && hoveredSeries_ >= 0 && hoveredSeries_ != si && !s.isReference;
        QColor col = s.color;
        if (isDimmed) col.setAlpha(95);

        QPen linePen(col, (interactive && hoveredSeries_ == si) ? (s.penWidth + 1.1) : s.penWidth);
        linePen.setCapStyle(Qt::RoundCap);
        linePen.setJoinStyle(Qt::RoundJoin);
        if (s.dashed) {
            linePen.setStyle(Qt::DashLine);
        }
        p.setPen(linePen);
        p.setBrush(Qt::NoBrush);

        if (screenPts.size() >= 2) {
            QPainterPath path;
            path.moveTo(screenPts[0]);
            for (std::size_t k = 1; k < screenPts.size(); ++k) {
                path.lineTo(screenPts[k]);
            }
            p.drawPath(path);
        }

        // Markers + inline labels
        if (!s.isReference) {
            const double r = (interactive && hoveredSeries_ == si) ? 4.4 : 3.4;
            for (std::size_t k = 0; k < screenPts.size(); ++k) {
                const QPointF sp = screenPts[k];
                const int pi = origIdx[k];
                if (interactive) {
                    lastScreenPoints_.push_back(ScreenPoint{si, pi, sp});
                }
                p.setPen(QPen(pal.surface, 1.4));
                p.setBrush(col);
                p.drawEllipse(sp, r, r);

                const QString& lbl = s.points[static_cast<std::size_t>(pi)].label;
                if (!lbl.isEmpty()) {
                    p.setFont(pointLabelFont);
                    const double tw = plFm.horizontalAdvance(lbl);
                    double lx = std::clamp(sp.x() - tw * 0.5, plotRect.left() + 6.0,
                                           plotRect.right() - tw - 6.0);
                    double ly = sp.y() - 10.0;
                    if (ly < plotRect.top() + plFm.height() + 4.0) ly = sp.y() + plFm.height() + 8.0;
                    const QRectF pill(lx - 4.0, ly - plFm.ascent() - 2.0, tw + 8.0,
                                      plFm.height() + 3.0);
                    QColor bg = pal.surface;
                    bg.setAlpha(210);
                    p.setPen(Qt::NoPen);
                    p.setBrush(bg);
                    p.drawRoundedRect(pill, 4.0, 4.0);
                    p.setPen(col);
                    p.drawText(QPointF(lx, ly), lbl);
                }
            }
        }
    }
    p.restore();

    // Legend
    if (!legend.items.empty()) {
        p.setFont(legendFont);
        const double legTop = outer.bottom() - legend.totalHeight - 8.0;
        const double legLeft = outer.left() + 18.0;
        for (const LegendLayout::Item& item : legend.items) {
            const ChartSeries& s = series_[static_cast<std::size_t>(item.seriesIndex)];
            const QRectF r = item.rect.translated(legLeft, legTop);
            const double cy = r.center().y();

            QPen swPen(s.color, s.penWidth);
            if (s.dashed) swPen.setStyle(Qt::DashLine);
            p.setPen(swPen);
            p.drawLine(QPointF(r.left(), cy), QPointF(r.left() + 20.0, cy));
            if (!s.isReference) {
                p.setPen(Qt::NoPen);
                p.setBrush(s.color);
                p.drawEllipse(QPointF(r.left() + 10.0, cy), 3.0, 3.0);
            }
            p.setPen(pal.text);
            p.drawText(QRectF(r.left() + 26.0, r.top(), r.width() - 26.0, r.height()),
                       Qt::AlignLeft | Qt::AlignVCenter, s.name);
        }
    }

    // Interactive hover tooltip
    if (interactive && hoveredSeries_ >= 0) {
        paintHoverTooltip(p, outer, plotRect, b, pal);
    }
}
