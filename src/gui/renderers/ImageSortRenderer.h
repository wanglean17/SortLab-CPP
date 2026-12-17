#pragma once
// 4th visualization strategy: slices an image into n vertical strips mapped to the sorted
// rank of each element (tie-broken by originalIndex, so duplicates and negative values
// always map 1-to-1 to [0, n-1]).

#include <span>
#include <vector>

#include <QImage>
#include <QString>

#include "core/SortTypes.h"
#include "renderers/ISortRenderer.h"

class ImageSortRenderer final : public ISortRenderer {
public:
    ImageSortRenderer();

    [[nodiscard]] QString displayName() const override {
        return QStringLiteral("Сортировка изображения");
    }

    // Recomputes originalIndex -> sorted rank [0, n-1] lookup table for the current array.
    void setReferenceItems(std::span<const sortlab::SortItem> items);

    // Load a user image (PNG/JPG/BMP/WebP). Returns false and fills errorOut on failure.
    [[nodiscard]] bool loadImage(const QString& filePath, QString* errorOut = nullptr);
    void resetToDefaultImage();

    [[nodiscard]] bool isCustomImage() const noexcept { return customImage_; }
    [[nodiscard]] QString imageTitle() const { return imageTitle_; }
    [[nodiscard]] bool hasValidImage() const noexcept { return !image_.isNull(); }

    void paint(QPainter& painter, const QRectF& area, const RenderContext& ctx) override;

private:
    [[nodiscard]] static QImage generateDefaultPattern(int width = 960, int height = 540);
    [[nodiscard]] std::vector<int> computeRanksFor(
        const std::vector<sortlab::SortItem>& items) const;

    QImage image_;
    bool customImage_ = false;
    QString imageTitle_ = QStringLiteral("Встроенный паттерн");
    std::vector<int> rankByOriginalIndex_;
    std::size_t refSize_ = 0;
};
