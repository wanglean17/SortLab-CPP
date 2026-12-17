#pragma once
// Custom HiDPI QPainter chart widget for SortLab benchmarks (no QtCharts).
// Supports Linear and Log-Log scales, theoretical Big-O reference slopes,
// secondary Y-axis (for Speedup E(p)), interactive hover tooltips, and offscreen PNG export.

#include <vector>

#include <QColor>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QWidget>

#include "Theme.h"

enum class ChartScaleMode {
    Linear,
    LogLog,
};

enum class ChartAxisFormat {
    Integer,
    Milliseconds,
    Operations,
    Bytes,
    Speedup,
    Percent,
};

struct ChartPoint {
    double x = 0.0;
    double y = 0.0;
    QString note;   // extra info displayed in hover tooltip
    QString label;  // optional inline annotation near the point
};

struct ChartSeries {
    QString id;
    QString name;
    QColor color;
    bool dashed = false;
    bool secondaryY = false;   // plotted against right Y-axis (e.g., E(p) %)
    bool isReference = false;  // guide line (e.g., ideal S(p) = p)
    double penWidth = 2.2;
    std::vector<ChartPoint> points;
};

class ChartWidget : public QWidget {
    Q_OBJECT

public:
    explicit ChartWidget(QWidget* parent = nullptr);

    void setThemePalette(const ThemePalette& palette);
    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);
    void setXAxis(const QString& label, ChartAxisFormat format);
    void setYAxis(const QString& label, ChartAxisFormat format);
    void setSecondaryYAxis(const QString& label, ChartAxisFormat format);
    void setEmptyMessage(const QString& message);
    void setExplicitXTicks(std::vector<double> ticks);
    void setScaleMode(ChartScaleMode mode);
    void setShowReferenceSlopes(bool show);
    void setSeries(std::vector<ChartSeries> series);
    void clear();

    [[nodiscard]] ChartScaleMode scaleMode() const noexcept { return scaleMode_; }
    [[nodiscard]] bool showReferenceSlopes() const noexcept { return showReferenceSlopes_; }
    [[nodiscard]] bool hasData() const noexcept;

    // Renders the chart offscreen at HiDPI resolution for PNG / HTML export.
    [[nodiscard]] QPixmap renderToPixmap(const QSize& logicalSize, double dpr = 2.0,
                                         const ThemePalette* overridePalette = nullptr) const;

    // Distinct accessible palette for up to 17 algorithms in Light / Dark themes.
    [[nodiscard]] static QColor seriesColor(int index, ThemeMode mode);
    [[nodiscard]] static QString formatValue(double value, ChartAxisFormat format, bool compact);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct Bounds {
        double xMin = 0.0;
        double xMax = 1.0;
        double yMin = 0.0;
        double yMax = 1.0;
        double y2Min = 0.0;
        double y2Max = 100.0;
        bool hasPrimary = false;
        bool hasSecondary = false;
    };

    struct ScreenPoint {
        int seriesIndex = -1;
        int pointIndex = -1;
        QPointF pos;
    };

    struct LegendLayout {
        struct Item {
            int seriesIndex = 0;
            QRectF rect;
        };
        std::vector<Item> items;
        double totalHeight = 0.0;
    };

    [[nodiscard]] Bounds computeBounds() const;
    [[nodiscard]] LegendLayout layoutLegend(const QFontMetricsF& fm, double maxWidth) const;
    [[nodiscard]] QRectF computePlotRect(const QRectF& outer, double legendHeight,
                                         bool hasSecondary) const;
    [[nodiscard]] QPointF dataToScreen(double x, double y, const QRectF& plotRect,
                                       const Bounds& b, bool secondaryY) const;
    [[nodiscard]] std::vector<double> buildTicks(double lo, double hi, bool logAxis,
                                                 bool isX) const;

    void paintChart(QPainter& p, const QRectF& outer, const ThemePalette& pal,
                    bool interactive) const;
    void paintReferenceSlopes(QPainter& p, const QRectF& plotRect, const Bounds& b,
                              const ThemePalette& pal) const;
    void paintHoverTooltip(QPainter& p, const QRectF& outer, const QRectF& plotRect,
                           const Bounds& b, const ThemePalette& pal) const;

    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    QString title_;
    QString subtitle_;
    QString xLabel_;
    QString yLabel_;
    QString y2Label_;
    QString emptyMessage_ = QStringLiteral("Запустите бенчмарк, чтобы построить график");
    ChartAxisFormat xFormat_ = ChartAxisFormat::Integer;
    ChartAxisFormat yFormat_ = ChartAxisFormat::Milliseconds;
    ChartAxisFormat y2Format_ = ChartAxisFormat::Percent;
    ChartScaleMode scaleMode_ = ChartScaleMode::Linear;
    bool showReferenceSlopes_ = true;
    std::vector<double> explicitXTicks_;
    std::vector<ChartSeries> series_;

    mutable std::vector<ScreenPoint> lastScreenPoints_;
    int hoveredSeries_ = -1;
    int hoveredPoint_ = -1;
};
