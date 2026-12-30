#ifndef CP_OFFLINE_TREE_MO_HPP
#define CP_OFFLINE_TREE_MO_HPP
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include <limits>
#include <numeric>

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

// Embedded so each Mo header also works as a standalone contest snippet.
#ifndef CP_MO_SORT_IDS_HPP
#define CP_MO_SORT_IDS_HPP
namespace mo_detail {
// Keep a single stable scheduler for all Mo variants, including 93-bit keys.
template<class Key, class MakeKey>
std::vector<int> sorted_ids(int q, Key, MakeKey make_key, bool radix) {
    return integer_detail::order<Key>(q, make_key, false, radix);
}

// Sort by left block, then by alternating right endpoint. Use the actual
// endpoint span for both the origin and the key range.
template<class GetRange>
std::vector<int> range_order(int q, int origin, int end, int width, GetRange range, bool radix) {
    const auto span = static_cast<std::uint64_t>(end - origin);
    const auto limit = (span / width + 1) * (span + 1) - 1;
    // Use a smaller record when all encoded keys fit in 32 bits.
    auto build = [&](auto max_key) {
        using Key = decltype(max_key);
        return sorted_ids(q, max_key, [&](int i) {
            const auto [l, r] = range(i);
            const int block = (l - origin) / width;
            return static_cast<Key>(block * (span + 1) + ((block & 1) ? end - r : r - origin));
        }, radix);
    };
    if (limit <= UINT32_MAX) return build(static_cast<std::uint32_t>(limit));
    return build(limit);
}
}  // namespace mo_detail
#endif  // CP_MO_SORT_IDS_HPP

