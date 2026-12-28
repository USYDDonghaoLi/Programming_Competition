#ifndef CP_GEOMETRY_CONVEX_HULL_HPP
#define CP_GEOMETRY_CONVEX_HULL_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace cp {

// Exact predicates for integer coordinates with absolute values up to 10^18.
// The wide integer type is available on 64-bit GCC and Clang.
using HullWide = __int128;

struct HullPoint {
    long long x, y;

    // Compare integer coordinates exactly for deduplication.
    bool operator==(HullPoint b) const { return x == b.x && y == b.y; }

    // Order points lexicographically by x, then by y.
    bool operator<(HullPoint b) const { return x == b.x ? y < b.y : x < b.x; }

    // Return the exact squared distance to b in O(1).
    HullWide distance_squared(HullPoint b) const {
        const HullWide dx = HullWide(x) - b.x, dy = HullWide(y) - b.y;
        return dx * dx + dy * dy;
    }

    // Return Euclidean distance to another integer point.
    long double distance_to(HullPoint b) const {
        return std::sqrt(static_cast<long double>(distance_squared(b)));
    }
};

// Return twice the signed area of triangle oab, positive for counterclockwise order.
inline HullWide cross_product(HullPoint o, HullPoint a, HullPoint b) {
    return (HullWide(a.x) - o.x) * (HullWide(b.y) - o.y)
         - (HullWide(a.y) - o.y) * (HullWide(b.x) - o.x);
}

// Build the counterclockwise hull from the lexicographic minimum in O(n log n).
// Keep collinear boundary points on request. A collinear hull then follows sorted order.
inline std::vector<HullPoint> convex_hull(std::vector<HullPoint> points,
                                          bool include_collinear = false) {
    std::sort(points.begin(), points.end());
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() < 3) return points;
    if (include_collinear) {
        bool line = true;
        for (HullPoint p : points)
            if (cross_product(points.front(), points.back(), p)) {
                line = false;
                break;
            }
        if (line) return points;
    }
    std::vector<HullPoint> hull;
    hull.reserve(points.size() + 1);
    for (int pass = 0; pass < 2; ++pass) {
        const auto begin = hull.size();
        for (HullPoint p : points) {
            while (hull.size() >= begin + 2) {
                const auto turn = cross_product(hull[hull.size() - 2], hull.back(), p);
                if (turn > 0 || (turn == 0 && include_collinear)) break;
                hull.pop_back();
            }
            hull.push_back(p);
        }
        hull.pop_back();
        if (!pass) std::reverse(points.begin(), points.end());
    }
    return hull;
}

class ConvexHull {
    std::vector<HullPoint> h_;

public:
    // Build a strict integer hull in O(n log n) for repeated queries.
    explicit ConvexHull(std::vector<HullPoint> points) : h_(convex_hull(std::move(points))) {}

    // Read the counterclockwise hull vertices without copying them.
    const std::vector<HullPoint>& get_hull_points() const { return h_; }

    // Return the lower chain, left to right excluding the last endpoint, in O(h).
    std::vector<HullPoint> lower_hull() const {
        return {h_.begin(), std::max_element(h_.begin(), h_.end())};
    }

    // Return the upper chain, right to left excluding the last endpoint, in O(h).
    std::vector<HullPoint> upper_hull() const {
        if (h_.size() < 2) return {};
        return {std::max_element(h_.begin(), h_.end()), h_.end()};
    }

    // Return twice the exact nonnegative area by triangulation in O(h).
    HullWide twice_area() const {
        HullWide sum = 0;
        for (std::size_t i = 2; i < h_.size(); ++i)
            sum += cross_product(h_[0], h_[i - 1], h_[i]);
        return sum;
    }

    // Return the unsigned area, including zero for degenerate hulls, in O(h).
    long double area() const { return static_cast<long double>(twice_area()) / 2; }

    // Return the closed perimeter in O(h). A segment contributes twice its length.
    long double perimeter() const {
        long double result = 0;
        for (std::size_t i = 0; i < h_.size(); ++i)
            result += h_[i].distance_to(h_[(i + 1) % h_.size()]);
        return result;
    }

    // Classify p in O(log h) as outside (0), boundary (1), or strictly inside (2).
    int locate(HullPoint p) const {
        const int n = static_cast<int>(h_.size());
        if (n < 2) return n && h_[0] == p;
        const auto left = cross_product(h_[0], h_[1], p);
        const auto right = cross_product(h_[0], h_.back(), p);
        if (left < 0 || right > 0) return 0;
        if (!left || !right) {
            const auto end = !left ? h_[1] : h_.back();
            return !(p < h_[0]) && !(end < p);
        }
        int lo = 1, hi = n - 1;
        while (hi - lo > 1) {
            const int mid = lo + (hi - lo) / 2;
            if (cross_product(h_[0], h_[mid], p) >= 0) lo = mid;
            else hi = mid;
        }
        const auto side = cross_product(h_[lo], h_[hi], p);
        return side > 0 ? 2 : side == 0;
    }

    // Return whether p is strictly inside, excluding all boundary points.
    bool contains_point(HullPoint p) const { return locate(p) == 2; }

    // Return whether p belongs to the closed hull, including point and segment hulls.
    bool contains_or_on_boundary(HullPoint p) const { return locate(p) != 0; }

    // Return the exact maximum squared distance by rotating calipers in O(h).
    HullWide diameter_squared() const {
        const int n = static_cast<int>(h_.size());
        if (n < 3) return n == 2 ? h_[0].distance_squared(h_[1]) : 0;
        HullWide best = 0;
        int j = 1;
        for (int i = 0; i < n; ++i) {
            const auto a = h_[i], b = h_[(i + 1) % n];
            while (cross_product(a, b, h_[(j + 1) % n]) > cross_product(a, b, h_[j]))
                j = (j + 1) % n;
            best = std::max({best, a.distance_squared(h_[j]), b.distance_squared(h_[j])});
        }
        return best;
    }

    // Return the farthest-pair distance in O(h), zero for fewer than two vertices.
    long double diameter() const { return std::sqrt(static_cast<long double>(diameter_squared())); }
};

}  // namespace cp

#endif  // CP_GEOMETRY_CONVEX_HULL_HPP
