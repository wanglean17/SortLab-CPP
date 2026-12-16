#include "benchmark/ComplexityFitter.h"

#include <cmath>
#include <cstddef>

namespace sortlab {

namespace {

ModelFit fitSingleModel(ComplexityModel model, std::span<const EmpiricalPoint> points,
                        double yMean, double ssTot) {
    ModelFit out{};
    out.model = model;
    out.label = std::string(ComplexityFitter::modelLabel(model));

    double sumXY = 0.0;
    double sumXX = 0.0;
    for (const EmpiricalPoint& p : points) {
        if (p.n < 2.0) continue;
        const double x = ComplexityFitter::basisValue(model, p.n);
        sumXY += x * p.y;
        sumXX += x * x;
    }

    if (sumXX <= 1e-30) {
        out.coefficient = 0.0;
        out.rSquared = 0.0;
        return out;
    }

    const double c = sumXY / sumXX;
    out.coefficient = c;

    double ssRes = 0.0;
    for (const EmpiricalPoint& p : points) {
        if (p.n < 2.0) continue;
        const double pred = c * ComplexityFitter::basisValue(model, p.n);
        const double diff = p.y - pred;
        ssRes += diff * diff;
    }

    if (ssTot <= 1e-30) {
        out.rSquared = (ssRes <= 1e-30) ? 1.0 : 0.0;
    } else {
        out.rSquared = 1.0 - (ssRes / ssTot);
    }
    (void)yMean;
    return out;
}

}  // namespace

std::string_view ComplexityFitter::modelLabel(ComplexityModel model) noexcept {
    switch (model) {
        case ComplexityModel::Linear:
            return "O(n)";
        case ComplexityModel::Linearithmic:
            return "O(n log n)";
        case ComplexityModel::Quadratic:
            return "O(n^2)";
    }
    return "O(n log n)";
}

double ComplexityFitter::basisValue(ComplexityModel model, double n) noexcept {
    if (n <= 0.0) return 0.0;
    switch (model) {
        case ComplexityModel::Linear:
            return n;
        case ComplexityModel::Linearithmic:
            return n * std::log2(n);
        case ComplexityModel::Quadratic:
            return n * n;
    }
    return n;
}

FitResult ComplexityFitter::fit(std::span<const EmpiricalPoint> points) {
    FitResult result{};

    std::size_t validCount = 0;
    double sumY = 0.0;
    for (const EmpiricalPoint& p : points) {
        if (p.n >= 2.0 && std::isfinite(p.n) && std::isfinite(p.y)) {
            ++validCount;
            sumY += p.y;
        }
    }
    if (validCount < 2) {
        return result;
    }

    const double yMean = sumY / static_cast<double>(validCount);
    double ssTot = 0.0;
    for (const EmpiricalPoint& p : points) {
        if (p.n >= 2.0 && std::isfinite(p.n) && std::isfinite(p.y)) {
            const double dy = p.y - yMean;
            ssTot += dy * dy;
        }
    }

    result.linear = fitSingleModel(ComplexityModel::Linear, points, yMean, ssTot);
    result.linearithmic = fitSingleModel(ComplexityModel::Linearithmic, points, yMean, ssTot);
    result.quadratic = fitSingleModel(ComplexityModel::Quadratic, points, yMean, ssTot);
    result.valid = true;

    result.bestModel = ComplexityModel::Linear;
    double bestR2 = result.linear.rSquared;
    if (result.linearithmic.rSquared > bestR2) {
        bestR2 = result.linearithmic.rSquared;
        result.bestModel = ComplexityModel::Linearithmic;
    }
    if (result.quadratic.rSquared > bestR2) {
        result.bestModel = ComplexityModel::Quadratic;
    }

    return result;
}

}  // namespace sortlab
