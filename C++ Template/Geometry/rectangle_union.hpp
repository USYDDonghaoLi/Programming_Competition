#ifndef CP_GEOMETRY_RECTANGLE_UNION_HPP
#define CP_GEOMETRY_RECTANGLE_UNION_HPP

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Return (area, perimeter) for integer rectangles {x1,y1,x2,y2} in either
// corner order. Ignore zero-area rectangles. Include hole boundaries.
// O(n log n) time, O(n) space. Unsigned 128-bit results cover the full
// signed 64-bit coordinate box. Output with FastOutput::write_int.
inline std::pair<unsigned __int128, unsigned __int128> rectangle_union(
        const std::vector<std::array<long long, 4>>& rectangles) {
    using Wide = unsigned __int128;
    using Length = std::uint64_t;
    struct Event { long long x; int lo, hi, delta; };
    struct Node {
        Length length = 0;
        int cover = 0, parts = 0;
        bool first = false, last = false;
    };
    if (rectangles.size() > static_cast<std::size_t>(std::numeric_limits<int>::max() / 2))
        throw std::length_error("Too many rectangles");
    std::vector<Event> events;
    std::vector<long long> ys;
    events.reserve(2 * rectangles.size());
    ys.reserve(2 * rectangles.size());
    for (auto [x1, y1, x2, y2] : rectangles) {
        if (x1 == x2 || y1 == y2) continue;
        ys.push_back(y1);
        ys.push_back(y2);
    }
    if (ys.empty()) return {};
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    // Both events share the same compressed y-interval.
    for (auto [x1, y1, x2, y2] : rectangles) {
        if (x1 == x2 || y1 == y2) continue;
        if (x2 < x1) std::swap(x1, x2);
        if (y2 < y1) std::swap(y1, y2);
        const int lo = static_cast<int>(std::lower_bound(ys.begin(),ys.end(),y1)-ys.begin());
        const int hi = static_cast<int>(std::lower_bound(ys.begin()+lo+1,ys.end(),y2)-ys.begin());
        events.push_back({x1,lo,hi,1});
        events.push_back({x2,lo,hi,-1});
    }
    // Starts before ends at equal x cancel all shared vertical boundary.
    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.x != b.x ? a.x < b.x : a.delta > b.delta;
    });
    const int n = static_cast<int>(ys.size()) - 1;
    std::size_t capacity = 1;
    while (capacity < static_cast<std::size_t>(n)) capacity <<= 1;
    std::vector<Node> tree(2 * capacity);

    // Add delta on slabs [a,b), maintaining union length and connected runs.
    auto update = [&](auto&& self, std::size_t v, int lo, int hi, int a, int b, int delta) -> void {
        auto& state = tree[v];
        if (a <= lo && hi <= b) state.cover += delta;
        else {
            const int mid = lo + (hi - lo) / 2;
            if (a < mid) self(self, 2*v, lo, mid, a, b, delta);
            if (b > mid) self(self, 2*v+1, mid, hi, a, b, delta);
        }
        if (state.cover) {
            state.length = static_cast<Length>(ys[hi]) - static_cast<Length>(ys[lo]);
            state.parts = 1;
            state.first = state.last = true;
        } else if (hi - lo == 1) state = {};
        else {
            const auto& l = tree[2*v];
            const auto& r = tree[2*v+1];
            state.length = l.length + r.length;
            state.parts = l.parts + r.parts - (l.last && r.first);
            state.first = l.first;
            state.last = r.last;
        }
    };

    Wide area = 0, perimeter = 0;
    auto prev = events.front().x;
    for (const auto& e : events) {
        const auto dx = static_cast<Length>(e.x) - static_cast<Length>(prev);
        const auto old = tree[1].length;
        area += static_cast<Wide>(old) * dx;
        perimeter += static_cast<Wide>(2) * tree[1].parts * dx;
        update(update, 1, 0, n, e.lo, e.hi, e.delta);
        const auto now = tree[1].length;
        perimeter += now >= old ? now - old : old - now;
        prev = e.x;
    }
    return {area, perimeter};
}

} // namespace cp

#endif // CP_GEOMETRY_RECTANGLE_UNION_HPP
