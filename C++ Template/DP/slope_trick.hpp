#ifndef CP_DP_SLOPE_TRICK_HPP
#define CP_DP_SLOPE_TRICK_HPP
#include <algorithm>
#include <functional>
#include <limits>
#include <type_traits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Convex piecewise-linear functions with integer slope changes and a minimum.
// Use signed T wide enough for stored keys, offsets and returned costs.
// Up to 64-bit integers use widened intermediates and throw on narrowing overflow.
// With wider types all intermediate expressions must also fit T.
template<class T = long long>
class SlopeTrick {
    std::vector<T> left, right;
    T lo{}, hi{}, best;
    using Wide = std::conditional_t<std::is_integral_v<T> && sizeof(T) <= 8, __int128, T>;

    // Narrow only after evaluating a complete expression. Check bounded
    // integer costs, offsets and heap keys before storing them in T.
    static T checked(Wide value) {
        if constexpr (!std::is_same_v<T,Wide>) {
            if (value < std::numeric_limits<T>::lowest() || value > std::numeric_limits<T>::max())
                throw std::overflow_error("SlopeTrick value outside the chosen type");
        }
        return static_cast<T>(value);
    }

    // Replace a heap top in one downward pass. Compare defines heap priority.
    template<class Compare>
    static void replace_top(std::vector<T>& heap, T value, Compare cmp) {
        std::size_t i = 0;
        while (i < heap.size()/2) {
            auto child = 2*i + 1;
            if (child+1 < heap.size() && cmp(heap[child],heap[child+1])) ++child;
            if (!cmp(value,heap[child])) break;
            heap[i] = heap[child];
            i = child;
        }
        heap[i] = value;
    }

public:
    // Start with f(x)=value. Each added hinge takes one heap entry.
    explicit SlopeTrick(T value = T{}) : best(value) {}

    // Return the current minimum in O(1).
    T minimum() const { return best; }

    // Return both ends of the minimizer interval. nullopt means unbounded.
    std::pair<std::optional<T>,std::optional<T>> argmin() const {
        std::optional<T> l, r;
        if (!left.empty()) l = checked(Wide(left.front()) + lo);
        if (!right.empty()) r = checked(Wide(right.front()) + hi);
        return {l, r};
    }

    // Add a constant in O(1).
    void add_constant(T value) { best = checked(Wide(best) + value); }

    // Add max(a-x,0) in O(log n). Restore left <= right at the heap tops.
    void add_a_minus_x(T a) {
        if (!right.empty() && a > Wide(right.front()) + hi) {
            const Wide b = Wide(right.front()) + hi;
            const T cost = checked(Wide(best) + a - b);
            const T key = checked(Wide(a) - hi);
            left.push_back(checked(b - lo));
            replace_top(right, key, std::greater<T>{});
            best = cost;
        } else left.push_back(checked(Wide(a) - lo));
        std::push_heap(left.begin(), left.end());
    }

    // Add max(x-a,0) in O(log n).
    void add_x_minus_a(T a) {
        if (!left.empty() && a < Wide(left.front()) + lo) {
            const Wide b = Wide(left.front()) + lo;
            const T cost = checked(Wide(best) + b - a);
            const T key = checked(Wide(a) - lo);
            right.push_back(checked(b - hi));
            replace_top(left, key, std::less<T>{});
            best = cost;
        } else right.push_back(checked(Wide(a) - hi));
        std::push_heap(right.begin(), right.end(), std::greater<T>{});
    }

    // Add abs(x-a) in O(log n).
    void add_abs(T a) { add_a_minus_x(a); add_x_minus_a(a); }

    // Replace f(x) with f(x-delta) in O(1).
    void shift(T delta) { window_min(delta,delta); }

    // Take min f(y) over x-high <= y <= x-low in O(1).
    void window_min(T low, T high) {
        if (low > high) throw std::invalid_argument("Empty shift interval");
        const T new_lo = checked(Wide(lo) + low);
        hi = checked(Wide(hi) + high);
        lo = new_lo;
    }

    // Take min f(y) over y <= x. Discard the increasing side.
    void prefix_min() { right.clear(); hi = T{}; }

    // Take min f(y) over y >= x. Discard the decreasing side.
    void suffix_min() { left.clear(); lo = T{}; }

    // Evaluate f(x) in O(n) without consuming the breakpoints.
    T value_at(T x) const {
        Wide value = best;
        for (T v : left) value += std::max(Wide{}, Wide(v) + lo - x);
        for (T v : right) value += std::max(Wide{}, Wide(x) - hi - v);
        return checked(value);
    }
};
}  // namespace cp
#endif  // CP_DP_SLOPE_TRICK_HPP
