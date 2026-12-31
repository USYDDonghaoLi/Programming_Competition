#ifndef CP_GRAPH_MAX_FLOW_HPP
#define CP_GRAPH_MAX_FLOW_HPP

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace cp {

// Integer capacities on [0,n). Repeated calls with the same terminals return additional flow.
// The first call includes mandatory lower bounds. Total returned flow must fit a long long.
class MaxFlow {
    using Cap = long long;
    static constexpr Cap unlimited = std::numeric_limits<Cap>::max();
    struct Arc {
        int to;
        Cap cap;
    };
    std::vector<std::vector<int>> adj;
    std::vector<Arc> arcs;
    std::vector<Cap> lower;
    bool shared_;
    bool bounded = false, started = false;
    Cap max_capacity = 0;

    // Insert a residual pair for an original [lo,hi] arc. The two IDs differ by XOR 1.
    int insert(int u, int v, Cap lo, Cap hi) {
        const int i = static_cast<int>(arcs.size());
        adj[u].push_back(i);
        adj[v].push_back(i + 1);
        arcs.push_back({v, hi - lo});
        arcs.push_back({u, 0});
        lower.push_back(lo);
        max_capacity = std::max(max_capacity, hi - lo);
        return i / 2;
    }

    // For a fresh bounded network, find a feasible s-t flow in [0,limit].
    // Modify the original residual graph only after all demands have been met.
    Cap feasible_flow(int s, int t, Cap limit) {
        const int n = static_cast<int>(adj.size());
        std::vector<__int128> balance(n);
        MaxFlow aux(n + 2, shared_);
        for (int i = 0; i < static_cast<int>(lower.size()); ++i) {
            int u = arcs[2 * i + 1].to, v = arcs[2 * i].to;
            balance[u] -= lower[i];
            balance[v] += lower[i];
            aux.add_edge(u, v, arcs[2 * i].cap);
        }
        __int128 demand = 0;
        for (int u = 0; u < n; ++u) {
            // Split auxiliary arcs when several lower bounds exceed one capacity.
            while (balance[u] > 0) {
                Cap part = static_cast<Cap>(std::min<__int128>(balance[u], unlimited));
                aux.add_edge(n, u, part);
                demand += part;
                balance[u] -= part;
            }
            while (balance[u] < 0) {
                Cap part = static_cast<Cap>(std::min<__int128>(-balance[u], unlimited));
                aux.add_edge(u, n + 1, part);
                balance[u] += part;
            }
        }
        int back = aux.add_edge(t, s, limit);
        while (demand > 0) {
            Cap pushed = aux.dinic(n, n + 1, unlimited, 1);
            if (pushed == 0) throw std::domain_error("Infeasible flow bounds or limit");
            demand -= pushed;
        }
        for (int i = 0; i < static_cast<int>(arcs.size()); ++i) arcs[i].cap = aux.arcs[i].cap;
        return aux.get_flow(back);
    }

    // Validate distinct terminals, initialize lower bounds once and return the initial amount.
    Cap prepare(int s, int t, Cap limit) {
        if (s == t || limit < 0) throw std::invalid_argument("Invalid flow terminals or limit");
        Cap initial = bounded && !started ? feasible_flow(s, t, limit) : 0;
        started = true;
        return initial;
    }

    // Send a blocking flow up to limit. Reuse the BFS queue for the path of
    // arc IDs. Each depth tracks its unsent demand until all children return.
    Cap shared_block(int s, int t, Cap limit, Cap threshold, std::vector<int>& level,
                     std::vector<int>& cursor, std::vector<int>& path,
                     std::vector<Cap>& remaining) {
        int u = s, top = 0;
        remaining[0] = limit;
        while (true) {
            if (u == t) {
                remaining[top] = 0;
            } else if (remaining[top] >= threshold) {
                int& i = cursor[u];
                while (i < static_cast<int>(adj[u].size())) {
                    const auto& e = arcs[adj[u][i]];
                    if (e.cap >= threshold && level[e.to] == level[u] + 1) break;
                    ++i;
                }
                if (i < static_cast<int>(adj[u].size())) {
                    const int id = adj[u][i];
                    path[top] = id;
                    remaining[top + 1] = std::min(remaining[top], arcs[id].cap);
                    ++top;
                    u = arcs[id].to;
                    continue;
                }
                level[u] = -1;
            }
            if (!top) return limit - remaining[0];
            const int id = path[--top];
            // The incoming arc cannot be traversed below its child in this
            // level graph. Recover the original request and commit once.
            const Cap sent = std::min(remaining[top], arcs[id].cap) - remaining[top + 1];
            remaining[top] -= sent;
            arcs[id].cap -= sent;
            arcs[id ^ 1].cap += sent;
            u = arcs[id ^ 1].to;
        }
    }

    // Gomory-Hu reuses the buffers across all its independent max-flow calls.
    friend class GomoryHu;
    struct Workspace {
        std::vector<int> level, cursor, queue, path;
        std::vector<Cap> remaining;
    };

    // Push remaining flow with iterative Dinic. Start threshold at 1 for standard Dinic.
    Cap dinic(int s, int t, Cap limit, Cap threshold, Workspace* reuse = nullptr) {
        if (limit == 0) return 0;
        const int n = static_cast<int>(adj.size());
        Workspace local;
        auto& [level, cursor, queue, path, remaining] = reuse ? *reuse : local;
        level.resize(n);
        cursor.resize(n);
        queue.resize(n);
        path.clear();
        if (shared_) remaining.resize(n);
        else path.reserve(n);
        Cap total = 0;
        while (threshold > 0 && total < limit) {
            // Defer a partial final batch until it reaches the current scale.
            if (shared_ && limit - total < threshold) {
                threshold >>= 1;
                continue;
            }
            std::fill(level.begin(), level.end(), -1);
            level[s] = 0;
            queue[0] = s;
            int tail = 1;
            for (int head = 0; head < tail && level[t] == -1; ++head) {
                int u = queue[head];
                for (int id : adj[u]) {
                    const auto& e = arcs[id];
                    if (e.cap >= threshold && level[e.to] == -1) {
                        level[e.to] = level[u] + 1;
                        queue[tail++] = e.to;
                    }
                }
            }
            if (level[t] == -1) {
                threshold >>= 1;
                continue;
            }
            std::fill(cursor.begin(), cursor.end(), 0);
            if (shared_) {
                total += shared_block(s, t, limit - total, threshold, level, cursor, queue, remaining);
                continue;
            }
            int u = s;
            while (total < limit) {
                if (u == t) {
                    Cap push = limit - total;
                    for (int id : path) push = std::min(push, arcs[id].cap);
                    for (int id : path) {
                        arcs[id].cap -= push;
                        arcs[id ^ 1].cap += push;
                    }
                    total += push;
                    path.clear();
                    u = s;
                    continue;
                }
                int& i = cursor[u];
                while (i < static_cast<int>(adj[u].size())) {
                    const auto& e = arcs[adj[u][i]];
                    if (e.cap >= threshold && level[e.to] == level[u] + 1) break;
                    ++i;
                }
                if (i == static_cast<int>(adj[u].size())) {
                    level[u] = -1;
                    if (path.empty()) break;
                    u = arcs[path.back() ^ 1].to;
                    path.pop_back();
                } else {
                    path.push_back(adj[u][i]);
                    u = arcs[path.back()].to;
                }
            }
        }
        return total;
    }

public:
    struct Edge {
        int from, to;
        Cap cap, flow, lower;
    };

    // Allocate an empty directed network on [0,n) in O(n). Set shared=true
    // for long common path prefixes in Dinic, including scaling and lower bounds.
    // Both modes use O(n) iterative workspace and have the same worst-case time.
    explicit MaxFlow(int n, bool shared = false) : adj(n), shared_(shared) {}

    // Add u -> v with nonnegative capacity, returning its zero-based ID in amortized O(1).
    int add_edge(int u, int v, Cap cap) {
        if (cap < 0) throw std::invalid_argument("Negative capacity");
        return insert(u, v, 0, cap);
    }

    // Before the first flow call, add an edge with 0 <= lo <= flow <= hi. Return its ID.
    int add_edge_with_bound(int u, int v, Cap lo, Cap hi) {
        if (started || lo < 0 || hi < lo) throw std::invalid_argument("Invalid lower bound or state");
        bounded = bounded || lo > 0;
        return insert(u, v, lo, hi);
    }

    // Read the current flow including the lower bound of one original edge in O(1).
    Cap get_flow(int id) const { return lower[id] + arcs[2 * id + 1].cap; }

    // Read one original edge by its insertion ID in O(1).
    Edge get_edge(int id) const {
        Cap sent = get_flow(id);
        return {arcs[2 * id + 1].to, arcs[2 * id].to, sent + arcs[2 * id].cap, sent, lower[id]};
    }

    // Return all original edges in insertion order in O(E).
    std::vector<Edge> edges() const {
        std::vector<Edge> out;
        out.reserve(lower.size());
        for (int i = 0; i < static_cast<int>(lower.size()); ++i) out.push_back(get_edge(i));
        return out;
    }

    // Set capacity and flow in O(1), keeping the lower bound. The caller must
    // preserve flow conservation across edits before resuming the algorithm.
    // For bounded networks, complete one feasible flow call before making edits.
    void change_edge(int id, Cap cap, Cap sent) {
        if ((bounded && !started) || sent < lower[id] || sent > cap)
            throw std::invalid_argument("Invalid edge state");
        arcs[2 * id].cap = cap - sent;
        arcs[2 * id + 1].cap = sent - lower[id];
        max_capacity = std::max(max_capacity, cap - lower[id]);
        started = true;
    }

    // In O(E), restore flows to their lower bounds and retain all current capacities.
    // The next flow call checks feasibility again and may use new terminals.
    void reset_flow() {
        for (int i = 0; i < static_cast<int>(arcs.size()); i += 2) {
            arcs[i].cap += arcs[i ^ 1].cap;
            arcs[i ^ 1].cap = 0;
        }
        started = false;
    }

    // For s != t, send up to limit units in O(V^2 E). Infeasible bounds throw domain_error.
    Cap flow(int s, int t, Cap limit = unlimited) {
        Cap initial = prepare(s, t, limit);
        return initial + dinic(s, t, limit - initial, 1);
    }

    // Use capacity scaling between distinct terminals, O(VE log(C+1)) for maximum capacity C
    // after any initial lower-bound feasibility pass.
    Cap flow_scaling(int s, int t, Cap limit = unlimited) {
        Cap initial = prepare(s, t, limit);
        Cap threshold = 1;
        while (threshold <= max_capacity / 2) threshold <<= 1;
        return initial + dinic(s, t, limit - initial, threshold);
    }

    // Augment by shortest paths between distinct terminals, O(V E^2) on ordinary networks.
    Cap edmonds_karp(int s, int t, Cap limit = unlimited) {
        Cap total = prepare(s, t, limit);
        std::vector<int> prev(adj.size(), -1), queue(adj.size());
        while (total < limit) {
            prev[s] = -2;
            queue[0] = s;
            int tail = 1;
            for (int head = 0; head < tail && prev[t] == -1; ++head) {
                for (int id : adj[queue[head]]) {
                    const auto& e = arcs[id];
                    if (e.cap && prev[e.to] == -1) {
                        prev[e.to] = id;
                        queue[tail++] = e.to;
                    }
                }
            }
            if (prev[t] == -1) break;
            Cap push = limit - total;
            for (int u = t; u != s; u = arcs[prev[u] ^ 1].to)
                push = std::min(push, arcs[prev[u]].cap);
            for (int u = t; u != s; u = arcs[prev[u] ^ 1].to) {
                arcs[prev[u]].cap -= push;
                arcs[prev[u] ^ 1].cap += push;
            }
            total += push;
            // The BFS queue contains each reached vertex exactly once.
            if (static_cast<std::size_t>(tail) <= prev.size() / 8) {
                for (int j = 0; j < tail; ++j) prev[queue[j]] = -1;
            } else {
                std::fill(prev.begin(), prev.end(), -1);
            }
        }
        return total;
    }

    // Return residual reachability from s in O(V+E). Exhaust the flow first for a minimum cut.
    std::vector<bool> min_cut(int s) const {
        std::vector<bool> reachable(adj.size());
        std::vector<int> queue{s};
        reachable[s] = true;
        for (int i = 0; i < static_cast<int>(queue.size()); ++i) {
            for (int id : adj[queue[i]]) {
                const auto& e = arcs[id];
                if (e.cap && !reachable[e.to]) {
                    reachable[e.to] = true;
                    queue.push_back(e.to);
                }
            }
        }
        return reachable;
    }

    // After exhausting s-t flow, return (cut value, IDs of outgoing original edges) in O(V+E).
    // Incoming lower bounds are subtracted from the cut value.
    std::pair<Cap, std::vector<int>> cut_edges(int s) const {
        auto side = min_cut(s);
        std::vector<int> ids;
        __int128 value = 0;
        for (int id = 0; id < static_cast<int>(lower.size()); ++id) {
            Edge e = get_edge(id);
            if (side[e.from] && !side[e.to]) {
                ids.push_back(id);
                value += e.cap;
            }
            if (!side[e.from] && side[e.to]) value -= e.lower;
        }
        if (value > unlimited || value < std::numeric_limits<Cap>::lowest())
            throw std::overflow_error("Cut capacity overflow");
        return {static_cast<Cap>(value), std::move(ids)};
    }
};

// Undirected cut-equivalent tree with binary lifting for pairwise minimum cuts.
class GomoryHu {
    int n;
    MaxFlow graph;
    bool built = false;
    std::vector<int> depth;
    std::vector<std::vector<int>> up;
    std::vector<std::vector<long long>> minimum;

public:
    // Allocate an undirected graph on [0,n) with n >= 1 vertices.
    // Set shared=true to aggregate shared prefixes in every Dinic run.
    explicit GomoryHu(int n, bool shared = false) : n(n), graph(n, shared) {
        if (n <= 0) throw std::invalid_argument("A cut tree needs at least one vertex");
    }

    // Add each nonnegative undirected capacity once. Parallel edges are allowed.
    // Self-loops are ignored. Rebuild the cut tree after adding more edges.
    void add_edge(int u, int v, long long cap) {
        if (cap < 0) throw std::invalid_argument("Negative capacity");
        if (u == v || !cap) return;
        graph.add_edge(u, v, cap);
        graph.add_edge(v, u, cap);
        built = false;
    }

    // Run n-1 max flows plus O(n*(n+m)) work using O(m + n log n) storage.
    // Each pairwise minimum cut must fit a signed long long.
    void build() {
        if (built) return;
        std::vector<int> parent(n);
        std::vector<long long> weight(n, std::numeric_limits<long long>::max());
        MaxFlow::Workspace work;
        std::vector<bool> side(n);
        for (int s = 1; s < n; ++s) {
            int t = parent[s];
            graph.reset_flow();
            // This private graph never has lower bounds. Unless the numeric
            // limit was reached, the last failed BFS is exactly the source side.
            long long cut = graph.dinic(s, t, MaxFlow::unlimited, 1, &work);
            if (cut == MaxFlow::unlimited) {
                side = graph.min_cut(s);
                if (side[t]) throw std::overflow_error("Cut capacity overflow");
            } else {
                for (int v = 0; v < n; ++v) side[v] = work.level[v] >= 0;
            }
            // Include already processed children to preserve the actual cut partitions.
            for (int v = 1; v < n; ++v) {
                if (v != s && parent[v] == t && side[v]) parent[v] = s;
            }
            if (t && side[parent[t]]) {
                parent[s] = parent[t];
                parent[t] = s;
                weight[s] = weight[t];
                weight[t] = cut;
            } else {
                weight[s] = cut;
            }
        }

        std::vector<std::vector<int>> children(n);
        for (int u = 1; u < n; ++u) children[parent[u]].push_back(u);
        depth.assign(n, 0);
        std::vector<int> order{0};
        for (int i = 0; i < static_cast<int>(order.size()); ++i) {
            int u = order[i];
            for (int v : children[u]) {
                depth[v] = depth[u] + 1;
                order.push_back(v);
            }
        }
        up.clear();
        minimum.clear();
        up.push_back(std::move(parent));
        minimum.push_back(std::move(weight));
        int height = depth[order.back()];
        for (int k = 1; (1LL << k) <= height; ++k) {
            up.emplace_back(n);
            minimum.emplace_back(n);
            for (int u = 0; u < n; ++u) {
                int mid = up[k - 1][u];
                up[k][u] = up[k - 1][mid];
                minimum[k][u] = std::min(minimum[k - 1][u], minimum[k - 1][mid]);
            }
        }
        built = true;
    }

    // After build(), list (u, parent, cut value) edges rooted at 0 in O(n).
    std::vector<std::tuple<int, int, long long>> edges() const {
        if (!built) throw std::logic_error("Build the cut tree first");
        std::vector<std::tuple<int, int, long long>> tree;
        tree.reserve(n - 1);
        for (int u = 1; u < n; ++u) tree.emplace_back(u, up[0][u], minimum[0][u]);
        return tree;
    }

    // After build(), return the minimum cut between distinct vertices in O(log n).
    // Disconnected pairs have cut value zero.
    long long query(int u, int v) const {
        if (!built) throw std::logic_error("Build the cut tree first");
        if (u == v) throw std::invalid_argument("Cut terminals must differ");
        if (depth[u] < depth[v]) std::swap(u, v);
        long long result = std::numeric_limits<long long>::max();
        int delta = depth[u] - depth[v];
        for (int k = 0; delta; ++k, delta >>= 1) {
            if (delta & 1) {
                result = std::min(result, minimum[k][u]);
                u = up[k][u];
            }
        }
        if (u == v) return result;
        for (int k = static_cast<int>(up.size()) - 1; k >= 0; --k) {
            if (up[k][u] == up[k][v]) continue;
            result = std::min({result, minimum[k][u], minimum[k][v]});
            u = up[k][u];
            v = up[k][v];
        }
        return std::min({result, minimum[0][u], minimum[0][v]});
    }
};

// Pass a square matrix of nonnegative capacities. Return maximum flow between distinct s and t.
inline long long edmonds_karp(const std::vector<std::vector<long long>>& capacity, int s, int t) {
    const int n = static_cast<int>(capacity.size());
    MaxFlow graph(n);
    for (int u = 0; u < n; ++u) {
        for (int v = 0; v < n; ++v) {
            if (capacity[u][v]) graph.add_edge(u, v, capacity[u][v]);
        }
    }
    return graph.edmonds_karp(s, t);
}

}  // namespace cp

#endif  // CP_GRAPH_MAX_FLOW_HPP
