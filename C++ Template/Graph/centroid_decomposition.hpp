#ifndef CP_GRAPH_CENTROID_DECOMPOSITION_HPP
#define CP_GRAPH_CENTROID_DECOMPOSITION_HPP

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Iterative centroid decomposition for nonnegative tree distances and insert-only marks.
class CentroidDecomposition {
    using Entry = std::pair<long long, int>;
    std::vector<std::vector<std::pair<int, long long>>> adj;
    std::vector<std::vector<long long>> distances;
    std::vector<Entry> best;
    std::vector<int> touched;
    int edge_count = 0;

    // Collect the unremoved component of start and return its centroid in linear time.
    // Every descendant is processed before its parent when computing subtree sizes.
    int centroid(int start, const std::vector<char>& removed, std::vector<int>& order,
                 std::vector<int>& up, std::vector<int>& size) const {
        order.clear();
        order.push_back(start);
        up[start] = -1;
        for (int i = 0; i < static_cast<int>(order.size()); ++i) {
            int u = order[i];
            size[u] = 1;
            for (const auto& edge : adj[u]) {
                int v = edge.first;
                if (removed[v] || up[u] == v) continue;
                if (root == -1 && up[v] != -2) throw std::invalid_argument("Expected a tree");
                up[v] = u;
                order.push_back(v);
            }
        }
        if (root == -1 && order.size() != adj.size()) throw std::invalid_argument("Disconnected tree");
        int half = (static_cast<int>(order.size()) + 1) / 2;
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            int u = *it;
            if (size[u] >= half) return u;
            size[up[u]] += size[u];
        }
        return start;
    }

public:
    int root = -1;
    std::vector<int> parent, depth;

    // Allocate a static tree with n positive and vertices in [0,n).
    explicit CentroidDecomposition(int n)
        : adj(n), distances(n), best(n, {0, -1}), parent(n, -1), depth(n) {}

    // Optionally reserve undirected degrees before inserting a static weighted tree.
    void reserve_degrees(const std::vector<int>& degree) {
        if (degree.size() != adj.size()) throw std::invalid_argument("Wrong degree count");
        for (int x : degree) if (x < 0) throw std::invalid_argument("Negative degree");
        for (std::size_t i = 0; i < degree.size(); ++i) adj[i].reserve(degree[i]);
    }

    // Insert an undirected nonnegative edge before build() in amortized O(1).
    void add_edge(int u, int v, long long weight = 1) {
        if (root != -1 || weight < 0 || u == v) throw std::invalid_argument("Invalid tree edge");
        adj[u].emplace_back(v, weight);
        adj[v].emplace_back(u, weight);
        ++edge_count;
    }

    // Decompose in O(n log n) time and space and return the centroid root.
    // Each tree distance must fit a long long. Repeated calls preserve existing marks.
    int build() {
        if (root != -1) return root;
        const int n = static_cast<int>(adj.size());
        if (edge_count != n - 1) throw std::invalid_argument("Expected n-1 edges");
        std::vector<char> removed(n);
        std::vector<int> up(n, -2), size(n), order;
        std::vector<std::pair<int, int>> tasks{{0, -1}};
        struct Step {
            int u, prev;
            long long distance;
        };
        std::vector<Step> stack;
        while (!tasks.empty()) {
            auto [start, above] = tasks.back();
            tasks.pop_back();
            int c = centroid(start, removed, order, up, size);
            parent[c] = above;
            if (above == -1) root = c;
            else depth[c] = depth[above] + 1;
            removed[c] = true;
            distances[c].push_back(0);
            for (auto [v, w] : adj[c]) {
                if (removed[v]) continue;
                tasks.emplace_back(v, c);
                stack.push_back({v, c, w});
                while (!stack.empty()) {
                    auto [x, prev, d] = stack.back();
                    stack.pop_back();
                    distances[x].push_back(d);
                    for (auto [y, length] : adj[x]) {
                        if (y == prev || removed[y]) continue;
                        if (length > std::numeric_limits<long long>::max() - d)
                            throw std::overflow_error("Tree distance overflow");
                        stack.push_back({y, x, d + length});
                    }
                }
            }
        }
        return root;
    }

    // After build(), return (centroid, original distance) from u up to root in O(log n).
    std::vector<std::pair<int, long long>> ancestors(int u) const {
        std::vector<std::pair<int, long long>> out;
        out.reserve(distances[u].size());
        for (int c = u; c != -1; c = parent[c]) out.emplace_back(c, distances[u][depth[c]]);
        return out;
    }

    // After build(), mark u in O(log n). Repeated marks are harmless.
    void mark(int u) {
        for (int c = u; c != -1; c = parent[c]) {
            Entry entry{distances[u][depth[c]], u};
            if (best[c].second == -1) touched.push_back(c);
            else if (entry >= best[c]) continue;
            best[c] = entry;
        }
    }

    // After build(), return (minimum distance, smallest tied marked ID) or nullopt in O(log n).
    std::optional<Entry> nearest(int u) const {
        std::optional<Entry> answer;
        for (int c = u; c != -1; c = parent[c]) {
            auto [distance, vertex] = best[c];
            if (vertex == -1) continue;
            __int128 d = static_cast<__int128>(distance) + distances[u][depth[c]];
            if (d > std::numeric_limits<long long>::max()) continue;
            Entry candidate{static_cast<long long>(d), vertex};
            if (!answer || candidate < *answer) answer = candidate;
        }
        if (!answer && best[root].second != -1) throw std::overflow_error("Tree distance overflow");
        return answer;
    }

    // After build(), return just the nearest distance or nullopt when empty in O(log n).
    std::optional<long long> query(int u) const {
        auto answer = nearest(u);
        if (!answer) return std::nullopt;
        return answer->first;
    }

    // Clear in O(number of touched centroids), retaining all decomposition data.
    void clear() {
        for (int c : touched) best[c] = {0, -1};
        touched.clear();
    }
};

}  // namespace cp

#endif  // CP_GRAPH_CENTROID_DECOMPOSITION_HPP
