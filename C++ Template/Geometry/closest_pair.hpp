#ifndef CP_GEOMETRY_CLOSEST_PAIR_HPP
#define CP_GEOMETRY_CLOSEST_PAIR_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace cp {

struct ClosestPair {
    unsigned __int128 distance_squared;
    std::size_t i, j;
};

// Find any pair of integer points at minimum distance. Return original indices
// i < j or nullopt for fewer than two points. O(n log n) time, O(n) space.
// The minimum squared distance must fit unsigned 128 bits; other distances may overflow.
inline std::optional<ClosestPair> closest_pair(
        const std::vector<std::pair<long long,long long>>& points) {
    using Wide = unsigned __int128;
    using Index = std::size_t;
    struct P { long long x, y; Index index; };
    const Index n = points.size();
    if (n < 2) return std::nullopt;
    std::vector<P> order(n);
    for (Index i = 0; i < n; ++i) order[i] = {points[i].first, points[i].second, i};
    std::sort(order.begin(), order.end(), [](const P& a, const P& b) {
        return std::tie(a.x,a.y,a.index) < std::tie(b.x,b.y,b.index);
    });
    for (Index i = 1; i < n; ++i) {
        const auto& a = order[i-1];
        const auto& b = order[i];
        if (a.x == b.x && a.y == b.y) return ClosestPair{0, a.index, b.index};
    }
    std::vector<P> scratch(n);
    std::optional<ClosestPair> best;

    // Widen before subtraction. The square of one coordinate always fits.
    auto square = [](long long x, long long y) {
        const auto d = static_cast<__int128>(x) - y;
        const auto magnitude = static_cast<Wide>(d < 0 ? -d : d);
        return magnitude * magnitude;
    };

    // Ignore sums beyond the supported result range until a closer pair is seen.
    auto consider = [&](const P& a, const P& b) {
        const Wide x = square(a.x,b.x), d = x + square(a.y,b.y);
        if (d >= x && (!best || d < best->distance_squared))
            best = ClosestPair{d, std::min(a.index,b.index), std::max(a.index,b.index)};
    };

    // On entry the subrange is sorted by x; on return it is sorted by y.
    // Reuse one scratch array for all merges and the active strip.
    auto solve = [&](auto&& self, Index lo, Index hi) -> void {
        auto first = order.data() + lo, last = order.data() + hi;
        auto by_y = [](const P& a, const P& b) { return a.y < b.y; };
        if (hi - lo <= 8) {
            for (Index i = lo; i < hi; ++i)
                for (Index j = lo; j < i; ++j) consider(order[i], order[j]);
            std::sort(first, last, by_y);
            return;
        }
        const auto mid = lo + (hi-lo)/2;
        const auto split = order[mid].x;
        self(self, lo, mid);
        self(self, mid, hi);
        auto middle = order.data() + mid;
        std::merge(first, middle, middle, last, scratch.data(), by_y);
        std::copy_n(scratch.data(), hi - lo, first);
        Index count = 0;
        for (auto it = first; it != last; ++it) {
            if (best && square(it->x,split) >= best->distance_squared) continue;
            for (Index j = count; j > 0; --j) {
                const auto& q = scratch[j-1];
                if (best && square(it->y,q.y) >= best->distance_squared) break;
                consider(*it,q);
            }
            scratch[count++] = *it;
        }
    };
    solve(solve, 0, n);
    if (!best) throw std::overflow_error("Closest squared distance exceeds 128 bits");
    return best;
}

} // namespace cp

#endif // CP_GEOMETRY_CLOSEST_PAIR_HPP