// Use inclusive vertex paths on an undirected tree rooted at root. Pass
// order-independent add(v), remove(v) and answer() or answer(int query_id).
// IDs are zero-based input indices. The no-argument overload takes precedence.
// If values is non-null, pass (*values)[v] to both update callbacks instead.
// Start and finish empty. Results must be default constructible.
// A positive block_size forces the width and bypasses the direct walk heuristic.
// Use skip_subtrees=true for a paired Euler sweep that skips entire subtrees.
// radix enables fixed-pass sorting with extra O(q) workspace for large batches.
// Require 2*n and q to fit int. Default O(n log n + q log q) preprocessing
// and O(n sqrt(q) + q) moves, with no recursive traversal.
template<class Add, class Remove, class Answer, class Adjacency = std::vector<std::vector<int>>>
auto tree_mo(const Adjacency& adj,
             const std::vector<std::pair<int,int>>& queries,
             Add add, Remove remove, Answer answer, int root = 0,
             int block_size = 0, bool skip_subtrees = false, bool radix = true,
             const std::vector<int>* values = nullptr) {
    // Select the callback at compile time without inspecting or calling it early.
    auto snapshot = [&](int i) -> decltype(auto) {
        if constexpr (std::is_invocable_v<Answer&>) return answer();
        else return answer(i);
    };
    using Result = std::decay_t<decltype(snapshot(0))>;
    // Project vertex IDs to the optional label sequence.
    auto value = [&](int u) { return values ? (*values)[u] : u; };
    if (values && values->size() != adj.size())
        throw std::invalid_argument("Expected one value per vertex");
    const int n = static_cast<int>(adj.size()), q = static_cast<int>(queries.size());
    std::vector<Result> result(q);
    if (!q) return result;
    if (root < 0 || root >= n || block_size < 0)
        throw std::invalid_argument("Invalid root or block size");
    struct Path { int l, r, extra; };
    std::vector<Path> paths;
    std::vector<int> tour, mate;
    bool chain = true;
    {
        std::vector<int> parent(n, -1), depth(n), stack{root}, preorder;
        preorder.reserve(n);
        int endpoint = root, height = 0;
        parent[root] = root;
        while (!stack.empty()) {
            const int u = stack.back();
            stack.pop_back();
            preorder.push_back(u);
            height = std::max(height, depth[u]);
            if (adj[u].size() > 2) chain = false;
            if (adj[u].size() == 1) endpoint = u;
            for (int v : adj[u]) {
                if (v == parent[u] && u != root) continue;
                if (v < 0 || v >= n || parent[v] >= 0)
                    throw std::invalid_argument("Expected a tree");
                parent[v] = u;
                depth[v] = depth[u] + 1;
                stack.push_back(v);
            }
        }
        if (static_cast<int>(preorder.size()) != n)
            throw std::invalid_argument("Disconnected tree");

        long long bound = 0;
        for (auto [u, v] : queries) {
            if (u < 0 || v < 0 || u >= n || v >= n)
                throw std::out_of_range("Invalid path endpoint");
            if (u != v) bound += depth[u] + depth[v];
        }
        if (!bound) {
            for (int i = 0; i < q; ++i) {
                const int u = queries[i].first;
                add(value(u));
                result[i] = snapshot(i);
                remove(value(u));
            }
            return result;
        }

        // The sum of depths bounds the number of parent steps for any root.
        if (!block_size && !chain && 2 * bound <= 1LL * n * static_cast<int>(std::sqrt(q))) {
            std::vector<int> path;
            for (int i = 0; i < q; ++i) {
                auto [u, v] = queries[i];
                path.clear();
                if (depth[u] < depth[v]) std::swap(u, v);
                while (depth[u] > depth[v]) {
                    path.push_back(u);
                    u = parent[u];
                }
                while (u != v) {
                    path.push_back(u);
                    path.push_back(v);
                    u = parent[u];
                    v = parent[v];
                }
                path.push_back(u);
                for (int x : path) add(value(x));
                result[i] = snapshot(i);
                for (int x : path) remove(value(x));
            }
            return result;
        }

        paths.reserve(q);
        std::vector<int> tin(n);
        if (chain) {
            // Start from a leaf, including when root lies inside the chain.
            tour.reserve(n);
            int prev = -1, u = endpoint;
            while (u >= 0) {
                tin[u] = static_cast<int>(tour.size());
                tour.push_back(value(u));
                int next = -1;
                for (int v : adj[u]) if (v != prev) { next = v; break; }
                prev = u;
                u = next;
            }
            for (auto [a, b] : queries) {
                if (tin[a] > tin[b]) std::swap(a, b);
                paths.push_back({tin[a], tin[b] + 1, -1});
            }
        } else {
            tour.resize(2 * adj.size());
            std::vector<int> tout(n);
            mate.resize(tour.size());
            // At entry i, depth[v] earlier entries have no matching exit yet.
            for (int i = 0; i < n; ++i) {
                const int v = preorder[i];
                tin[v] = 2 * i - depth[v];
                tout[v] = tin[v] + 1;
            }
            for (auto it = preorder.rbegin(); it != preorder.rend(); ++it) {
                const int v = *it;
                tour[tin[v]] = tour[tout[v]] = value(v);
                mate[tin[v]] = tout[v];
                mate[tout[v]] = tin[v];
                if (v != root) tout[parent[v]] = std::max(tout[parent[v]], tout[v] + 1);
            }
            std::vector<std::vector<int>> up;
            for (auto [u, v] : queries) {
                if (tin[u] > tin[v]) std::swap(u, v);
                int l = tin[u], extra = -1;
                if (tout[u] < tin[v]) {
                    l = tout[u];
                    // Ancestor-only workloads do not need a lifting table.
                    if (up.empty()) {
                        up.push_back(std::move(parent));
                        while ((1LL << up.size()) <= height) {
                            std::vector<int> row(n);
                            const auto& last = up.back();
                            for (int x = 0; x < n; ++x) row[x] = last[last[x]];
                            up.push_back(std::move(row));
                        }
                    }
                    for (auto it = up.rbegin(); it != up.rend(); ++it)
                        if (tout[(*it)[u]] < tin[v]) u = (*it)[u];
                    extra = up[0][u];
                }
                paths.push_back({l, tin[v] + 1, extra});
            }
        }
    }
    int origin = static_cast<int>(tour.size()), end = 0;
    for (const auto& p : paths) {
        origin = std::min(origin, p.l);
        end = std::max(end, p.r);
    }
    const int width = block_size ? block_size :
                      std::max(1, static_cast<int>((end - origin) / std::sqrt(q)));
    const auto order = mo_detail::range_order(q, origin, end, width, [&](int i) {
        return std::pair<int,int>{paths[i].l, paths[i].r};
    }, radix);

    int l = origin, r = origin;
    if (chain) {
        for (int id : order) {
            const auto& p = paths[id];
            if (r <= p.l || p.r <= l) {
                while (l < r) remove(tour[l++]);
                l = r = p.l;
            }
            while (l > p.l) add(tour[--l]);
            while (r < p.r) add(tour[r++]);
            while (l < p.l) remove(tour[l++]);
            while (r > p.r) remove(tour[--r]);
            result[id] = snapshot(id);
        }
        while (l < r) remove(tour[l++]);
        return result;
    }
    // A vertex is present if and only if one of its visits is in [l,r).
    // A pair wholly inside one move encloses a subtree with zero net change.
    auto sweep = [&](auto skip) {
        for (int id : order) {
            const auto& p = paths[id];
            while (l > p.l) {
                const int j = --l, k = mate[j];
                if (skip && p.l <= k && k < j) { l = k; continue; }
                if (j < k && k < r) remove(tour[j]);
                else add(tour[j]);
            }
            while (r < p.r) {
                const int j = r++, k = mate[j];
                if (skip && j < k && k < p.r) { r = k + 1; continue; }
                if (l <= k && k < j) remove(tour[j]);
                else add(tour[j]);
            }
            while (l < p.l) {
                const int j = l++, k = mate[j];
                if (skip && j < k && k < p.l) { l = k + 1; continue; }
                if (j < k && k < r) add(tour[j]);
                else remove(tour[j]);
            }
            while (r > p.r) {
                const int j = --r, k = mate[j];
                if (skip && p.r <= k && k < j) { r = k; continue; }
                if (l <= k && k < j) add(tour[j]);
                else remove(tour[j]);
            }
            if (p.extra >= 0) add(value(p.extra));
            result[id] = snapshot(id);
            if (p.extra >= 0) remove(value(p.extra));
        }
    };
    if (skip_subtrees) sweep(std::true_type{});
    else sweep(std::false_type{});
    for (int i = l; i < r; ++i)
        if (mate[i] < l || mate[i] >= r) remove(tour[i]);
    return result;
}

