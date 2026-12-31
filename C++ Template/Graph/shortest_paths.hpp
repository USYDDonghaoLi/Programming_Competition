#ifndef CP_GRAPH_SHORTEST_PATHS_HPP
#define CP_GRAPH_SHORTEST_PATHS_HPP

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// All vertex indices are in [0, n). Finite answers must fit signed 64 bits.
class ShortestPaths {
    using Wide = __int128;
    static constexpr Wide inf = Wide(1) << 120;
    std::vector<std::vector<std::pair<int, long long>>> adj;
    long long heaviest = 0;

public:
    struct Result {
        std::vector<long long> distance;
        std::vector<int> parent;

        // Return reachability in O(1). An unreachable vertex also has distance LLONG_MAX.
        bool reachable(int v) const { return parent[v] != -1; }

        // Return the source-to-v path in output-linear time, or an empty list.
        std::vector<int> path_to(int v) const {
            std::vector<int> path;
            if (!reachable(v)) return path;
            while (parent[v] != v) {
                path.push_back(v);
                v = parent[v];
            }
            path.push_back(v);
            std::reverse(path.begin(), path.end());
            return path;
        }
    };

    // Allocate a weighted graph on n vertices in O(n).
    explicit ShortestPaths(int n) : adj(n) {}

    // Preallocate rows for online insertion from known outgoing arc counts.
    void reserve_degrees(const std::vector<int>& degree) {
        if (degree.size() != adj.size()) throw std::invalid_argument("Wrong degree count");
        for (int x : degree) if (x < 0) throw std::invalid_argument("Negative degree");
        for (std::size_t i = 0; i < degree.size(); ++i) adj[i].reserve(degree[i]);
    }

    // Insert u -> v in amortized O(1). Set undirected=true to insert both arcs.
    void add_edge(int u, int v, long long weight = 1, bool undirected = false) {
        heaviest = std::max(heaviest, weight);
        adj[u].emplace_back(v, weight);
        if (undirected) adj[v].emplace_back(u, weight);
    }

private:
    // Traverse outgoing edges through visit(u, relax). Small integer weights
    // allow one-word keys; unpacked 64-bit keys preserve lexicographic ties.
    template<class Dist, bool Packed, class Visit>
    static Result run(int n, int s, int bits, Visit visit) {
        using Key = std::conditional_t<sizeof(Dist) == 8, std::uint64_t, unsigned __int128>;
        using Entry = std::conditional_t<Packed, Key, std::pair<Dist,int>>;
        constexpr Dist missing = sizeof(Dist) == 8 ? std::numeric_limits<Dist>::max() : static_cast<Dist>(inf);
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> heap;
        std::vector<Dist> dist(n, missing);
        std::vector<int> parent(n, -1);
        // Insert the (distance, vertex) key with no loss of significant bits.
        auto push = [&](Dist d, int v) {
            if constexpr (Packed) heap.push((static_cast<Key>(d) << bits) | static_cast<Key>(v));
            else heap.emplace(d, v);
        };
        [[maybe_unused]] const Key mask = (Key(1) << bits) - 1;
        dist[s] = 0;
        parent[s] = s;
        push(0,s);
        while (!heap.empty()) {
            const Entry key = heap.top();
            heap.pop();
            int u;
            Dist d;
            if constexpr (Packed) {
                u = static_cast<int>(key & mask);
                d = static_cast<Dist>(key >> bits);
            } else {
                u = key.second;
                d = key.first;
            }
            if (d != dist[u]) continue;
            // A settled shortest simple path plus one edge costs at most n*max_weight.
            visit(u, [&](int v, long long w) {
                if (w < 0) throw std::invalid_argument("Dijkstra needs nonnegative weights");
                if (d + w < dist[v]) {
                    dist[v] = d + w;
                    parent[v] = u;
                    push(dist[v],v);
                }
            });
        }
        if constexpr (sizeof(Dist) == 8) return {std::move(dist), std::move(parent)};
        else return finish(dist, std::move(parent));
    }

