#ifndef CP_GRAPH_MIN_COST_FLOW_HPP
#define CP_GRAPH_MIN_COST_FLOW_HPP

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Successive shortest augmenting paths for signed integer unit costs.
// The network must contain no improving cost cycle. Capacities, total flow and
// total cost at every returned breakpoint must fit signed 64 bits.
// Paths tied on cost may yield different optimal flows on individual edges.
class MinCostFlow {
    using Wide = __int128;
    using Point = std::pair<long long, long long>;
    static constexpr long long unlimited = std::numeric_limits<long long>::max();
    static constexpr Wide inf = Wide(1) << 120;
    struct Arc {
        int to;
        long long cap;
    };
    std::vector<std::vector<int>> adj;
    std::vector<Arc> arcs;
    std::vector<long long> costs;
    std::vector<Wide> potential;
    int sign;
    bool dag;
    bool ready = true;

    // Read a residual unit cost for the selected objective, including reverse arcs.
    Wide cost(int id) const {
        Wide value = static_cast<Wide>(costs[id / 2]) * sign;
        return (id & 1) ? -value : value;
    }

    // Start with all potentials zero. Relax positive-capacity arcs in O(V+E)
    // using Kahn's algorithm. A cycle requires fresh general initialization.
    bool initialize_dag() {
        const int n = static_cast<int>(adj.size());
        std::vector<int> indegree(n), order;
        for (const auto& e : arcs) if (e.cap) ++indegree[e.to];
        order.reserve(n);
        for (int u = 0; u < n; ++u) if (!indegree[u]) order.push_back(u);
        for (std::size_t i = 0; i < order.size(); ++i) {
            const int u = order[i];
            for (int id : adj[u]) {
                const auto& e = arcs[id];
                if (!e.cap) continue;
                potential[e.to] = std::min(potential[e.to], potential[u] + cost(id));
                if (!--indegree[e.to]) order.push_back(e.to);
            }
        }
        return order.size() == adj.size();
    }

    // Initialize feasible potentials by queue-based Bellman-Ford from a virtual source.
    // Reject improving cycles anywhere in the residual graph. Worst case O(VE + V).
    void initialize() {
        const int n = static_cast<int>(adj.size());
        std::fill(potential.begin(), potential.end(), 0);
        if (dag) {
            if (initialize_dag()) {
                ready = true;
                return;
            }
            std::fill(potential.begin(), potential.end(), 0);
        }
        std::vector<int> length(n);
        std::vector<char> queued(n, true);
        std::queue<int> queue;
        for (int u = 0; u < n; ++u) queue.push(u);
        while (!queue.empty()) {
            int u = queue.front();
            queue.pop();
            queued[u] = false;
            for (int id : adj[u]) {
                const auto& e = arcs[id];
                if (!e.cap) continue;
                Wide next = potential[u] + cost(id);
                if (next >= potential[e.to]) continue;
                potential[e.to] = next;
                length[e.to] = length[u] + 1;
                if (length[e.to] >= n) throw std::domain_error("Improving cost cycle");
                if (!queued[e.to]) {
                    queue.push(e.to);
                    queued[e.to] = true;
                }
            }
        }
        ready = true;
    }