// Pass a built zero-based HLD. Query IDs follow input order. Optional values
// replace vertex IDs in add/remove. Callbacks start and finish with an empty bag.
// Paths include both endpoints. Updates must be independent of order.
// Each endpoint moves by toggling contiguous parts of heavy chains. Setting
// light_first=false changes only the schedule. Both orders use the same HLD.
// Pass block_size=0 for automatic width. Require 2*n and q to fit int.
// Working memory is O(n+q), in addition to the decomposition and callback state.
template<class Tree, class Add, class Remove, class Answer>
auto tree_mo_hld(const Tree& tree, const std::vector<std::pair<int,int>>& queries,
                 Add add, Remove remove, Answer answer, int block_size = 0,
                 bool radix = true, const std::vector<int>* values = nullptr,
                 bool light_first = true) {
    // Prefer the legacy no-argument callback when both signatures are valid.
    auto snapshot = [&](int i) -> decltype(auto) {
        if constexpr (std::is_invocable_v<Answer&>) return answer();
        else return answer(i);
    };
    using Result = std::decay_t<decltype(snapshot(0))>;
    const int n = int(tree.pos.size()), q = int(queries.size());
    if (block_size < 0 || (values && int(values->size()) != n))
        throw std::invalid_argument("Invalid block size or value count");
    std::vector<Result> result(q);
    if (!q) return result;
    if (!n || tree.size[tree.vertex[0]] != n)
        throw std::invalid_argument("Build the decomposition first");
    const auto& pos = tree.pos;
    std::vector<int> first(n), above(n), time(n), vertex(n);
    for (int i = 0; i < n; ++i) {
        const int u = tree.vertex[i], h = tree.head[u];
        first[i] = pos[h];
        if (h == u && tree.parent[h] >= 0) above[i] = pos[tree.parent[h]];
        vertex[i] = values ? (*values)[u] : u;
        // Reverse postorder visits light subtrees first, keeping the heavy path last.
        time[i] = light_first ? 2 * (n - i - tree.size[u]) + tree.depth[u]
                              : 2 * i - tree.depth[u];
    }
    struct Path { int a, b, lca; };
    std::vector<Path> paths;
    paths.reserve(q);
    int origin = 2 * n, end = 0;
    for (auto [u, v] : queries) {
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid path endpoint");
        int a = pos[u], b = pos[v];
        if (time[a] > time[b]) std::swap(a, b);
        int x = a, y = b;
        // The chain with the later preorder position cannot hold the LCA.
        while (first[x] != first[y]) {
            if (x > y) x = above[first[x]];
            else y = above[first[y]];
        }
        paths.push_back({a, b, std::min(x, y)});
        origin = std::min(origin, time[a]);
        end = std::max(end, time[b]);
    }
    // Entry-time distance bounds the number of edges crossed by an endpoint.
    const int width = block_size ? block_size :
        std::max(1, int((end - origin) / std::sqrt(q)));
    auto ids = mo_detail::range_order(q, origin, end, width, [&](int i) {
        return std::pair<int,int>{time[paths[i].a], time[paths[i].b]};
    }, radix);

    // Track the XOR of the two exclusive prefix ends on each chain.
    std::vector<int> ends(n);
    // Toggle [l,r) by splitting at the other endpoint's prefix boundary.
    // Existing contributions leave first, then the remaining vertices enter.
    auto move = [&](int a, int b) {
        while (a != b) {
            const bool shrink = a > b;
            const int high = std::max(a, b), low = std::min(a, b);
            const int h = first[high], l = std::max(h, low + 1), r = high + 1;
            const int other = ends[h] ^ (shrink ? r : l);
            const int mid = std::clamp(other, l, r);
            ends[h] ^= l ^ r;
            if (shrink) {
                for (int i = mid; i < r; ++i) remove(vertex[i]);
                for (int i = l; i < mid; ++i) add(vertex[i]);
                a = low < h ? above[h] : b;
            } else {
                for (int i = l; i < mid; ++i) remove(vertex[i]);
                for (int i = mid; i < r; ++i) add(vertex[i]);
                b = low < h ? above[h] : a;
            }
        }
    };
    int a = paths[ids[0]].a, b = a, extra = -1;
    for (int i : ids) {
        const auto& p = paths[i];
        if (extra != p.lca && extra >= 0) remove(vertex[extra]);
        move(a, p.a);
        move(b, p.b);
        // A shared LCA stays active: both moves stay inside its subtree.
        if (extra != p.lca) add(vertex[p.lca]);
        a = p.a;
        b = p.b;
        extra = p.lca;
        result[i] = snapshot(i);
    }
    remove(vertex[extra]);
    move(a, b);
    return result;
}
}  // namespace cp

#endif  // CP_OFFLINE_TREE_MO_HPP