    // Prove a safe width from the graph bound. Keep 128-bit intermediates
    // when a 64-bit sentinel could coincide with a legitimate path cost.
    template<class Visit>
    static Result dispatch(int n, int s, long long max_weight, Visit visit) {
        if (s < 0 || s >= n) throw std::out_of_range("Invalid source");
        int bits = 1;
        while ((1LL << bits) < n) ++bits;
        const Wide bound = Wide(n) * max_weight;
        if (bound >= std::numeric_limits<long long>::max()) return run<Wide,true>(n,s,bits,visit);
        if (bound <= (std::numeric_limits<std::uint64_t>::max() >> bits))
            return run<long long,true>(n,s,bits,visit);
        return run<long long,false>(n,s,bits,visit);
    }

public:
    // Nonnegative weights. Return distances and parents in O(V + E log(E+1)).
    Result dijkstra(int s) const {
        return dispatch(static_cast<int>(adj.size()),s,heaviest,[&](int u, auto relax) {
            for (auto [v,w] : adj[u]) relax(v,w);
        });
    }

    // Optional zero-copy entry for CSR and CSR::weighted graphs. The weight
    // scan selects key width once per query. Unweighted edges cost one.
    template<class Graph>
    static Result dijkstra_csr(const Graph& graph, int s) {
        long long maximum = 1;
        for (long long w : graph.weights) maximum = std::max(maximum,w);
        return dispatch(graph.size(),s,maximum,[&](int u, auto relax) {
            for (int j = graph.offset[u]; j < graph.offset[u+1]; ++j)
                relax(graph.to[j], graph.weights.empty() ? 1LL : graph.weights[j]);
        });
    }

    // Run Dijkstra directly on an EdgePool-like graph with nonnegative weights.
    template<class Pool>
    static Result dijkstra_pool(const Pool& graph, int s) {
        long long maximum = 0;
        for (long long w : graph.weights) maximum = std::max(maximum, w);
        return dispatch(graph.size(), s, maximum, [&](int u, auto relax) {
            graph.for_each(u, relax);
        });
    }

    // Allow signed weights. Return nullopt on a reachable negative cycle, O(VE + V) worst case.
    std::optional<Result> spfa(int s) const {
        const int n = static_cast<int>(adj.size());
        std::vector<Wide> dist(n, inf);
        std::vector<int> parent(n, -1), length(n);
        std::vector<char> queued(n);
        std::queue<int> queue;
        dist[s] = 0;
        parent[s] = s;
        queued[s] = true;
        queue.push(s);
        while (!queue.empty()) {
            int u = queue.front();
            queue.pop();
            queued[u] = false;
            for (auto [v, w] : adj[u]) {
                if (dist[u] + w >= dist[v]) continue;
                dist[v] = dist[u] + w;
                parent[v] = u;
                length[v] = length[u] + 1;
                if (length[v] >= n) return std::nullopt;
                if (!queued[v]) {
                    queued[v] = true;
                    queue.push(v);
                }
            }
        }
        return finish(dist, std::move(parent));
    }

    // Try signed shortest paths from s in O(V+E) on a DAG. On any cycle use
    // spfa(s), retaining its nullopt result for reachable negative cycles.
    std::optional<Result> dag_or_spfa(int s) const {
        const int n = static_cast<int>(adj.size());
        std::vector<int> indegree(n), order;
        for (const auto& row : adj)
            for (const auto& edge : row) ++indegree[edge.first];
        order.reserve(n);
        for (int u = 0; u < n; ++u) if (!indegree[u]) order.push_back(u);
        std::vector<Wide> dist(n, inf);
        std::vector<int> parent(n, -1);
        dist[s] = 0;
        parent[s] = s;
        for (std::size_t i = 0; i < order.size(); ++i) {
            const int u = order[i];
            for (auto [v, w] : adj[u]) {
                if (dist[u] != inf && dist[u] + w < dist[v]) {
                    dist[v] = dist[u] + w;
                    parent[v] = u;
                }
                if (!--indegree[v]) order.push_back(v);
            }
        }
        if (order.size() != adj.size()) return spfa(s);
        return finish(dist, std::move(parent));
    }

private:
    // Convert final distances in O(V), checking for overflow only after all relaxations.
    static Result finish(const std::vector<Wide>& dist, std::vector<int> parent) {
        constexpr auto high = std::numeric_limits<long long>::max();
        constexpr auto low = std::numeric_limits<long long>::lowest();
        std::vector<long long> out(dist.size(), high);
        for (int v = 0; v < static_cast<int>(dist.size()); ++v) {
            if (dist[v] == inf) continue;
            if (dist[v] < low || dist[v] > high) throw std::overflow_error("Distance overflow");
            out[v] = static_cast<long long>(dist[v]);
        }
        return {std::move(out), std::move(parent)};
    }
};

