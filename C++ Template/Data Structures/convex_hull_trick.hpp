#ifndef CP_DATA_STRUCTURES_CONVEX_HULL_TRICK_HPP
#define CP_DATA_STRUCTURES_CONVEX_HULL_TRICK_HPP
#include <cassert>
#include <deque>
#include <optional>

namespace cp {

// Exact signed 64-bit coefficients and x. Queries return signed 128-bit values.
class ConvexHullTrick {
    using I = __int128;
    struct Line {
        long long m, b;

        // Evaluate at x with a widened product and sum.
        I eval(long long x) const { return I(m) * x + b; }
    };
    std::deque<Line> lines;
    std::optional<long long> last;
    bool maximum;

    // Detect an empty optimality interval for the middle line with strictly ordered slopes.
    bool redundant(Line a, Line b, Line c) const {
        using U = unsigned __int128;
        I dy1 = maximum ? I(a.b) - b.b : I(b.b) - a.b;
        I dy2 = maximum ? I(b.b) - c.b : I(c.b) - b.b;
        I dx1 = maximum ? I(b.m) - a.m : I(a.m) - b.m;
        I dx2 = maximum ? I(c.m) - b.m : I(b.m) - c.m;
        if ((dy1 < 0) != (dy2 < 0)) return dy1 >= 0;
        if (dy1 < 0) return U(-dy1) * U(dx2) <= U(-dy2) * U(dx1);
        return U(dy1) * U(dx2) >= U(dy2) * U(dx1);
    }

public:
    // Start a minimum hull. Pass true for a maximum hull.
    explicit ConvexHullTrick(bool maximize = false) : maximum(maximize) {}

    // Insert m*x+b in amortized O(1). Slopes must decrease for min or increase for max, ties allowed.
    void add_line(long long m, long long b) {
        assert(lines.empty() || (maximum ? m >= lines.back().m : m <= lines.back().m));
        if (!lines.empty() && lines.back().m == m) {
            if (maximum ? lines.back().b >= b : lines.back().b <= b) return;
            lines.pop_back();
        }
        Line next{m, b};
        while (lines.size() >= 2 && redundant(lines[lines.size() - 2], lines.back(), next))
            lines.pop_back();
        lines.push_back(next);
    }

    // For nondecreasing x, return the optimum or nullopt if empty in amortized O(1).
    std::optional<I> query(long long x) {
        assert(!last || x >= *last);
        last = x;
        if (lines.empty()) return std::nullopt;
        while (lines.size() >= 2) {
            I a = lines[0].eval(x), b = lines[1].eval(x);
            if (maximum ? a > b : a < b) break;
            lines.pop_front();
        }
        return lines.front().eval(x);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_CONVEX_HULL_TRICK_HPP
