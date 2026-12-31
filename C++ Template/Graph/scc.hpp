#ifndef CP_GRAPH_SCC_HPP
#define CP_GRAPH_SCC_HPP

#include <algorithm>
#include <optional>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

class SCC {
    int n;
    std::vector<std::pair<int,int>> edges;

public:
    // Allocate a directed graph on [0,n) in O(n).
    explicit SCC(int n) : n(n) {
        if (n < 0) throw std::length_error("Negative vertex count");
    }

    // Optionally reserve the number of directed edges before insertion.
    void reserve_edges(std::size_t m) { edges.reserve(m); }

    // Insert arc u -> v in amortized O(1). Loops and parallel arcs are valid.
    void add_edge(int u, int v) {
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
        edges.emplace_back(u, v);
    }

    // Return (count, component ID for each vertex) in O(V+E) by iterative Tarjan.
    // The IDs are topological by default. Set sinks_first=true to reverse them.
    std::pair<int, std::vector<int>> ids(bool sinks_first = false) const {
        if (edges.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("Too many arcs");
        std::vector<int> offset(static_cast<std::size_t>(n) + 1), to(edges.size());
        for (auto e : edges) ++offset[e.first + 1];
        for (int i = 0; i < n; ++i) offset[i + 1] += offset[i];
        auto cursor = offset;
        for (auto [u,v] : edges) to[cursor[u]++] = v;
        cursor = offset;
        std::vector<int> order(n, -1), low(n), id(n, -1), stack, active;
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
                if (cursor[u] < offset[u+1]) {
                    int v = to[cursor[u]++];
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
        for (int v = 0; v < n; ++v) out[id[v]].push_back(v);
        return out;
    }
};

class TwoSat {
    SCC graph;

public:
    // Allocate a formula on Boolean variables [0,n) in O(n).
    explicit TwoSat(int n) : graph(2 * n) {}

    // Reserve both implications of every clause in advance.
    void reserve_clauses(std::size_t m) {
        if (m > std::numeric_limits<int>::max() / 2) throw std::length_error("Too many clauses");
        graph.reserve_edges(2 * m);
    }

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
