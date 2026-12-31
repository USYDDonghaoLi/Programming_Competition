#ifndef CP_GRAPH_LCA_HPP
#define CP_GRAPH_LCA_HPP

#include <algorithm>
#include <stdexcept>
#include <limits>
#include <utility>
#include <vector>

namespace cp {

// Embedded so any tree template can be pasted into a submission on its own.
#ifndef CP_DETAIL_LEAF_QUEUE_HPP
#define CP_DETAIL_LEAF_QUEUE_HPP
enum class TreeBuild { csr, peel };

namespace graph_detail {
struct LeafQueue {
    int edges = 0;
    bool consumed = false;

    // Record a tree edge in zero-initialized XOR and degree tables.
    void add(int u, int v, std::vector<int>& parent, std::vector<int>& degree) {
        const int n = static_cast<int>(parent.size());
        if (consumed) throw std::logic_error("Tree already consumed");
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
        if (u == v || edges >= n - 1) throw std::invalid_argument("Expected a tree");
        parent[u] ^= v;
        parent[v] ^= u;
        ++degree[u];
        ++degree[v];
        ++edges;
    }

    // Consume n-1 edges once. Return children before parents in order, root last.
    void strip(int root, std::vector<int>& parent, std::vector<int>& degree,
               std::vector<int>& order) {
        const int n = static_cast<int>(parent.size());
        if (consumed) throw std::logic_error("Tree already consumed");
        if (root < 0 || root >= n) throw std::out_of_range("Invalid root");
        if (edges != n - 1) throw std::invalid_argument("Expected n-1 edges");
        consumed = true;
        int tail = 0;
        for (int u = 0; u < n; ++u)
            if (degree[u] == 1 && u != root) order[tail++] = u;
        for (int i = 0; i < tail; ++i) {
            const int u = order[i];
            // Two queued leaves may share a disconnected component.
            if (degree[u] != 1) throw std::invalid_argument("Disconnected tree");
            const int p = parent[u];
            parent[p] ^= u;
            if (--degree[p] == 1 && p != root) order[tail++] = p;
        }
        if (tail != n - 1) throw std::invalid_argument("Disconnected tree");
        order[tail] = root;
        parent[root] = -1;
    }
};
}  // namespace graph_detail
#endif  // CP_DETAIL_LEAF_QUEUE_HPP

// Embedded for single-file submissions. Preserve insertion order on both ends.
#ifndef CP_DETAIL_TREE_ROWS_HPP
#define CP_DETAIL_TREE_ROWS_HPP
namespace graph_detail {
class TreeRows {
    int n;
    bool frozen = false, released = false;
    std::vector<std::pair<int,int>> edges;
    std::vector<int> offset, to;
public:
    // Reserve the n-1 input edges, storing each undirected edge only once.
    explicit TreeRows(int count) : n(count) {
        if (n < 0 || n > std::numeric_limits<int>::max() / 2 + 1)
            throw std::length_error("Invalid tree size");
        if (n) edges.reserve(n - 1);
    }

    // Report the vertex count even after releasing preprocessing storage.
    int size() const { return n; }

    // Stage one undirected edge before the first successful build.
    void add(int u, int v) {
        if (frozen) throw std::logic_error("Tree already built");
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
        edges.emplace_back(u, v);
    }

    // Freeze to contiguous neighbor rows in O(n). Subsequent roots reuse them.
    void freeze() {
        if (released) throw std::logic_error("Adjacency was released");
        if (frozen) return;
        if (!n || edges.size() != static_cast<std::size_t>(n - 1))
            throw std::invalid_argument("Expected n-1 edges");
        offset.assign(n + 1, 0);
        for (auto [u, v] : edges) { ++offset[u + 1]; ++offset[v + 1]; }
        for (int i = 0; i < n; ++i) offset[i + 1] += offset[i];
        to.resize(offset.back());
        // Fill backwards so each end cursor becomes the corresponding row start.
        for (auto it = edges.rbegin(); it != edges.rend(); ++it) {
            auto [u, v] = *it;
            to[--offset[u + 1]] = v;
            to[--offset[v + 1]] = u;
        }
        for (int i = 0; i < n; ++i) offset[i] = offset[i + 1];
        offset[n] = static_cast<int>(to.size());
        decltype(edges)().swap(edges);
        frozen = true;
    }

    // After build, release rows permanently. Derived query tables remain valid.
    void release() {
        if (!frozen) throw std::logic_error("Build first");
        std::vector<int>().swap(offset);
        std::vector<int>().swap(to);
        released = true;
    }

    struct Row {
        std::vector<int>::const_iterator first, last;
        // Use the half-open range in a range-based loop.
        auto begin() const { return first; }
        // Return the end of the row.
        auto end() const { return last; }
        // Return the degree in O(1).
        int size() const { return static_cast<int>(last - first); }
    };

    // Access the neighbor range while the frozen rows are retained.
    Row operator[](int u) const { return {to.begin() + offset[u], to.begin() + offset[u+1]}; }
};
}  // namespace graph_detail
#endif  // CP_DETAIL_TREE_ROWS_HPP

// Binary lifting on a nonempty tree. The subtree of v occupies [tin[v], tout[v]).
class LCA {
    graph_detail::TreeRows adj;
    graph_detail::LeafQueue leaves;
    bool peel;
    std::vector<std::vector<int>> up;

