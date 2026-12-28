#ifndef CP_GRAPH_BIPARTITE_MATCHING_HPP
#define CP_GRAPH_BIPARTITE_MATCHING_HPP

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// Iterative Hopcroft-Karp for unweighted bipartite graphs.
class BipartiteMatching {
    std::vector<std::vector<int>> adj;
    std::vector<int> left, right, dist, cursor, path;
    int shortest = 0, cardinality = 0;
    bool dirty = false;

    // Layer alternating paths from all free left vertices. Return whether a free right is reachable.
    bool layer() {
        std::fill(dist.begin(), dist.end(), -1);
        path.clear();
        for (int u = 0; u < static_cast<int>(left.size()); ++u) {
            if (left[u] == -1) {
                dist[u] = 0;
                path.push_back(u);
            }
        }
        shortest = -1;
        for (int i = 0; i < static_cast<int>(path.size()); ++i) {
            int u = path[i];
            if (shortest != -1 && dist[u] >= shortest) break;
            for (int v : adj[u]) {
                int other = right[v];
                if (other == -1) shortest = dist[u] + 1;
                else if (dist[other] == -1) {
                    dist[other] = dist[u] + 1;
                    path.push_back(other);
                }
            }
        }
        return shortest != -1;
    }

    // Start at a free left vertex and flip one shortest alternating path if possible.
    bool augment(int start) {
        path.clear();
        path.push_back(start);
        while (!path.empty()) {
            int u = path.back();
            bool advanced = false;
            while (cursor[u] < static_cast<int>(adj[u].size())) {
                int v = adj[u][cursor[u]++];
                int other = right[v];
                if (other == -1) {
                    if (dist[u] + 1 != shortest) continue;
                    while (!path.empty()) {
                        int node = path.back();
                        path.pop_back();
                        right[v] = node;
                        std::swap(v, left[node]);
                    }
                    return true;
                }
                if (dist[other] == dist[u] + 1 && dist[other] < shortest) {
                    path.push_back(other);
                    advanced = true;
                    break;
                }
            }
            if (!advanced) {
                dist[u] = -1;
                path.pop_back();
            }
        }
        return false;
    }

public:
    // Allocate left [0,m) and right [0,n) vertex sets in O(m+n).
    BipartiteMatching(int m, int n) : adj(m), left(m, -1), right(n, -1), dist(m), cursor(m) {
        path.reserve(m);
    }

    // Add an edge from left u to right v in amortized O(1).
    void add_edge(int u, int v) {
        adj[u].push_back(v);
        dirty = true;
    }

    // Return maximum cardinality in O((V+E) sqrt(V)) from scratch or O(1) if unchanged.
    int max_matching() {
        if (!dirty) return cardinality;
        while (layer()) {
            std::fill(cursor.begin(), cursor.end(), 0);
            for (int u = 0; u < static_cast<int>(left.size()); ++u) {
                if (left[u] == -1 && augment(u)) ++cardinality;
            }
        }
        dirty = false;
        return cardinality;
    }

    // Solve if needed and list (left, right) matched pairs in O(m) extra time.
    std::vector<std::pair<int, int>> matching() {
        max_matching();
        std::vector<std::pair<int, int>> edges;
        edges.reserve(cardinality);
        for (int u = 0; u < static_cast<int>(left.size()); ++u) {
            if (left[u] != -1) edges.emplace_back(u, left[u]);
        }
        return edges;
    }

    // Solve if needed and return a minimum vertex cover as (left IDs, right IDs).
    // The final layer search records all alternating-reachable left vertices.
    std::pair<std::vector<int>, std::vector<int>> min_vertex_cover() {
        max_matching();
        std::vector<int> l, r;
        for (int u = 0; u < static_cast<int>(left.size()); ++u) {
            if (dist[u] == -1) l.push_back(u);
            else if (left[u] != -1) r.push_back(left[u]);
        }
        return {std::move(l), std::move(r)};
    }
};

// Assign min(rows, cols) pairs in a complete rectangular integer matrix.
// Return (optimal sum, zero-based column per row), using -1 for unmatched rows.
// Set maximize=true for maximum weight. O(min(rows, cols)^2 * max(rows, cols))
// time and O(rows + cols) extra space. The total must fit a signed long long.
template<class T = long long>
std::pair<long long, std::vector<int>> hungarian(
    const std::vector<std::vector<T>>& cost, bool maximize = false) {
    static_assert(std::is_integral_v<T> && sizeof(T) <= 8, "Use integer weights up to 64 bits");
    using Wide = __int128;
    constexpr Wide inf = Wide(1) << 120;
    const int rows = static_cast<int>(cost.size());
    const int cols = rows ? static_cast<int>(cost[0].size()) : 0;
    for (const auto& row : cost) {
        if (static_cast<int>(row.size()) != cols) throw std::invalid_argument("Expected a rectangle");
    }
    std::vector<int> assignment(rows, -1);
    if (!rows || !cols) return {0, std::move(assignment)};

    // Match every vertex on the smaller side without materializing a transpose.
    const bool transpose = rows > cols;
    const int n = std::min(rows, cols), m = std::max(rows, cols);
    const int sign = maximize ? -1 : 1;
    std::vector<Wide> u(n + 1), v(m + 1), slack(m + 1);
    std::vector<int> match(m + 1), prev(m + 1), settled;
    settled.reserve(n);
    std::vector<char> used(m + 1);
    for (int i = 1; i <= n; ++i) {
        match[0] = i;
        int j = 0;
        std::fill(used.begin(), used.end(), false);
        settled.clear();
        while (match[j]) {
            used[j] = true;
            settled.push_back(j);
            int a = match[j], next = 0;
            const Wide shift = slack[j] - u[a];
            Wide delta = inf;
            for (int b = 1; b <= m; ++b) {
                if (used[b]) continue;
                Wide weight = transpose ? cost[b - 1][a - 1] : cost[a - 1][b - 1];
                Wide reduced = sign * weight + shift - v[b];
                // The first visit starts at column zero and writes every slack.
                if (!j || reduced < slack[b]) {
                    slack[b] = reduced;
                    prev[b] = j;
                }
                if (slack[b] < delta) {
                    delta = slack[b];
                    next = b;
                }
            }
            j = next;
        }
        // Slacks are absolute labels. Only update the settled columns once,
        // by the price difference after each one joined the alternating tree.
        for (int b : settled) {
            const Wide delta = slack[j] - slack[b];
            if (!delta) continue;
            u[match[b]] += delta;
            v[b] -= delta;
        }
        while (j) {
            match[j] = match[prev[j]];
            j = prev[j];
        }
    }
    for (int j = 1; j <= m; ++j) {
        if (!match[j]) continue;
        if (transpose) assignment[j - 1] = match[j] - 1;
        else assignment[match[j] - 1] = j - 1;
    }
    Wide total = -sign * v[0];
    if (total < std::numeric_limits<long long>::lowest() || total > std::numeric_limits<long long>::max())
        throw std::overflow_error("Assignment sum overflow");
    return {static_cast<long long>(total), std::move(assignment)};
}

}  // namespace cp

#endif  // CP_GRAPH_BIPARTITE_MATCHING_HPP
