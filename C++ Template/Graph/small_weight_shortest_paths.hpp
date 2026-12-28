#ifndef CP_GRAPH_SMALL_WEIGHT_SHORTEST_PATHS_HPP
#define CP_GRAPH_SMALL_WEIGHT_SHORTEST_PATHS_HPP
#include <cstddef>
#include <cstdint>
#include <deque>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

using SmallWeightResult = std::pair<std::vector<long long>,std::vector<int>>;

// Pass adj[u] of (v,0/1) arcs and zero-based sources. Return (distance,parent)
// with -1 for unreachable vertices and each source its own parent. O(n+m).
template<class Adjacency>
SmallWeightResult zero_one_bfs(const Adjacency& adj, const std::vector<int>& sources) {
    const int n = static_cast<int>(adj.size());
    std::vector<long long> dist(n,-1);
    std::vector<int> parent(n,-1);
    std::vector<char> settled(n);
    std::deque<int> queue;
    for (int s : sources) {
        if (s < 0 || s >= n) throw std::out_of_range("Invalid source");
        if (parent[s] >= 0) continue;
        parent[s] = s;
        dist[s] = 0;
        queue.push_back(s);
    }
    while (!queue.empty()) {
        int u = queue.front();
        queue.pop_front();
        if (settled[u]) continue;
        settled[u] = true;
        for (auto [v,w] : adj[u]) {
            if (w != 0 && w != 1) throw std::invalid_argument("Expected binary weights");
            const auto next = dist[u]+static_cast<long long>(w);
            if (dist[v] < 0 || next < dist[v]) {
                dist[v] = next;
                parent[v] = u;
                if (w) queue.push_back(v);
                else queue.push_front(v);
            }
        }
    }
    return {std::move(dist),std::move(parent)};
}

// Single-source overload of 0-1 BFS, with the same return convention.
template<class Adjacency>
SmallWeightResult zero_one_bfs(const Adjacency& adj, int source) {
    return zero_one_bfs(adj,std::vector<int>{source});
}

// Pass adj[u] of (v,w) arcs with signed integer weights in [0,C], C=max_weight.
// Return (distance,parent) with -1 for unreachable vertices. Each source is
// its own parent. O(n*(C+1)+m) time and O(n+m+C) working storage.
template<class Adjacency>
SmallWeightResult dial(const Adjacency& adj, const std::vector<int>& sources, int max_weight) {
    if (max_weight < 0) throw std::invalid_argument("Negative weight bound");
    const int n = static_cast<int>(adj.size());
    std::vector<long long> dist(n,-1);
    std::vector<int> parent(n,-1);
    const long long width = 1LL + max_weight;
    std::vector<std::vector<int>> buckets(static_cast<std::size_t>(width));
    for (int s : sources) {
        if (s < 0 || s >= n) throw std::out_of_range("Invalid source");
        if (parent[s] >= 0) continue;
        parent[s] = s;
        dist[s] = 0;
        buckets[0].push_back(s);
    }
    if (width <= 64) {
        // Bit w represents distance d+w. New zero-weight entries belong to
        // the current bucket, which must be drained before advancing d.
        std::uint64_t active = !buckets[0].empty();
        long long d = 0, slot = 0;
        while (active) {
            const int gap = __builtin_ctzll(active);
            active >>= gap;
            d += gap;
            slot += gap;
            if (slot >= width) slot -= width;
            auto& row = buckets[slot];
            while (!row.empty()) {
                int u = row.back();
                row.pop_back();
                if (dist[u] != d) continue;
                for (auto [v,w] : adj[u]) {
                    if (w < 0 || w > max_weight) throw std::invalid_argument("Invalid weight");
                    const long long next = d+w;
                    if (dist[v] < 0 || next < dist[v]) {
                        dist[v] = next;
                        parent[v] = u;
                        const long long j = slot+w;
                        buckets[j >= width ? j-width : j].push_back(v);
                        active |= std::uint64_t(1) << w;
                    }
                }
            }
            active ^= 1;
        }
        return {std::move(dist),std::move(parent)};
    }
    std::size_t count = buckets[0].size();
    long long d = 0;
    while (count) {
        auto& row = buckets[d%width];
        if (row.empty()) { ++d; continue; }
        int u = row.back();
        row.pop_back();
        --count;
        if (dist[u] != d) continue;
        for (auto [v,w] : adj[u]) {
            if (w < 0 || w > max_weight) throw std::invalid_argument("Invalid weight");
            const auto next = d+w;
            if (dist[v] < 0 || next < dist[v]) {
                dist[v] = next;
                parent[v] = u;
                buckets[next%width].push_back(v);
                ++count;
            }
        }
    }
    return {std::move(dist),std::move(parent)};
}

// Single-source overload of Dial's algorithm, with the same return convention.
template<class Adjacency>
SmallWeightResult dial(const Adjacency& adj, int source, int max_weight) {
    return dial(adj,std::vector<int>{source},max_weight);
}

}  // namespace cp

#endif  // CP_GRAPH_SMALL_WEIGHT_SHORTEST_PATHS_HPP
