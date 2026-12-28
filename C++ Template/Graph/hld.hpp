#ifndef CP_GRAPH_HLD_HPP
#define CP_GRAPH_HLD_HPP

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Iterative heavy-light decomposition for path and subtree queries on a static tree.
class HLD {
    std::vector<std::vector<int>> adj;

public:
    struct Segment {
        int l, r;
        bool reversed;
    };
    std::vector<int> parent, depth, size, heavy, head, pos, vertex;

    // Allocate a nonempty tree on [0,n) in O(n).
    explicit HLD(int n)
        : adj(n), parent(n), depth(n), size(n), heavy(n), head(n), pos(n), vertex(n) {}

    // Add one undirected tree edge before build().
    void add_edge(int u, int v) {
        adj[u].push_back(v);
        adj[v].push_back(u);
    }

    // Root and decompose the tree in O(n). Map node u to pos[u] and index i to vertex[i].
    void build(int root = 0) {
        const int n = static_cast<int>(adj.size());
        std::fill(parent.begin(), parent.end(), -1);
        std::fill(heavy.begin(), heavy.end(), -1);
        std::fill(size.begin(), size.end(), 1);
        std::vector<int> order{root};
        order.reserve(n);
        parent[root] = root;
        depth[root] = 0;
        for (int i = 0; i < static_cast<int>(order.size()); ++i) {
            int u = order[i];
            for (int v : adj[u]) {
                if (v == parent[u]) continue;
                if (parent[v] != -1) throw std::invalid_argument("Expected a tree");
                parent[v] = u;
                depth[v] = depth[u] + 1;
                order.push_back(v);
            }
        }
        if (static_cast<int>(order.size()) != n) throw std::invalid_argument("Disconnected tree");
        for (int i = n - 1; i > 0; --i) {
            int v = order[i], p = parent[v];
            size[p] += size[v];
            if (heavy[p] == -1 || size[heavy[p]] < size[v]) heavy[p] = v;
        }
        parent[root] = -1;
        int timer = 0;
        order.resize(1);
        while (!order.empty()) {
            int top = order.back();
            order.pop_back();
            for (int u = top; u != -1; u = heavy[u]) {
                head[u] = top;
                pos[u] = timer;
                vertex[timer++] = u;
                for (int v : adj[u]) {
                    if (parent[v] == u && v != heavy[u]) order.push_back(v);
                }
            }
        }
    }

    // After build(), return the lowest common ancestor in O(log n).
    int lca(int u, int v) const {
        while (head[u] != head[v]) {
            if (depth[head[u]] < depth[head[v]]) std::swap(u, v);
            u = parent[head[u]];
        }
        return depth[u] <= depth[v] ? u : v;
    }

    // Return the number of edges between u and v in O(log n).
    int distance(int u, int v) const {
        int d = depth[lca(u, v)];
        return (depth[u] - d) + (depth[v] - d);
    }

    // Return the subtree range [l,r) in O(1). For edge values stored at the deeper endpoint,
    // set edges=true to exclude the incoming edge of u.
    std::pair<int, int> subtree(int u, bool edges = false) const {
        return {pos[u] + edges, pos[u] + size[u]};
    }

    // After build(), check ancestry including equality in O(1).
    bool is_ancestor(int u, int v) const {
        return pos[u] <= pos[v] && pos[v] < pos[u] + size[u];
    }

    // Return the ancestor k edges above u or -1 if absent in O(log n).
    int jump(int u, int k) const {
        if (k < 0 || k > depth[u]) return -1;
        const int target = depth[u] - k;
        while (depth[head[u]] > target) u = parent[head[u]];
        return vertex[pos[u] - (depth[u] - target)];
    }

    // Walk k edges from u toward v in O(log n). Return -1 outside the path.
    int jump_path(int u, int v, int k) const {
        int a = lca(u, v);
        int first = depth[u] - depth[a];
        if (k <= first) return jump(u, k);
        return jump(v, first + (depth[v] - depth[a]) - k);
    }

    // Return the zero-based k-th path vertex, or -1 if missing, in O(log n).
    int kth_on_path(int u, int v, int k) const { return jump_path(u, v, k); }

    // Return the parent of u under a temporary root, or -1 for the root, in O(log n).
    int rooted_parent(int root, int u) const {
        if (root == u) return -1;
        if (!is_ancestor(u, root)) return parent[u];
        return jump(root, depth[root] - depth[u] - 1);
    }

    // Return the size of u's subtree under a temporary root in O(log n).
    int rooted_size(int root, int u) const {
        if (root == u) return static_cast<int>(adj.size());
        if (!is_ancestor(u, root)) return size[u];
        return static_cast<int>(adj.size()) - size[rooted_parent(root, u)];
    }

    // Return the LCA of u and v under a temporary root in O(log n) without rebuilding.
    int rooted_lca(int root, int u, int v) const {
        int a = lca(u, v), b = lca(root, u), c = lca(root, v);
        return a == b ? c : a == c ? b : a;
    }

    // Call visit(l, r, reversed) on [l,r) segments in u-to-v order without heap allocation.
    // Set edges=true for weights stored at deeper endpoints. O(log n) callback invocations.
    template<class Visit>
    void visit_path(int u, int v, Visit&& visit, bool edges = false) const {
        // Each postponed light edge at least doubles the subtree size on ascent.
        std::array<int, std::numeric_limits<unsigned>::digits> pending;
        int count = 0;
        while (head[u] != head[v]) {
            if (depth[head[u]] > depth[head[v]]) {
                visit(pos[head[u]], pos[u] + 1, true);
                u = parent[head[u]];
            } else {
                pending[count++] = v;
                v = parent[head[v]];
            }
        }
        int l = std::min(pos[u], pos[v]) + edges;
        int r = std::max(pos[u], pos[v]) + 1;
        if (l < r) visit(l, r, pos[u] > pos[v]);
        while (count) {
            int end = pending[--count];
            visit(pos[head[end]], pos[end] + 1, false);
        }
    }

    // Apply visit(l, r, reversed) to ordered half-open segments, optionally skipping the LCA.
    template<class Visit>
    void apply_path(int u, int v, Visit&& visit, bool edges = false) const {
        visit_path(u, v, visit, edges);
    }

    // Return O(log n) segments in u-to-v order. Reverse [l,r) when reversed is true.
    // Set edges=true to exclude the LCA when storing edges at their deeper endpoints.
    std::vector<Segment> path(int u, int v, bool edges = false) const {
        std::vector<Segment> result;
        // Collect callback intervals for callers that need a materialized path.
        visit_path(u, v, [&](int l, int r, bool reversed) {
            result.push_back({l, r, reversed});
        }, edges);
        return result;
    }
};

}  // namespace cp

#endif  // CP_GRAPH_HLD_HPP
