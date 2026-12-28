#ifndef CP_OFFLINE_DYNAMIC_CONNECTIVITY_HPP
#define CP_OFFLINE_DYNAMIC_CONNECTIVITY_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Record operations on an undirected multigraph, then request answers in order.
class DynamicConnectivity {
    using Edge = std::pair<int,int>;
    struct Interval { int l, r; Edge edge; };
    int n;
    std::map<Edge,std::pair<int,int>> active;
    std::vector<Interval> closed;
    std::vector<Edge> queries;

    // Normalize endpoints of a valid edge.
    Edge key(int u, int v) const {
        assert(0 <= u && u < n && 0 <= v && v < n);
        if (v < u) std::swap(u,v);
        return {u,v};
    }

    // Number of queries already recorded, also the current time boundary.
    int time() const { return static_cast<int>(queries.size()); }

public:
    // Start with isolated vertices [0,vertices). Event counts must fit int.
    explicit DynamicConnectivity(int vertices) : n(vertices) { assert(n >= 0); }

    // Insert one copy in logarithmic time. Parallel copies share one lifetime.
    void add(int u, int v) {
        auto& state = active[key(u,v)];
        if (!state.second++) state.first = time();
    }

    // Delete one active copy. Only the final deletion closes the interval.
    void remove(int u, int v) {
        auto it = active.find(key(u,v));
        if (it == active.end()) throw std::invalid_argument("Inactive edge");
        if (--it->second.second) return;
        if (it->second.first < time() && u != v)
            closed.push_back({it->second.first,time(),it->first});
        active.erase(it);
    }

    // Record connectivity (0 or 1), returning its answer index.
    int same(int u, int v) { queries.push_back(key(u,v)); return time()-1; }

    // Record component size, returning its answer index.
    int size(int u) {
        assert(0 <= u && u < n);
        queries.emplace_back(u,-1);
        return time()-1;
    }

    // Record component count, returning its answer index.
    int count() { queries.emplace_back(-1,-1); return time()-1; }

    // Solve without changing the log. For m intervals and q queries, use
    // O(n+(m log(q+2)+q) log(n+2)) time and O(n+q+m log(q+2)) storage.
    // Insertion-only histories use O(n + (m+q) alpha(n)) time and O(n+m+q) space.
    std::vector<int> solve() const {
        const int q = time();
        if (!q) return {};
        if (closed.empty()) return incremental();
        std::size_t base = 1;
        while (base < queries.size()) base *= 2;
        std::vector<std::vector<Edge>> tree(2*base);
        // Place an edge on the canonical nodes of its lifetime [l,r).
        auto put = [&](std::size_t l, std::size_t r, Edge e) {
            for (l += base, r += base; l < r; l /= 2, r /= 2) {
                if (l & 1) tree[l++].push_back(e);
                if (r & 1) tree[--r].push_back(e);
            }
        };
        for (const auto& it : closed) put(it.l,it.r,it.edge);
        // No answers exist beyond q. Extending open intervals through padded
        // leaves reduces the number of canonical segments for each live edge.
        for (const auto& it : active)
            if (it.second.first < q) put(it.second.first,base,it.first);
        std::vector<int> parent(n,-1), answer(q);
        std::vector<Edge> history;
        // Find without path compression to keep each union reversible in O(1).
        auto root = [&](int u) {
            while (parent[u] >= 0) u = parent[u];
            return u;
        };
        // Logarithmic-depth traversal. Restore the subtree's entry snapshot on exit.
        auto visit = [&](auto&& self, std::size_t p) -> void {
            const auto snapshot = history.size();
            for (auto [x,y] : tree[p]) {
                int u = root(x), v = root(y);
                if (u == v) continue;
                if (parent[u] > parent[v]) std::swap(u,v);
                history.emplace_back(v,parent[v]);
                parent[u] += parent[v];
                parent[v] = u;
            }
            if (p < base) {
                self(self,2*p);
                self(self,2*p+1);
            } else if (p-base < queries.size()) {
                auto [u,v] = queries[p-base];
                if (u < 0) answer[p-base] = n-static_cast<int>(history.size());
                else if (v < 0) answer[p-base] = -parent[root(u)];
                else answer[p-base] = root(u) == root(v);
            }
            while (history.size() > snapshot) {
                auto [child,old] = history.back();
                history.pop_back();
                parent[parent[child]] -= old;
                parent[child] = old;
            }
        };
        visit(visit,1);
        return answer;
    }

private:
    // Bucket surviving insertions by time. When no observed edge was deleted,
    // path compression is safe and each edge is processed only once.
    std::vector<int> incremental() const {
        const int q = time();
        std::vector<int> parent(n,-1), result(q);
        std::vector<std::vector<Edge>> added(q);
        for (const auto& [edge, state] : active)
            if (state.first < q) added[state.first].push_back(edge);
        int components = n;
        // Find with path halving on the insertion-only timeline.
        auto root = [&](int u) {
            while (parent[u] >= 0) {
                int p = parent[u];
                if (parent[p] >= 0) parent[u] = parent[p];
                u = p;
            }
            return u;
        };
        for (int i = 0; i < q; ++i) {
            for (auto [a,b] : added[i]) {
                int x = root(a), y = root(b);
                if (x == y) continue;
                if (parent[x] > parent[y]) std::swap(x,y);
                parent[x] += parent[y];
                parent[y] = x;
                --components;
            }
            auto [u,v] = queries[i];
            if (u < 0) result[i] = components;
            else if (v < 0) result[i] = -parent[root(u)];
            else result[i] = root(u) == root(v);
        }
        return result;
    }
};
}  // namespace cp

#endif  // CP_OFFLINE_DYNAMIC_CONNECTIVITY_HPP
