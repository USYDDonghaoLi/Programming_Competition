#ifndef CP_GRAPH_SCC_HPP
#define CP_GRAPH_SCC_HPP

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace cp {

class SCC {
    std::vector<std::vector<int>> adj;

public:
    // Allocate a directed graph on [0,n) in O(n).
    explicit SCC(int n) : adj(n) {}

    // Insert arc u -> v in amortized O(1). Loops and parallel arcs are valid.
    void add_edge(int u, int v) { adj[u].push_back(v); }

    // Return (count, component ID for each vertex) in O(V+E) by iterative Tarjan.
    // The IDs are topological by default. Set sinks_first=true to reverse them.
    std::pair<int, std::vector<int>> ids(bool sinks_first = false) const {
        const int n = static_cast<int>(adj.size());
        std::vector<int> order(n, -1), low(n), id(n, -1), cursor(n), stack, active;
        stack.reserve(n);
        active.reserve(n);
        int timer = 0, count = 0;
        for (int root = 0; root < n; ++root) {
            if (order[root] != -1) continue;
            stack.push_back(root);
            while (!stack.empty()) {
                int u = stack.back();
                if (order[u] == -1) {
                    order[u] = low[u] = timer++;
                    active.push_back(u);
                }
                if (cursor[u] < static_cast<int>(adj[u].size())) {
                    int v = adj[u][cursor[u]++];
                    if (order[v] == -1) stack.push_back(v);
                    else if (id[v] == -1) low[u] = std::min(low[u], order[v]);
                    continue;
                }
                stack.pop_back();
                if (low[u] == order[u]) {
                    while (true) {
                        int v = active.back();
                        active.pop_back();
                        id[v] = count;
                        if (v == u) break;
                    }
                    ++count;
                }
                if (!stack.empty()) {
                    int p = stack.back();
                    low[p] = std::min(low[p], low[u]);
                }
            }
        }
        if (!sinks_first) {
            for (int& x : id) x = count - 1 - x;
        }
        return {count, std::move(id)};
    }

    // Return components in ID order, each with sorted vertex indices, in O(V+E).
    std::vector<std::vector<int>> groups(bool sinks_first = false) const {
        auto [count, id] = ids(sinks_first);
        std::vector<std::vector<int>> out(count);
        for (int v = 0; v < static_cast<int>(adj.size()); ++v) out[id[v]].push_back(v);
        return out;
    }
};

class TwoSat {
    SCC graph;

public:
    // Allocate a formula on Boolean variables [0,n) in O(n).
    explicit TwoSat(int n) : graph(2 * n) {}

    // Add (x[i] == f) OR (x[j] == g) in amortized O(1). Repeat a literal to force it.
    void add_clause(int i, bool f, int j, bool g) {
        int a = 2 * i + f, b = 2 * j + g;
        graph.add_edge(a ^ 1, b);
        graph.add_edge(b ^ 1, a);
    }

    // Return a satisfying assignment or nullopt in O(n + number of clauses).
    std::optional<std::vector<bool>> solve() const {
        auto id = graph.ids().second;
        std::vector<bool> answer(id.size() / 2);
        for (int i = 0; i < static_cast<int>(answer.size()); ++i) {
            if (id[2 * i] == id[2 * i + 1]) return std::nullopt;
            answer[i] = id[2 * i + 1] > id[2 * i];
        }
        return answer;
    }
};

}  // namespace cp

#endif  // CP_GRAPH_SCC_HPP
