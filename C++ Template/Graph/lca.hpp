#ifndef CP_GRAPH_LCA_HPP
#define CP_GRAPH_LCA_HPP

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace cp {

// Binary lifting on a nonempty tree. The subtree of v occupies [tin[v], tout[v]).
class LCA {
    std::vector<std::vector<int>> adj, up;

public:
    std::vector<int> depth, parent, tin, tout;

    // Allocate a tree on [0,n) before adding edges.
    explicit LCA(int n) : adj(n), depth(n), parent(n), tin(n), tout(n) {}

    // Add one undirected tree edge before build().
    void add_edge(int u, int v) {
        adj[u].push_back(v);
        adj[v].push_back(u);
    }

    // Set the root as its own parent. Build only the levels required by the
    // maximum depth D, in O(n log(D+2)) time and space.
    void build(int root = 0) {
        const int n = static_cast<int>(adj.size());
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
        up.clear();
        up.push_back(parent);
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
