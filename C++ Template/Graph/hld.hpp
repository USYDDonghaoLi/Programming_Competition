#ifndef CP_GRAPH_HLD_HPP
#define CP_GRAPH_HLD_HPP

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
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

// Iterative heavy-light decomposition for path and subtree queries on a static tree.
class HLD {
    graph_detail::TreeRows adj;
    graph_detail::LeafQueue leaves;
    bool peel;

    // Reuse vertex as a leaf queue and depth as the available right boundary.
    void build_peeled(int root) {
        const int n = static_cast<int>(parent.size());
        leaves.strip(root, parent, depth, vertex);
        std::fill(size.begin(), size.end(), 1);
        std::fill(heavy.begin(), heavy.end(), -1);
        for (int i = 0; i < n - 1; ++i) {
            const int u = vertex[i], p = parent[u];
            size[p] += size[u];
            if (heavy[p] == -1 || size[heavy[p]] < size[u]) heavy[p] = u;
        }
        auto& end = depth;
        pos[root] = 0;
        head[root] = root;
        end[root] = n;
        for (int i = n - 2; i >= 0; --i) {
            const int u = vertex[i], p = parent[u];
            if (heavy[p] == u) {
                pos[u] = pos[p] + 1;
                head[u] = head[p];
            } else {
                end[p] -= size[u];
                pos[u] = end[p];
                head[u] = u;
            }
            end[u] = pos[u] + size[u];
        }
        for (int u = 0; u < n; ++u) vertex[pos[u]] = u;
        depth[root] = 0;
        for (int i = 1; i < n; ++i) {
            const int u = vertex[i];
            depth[u] = depth[parent[u]] + 1;
        }
    }

public:
    struct Segment {
        int l, r;
        bool reversed;
    };
    std::vector<int> parent, depth, size, heavy, head, pos, vertex;

    // Allocate a nonempty tree on [0,n) in O(n).
    // Select TreeBuild::peel for one build without retaining adjacency.
    // Sibling order may change. All query interfaces use the resulting numbering.
    explicit HLD(int n, TreeBuild mode = TreeBuild::csr)
        : adj(mode == TreeBuild::peel && n > 0 ? 0 : n), peel(mode == TreeBuild::peel),
          parent(n), depth(n), size(n), heavy(n), head(n), pos(n), vertex(n) {}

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

    // Root and decompose the tree in O(n). Map node u to pos[u] and index i to vertex[i].
    void build(int root = 0) {
        if (peel) return build_peeled(root);
        if (root < 0 || root >= adj.size()) throw std::out_of_range("Invalid root");
        adj.freeze();
        const int n = adj.size();
        std::fill(parent.begin(), parent.end(), -1);
        std::fill(heavy.begin(), heavy.end(), -1);
        std::fill(size.begin(), size.end(), 1);
        std::vector<int> order;
        order.reserve(n);
        order.push_back(root);
        parent[root] = root;
        depth[root] = 0;
        for (int i = 0; i < static_cast<int>(order.size()); ++i) {
            int u = order[i];
            for (int v : adj[u]) {
                if (v == parent[u] && u != root) continue;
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
                if (adj[u].size() > 2 || u == root) {
                    for (int v : adj[u]) {
                        if (v != parent[u] && v != heavy[u]) order.push_back(v);
                    }
                }
            }
        }
    }

    // After build(), return the lowest common ancestor in O(log n).
    int lca(int u, int v) const {
        // The later chain in heavy-first order cannot contain the LCA.
        while (head[u] != head[v]) {
            if (pos[u] > pos[v]) u = parent[head[u]];
            else v = parent[head[v]];
        }
        return pos[u] <= pos[v] ? u : v;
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
        if (head[u] == head[v]) {
            const int d = pos[v] - pos[u];
            if (k < 0 || k > (d < 0 ? -d : d)) return -1;
            return vertex[d < 0 ? pos[u] - k : pos[u] + k];
        }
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
        if (root == u) return static_cast<int>(parent.size());
        if (!is_ancestor(u, root)) return size[u];
        const int child = jump(root, depth[root] - depth[u] - 1);
        return static_cast<int>(parent.size()) - size[child];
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
            if (pos[u] > pos[v]) {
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

    // For commutative operations call visit(l,r) on half-open ranges in any order.
    // With edges=true skip the LCA. No pending segments are needed.
    template<class Visit>
    void visit_path_unordered(int u, int v, Visit&& visit, bool edges = false) const {
        while (head[u] != head[v]) {
            if (pos[u] < pos[v]) std::swap(u, v);
            const int h = head[u];
            visit(pos[h], pos[u] + 1);
            u = parent[h];
        }
        if (pos[u] > pos[v]) std::swap(u, v);
        if (u != v || !edges) visit(pos[u] + edges, pos[v] + 1);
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