class DifferenceConstraints {
    int source;
    ShortestPaths graph;
    bool dag;

public:
    // Allocate x[0..n) with x[i] <= upper for every i, in O(n).
    // Set dag=true to solve acyclic constraints in O(n+m) with automatic fallback.
    explicit DifferenceConstraints(int n, long long upper = 0, bool dag = false)
        : source(n), graph(n + 1), dag(dag) {
        for (int i = 0; i < n; ++i) graph.add_edge(source, i, upper);
    }

    // Add x[v] - x[u] <= bound in amortized O(1).
    void add(int u, int v, long long bound) { graph.add_edge(u, v, bound); }

    // Return the coordinatewise largest feasible solution or nullopt, O(n(n+m)) worst case.
    std::optional<std::vector<long long>> solve() const {
        auto result = dag ? graph.dag_or_spfa(source) : graph.spfa(source);
        if (!result) return std::nullopt;
        result->distance.pop_back();
        return std::move(result->distance);
    }
};

using WeightedCycle = std::pair<long long, std::vector<int>>;

// Pass a symmetric matrix of nonnegative lengths with negative entries for missing edges.
// Return (length, cycle from root without repeating root) or nullopt, in O(n^2) time and O(n) space.
inline std::optional<WeightedCycle> shortest_cycle(
    const std::vector<std::vector<long long>>& matrix, int root) {
    using Wide = __int128;
    constexpr Wide inf = Wide(1) << 120;
    const int n = static_cast<int>(matrix.size());
    std::vector<Wide> dist(n, inf);
    std::vector<int> parent(n, -1), branch(n, -1);
    std::vector<char> used(n);
    dist[root] = 0;
    branch[root] = root;
    for (int i = 0; i < n; ++i) {
        int u = -1;
        for (int v = 0; v < n; ++v) {
            if (!used[v] && (u == -1 || dist[v] < dist[u])) u = v;
        }
        if (u == -1 || dist[u] == inf) break;
        used[u] = true;
        for (int v = 0; v < n; ++v) {
            long long w = matrix[u][v];
            if (w >= 0 && dist[u] + w < dist[v]) {
                dist[v] = dist[u] + w;
                parent[v] = u;
                branch[v] = u == root ? v : branch[u];
            }
        }
    }
    Wide best = inf;
    int a = -1, b = -1;
    for (int u = 0; u < n; ++u) {
        for (int v = u + 1; v < n; ++v) {
            if (branch[u] == branch[v] || parent[u] == v || parent[v] == u) continue;
            long long w = matrix[u][v];
            if (w >= 0 && dist[u] + dist[v] + w < best) {
                best = dist[u] + dist[v] + w;
                a = u;
                b = v;
            }
        }
    }
    if (a == -1) return std::nullopt;
    if (best > std::numeric_limits<long long>::max()) throw std::overflow_error("Cycle length overflow");
    std::vector<int> path;
    for (; a != root; a = parent[a]) path.push_back(a);
    path.push_back(root);
    std::reverse(path.begin(), path.end());
    for (; b != root; b = parent[b]) path.push_back(b);
    return std::make_pair(static_cast<long long>(best), std::move(path));
}

}  // namespace cp

#endif  // CP_GRAPH_SHORTEST_PATHS_HPP