    // Retain neighbor rows for rebuilding with another root.
    int build_csr(int root) {
        if (root < 0 || root >= adj.size()) throw std::out_of_range("Invalid root");
        adj.freeze();
        const int n = adj.size();
        std::fill(parent.begin(), parent.end(), -1);
        std::vector<int> stack{root};
        parent[root] = root;
        depth[root] = 0;
        int timer = 0, height = 0;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            if (u < 0) {
                tout[~u] = timer;
                continue;
            }
            tin[u] = timer++;
            stack.push_back(~u);
            for (int v : adj[u]) {
                if (v == parent[u]) continue;
                if (parent[v] != -1) throw std::invalid_argument("Expected a tree");
                parent[v] = u;
                depth[v] = depth[u] + 1;
                height = std::max(height, depth[v]);
                stack.push_back(v);
            }
        }
        if (timer != n) throw std::invalid_argument("Disconnected tree");
        return height;
    }

    // Use the first lifting row as a queue and tout as subtree sizes.
    int build_peeled(int root) {
        if (leaves.consumed) throw std::logic_error("Tree already consumed");
        const int n = static_cast<int>(parent.size());
        up.resize(1);
        auto& order = up[0];
        order.resize(n);
        leaves.strip(root, parent, depth, order);
        parent[root] = root;
        std::fill(tout.begin(), tout.end(), 1);
        for (int i = 0; i < n - 1; ++i) {
            const int u = order[i];
            tout[parent[u]] += tout[u];
        }
        // Allocate subtrees from the right. Each parent keeps one slot.
        tin[root] = n;
        depth[root] = 0;
        int height = 0;
        for (int i = n - 2; i >= 0; --i) {
            const int u = order[i], p = parent[u];
            tin[u] = tin[p];
            tin[p] -= tout[u];
            depth[u] = depth[p] + 1;
            height = std::max(height, depth[u]);
        }
        for (int u = 0; u < n; ++u) {
            --tin[u];
            tout[u] += tin[u];
        }
        return height;
    }

public:
    std::vector<int> depth, parent, tin, tout;

    // Allocate a tree on [0,n) before adding edges.
    // Select TreeBuild::peel for one build with no adjacency and arbitrary sibling order.
    explicit LCA(int n, TreeBuild mode = TreeBuild::csr)
        : adj(mode == TreeBuild::peel && n > 0 ? 0 : n), peel(mode == TreeBuild::peel),
          depth(n), parent(n), tin(n), tout(n) {}

    // After a successful build, keep all queries but disable further builds.
    void release_adjacency() {
        if (!peel) adj.release();
        else if (!leaves.consumed) throw std::logic_error("Build first");
    }

    // Add one undirected tree edge before build().
    void add_edge(int u, int v) {
        if (peel) leaves.add(u, v, parent, depth);
        else adj.add(u, v);
    }

    // Set the root as its own parent. Build only the levels required by the
    // maximum depth D, in O(n log(D+2)) time and space.
    void build(int root = 0) {
        const int n = static_cast<int>(parent.size());
        const int height = peel ? build_peeled(root) : build_csr(root);
        up.resize(1);
        up[0] = parent;
        for (int k = 1; (1LL << k) <= height; ++k) {
            up.emplace_back(n);
            const auto& prev = up[k - 1];
            for (int v = 0; v < n; ++v) up[k][v] = prev[prev[v]];
        }
    }

    // After build(), return whether u is an ancestor of v, including equality, in O(1).
    bool is_ancestor(int u, int v) const { return tin[u] <= tin[v] && tin[v] < tout[u]; }

    // Return the ancestor k edges above v or -1 if absent, in O(log(D+2)).
    int ancestor(int v, int k) const {
        if (k < 0 || k > depth[v]) return -1;
        for (int i = 0; k; ++i, k >>= 1) {
            if (k & 1) v = up[i][v];
        }
        return v;
    }

    // After build(), return the lowest common ancestor of u and v in O(log(D+2)).
    int lca(int u, int v) const {
        if (is_ancestor(u, v)) return u;
        if (is_ancestor(v, u)) return v;
        for (int k = static_cast<int>(up.size()) - 1; k >= 0; --k) {
            if (!is_ancestor(up[k][u], v)) u = up[k][u];
        }
        return parent[u];
    }

    // Return the number of edges on the u-v path in O(log(D+2)).
    int distance(int u, int v) const {
        int d = depth[lca(u, v)];
        return (depth[u] - d) + (depth[v] - d);
    }

    // List the vertices from u through v in O(log(D+2) + path length).
    std::vector<int> path(int u, int v) const {
        int a = lca(u, v);
        std::vector<int> route;
        while (u != a) {
            route.push_back(u);
            u = parent[u];
        }
        route.push_back(a);
        int split = static_cast<int>(route.size());
        while (v != a) {
            route.push_back(v);
            v = parent[v];
        }
        std::reverse(route.begin() + split, route.end());
        return route;
    }
};

}  // namespace cp

#endif  // CP_GRAPH_LCA_HPP