    // Send additional s-t flow and optionally collect equal-price segments in curve.
    // Use reduced costs and stop Dijkstra as soon as t is settled.
    Point augment(int s, int t, long long limit, std::vector<Point>* curve) {
        if (s == t || limit < 0) throw std::invalid_argument("Invalid terminals or flow limit");
        if (!ready) initialize();
        const int n = static_cast<int>(adj.size());
        std::vector<Wide> dist(n, inf);
        std::vector<int> prev(n), settled, same, touched;
        settled.reserve(n);
        same.reserve(n);
        long long sent = 0, total = 0;
        Wide last = inf;
        using Entry = std::pair<Wide, int>;
        std::vector<Entry> heap;
        while (sent < limit) {
            // Early termination can leave discovered vertices outside settled.
            for (int v : touched) dist[v] = inf;
            touched.clear();
            touched.push_back(s);
            settled.clear();
            same.clear();
            heap.clear();
            dist[s] = 0;
            same.push_back(s);
            // Zero reduced costs stay at the current minimum distance. Drain
            // those vertices first, even if another heap entry has the same key.
            while (!same.empty() || !heap.empty()) {
                int u;
                if (!same.empty()) {
                    u = same.back();
                    same.pop_back();
                } else {
                    std::pop_heap(heap.begin(), heap.end(), std::greater<Entry>{});
                    const auto [key, vertex] = heap.back();
                    heap.pop_back();
                    if (dist[vertex] != key) continue;
                    u = vertex;
                }
                settled.push_back(u);
                if (u == t) break;
                const Wide d = dist[u];
                for (int id : adj[u]) {
                    const auto& e = arcs[id];
                    if (!e.cap) continue;
                    Wide next = d + cost(id) + potential[u] - potential[e.to];
                    if (next < dist[e.to]) {
                        if (dist[e.to] == inf) touched.push_back(e.to);
                        dist[e.to] = next;
                        prev[e.to] = id;
                        if (next == d) same.push_back(e.to);
                        else {
                            heap.emplace_back(next, e.to);
                            std::push_heap(heap.begin(), heap.end(), std::greater<Entry>{});
                        }
                    }
                }
            }
            if (dist[t] == inf) break;
            for (int u : settled) potential[u] += dist[u] - dist[t];
            long long push = limit - sent;
            for (int u = t; u != s; u = arcs[prev[u] ^ 1].to)
                push = std::min(push, arcs[prev[u]].cap);

            Wide price = (potential[t] - potential[s]) * sign;
            constexpr Wide low = std::numeric_limits<long long>::lowest();
            constexpr Wide high = std::numeric_limits<long long>::max();
            if (price < (low - total) / push || price > (high - total) / push)
                throw std::overflow_error("Total flow cost overflow");
            total = static_cast<long long>(total + price * push);
            sent += push;
            for (int u = t; u != s; u = arcs[prev[u] ^ 1].to) {
                arcs[prev[u]].cap -= push;
                arcs[prev[u] ^ 1].cap += push;
            }
            if (curve) {
                if (last == price) curve->pop_back();
                curve->emplace_back(sent, total);
                last = price;
            }
        }
        return {sent, total};
    }

public:
    struct Edge {
        int from, to;
        long long cap, flow, cost;
    };

    // Allocate vertices [0,n). Set maximize=true to maximize cost at each flow value.
    // Set dag=true for linear initialization when the residual graph is acyclic.
    explicit MinCostFlow(int n, bool maximize = false, bool dag = false)
        : adj(n), potential(n), sign(maximize ? -1 : 1), dag(dag) {}

    // Insert u -> v with nonnegative capacity and signed unit cost. Return its ID in amortized O(1).
    int add_edge(int u, int v, long long cap, long long unit_cost) {
        if (cap < 0) throw std::invalid_argument("Negative capacity");
        int id = static_cast<int>(arcs.size());
        adj[u].push_back(id);
        adj[v].push_back(id + 1);
        arcs.push_back({v, cap});
        arcs.push_back({u, 0});
        costs.push_back(unit_cost);
        if (cap && potential[u] + cost(id) < potential[v]) ready = false;
        return id / 2;
    }

    // Return one original arc's endpoints, capacity, current flow and cost by ID in O(1).
    Edge get_edge(int id) const {
        const auto& e = arcs[2 * id];
        const auto& reverse = arcs[2 * id + 1];
        return {reverse.to, e.to, e.cap + reverse.cap, reverse.cap, costs[id]};
    }

    // Read all original edges in insertion order in O(E).
    std::vector<Edge> edges() const {
        std::vector<Edge> out;
        out.reserve(costs.size());
        for (int i = 0; i < static_cast<int>(costs.size()); ++i) out.push_back(get_edge(i));
        return out;
    }

    // Restore zero flow and reset potentials in O(V+E), preserving all original costs.
    void reset_flow() {
        std::fill(potential.begin(), potential.end(), 0);
        ready = true;
        for (int i = 0; i < static_cast<int>(arcs.size()); i += 2) {
            arcs[i].cap += arcs[i ^ 1].cap;
            arcs[i ^ 1].cap = 0;
            if (arcs[i].cap && cost(i) < 0) ready = false;
        }
    }

    // For distinct terminals, return (additional flow, additional optimal cost) and update residuals.
    // Each augmentation takes O(V + E log(E+1)). New negative reduced costs require initialization.
    Point flow(int s, int t, long long limit = unlimited) {
        return augment(s, t, limit, nullptr);
    }

    // Augment as in flow() and return (flow, cost) breakpoints for this call starting at (0,0).
    std::vector<Point> slope(int s, int t, long long limit = unlimited) {
        std::vector<Point> curve{{0, 0}};
        augment(s, t, limit, &curve);
        return curve;
    }
};

}  // namespace cp

#endif  // CP_GRAPH_MIN_COST_FLOW_HPP
