#pragma once
// Empirical complexity fitting via Ordinary Least Squares (OLS) and R^2.
// Pure C++20 + STL: no Qt here.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace sortlab {

enum class ComplexityModel : std::uint8_t {
    Linear,        // c * n
    Linearithmic,  // c * n * log2(n)
    Quadratic,     // c * n^2
};

struct EmpiricalPoint {
    double n = 0.0;  // input array size
    double y = 0.0;  // measured time (us) or operation count
};

struct ModelFit {
    ComplexityModel model = ComplexityModel::Linearithmic;
    double coefficient = 0.0;  // OLS slope c in y ~ c * f(n)
    double rSquared = 0.0;     // coefficient of determination R^2
    std::string label;         // e.g. "O(n log n)"
};

struct FitResult {
    bool valid = false;
    ComplexityModel bestModel = ComplexityModel::Linearithmic;
    ModelFit linear{};
    ModelFit linearithmic{};
    ModelFit quadratic{};

    [[nodiscard]] const ModelFit& best() const noexcept {
        switch (bestModel) {
            case ComplexityModel::Linear:
                return linear;
            case ComplexityModel::Linearithmic:
                return linearithmic;
            case ComplexityModel::Quadratic:
                return quadratic;
        }
        return linearithmic;
    }
};

class ComplexityFitter {
public:
    [[nodiscard]] static std::string_view modelLabel(ComplexityModel model) noexcept;
    [[nodiscard]] static double basisValue(ComplexityModel model, double n) noexcept;

    // Fits empirical (n, y) points against c*n, c*n*log2(n), and c*n^2 using OLS
    // through the origin and selects the model with the highest R^2.
    [[nodiscard]] static FitResult fit(std::span<const EmpiricalPoint> points);
};

}  // namespace sortlab
