#include "core/SortVerifier.h"

#include <cstddef>

namespace sortlab {

bool isSorted(std::span<const SortItem> items) noexcept {
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i - 1].value > items[i].value) {
            return false;
        }
    }
    return true;
}

bool isStable(std::span<const SortItem> items) noexcept {
    if (!isSorted(items)) {
        return false;
    }
    for (std::size_t i = 1; i < items.size(); ++i) {
        if (items[i - 1].value == items[i].value &&
            items[i - 1].originalIndex >= items[i].originalIndex) {
            return false;
        }
    }
    return true;
}

}  // namespace sortlab
