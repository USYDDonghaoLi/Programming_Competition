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

struct TreePostorder {
    std::vector<int> order, parent;
};

// Pass a nonempty undirected tree on [0,n). Return DFS postorder and the parent array
// with parent[root] = -1 in O(n), suitable for bottom-up tree DP.
template<class Adjacency = std::vector<std::vector<int>>>
inline TreePostorder tree_postorder(const Adjacency& adj, int root = 0) {
    const int n = static_cast<int>(adj.size());
    std::vector<int> parent(n, -1), order, stack{root};
    order.reserve(adj.size());
    parent[root] = root;
    while (!stack.empty()) {
        int u = stack.back();
        stack.pop_back();
        order.push_back(u);
        for (int v : adj[u]) {
            if (v == parent[u]) continue;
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
