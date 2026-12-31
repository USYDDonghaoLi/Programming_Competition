#ifndef CP_GRAPH_TOPOLOGICAL_SORT_HPP
#define CP_GRAPH_TOPOLOGICAL_SORT_HPP

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Pass directed adjacency on [0,n). Return a topological order or nullopt on cycles.
// Set reverse=true for sinks first. Parallel arcs are allowed. O(V+E).
template<class Adjacency = std::vector<std::vector<int>>>
inline std::optional<std::vector<int>> topological_sort(
    const Adjacency& adj, bool reverse = false) {
    const int n = static_cast<int>(adj.size());
    std::vector<int> degree(n), order;
    order.reserve(n);
    for (int u = 0; u < n; ++u) {
        for (int v : adj[u]) ++degree[v];
    }
    for (int u = 0; u < n; ++u) {
        if (!degree[u]) order.push_back(u);
    }
    for (int i = 0; i < static_cast<int>(order.size()); ++i) {
        for (int v : adj[order[i]]) {
            if (--degree[v] == 0) order.push_back(v);
        }
    }
    if (static_cast<int>(order.size()) != n) return std::nullopt;
    if (reverse) std::reverse(order.begin(), order.end());
    return order;
}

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

struct TreePostorder {
    std::vector<int> order, parent;
};

// A one-shot bottom-up order for tree DP. Siblings may interleave, so use
// tree_postorder instead when a true DFS postorder is required.
class TreePeeler {
    graph_detail::LeafQueue leaves;
    std::vector<int> parent, degree;
public:
    // Allocate XOR and degree tables on [0,n), without storing edges.
    explicit TreePeeler(int n) {
        if (n <= 0) throw std::invalid_argument("Expected a nonempty tree");
        parent.resize(n);
        degree.resize(n);
    }

    // Add one undirected edge before build().
    void add_edge(int u, int v) { leaves.add(u, v, parent, degree); }

    // Consume the tree and return children before parents, with parent[root] = -1.
    TreePostorder build(int root = 0) {
        if (leaves.consumed) throw std::logic_error("Tree already consumed");
        std::vector<int> order(parent.size());
        leaves.strip(root, parent, degree, order);
        std::vector<int>().swap(degree);
        return {std::move(order), std::move(parent)};
    }
};

// Pass a nonempty undirected tree on [0,n). Return DFS postorder and the parent array
// with parent[root] = -1 in O(n), suitable for bottom-up tree DP.
template<class Adjacency = std::vector<std::vector<int>>>
inline TreePostorder tree_postorder(const Adjacency& adj, int root = 0) {
    const int n = static_cast<int>(adj.size());
    if (root < 0 || root >= n) throw std::out_of_range("Invalid root");
    std::vector<int> parent(n, -1), order, stack{root};
    order.reserve(adj.size());
    parent[root] = root;
    while (!stack.empty()) {
        int u = stack.back();
        stack.pop_back();
        order.push_back(u);
        for (int v : adj[u]) {
            if (v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
            if (v == parent[u] && u != root) continue;
            if (parent[v] != -1) throw std::invalid_argument("Expected a tree");
            parent[v] = u;
            stack.push_back(v);
        }
    }
    if (static_cast<int>(order.size()) != n) throw std::invalid_argument("Disconnected tree");
    parent[root] = -1;
    std::reverse(order.begin(), order.end());
    return {std::move(order), std::move(parent)};
}

}  // namespace cp

#endif  // CP_GRAPH_TOPOLOGICAL_SORT_HPP
