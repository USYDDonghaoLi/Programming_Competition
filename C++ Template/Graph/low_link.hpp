#ifndef CP_GRAPH_LOW_LINK_HPP
#define CP_GRAPH_LOW_LINK_HPP

#include <algorithm>
#include <utility>
#include <vector>

namespace cp {

// Undirected multigraph. Each input edge has a unique ID so parallel edges are safe.
class LowLink {
    std::vector<std::vector<std::pair<int, int>>> adj;
    int edge_count = 0;

public:
    std::vector<int> articulation_points, bridge_ids;
    std::vector<std::pair<int, int>> bridges;
    // blocks[i] lists the vertices of block i. blocks_of[u] lists every block containing u.
    // edge_components[i] lists one bridge-free component. component_of[u] gives its ID.
    std::vector<std::vector<int>> blocks, blocks_of, edge_components;
    std::vector<int> component_of;

    // Allocate an empty undirected graph on [0,n).
    explicit LowLink(int n) : adj(n) {}

    // Insert one undirected edge and return its zero-based ID in amortized O(1).
    int add_edge(int u, int v) {
        adj[u].emplace_back(v, edge_count);
        adj[v].emplace_back(u, edge_count);
        return edge_count++;
    }

    // Recompute cuts, bridges and optional vertex/edge components in O(V+E).
    // Set components=false for cuts and bridges only. Self-loops do not create blocks.
    void build(bool components = true) {
        const int n = static_cast<int>(adj.size());
        articulation_points.clear();
        bridge_ids.clear();
        bridges.clear();
        blocks.clear();
        blocks_of.clear();
        edge_components.clear();
        component_of.clear();
        if (components) blocks_of.resize(n);
        std::vector<int> order(n, -1), low(n), incoming(n, -1), cursor(n), stack;
        // One bit per vertex. The mask is only tested once per output vertex.
        std::vector<bool> cut(n);
        std::vector<int> vertices;
        int timer = 0;
        for (int root = 0; root < n; ++root) {
            if (order[root] >= 0) continue;
            int children = 0;
            stack.push_back(root);
            order[root] = low[root] = timer++;
            while (!stack.empty()) {
                int u = stack.back();
                if (cursor[u] < static_cast<int>(adj[u].size())) {
                    auto [v, id] = adj[u][cursor[u]++];
                    if (id == incoming[u]) continue;
                    if (order[v] == -1) {
                        if (u == root) ++children;
                        incoming[v] = id;
                        order[v] = low[v] = timer++;
                        stack.push_back(v);
                        if (components) vertices.push_back(v);
                    } else {
                        low[u] = std::min(low[u], order[v]);
                    }
                    continue;
                }
                stack.pop_back();
                if (u == root) {
                    cut[root] = children > 1;
                    if (components && children == 0) {
                        blocks_of[root].push_back(static_cast<int>(blocks.size()));
                        blocks.push_back({root});
                    }
                    continue;
                }
                int p = stack.back();
                low[p] = std::min(low[p], low[u]);
                if (low[u] > order[p]) {
                    bridge_ids.push_back(incoming[u]);
                    bridges.emplace_back(std::min(p, u), std::max(p, u));
                } else {
                    // A finished vertex no longer needs a non-bridge parent edge.
                    incoming[u] = -1;
                }
                if (low[u] < order[p]) continue;
                if (p != root) cut[p] = true;
                if (components) {
                    const int id = static_cast<int>(blocks.size());
                    blocks.push_back({p});
                    blocks_of[p].push_back(id);
                    while (true) {
                        int v = vertices.back();
                        vertices.pop_back();
                        blocks.back().push_back(v);
                        blocks_of[v].push_back(id);
                        if (v == u) break;
                    }
                }
            }
        }
        for (int v = 0; v < n; ++v) {
            if (cut[v]) articulation_points.push_back(v);
        }
        if (components) split_at_bridges(incoming);
    }

private:
    // Reuse each vertex's incoming bridge ID instead of allocating an edge-sized
    // mask. Test both endpoints since the component scan can enter from either side.
    void split_at_bridges(const std::vector<int>& incoming) {
        component_of.assign(adj.size(), -1);
        for (int root = 0; root < static_cast<int>(adj.size()); ++root) {
            if (component_of[root] != -1) continue;
            int id = static_cast<int>(edge_components.size());
            component_of[root] = id;
            edge_components.push_back({root});
            auto& group = edge_components.back();
            for (int i = 0; i < static_cast<int>(group.size()); ++i) {
                const int u = group[i];
                for (auto [v, edge] : adj[u]) {
                    if (component_of[v] == -1 && incoming[u] != edge && incoming[v] != edge) {
                        component_of[v] = id;
                        group.push_back(v);
                    }
                }
            }
        }
    }
};

}  // namespace cp

#endif  // CP_GRAPH_LOW_LINK_HPP
