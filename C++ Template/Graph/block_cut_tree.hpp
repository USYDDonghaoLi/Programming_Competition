#ifndef CP_GRAPH_BLOCK_CUT_TREE_HPP
#define CP_GRAPH_BLOCK_CUT_TREE_HPP
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Block-cut forest. Original vertices occupy [0,n); block nodes occupy [n,adj.size()).
class BlockCutTree {
    std::vector<int> parent, tin, tout, component;

    // Return the incident branch from cut towards u, within the same tree.
    int branch(int cut, int u) const {
        if (tin[u] < tin[cut] || tin[u] >= tout[cut]) return parent[cut];
        const auto& row = adj[cut];
        auto it = std::upper_bound(row.begin(), row.end(), tin[u],
                                   [&](int time, int v) { return time < tin[v]; });
        return *--it;
    }

public:
    std::vector<std::vector<int>> adj;

    // Build from undirected edges supplied once each in O(n+m) time and space.
    // Ignore loops, support parallel edges and give isolates a singleton block.
    // Keep adj unchanged after construction.
    BlockCutTree(int n, const std::vector<std::pair<int,int>>& edges) {
        if (n < 0) throw std::invalid_argument("Negative vertex count");
        std::vector<int> start(n+1);
        for (auto [u,v] : edges) {
            if (u < 0 || v < 0 || u >= n || v >= n) throw std::out_of_range("Invalid vertex");
            if (u != v) { ++start[u+1]; ++start[v+1]; }
        }
        for (int i = 1; i <= n; ++i) start[i] += start[i-1];
        std::vector<int> graph(start.back());
        auto next = start;
        for (auto [u,v] : edges) if (u != v) {
            graph[next[u]++] = v;
            graph[next[v]++] = u;
        }
        next = start;
        adj.reserve(2*static_cast<std::size_t>(n));
        adj.resize(n);
        std::vector<int> order(n,-1), low(n), par(n,-1), pending, stack;
        std::vector<char> skip(n);
        int timer = 0;
        for (int root = 0; root < n; ++root) {
            if (order[root] >= 0) continue;
            if (start[root] == start[root+1]) {
                adj[root].push_back(static_cast<int>(adj.size()));
                adj.push_back({root});
                continue;
            }
            order[root] = low[root] = timer++;
            stack.push_back(root);
            while (!stack.empty()) {
                int u = stack.back();
                if (next[u] < start[u+1]) {
                    int v = graph[next[u]++];
                    if (v == par[u] && !skip[u]) { skip[u] = true; continue; }
                    if (order[v] == -1) {
                        par[v] = u;
                        pending.push_back(v);
                        stack.push_back(v);
                        order[v] = low[v] = timer++;
                    } else low[u] = std::min(low[u],order[v]);
                    continue;
                }
                stack.pop_back();
                if (u == root) continue;
                int p = par[u];
                low[p] = std::min(low[p],low[u]);
                if (low[u] >= order[p]) {
                    int block = static_cast<int>(adj.size());
                    adj[p].push_back(block);
                    adj.emplace_back();
                    adj.back().reserve(2);
                    adj.back().push_back(p);
                    for (;;) {
                        int v = pending.back();
                        pending.pop_back();
                        adj[v].push_back(block);
                        adj.back().push_back(v);
                        if (v == u) break;
                    }
                }
            }
        }
        // Only the DFS stack is needed again for the block-cut forest.
        for (auto* row : {&start,&graph,&next,&order,&low,&par,&pending})
            std::vector<int>().swap(*row);
        std::vector<char>().swap(skip);
        const auto count = adj.size();
        parent.assign(count,-1);
        tin.resize(count);
        tout.resize(count);
        component.assign(count,-1);
        timer = 0;
        // Put parent first. DFS visits children in the remaining order, so
        // each adjacency list is sorted by entry time without an explicit sort.
        for (int root = 0; root < n; ++root) {
            if (component[root] >= 0) continue;
            stack.push_back(root);
            while (!stack.empty()) {
                int u = stack.back();
                stack.pop_back();
                if (u < 0) { tout[~u] = timer; continue; }
                component[u] = root;
                tin[u] = timer++;
                stack.push_back(~u);
                auto& row = adj[u];
                if (parent[u] >= 0 && row[0] != parent[u])
                    std::iter_swap(row.begin(), std::find(row.begin(),row.end(),parent[u]));
                for (auto it = row.rbegin(); it != row.rend(); ++it) {
                    if (*it == parent[u]) continue;
                    parent[*it] = u;
                    stack.push_back(*it);
                }
            }
        }
    }

    // Test if deleting u increases the number of connected components. O(1).
    bool is_cut(int u) const { return adj[u].size() > 1; }

    // Test if two original vertices share a block in O(1).
    bool same_block(int u, int v) const {
        int p = parent[u], q = parent[v];
        return u == v || (p >= 0 && (p == q || parent[p] == v)) || (q >= 0 && parent[q] == u);
    }

    // Test connectivity after deleting cut in O(log(deg(cut)+2)).
    // A deleted endpoint is never reachable.
    bool connected_without(int u, int v, int cut) const {
        if (u == cut || v == cut || component[u] != component[v]) return false;
        return component[u] != component[cut] || !is_cut(cut) || branch(cut,u) == branch(cut,v);
    }
};

}  // namespace cp

#endif  // CP_GRAPH_BLOCK_CUT_TREE_HPP
