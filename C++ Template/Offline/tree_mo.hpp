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

namespace cp {

// Embedded so each Mo header also works as a standalone contest snippet.
#ifndef CP_MO_SORT_IDS_HPP
#define CP_MO_SORT_IDS_HPP
namespace mo_detail {
// Sort IDs by an unsigned key in [0, limit]. Optional LSD radix sorting uses
// an extra q records and 2048 counters. Small batches use comparison sorting.
template<class Key, class MakeKey>
std::vector<int> sorted_ids(int q, Key limit, MakeKey make_key, bool radix) {
    struct Item { Key key; int id; };
    std::vector<Item> order;
    order.reserve(q);
    for (int i = 0; i < q; ++i) order.push_back({make_key(i), i});
    if (radix && q >= 1024) {
        std::vector<Item> tmp(q);
        for (int shift = 0; limit; shift += 11, limit >>= 11) {
            int count[2048] = {};
            // Extract one digit without touching the query array.
            auto digit = [shift](Key x) { return static_cast<int>((x >> shift) & 2047); };
            for (const auto& item : order) ++count[digit(item.key)];
            int offset = 0;
            for (int& x : count) {
                const int size = x;
                x = offset;
                offset += size;
            }
            for (const auto& item : order) tmp[count[digit(item.key)]++] = item;
            order.swap(tmp);
        }
    } else {
        std::sort(order.begin(), order.end(), [](const Item& a, const Item& b) {
            return a.key < b.key;
        });
    }
    std::vector<int> ids(q);
    for (int i = 0; i < q; ++i) ids[i] = order[i].id;
    return ids;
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
// order-independent add(v), remove(v) and a snapshot answer(). The external
// state starts and ends empty. Results must be default constructible.
// A positive block_size forces the width and bypasses the direct walk heuristic.
// skip_subtrees retains both Euler index arrays to cancel full subtrees.
// radix enables fixed-pass sorting with extra O(q) workspace for large batches.
// Require 2*n and q to fit int. Default O(n log n + q log q) preprocessing
// and O(n sqrt(q) + q) moves, with no recursive traversal.
template<class Add, class Remove, class Answer>
auto tree_mo(const std::vector<std::vector<int>>& adj,
             const std::vector<std::pair<int,int>>& queries,
             Add add, Remove remove, Answer answer, int root = 0,
             int block_size = 0, bool skip_subtrees = false, bool radix = false) {
    using Result = std::decay_t<decltype(answer())>;
    const int n = static_cast<int>(adj.size()), q = static_cast<int>(queries.size());
    std::vector<Result> result(q);
    if (!q) return result;
    assert(0 <= root && root < n && block_size >= 0);
    struct Path { int l, r, extra; };
    std::vector<Path> paths;
    std::vector<int> tour, tin, tout;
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
            assert(0 <= u && u < n && 0 <= v && v < n);
            if (u != v) bound += depth[u] + depth[v];
        }
        if (!bound) {
            for (int i = 0; i < q; ++i) {
                const int u = queries[i].first;
                add(u);
                result[i] = answer();
                remove(u);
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
                for (int x : path) add(x);
                result[i] = answer();
                for (int x : path) remove(x);
            }
            return result;
        }

        paths.reserve(q);
        tin.resize(n);
        if (chain) {
            // Start from a leaf, including when root lies inside the chain.
            tour.reserve(n);
            int prev = -1, u = endpoint;
            while (u >= 0) {
                tin[u] = static_cast<int>(tour.size());
                tour.push_back(u);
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
            tout.resize(n);
            // At entry i, depth[v] earlier entries have no matching exit yet.
            for (int i = 0; i < n; ++i) {
                const int v = preorder[i];
                tin[v] = 2 * i - depth[v];
                tout[v] = tin[v] + 1;
            }
            for (auto it = preorder.rbegin(); it != preorder.rend(); ++it) {
                const int v = *it;
                tour[tin[v]] = tour[tout[v]] = v;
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
    if (chain || !skip_subtrees) {
        std::vector<int>().swap(tin);
        std::vector<int>().swap(tout);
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
            result[id] = answer();
        }
        while (l < r) remove(tour[l++]);
        return result;
    }
    std::vector<unsigned char> active(n);
    // Odd tour frequency is the path membership invariant.
    auto toggle = [&](int i) {
        const int v = tour[i];
        if (active[v]) remove(v);
        else add(v);
        active[v] ^= 1;
    };
    // Traverse the changed segment in either direction, skipping paired visits.
    auto jump = [&](int a, int b) {
        if (a > b) std::swap(a, b);
        while (a < b) {
            const int v = tour[a];
            if (tin[v] == a && tout[v] < b) a = tout[v] + 1;
            else toggle(a++);
        }
    };
    for (int id : order) {
        const auto& p = paths[id];
        if (skip_subtrees) {
            jump(l, p.l);
            jump(r, p.r);
            l = p.l;
            r = p.r;
        } else {
            while (l > p.l) toggle(--l);
            while (r < p.r) toggle(r++);
            while (l < p.l) toggle(l++);
            while (r > p.r) toggle(--r);
        }
        if (p.extra >= 0) add(p.extra);
        result[id] = answer();
        if (p.extra >= 0) remove(p.extra);
    }
    for (int u = 0; u < n; ++u) if (active[u]) remove(u);
    return result;
}
}  // namespace cp

#endif  // CP_OFFLINE_TREE_MO_HPP
