#ifndef CP_OFFLINE_OFFLINE_DISTINCT_HPP
#define CP_OFFLINE_OFFLINE_DISTINCT_HPP
#include <algorithm>
#include <cassert>
#include <numeric>
#include <type_traits>
#include <utility>
#include <vector>

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace cp {

// Embedded for standalone submissions. All copies share this definition.
#ifndef CP_INTEGER_ORDER_DETAIL_HPP
#define CP_INTEGER_ORDER_DETAIL_HPP
// Optional per-key-type scratch storage. Returned IDs always own their data.
template<class Key>
struct IntegerSortWorkspace {
    using Word = std::conditional_t<(sizeof(Key) <= 4), std::uint32_t,
                 std::conditional_t<(sizeof(Key) <= 8), std::uint64_t, unsigned __int128>>;
    std::vector<Word> keys;
    std::vector<int> tmp;

    // Drop retained capacity after the last large sort.
    void release() {
        std::vector<Word>().swap(keys);
        std::vector<int>().swap(tmp);
    }
};

namespace integer_detail {
// Return stable IDs for integral keys. Comparisons avoid bucket setup for
// short inputs. A uniform digit has no effect on a stable permutation.
template<class Key, class Get>
std::vector<int> order(int n, Get get, bool reverse, bool radix,
                       IntegerSortWorkspace<Key>* workspace = nullptr) {
    using U = typename IntegerSortWorkspace<Key>::Word;
    static_assert(std::numeric_limits<Key>::is_integer && sizeof(Key) <= sizeof(U));
    std::vector<int> ids(n);
    if (n < 2) return ids;
    if (!radix || n < 1024) {
        struct Item { Key key; int id; };
        std::vector<Item> items;
        items.reserve(n);
        for (int i = 0; i < n; ++i) items.push_back({get(i), i});
        // Original IDs break ties even in descending order.
        std::sort(items.begin(), items.end(), [reverse](const Item& a, const Item& b) {
            if (a.key == b.key) return a.id < b.id;
            return reverse ? a.key > b.key : a.key < b.key;
        });
        for (int i = 0; i < n; ++i) ids[i] = items[i].id;
        return ids;
    }
    constexpr U sign = std::numeric_limits<Key>::is_signed ? U(1) << (8 * sizeof(U) - 1) : 0;
    const U mask = reverse ? ~sign : sign;
    IntegerSortWorkspace<Key> local;
    auto& work = workspace ? *workspace : local;
    auto& keys = work.keys;
    keys.resize(n);
    U diff = 0;
    bool sorted = true;
    for (int i = 0; i < n; ++i) {
        keys[i] = static_cast<U>(get(i)) ^ mask;
        diff |= keys[0] ^ keys[i];
        if (i && keys[i] < keys[i-1]) sorted = false;
    }
    if (sorted) {
        std::iota(ids.begin(), ids.end(), 0);
        return ids;
    }
    auto& tmp = work.tmp;
    bool first = true;
    for (int shift = 0; diff; shift += 11, diff >>= 11) {
        if (!(diff & 2047u)) continue;
        int count[2048] = {};
        for (U x : keys) ++count[(x >> shift) & 2047u];
        int start = 0;
        for (int& x : count) {
            int len = x;
            x = start;
            start += len;
        }
        if (first) {
            for (int i = 0; i < n; ++i) ids[count[(keys[i] >> shift) & 2047u]++] = i;
            first = false;
        } else {
            tmp.resize(n);
            for (int i : ids) tmp[count[(keys[i] >> shift) & 2047u]++] = i;
            ids.swap(tmp);
        }
    }
    return ids;
}

// Apply a new-position-to-old-position permutation by disjoint cycles.
template<class T>
void permute(std::vector<T>& values, std::vector<int> ids) {
    for (int i = 0; i < static_cast<int>(ids.size()); ++i) {
        if (ids[i] == i) continue;
        T saved = std::move(values[i]);
        int j = i;
        while (ids[j] != i) {
            const int k = ids[j];
            values[j] = std::move(values[k]);
            ids[j] = j;
            j = k;
        }
        values[j] = std::move(saved);
        ids[j] = j;
    }
}
}  // namespace integer_detail
#endif  // CP_INTEGER_ORDER_DETAIL_HPP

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
        // Stable IDs make equal-key predecessors appear in original order.
        if constexpr (std::is_integral_v<T> && sizeof(T) <= 8) {
            tree = integer_detail::order<T>(n, [&](int i) { return a[i]; }, false, true);
            tree.resize(n + 1);
        } else {
            std::iota(tree.begin(), tree.begin() + n, 0);
            std::sort(tree.begin(), tree.begin()+n, [&](int i, int j) {
                return a[i] == a[j] ? i < j : a[i] < a[j];
            });
        }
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
