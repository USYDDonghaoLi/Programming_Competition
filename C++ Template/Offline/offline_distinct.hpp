#ifndef CP_OFFLINE_OFFLINE_DISTINCT_HPP
#define CP_OFFLINE_OFFLINE_DISTINCT_HPP
#include <algorithm>
#include <cassert>
#include <numeric>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// Count distinct keys in each [l,r) in input order. Use only the queried prefix.
// Keys in [0,n] have a direct last-index table. Otherwise sort once by key.
// O((n+q) log(n+2)) time and O(n+q) space for n equal to the largest right endpoint.
template<class T>
std::vector<int> offline_distinct(const std::vector<T>& a,
                                  const std::vector<std::pair<int,int>>& queries) {
    if (queries.empty()) return {};
    const int q = static_cast<int>(queries.size());
    int n = 0;
    for (auto [l,r] : queries) {
        assert(0 <= l && l <= r && static_cast<std::size_t>(r) <= a.size());
        n = std::max(n, r);
    }
    if (!n) return std::vector<int>(q);
    std::vector<int> prev(n), tree(n+1), heads(n+1, -1), next(q), answer(q);
    bool dense = false;
    if constexpr (std::is_integral_v<T> && sizeof(T) <= sizeof(unsigned long long)) {
        dense = true;
        for (int i = 0; i < n; ++i) {
            const auto k = static_cast<unsigned long long>(a[i]);
            if (k > static_cast<unsigned>(n)) { dense = false; break; }
            prev[i] = tree[k];
            tree[k] = i + 1;
        }
    }
    if (!dense) {
        std::iota(tree.begin(), tree.begin() + n, 0);
        // Group equal keys in original order to precompute predecessor links.
        std::sort(tree.begin(), tree.begin()+n, [&](int i, int j) {
            return a[i] == a[j] ? i < j : a[i] < a[j];
        });
        prev[tree[0]] = 0;
        for (int i = 1; i < n; ++i)
            prev[tree[i]] = a[tree[i]] == a[tree[i-1]] ? tree[i-1]+1 : 0;
    }
    std::fill(tree.begin(), tree.end(), 0);
    for (int i = 0; i < q; ++i) {
        int r = queries[i].second;
        assert(0 <= queries[i].first && queries[i].first <= r && r <= n);
        next[i] = heads[r];
        heads[r] = i;
    }
    int distinct = 0;
    for (int r = 1; r <= n; ++r) {
        // Mark a position only when a later copy supersedes it. Of the first l
        // positions, l minus the marked prefix still represent distinct keys.
        if (prev[r-1]) {
            for (int k = prev[r-1]; k <= n; k += k & -k) ++tree[k];
        } else ++distinct;
        for (int i = heads[r]; i != -1; i = next[i]) {
            int count = distinct - queries[i].first;
            for (int k = queries[i].first; k; k &= k-1) count += tree[k];
            answer[i] = count;
        }
    }
    return answer;
}
} // namespace cp

#endif  // CP_OFFLINE_OFFLINE_DISTINCT_HPP
