#ifndef CP_OFFLINE_PARALLEL_BINARY_SEARCH_HPP
#define CP_OFFLINE_PARALLEL_BINARY_SEARCH_HPP
#include <algorithm>
#include <cassert>
#include <limits>
#include <vector>

namespace cp {

// reset() clears state, apply(i) appends zero-based event i. Each check(j)
// must be monotone false to true as events arrive. Return the first matching
// prefix length in [0,steps] or steps+1 if absent. O(log(steps+2)) sweeps.
template<class Reset, class Apply, class Check>
std::vector<int> parallel_binary_search(int q, int steps, Reset reset, Apply apply, Check check) {
    assert(q >= 0 && steps >= 0 && steps < std::numeric_limits<int>::max());
    if (!q) return {};
    std::vector<int> lo(q,-1), hi(q,steps+1), link(q), head(steps+1,-1);
    const bool sparse = q <= steps/8;
    for (;;) {
        int last = -1;
        for (int j = 0; j < q; ++j) {
            if (lo[j]+1 >= hi[j]) continue;
            const int m = static_cast<int>((0LL+lo[j]+hi[j])/2);
            link[j] = head[m];
            head[m] = j;
            last = std::max(last,m);
        }
        if (last < 0) return hi;
        reset();
        for (int k = 0; k <= last; ++k) {
            if (k) apply(k-1);
            int j = head[k];
            if (sparse && j >= 0) head[k] = -1;
            for (; j != -1; j = link[j]) {
                if (check(j)) hi[j] = k;
                else lo[j] = k;
            }
        }
        if (!sparse) std::fill_n(head.begin(),last+1,-1);
    }
}
}  // namespace cp

#endif  // CP_OFFLINE_PARALLEL_BINARY_SEARCH_HPP
