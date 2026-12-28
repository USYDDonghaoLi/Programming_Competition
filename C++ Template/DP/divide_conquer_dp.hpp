#ifndef CP_DP_DIVIDE_CONQUER_DP_HPP
#define CP_DP_DIVIDE_CONQUER_DP_HPP
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// For first <= r <= n minimize previous[l]+cost(l,r) for first-1 <= l < r.
// Require valid previous entries, sums fitting T and nondecreasing leftmost
// minimizers. For g nonempty groups pass first=g and zero-based [l,r) costs.
// The unused prefix contains T{}. Supply &splits to record the minimizing l.
// Reuse capacity across layers with distinct previous, values and splits arrays.
// O(n log(n+1)) cost calls and O(log(n+1)) stack space besides the results.
template<class T, class Cost>
void divide_conquer_dp_into(const std::vector<T>& previous, Cost&& cost, std::vector<T>& values,
                            int first = 1, std::vector<int>* splits = nullptr) {
    if (static_cast<const void*>(&previous) == &values ||
        (splits && (static_cast<const void*>(splits) == &previous ||
                    static_cast<const void*>(splits) == &values)))
        throw std::invalid_argument("Use distinct input, output and split buffers");
    if (first < 1 || static_cast<std::size_t>(first) > previous.size() ||
        previous.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::invalid_argument("Invalid prefix layer or first endpoint");
    const int n = static_cast<int>(previous.size()) - 1;
    values.resize(previous.size());
    std::fill_n(values.begin(), first, T{});
    if (splits) {
        splits->resize(previous.size());
        std::fill_n(splits->begin(), first, -1);
    }
    // Split a nonempty inclusive endpoint interval using valid candidate bounds.
    auto solve = [&](auto&& self, int left, int right, int low, int high) -> void {
        const int mid = left + (right-left)/2;
        int arg = low;
        T best = previous[low] + cost(low, mid);
        for (int i = low+1; i <= std::min(high,mid-1); ++i) {
            const T value = previous[i] + cost(i, mid);
            if (value < best) { best = value; arg = i; }
        }
        values[mid] = best;
        if (splits) (*splits)[mid] = arg;
        if (left < mid) self(self, left, mid-1, low, arg);
        if (mid < right) self(self, mid+1, right, arg, high);
    };
    if (first <= n) solve(solve, first, n, first-1, n-1);
}

// Return a freshly allocated layer. For repeated layers use the same recurrence
// with divide_conquer_dp_into(previous,cost,next,first,splits) and swap buffers.
template<class T, class Cost>
std::vector<T> divide_conquer_dp(const std::vector<T>& previous, Cost&& cost,
                                 int first = 1, std::vector<int>* splits = nullptr) {
    std::vector<T> values;
    std::vector<int> temporary;
    divide_conquer_dp_into(previous,std::forward<Cost>(cost),values,first,splits ? &temporary : nullptr);
    if (splits) splits->swap(temporary);
    return values;
}
}  // namespace cp
#endif  // CP_DP_DIVIDE_CONQUER_DP_HPP
