#ifndef CP_GEOMETRY_IOU_HPP
#define CP_GEOMETRY_IOU_HPP

#include <algorithm>
#include <array>
#include <type_traits>
#include <utility>

namespace cp {

// Supply two axis-aligned boxes (x1, y1, x2, y2) in either corner order.
// Return intersection area divided by union area, or 0 for zero union, in O(1).
template <class T = long double>
long double iou(std::array<T, 4> a, std::array<T, 4> b) {
    // Subtract integer endpoints before conversion to preserve narrow translated boxes.
    const auto length = [](T lo, T hi) -> long double {
        if (hi <= lo) return 0;
        if constexpr (std::is_integral_v<T>) return static_cast<__int128>(hi) - lo;
        return static_cast<long double>(hi) - lo;
    };
    long double intersection = 1, area_a = 1, area_b = 1;
    for (int axis = 0; axis < 2; ++axis) {
        if (a[axis] > a[axis + 2]) std::swap(a[axis], a[axis + 2]);
        if (b[axis] > b[axis + 2]) std::swap(b[axis], b[axis + 2]);
        const auto hi = std::min(a[axis + 2], b[axis + 2]);
        const auto lo = std::max(a[axis], b[axis]);
        intersection *= length(lo, hi);
        area_a *= length(a[axis], a[axis + 2]);
        area_b *= length(b[axis], b[axis + 2]);
    }
    if (!intersection) return 0;
    const long double total = area_a + area_b - intersection;
    return intersection / total;
}

}  // namespace cp

#endif  // CP_GEOMETRY_IOU_HPP
