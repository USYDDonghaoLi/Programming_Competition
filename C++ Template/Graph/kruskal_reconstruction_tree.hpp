#ifndef CP_GRAPH_KRUSKAL_RECONSTRUCTION_TREE_HPP
#define CP_GRAPH_KRUSKAL_RECONSTRUCTION_TREE_HPP
#include <algorithm>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include <cstdint>
#include <limits>
#include <type_traits>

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

// Undirected bottleneck and threshold queries. Leaves are [0,n); every merge
// creates a new internal node. Isolated vertices remain singleton components.
class KruskalReconstructionTree {
    int n;
    bool descending;
    int offset;
    std::vector<int> first;
    std::vector<std::vector<int>> up;

public:
    std::vector<int> size, depth, root, tin, leaves;
    std::vector<long long> weight;
    std::vector<std::pair<int,int>> children;

    // Pass (u,v,weight) edges. Merge low to high for minimum bottlenecks or
    // descending=true for widest paths. Build in O(m log(m+1) + n log(n+1)).
    // Set compact=true to store only the first parent for each leaf.
    KruskalReconstructionTree(int vertices, std::vector<std::tuple<int,int,long long>> edges,
                              bool descending_order = false, bool compact = false, bool radix = true)
        : n(vertices), descending(descending_order), offset(compact ? vertices : 0) {
        if (n < 0) throw std::invalid_argument("Negative vertex count");
        std::vector<int> parent(n), uf(n,-1);
        std::iota(parent.begin(), parent.end(), 0);
        auto leader = parent;
        size.assign(n,1);
        weight.resize(n);
        children.resize(n, {-1,-1});
        // Find a representative with path halving.
        auto find = [&](int v) {
            while (uf[v] >= 0) {
                int p = uf[v];
                if (uf[p] >= 0) uf[v] = uf[p];
                v = p;
            }
            return v;
        };
        if (radix && edges.size() >= 1024 && edges.size() <= std::numeric_limits<int>::max()) {
            integer_detail::permute(edges, integer_detail::order<long long>(
                static_cast<int>(edges.size()), [&](int i) { return std::get<2>(edges[i]); },
                descending, true));
        } else {
            std::stable_sort(edges.begin(), edges.end(), [&](const auto& a, const auto& b) {
                return descending ? std::get<2>(a) > std::get<2>(b) : std::get<2>(a) < std::get<2>(b);
            });
        }
        for (auto [u,v,w] : edges) {
            if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
            int a = find(u), b = find(v);
            if (a == b) continue;
            if (uf[a] > uf[b]) std::swap(a,b);
            uf[a] += uf[b];
            uf[b] = a;
            const int x = leader[a], y = leader[b], node = static_cast<int>(parent.size());
            leader[a] = parent[x] = parent[y] = node;
            parent.push_back(node);
            children.emplace_back(x,y);
            size.push_back(-uf[a]);
            weight.push_back(w);
        }
        decltype(edges)().swap(edges);
        std::vector<int>().swap(uf);
        std::vector<int>().swap(leader);
        const int count = static_cast<int>(parent.size());
        depth.resize(count);
        root = parent;
        tin.resize(count);
        leaves.resize(n);
        int pos = 0, height = 0;
        // Descending IDs visit parents first. Assign contiguous leaf ranges.
        for (int v = count-1; v >= 0; --v) {
            int p = parent[v];
            if (v == p) {
                tin[v] = pos;
                pos += size[v];
            } else {
                depth[v] = depth[p]+1;
                height = std::max(height, depth[v]);
                root[v] = root[p];
            }
            if (v < n) leaves[tin[v]] = v;
            else {
                auto [x,y] = children[v];
                tin[x] = tin[v];
                tin[y] = tin[v]+size[x];
            }
        }
        if (compact) {
            first.assign(parent.begin(),parent.begin()+n);
            // Store local indices so doubling and lifting do not repeatedly
            // subtract the leaf count in the inner loops.
            up.emplace_back(parent.begin()+n,parent.end());
            for (int& ancestor : up[0]) ancestor -= n;
            std::vector<int>().swap(parent);
        } else up.push_back(std::move(parent));
        for (int k = 1; (1LL << k) <= height; ++k) {
            up.emplace_back(count-offset);
            const auto& prev = up[k-1];
            for (int v = 0; v < count-offset; ++v) up[k][v] = prev[prev[v]];
        }
    }

    // Return the first common component node, u if u==v, or -1 if disconnected.
    // Leaves of node p occupy [tin[p],tin[p]+size[p]) in leaves. O(log n).
    int merge_node(int u, int v) const {
        if (root[u] != root[v]) return -1;
        if (u == v) return u;
        if (u < offset) u = first[u];
        if (v < offset) v = first[v];
        if (depth[u] < depth[v]) std::swap(u,v);
        int delta = depth[u]-depth[v];
        u -= offset;
        v -= offset;
        for (; delta; delta &= delta-1) u = up[__builtin_ctz(static_cast<unsigned>(delta))][u];
        if (u == v) return u+offset;
        for (int k = static_cast<int>(up.size())-1; k >= 0; --k)
            if (up[k][u] != up[k][v]) { u = up[k][u]; v = up[k][v]; }
        return up[0][u]+offset;
    }

    // Return the minimum maximum edge or the widest bottleneck in descending mode.
    // Equal endpoints and disconnected vertices have no bottleneck. O(log n).
    std::optional<long long> bottleneck(int u, int v) const {
        int p = merge_node(u,v);
        if (p < n) return std::nullopt;
        return weight[p];
    }

    // Find u's component using weights <= limit (>= in descending mode). O(log n).
    int component(int u, long long limit) const {
        if (u < offset) {
            const int p = first[u];
            if (p == u || (descending ? weight[p] < limit : weight[p] > limit)) return u;
            u = p;
        }
        u -= offset;
        const long long* costs = weight.data()+offset;
        for (int k = static_cast<int>(up.size())-1; k >= 0; --k) {
            int p = up[k][u];
            if (p != u && (descending ? costs[p] >= limit : costs[p] <= limit)) u = p;
        }
        return u+offset;
    }

    // Count original vertices in u's threshold component in O(log n).
    int component_size(int u, long long limit) const { return size[component(u,limit)]; }
};

}  // namespace cp

#endif  // CP_GRAPH_KRUSKAL_RECONSTRUCTION_TREE_HPP
