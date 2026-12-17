#include "renderers/ImageSortRenderer.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <tuple>

#include <QFileInfo>
#include <QFont>
#include <QLinearGradient>
#include <QPainterPath>
#include <QPolygonF>
#include <QRadialGradient>

ImageSortRenderer::ImageSortRenderer() : image_(generateDefaultPattern()) {}

QImage ImageSortRenderer::generateDefaultPattern(int width, int height) {
    QImage img(width, height, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor("#0F172A"));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double w = static_cast<double>(width);
    const double h = static_cast<double>(height);

    // 1. Vibrant horizontal multi-stop spectrum backdrop so every vertical slice has
    // a distinct color progression from left (indigo/blue) to right (amber/magenta).
    QLinearGradient sky(0.0, 0.0, w, 0.0);
    sky.setColorAt(0.00, QColor("#1E1B4B"));
    sky.setColorAt(0.20, QColor("#2563EB"));
    sky.setColorAt(0.42, QColor("#06B6D4"));
    sky.setColorAt(0.62, QColor("#10B981"));
    sky.setColorAt(0.82, QColor("#F59E0B"));
    sky.setColorAt(1.00, QColor("#EC4899"));
    p.fillRect(img.rect(), sky);

    // Subtle vertical lighting gradient for depth.
    QLinearGradient vertShade(0.0, 0.0, 0.0, h);
    vertShade.setColorAt(0.0, QColor(15, 23, 42, 70));
    vertShade.setColorAt(0.48, QColor(255, 255, 255, 18));
    vertShade.setColorAt(1.0, QColor(15, 23, 42, 145));
    p.fillRect(img.rect(), vertShade);

    // 2. Subtle crisp diagonal geometric bands in the upper area.
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = -2; i < 10; ++i) {
        const double x0 = i * (w * 0.14);
        QPolygonF band;
        band << QPointF(x0, 0.0) << QPointF(x0 + w * 0.055, 0.0)
             << QPointF(x0 - w * 0.12 + w * 0.055, h) << QPointF(x0 - w * 0.12, h);
        p.setBrush(QColor(255, 255, 255, (i % 2 == 0) ? 22 : 10));
        p.drawPolygon(band);
    }
    p.restore();

    // 3. Large glowing geometric sun/orb with crisp concentric rings (immediately shows scrambling).
    const QPointF orbCenter(w * 0.34, h * 0.38);
    const double orbRadius = h * 0.24;
    QRadialGradient glow(orbCenter, orbRadius * 2.1);
    glow.setColorAt(0.0, QColor(255, 251, 235, 230));
    glow.setColorAt(0.45, QColor(253, 224, 71, 120));
    glow.setColorAt(1.0, QColor(253, 224, 71, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(orbCenter, orbRadius * 2.1, orbRadius * 2.1);

    p.setBrush(QColor("#FEF08A"));
    p.setPen(QPen(QColor("#FFFFFF"), 4.0));
    p.drawEllipse(orbCenter, orbRadius, orbRadius);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 170), 3.0, Qt::DashLine));
    p.drawEllipse(orbCenter, orbRadius * 1.38, orbRadius * 1.38);

    // 4. Crisp sweeping wave / ribbon from bottom-left to top-right.
    QPainterPath ribbon;
    const int samples = 180;
    for (int i = 0; i <= samples; ++i) {
        const double u = static_cast<double>(i) / static_cast<double>(samples);
        const double x = u * w;
        const double y = h * (0.72 - 0.44 * u) + std::sin(u * 3.0 * std::numbers::pi_v<double>) * (h * 0.11);
        if (i == 0) {
            ribbon.moveTo(x, y);
        } else {
            ribbon.lineTo(x, y);
        }
    }
    p.setPen(QPen(QColor(15, 23, 42, 140), 18.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(ribbon);
    p.setPen(QPen(QColor("#FFFFFF"), 9.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(ribbon);

    // 5. Crisp geometric diamond landmarks along a rising diagonal.
    const double diamondPos[][2] = {{0.16, 0.24}, {0.58, 0.28}, {0.78, 0.46}, {0.88, 0.22}};
    const QColor diamondColors[] = {QColor("#38BDF8"), QColor("#FFFFFF"), QColor("#FDE047"),
                                    QColor("#F472B6")};
    for (int k = 0; k < 4; ++k) {
        const double cx = w * diamondPos[k][0];
        const double cy = h * diamondPos[k][1];
        const double r = h * (k == 1 ? 0.095 : 0.068);
        QPolygonF poly;
        poly << QPointF(cx, cy - r) << QPointF(cx + r, cy) << QPointF(cx, cy + r)
             << QPointF(cx - r, cy);
        p.setPen(QPen(QColor("#0F172A"), 4.0));
        p.setBrush(diamondColors[k]);
        p.drawPolygon(poly);
    }

    // 6. Layered low-poly mountain silhouette at the bottom with high-contrast horizon ridge.
    QPolygonF backRange;
    backRange << QPointF(0.0, h) << QPointF(0.0, h * 0.72) << QPointF(w * 0.18, h * 0.56)
              << QPointF(w * 0.36, h * 0.70) << QPointF(w * 0.56, h * 0.50)
              << QPointF(w * 0.74, h * 0.67) << QPointF(w * 0.90, h * 0.53)
              << QPointF(w, h * 0.64) << QPointF(w, h);
    p.setPen(QPen(QColor(255, 255, 255, 190), 3.0));
    p.setBrush(QColor(30, 41, 59, 205));
    p.drawPolygon(backRange);

    QPolygonF frontRange;
    frontRange << QPointF(0.0, h) << QPointF(0.0, h * 0.84) << QPointF(w * 0.14, h * 0.74)
               << QPointF(w * 0.30, h * 0.86) << QPointF(w * 0.48, h * 0.68)
               << QPointF(w * 0.68, h * 0.83) << QPointF(w * 0.84, h * 0.71)
               << QPointF(w, h * 0.80) << QPointF(w, h);
    p.setPen(QPen(QColor("#38BDF8"), 3.5));
    p.setBrush(QColor(15, 23, 42, 235));
    p.drawPolygon(frontRange);

    // 7. Crisp bottom horizontal spectrum stripe so even slight local inversions stand out.
    const double stripeH = h * 0.045;
    QLinearGradient barGrad(0.0, 0.0, w, 0.0);
    barGrad.setColorAt(0.00, QColor("#6366F1"));
    barGrad.setColorAt(0.25, QColor("#06B6D4"));
    barGrad.setColorAt(0.50, QColor("#34D399"));
    barGrad.setColorAt(0.75, QColor("#FBBF24"));
    barGrad.setColorAt(1.00, QColor("#FB7185"));
    p.setPen(Qt::NoPen);
    p.fillRect(QRectF(0.0, h - stripeH, w, stripeH), barGrad);

    p.end();
    return img;
}

void ImageSortRenderer::setReferenceItems(std::span<const sortlab::SortItem> items) {
    refSize_ = items.size();
    if (items.empty()) {
        rankByOriginalIndex_.clear();
        return;
    }

    int maxOrig = -1;
    bool denseValid = true;
    for (const auto& it : items) {
        if (it.originalIndex < 0) {
            denseValid = false;
            break;
        }
        maxOrig = std::max(maxOrig, it.originalIndex);
    }

    if (!denseValid || static_cast<std::size_t>(maxOrig + 1) > items.size() * 4 + 64) {
        rankByOriginalIndex_.clear();
        return;
    }

    std::vector<sortlab::SortItem> sorted(items.begin(), items.end());
    std::sort(sorted.begin(), sorted.end(), [](const sortlab::SortItem& a, const sortlab::SortItem& b) {
        return std::tie(a.value, a.originalIndex) < std::tie(b.value, b.originalIndex);
    });

    rankByOriginalIndex_.assign(static_cast<std::size_t>(maxOrig + 1), -1);
    for (std::size_t r = 0; r < sorted.size(); ++r) {
        const int orig = sorted[r].originalIndex;
        if (orig >= 0 && static_cast<std::size_t>(orig) < rankByOriginalIndex_.size()) {
            rankByOriginalIndex_[static_cast<std::size_t>(orig)] = static_cast<int>(r);
        }
    }
}

bool ImageSortRenderer::loadImage(const QString& filePath, QString* errorOut) {
    QImage loaded(filePath);
    if (loaded.isNull()) {
        if (errorOut != nullptr) {
            *errorOut = QStringLiteral("Не удалось открыть изображение: %1").arg(filePath);
        }
        return false;
    }
    // Cap huge images for snappy 60 FPS slicing without hurting crispness.
    constexpr int kMaxDim = 1600;
    if (loaded.width() > kMaxDim || loaded.height() > kMaxDim) {
        loaded = loaded.scaled(kMaxDim, kMaxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    image_ = loaded.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    customImage_ = true;
    imageTitle_ = QFileInfo(filePath).fileName();
    return true;
}

void ImageSortRenderer::resetToDefaultImage() {
    image_ = generateDefaultPattern();
    customImage_ = false;
    imageTitle_ = QStringLiteral("Встроенный паттерн");
}

std::vector<int> ImageSortRenderer::computeRanksFor(
    const std::vector<sortlab::SortItem>& items) const {
    const std::size_t n = items.size();
    std::vector<int> ranks(n, 0);
    if (n == 0) return ranks;

    // Fast O(n) path using cached reference table.
    if (refSize_ == n && !rankByOriginalIndex_.empty()) {
        bool allOk = true;
        for (std::size_t i = 0; i < n; ++i) {
            const int orig = items[i].originalIndex;
            if (orig < 0 || static_cast<std::size_t>(orig) >= rankByOriginalIndex_.size()) {
                allOk = false;
                break;
            }
            const int r = rankByOriginalIndex_[static_cast<std::size_t>(orig)];
            if (r < 0 || static_cast<std::size_t>(r) >= n) {
                allOk = false;
                break;
            }
            ranks[i] = r;
        }
        if (allOk) return ranks;
    }

    // Fallback: compute exact sorted rank directly from current items.
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return std::tie(items[a].value, items[a].originalIndex, a) <
               std::tie(items[b].value, items[b].originalIndex, b);
    });
    for (std::size_t r = 0; r < n; ++r) {
        ranks[order[r]] = static_cast<int>(r);
    }
    return ranks;
}

void ImageSortRenderer::paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) {
    if (ctx.state == nullptr || ctx.palette == nullptr || image_.isNull()) return;
    const auto& items = ctx.state->items;
    const int n = static_cast<int>(items.size());
    if (n == 0) return;

    const ThemePalette& pal = *ctx.palette;

    // Reserve clean vertical zones: top marker/badge bar, image frame, bottom stability strip.
    const double approxSlot = std::max(1.0, (area.width() - 28.0) / n);
    const bool showBadges = n <= 35 && approxSlot >= 18.0;
    const double topMarkerZone = (showBadges ? 21.0 : 4.0) + 10.0;
    const bool stabilityLabels = ctx.showStability && approxSlot >= 16.0;
    const double stabilityGap = ctx.showStability ? 10.0 : 0.0;
    const double stabilityTickH = 5.0;
    const double stabilityLabelH = stabilityLabels ? 14.0 : 0.0;
    const double stabilityZone =
        ctx.showStability ? (stabilityTickH + (stabilityLabels ? 2.0 + stabilityLabelH : 0.0) + 8.0)
                          : 12.0;

    const QRectF avail = area.adjusted(14.0, topMarkerZone, -14.0, -(stabilityGap + stabilityZone));
    if (avail.width() < 20.0 || avail.height() < 20.0) return;

    // Fit image proportionally inside avail while keeping crisp centering.
    const double imgW = static_cast<double>(image_.width());
    const double imgH = static_cast<double>(image_.height());
    const double scale = std::min(avail.width() / imgW, avail.height() / imgH);
    const double drawW = std::max(16.0, imgW * scale);
    const double drawH = std::max(16.0, imgH * scale);
    const QRectF frameRect(avail.center().x() - drawW / 2.0, avail.center().y() - drawH / 2.0,
                           drawW, drawH);

    const std::vector<int> ranks = computeRanksFor(items);
    const double stripW = frameRect.width() / static_cast<double>(n);

    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Subtle dark backdrop frame behind the image.
    painter.setPen(Qt::NoPen);
    painter.setBrush(pal.base);
    painter.drawRoundedRect(frameRect.adjusted(-2.0, -2.0, 2.0, 2.0), 6.0, 6.0);

    // Clip strips to rounded image frame.
    QPainterPath clipPath;
    clipPath.addRoundedRect(frameRect, 5.0, 5.0);
    painter.save();
    painter.setClipPath(clipPath);

    // Draw the n vertical strips.
    for (int i = 0; i < n; ++i) {
        const int rank = std::clamp(ranks[static_cast<std::size_t>(i)], 0, n - 1);
        const double srcX = (static_cast<double>(rank) / static_cast<double>(n)) * imgW;
        const double srcNextX = (static_cast<double>(rank + 1) / static_cast<double>(n)) * imgW;
        const QRectF srcRect(srcX, 0.0, std::max(0.5, srcNextX - srcX), imgH);

        const double dstX = frameRect.left() + static_cast<double>(i) * stripW;
        const double dstNextX = frameRect.left() + static_cast<double>(i + 1) * stripW;
        // Slight +0.4 overlap avoids subpixel seams between adjacent strips.
        const QRectF dstRect(dstX, frameRect.top(), (dstNextX - dstX) + 0.4, frameRect.height());

        painter.drawImage(dstRect, image_, srcRect);
    }

    // Subtle overlay + crisp vertical frame on active strips (Compare / Swap / Write / Pivot).
    for (int i = 0; i < n; ++i) {
        const ElementState st = classifyElement(ctx, i);
        if (st != ElementState::Compare && st != ElementState::Swap && st != ElementState::Pivot) {
            continue;
        }
        const QColor c = colorFor(st, pal);
        const double dstX = frameRect.left() + static_cast<double>(i) * stripW;
        const QRectF stripRect(dstX, frameRect.top(), std::max(1.5, stripW), frameRect.height());

        painter.setPen(Qt::NoPen);
        painter.setBrush(withAlpha(c, 68));
        painter.drawRect(stripRect);

        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(c, std::clamp(stripW * 0.14, 1.5, 2.8)));
        painter.drawRect(stripRect.adjusted(0.75, 0.75, -0.75, -0.75));
    }

    painter.restore();  // remove clip

    // Crisp outer frame border.
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(pal.border, 1.2));
    painter.drawRoundedRect(frameRect, 5.0, 5.0);

    // Top marker bar (above the image frame): shows active subarray, sorted strips,
    // and bright markers/badges for Compare / Swap / Write / Pivot.
    const double markerY = frameRect.top() - 7.0;
    const auto& s = *ctx.state;
    if (s.rangeLo >= 0 && s.rangeHi >= s.rangeLo && s.rangeHi < n) {
        const double x1 = frameRect.left() + s.rangeLo * stripW;
        const double x2 = frameRect.left() + (s.rangeHi + 1) * stripW;
        painter.setPen(Qt::NoPen);
        painter.setBrush(withAlpha(pal.inRange, 130));
        painter.drawRoundedRect(QRectF(x1, markerY + 2.0, std::max(2.0, x2 - x1), 2.5), 1.0, 1.0);
    }

    for (int i = 0; i < n; ++i) {
        const ElementState st = classifyElement(ctx, i);
        const double x = frameRect.left() + static_cast<double>(i) * stripW;
        const double cx = x + stripW / 2.0;

        if (st == ElementState::Sorted) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(withAlpha(pal.sorted, 210));
            painter.drawRect(QRectF(x, markerY + 1.5, std::max(1.0, stripW - 0.5), 3.0));
        } else if (st == ElementState::Compare || st == ElementState::Swap ||
                   st == ElementState::Pivot) {
            const QColor c = colorFor(st, pal);
            painter.setPen(Qt::NoPen);
            painter.setBrush(c);
            const double markW = std::max(3.0, stripW - 1.0);
            painter.drawRoundedRect(QRectF(cx - markW / 2.0, markerY - 1.0, markW, 5.5), 2.0, 2.0);

            if (showBadges) {
                QString badgeText;
                QColor badgeColor;
                if (operationBadgeFor(ctx, i, &badgeText, &badgeColor)) {
                    const double badgeBottom = std::max(area.top() + 17.0, markerY - 3.0);
                    drawOperationBadge(painter, cx, badgeBottom, std::max(stripW + 6.0, 26.0),
                                       badgeText, badgeColor, pal);
                }
            }
        }
    }

    // Bottom stability strip (hue by originalIndex + index label when space allows).
    if (ctx.showStability) {
        const double tickY = frameRect.bottom() + stabilityGap;
        painter.setPen(QPen(withAlpha(pal.border, 140), 1.0));
        painter.drawLine(QPointF(frameRect.left(), tickY - 5.0),
                         QPointF(frameRect.right(), tickY - 5.0));

        const bool drawText = stripW >= 16.0;
        if (drawText) {
            QFont f = painter.font();
            f.setPixelSize(static_cast<int>(std::clamp(stripW * 0.38, 8.0, 11.0)));
            painter.setFont(f);
        }

        const bool gap = stripW >= 5.0;
        const double tickW = gap ? stripW - std::min(2.5, stripW * 0.18) : std::max(1.0, stripW);
        for (int i = 0; i < n; ++i) {
            const auto& item = items[static_cast<std::size_t>(i)];
            const double slotLeft = frameRect.left() + static_cast<double>(i) * stripW;
            const double tx = slotLeft + (stripW - tickW) / 2.0;
            const float hue = static_cast<float>(item.originalIndex % 64) / 64.0f;
            const QColor tick =
                QColor::fromHsvF(hue, 0.65f, pal.mode == ThemeMode::Dark ? 0.95f : 0.85f);
            painter.setPen(Qt::NoPen);
            painter.setBrush(tick);
            painter.drawRoundedRect(QRectF(tx, tickY, tickW, stabilityTickH), 1.5, 1.5);
            if (drawText) {
                painter.setPen(pal.textMuted);
                painter.drawText(QRectF(slotLeft, tickY + stabilityTickH + 2.0, stripW, stabilityLabelH),
                                 Qt::AlignCenter, QString::number(item.originalIndex));
            }
        }
    }

    painter.restore();
}
