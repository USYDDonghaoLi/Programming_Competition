#ifndef CP_OFFLINE_CDQ_HPP
#define CP_OFFLINE_CDQ_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
#include <vector>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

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

// For each input triple i count j with x[j] <= x[i], y[j] <= y[i], z[j] <= z[i].
// Equal triples at other indices count. Set include_self to count i too.
// Requires ordered coordinates and n fitting int. O(n log^2 n) time, O(n) space.
template <class T>
std::vector<int> dominance_counts_3d(const std::vector<std::array<T, 3>>& points,
                                     bool include_self = false) {
    const int n = static_cast<int>(points.size());
    if (!n) return {};

    std::vector<int> order(n), group(n);
    std::iota(order.begin(), order.end(), 0);
    // Lexicographic order ensures all distinct possible contributors occur earlier.
    std::sort(order.begin(), order.end(), [&](int i, int j) { return points[i] < points[j]; });

    struct Row {
        T y;
        int z, weight, id;
    };
    std::vector<Row> rows;
    rows.reserve(n);
    for (int i = 0; i < n; ++i) {
        const int id = order[i];
        if (!i || points[id] != points[order[i - 1]])
            rows.push_back({points[id][1], 0, 0, static_cast<int>(rows.size())});
        ++rows.back().weight;
        group[id] = rows.back().id;
    }

    // Compress z to positive Fenwick indices without hashing coordinates.
    if constexpr (std::is_integral_v<T> && sizeof(T) <= 8) {
        order = integer_detail::order<T>(n, [&](int i) { return points[i][2]; }, false, true);
    } else {
        std::sort(order.begin(), order.end(), [&](int i, int j) { return points[i][2] < points[j][2]; });
    }
    int size = 0;
    for (int i = 0; i < n; ++i) {
        if (!i || points[order[i - 1]][2] != points[order[i]][2]) ++size;
        rows[group[order[i]]].z = size;
    }

    std::vector<int> tree(static_cast<std::size_t>(size) + 1), touched, answer(rows.size());
    std::vector<Row> work(rows.size());
    for (const Row& row : rows) answer[row.id] = row.weight - !include_self;

    // Count contributions in [lo, hi), leaving the rows sorted by y and the tree empty.
    const auto divide = [&](auto&& self, int lo, int hi) -> void {
        if (hi - lo < 2) return;
        const int mid = lo + (hi - lo) / 2;
        self(self, lo, mid);
        self(self, mid, hi);
        int left = lo, out = lo;
        for (int right = mid; right < hi; ++right) {
            const Row& target = rows[right];
            while (left < mid && rows[left].y <= target.y) {
                const Row& source = rows[left++];
                for (std::size_t k = source.z; k < tree.size(); k += k & -k) {
                    if (!tree[k]) touched.push_back(static_cast<int>(k));
                    tree[k] += source.weight;
                }
                work[out++] = source;
            }
            if (left != lo) {
                for (int k = target.z; k; k &= k - 1) answer[target.id] += tree[k];
            }
            work[out++] = target;
        }
        std::copy(rows.begin() + left, rows.begin() + mid, work.begin() + out);
        std::copy(work.begin() + lo, work.begin() + hi, rows.begin() + lo);
        if (touched.size() > tree.size() / 8) std::fill(tree.begin(), tree.end(), 0);
        else for (int k : touched) tree[k] = 0;
        touched.clear();
    };
    divide(divide, 0, static_cast<int>(rows.size()));
    for (int i = 0; i < n; ++i) order[i] = answer[group[i]];
    return order;
}

}  // namespace cp

#endif  // CP_OFFLINE_CDQ_HPP
