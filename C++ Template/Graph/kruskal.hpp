#ifndef CP_GRAPH_KRUSKAL_HPP
#define CP_GRAPH_KRUSKAL_HPP

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

#include <cstdint>
#include <numeric>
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

struct KruskalEdge {
    int u, v;
    long long weight;

    // Compare edge weights for ascending Kruskal processing in O(1).
    bool operator<(const KruskalEdge& other) const { return weight < other.weight; }
};

struct SpanningTree {
    long long weight;
    std::vector<KruskalEdge> edges;
};

// Supply an undirected edge list on [0,n). Return a minimum spanning tree or nullopt
// if disconnected, in O(n + m log(m+1)). The total weight must fit a long long.
inline std::optional<SpanningTree> kruskal(int n, std::vector<KruskalEdge> edges, bool radix = true) {
    struct Forest {
        std::vector<int> parent;

        // Find a representative with path halving. Negative entries encode root sizes.
        int root(int u) {
            while (parent[u] >= 0) {
                if (parent[parent[u]] >= 0) parent[u] = parent[parent[u]];
                u = parent[u];
            }
            return u;
        }

        // Unite two vertices by size, returning true exactly for a successful merge.
        bool merge(int u, int v) {
            u = root(u);
            v = root(v);
            if (u == v) return false;
            if (parent[u] > parent[v]) std::swap(u, v);
            parent[u] += parent[v];
            parent[v] = u;
            return true;
        }
    } forest{std::vector<int>(n, -1)};

    SpanningTree result{0, {}};
    if (n <= 1) return result;
    if (static_cast<int>(edges.size()) < n - 1) return std::nullopt;
    if (radix && edges.size() >= 1024 && edges.size() <= std::numeric_limits<int>::max()) {
        integer_detail::permute(edges, integer_detail::order<long long>(
            static_cast<int>(edges.size()), [&](int i) { return edges[i].weight; }, false, true));
    } else {
        std::sort(edges.begin(), edges.end());
    }
    result.edges.reserve(n - 1);
    __int128 weight = 0;
    for (const auto& e : edges) {
        if (!forest.merge(e.u, e.v)) continue;
        result.edges.push_back(e);
        weight += e.weight;
        if (static_cast<int>(result.edges.size()) == n - 1) {
            if (weight < std::numeric_limits<long long>::lowest() ||
                weight > std::numeric_limits<long long>::max()) {
                throw std::overflow_error("MST weight overflow");
            }
            result.weight = static_cast<long long>(weight);
            return result;
        }
    }
    return std::nullopt;
}

}  // namespace cp

#endif  // CP_GRAPH_KRUSKAL_HPP
