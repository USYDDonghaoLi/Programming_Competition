#ifndef CP_GRAPH_KRUSKAL_HPP
#define CP_GRAPH_KRUSKAL_HPP

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace cp {

struct KruskalEdge {
    int u, v;
    long long weight;

    // Compare edge weights for ascending Kruskal processing in O(1).
    bool operator<(const KruskalEdge& other) const { return weight < other.weight; }
};

struct SpanningTree {
    long long weight;
    std::vector<KruskalEdge> edges;
};

// Supply an undirected edge list on [0,n). Return a minimum spanning tree or nullopt
// if disconnected, in O(n + m log(m+1)). The total weight must fit a long long.
inline std::optional<SpanningTree> kruskal(int n, std::vector<KruskalEdge> edges) {
    struct Forest {
        std::vector<int> parent;

        // Find a representative with path halving. Negative entries encode root sizes.
        int root(int u) {
            while (parent[u] >= 0) {
                if (parent[parent[u]] >= 0) parent[u] = parent[parent[u]];
                u = parent[u];
            }
            return u;
        }

        // Unite two vertices by size, returning true exactly for a successful merge.
        bool merge(int u, int v) {
            u = root(u);
            v = root(v);
            if (u == v) return false;
            if (parent[u] > parent[v]) std::swap(u, v);
            parent[u] += parent[v];
            parent[v] = u;
            return true;
        }
    } forest{std::vector<int>(n, -1)};

    SpanningTree result{0, {}};
    if (n <= 1) return result;
    if (static_cast<int>(edges.size()) < n - 1) return std::nullopt;
    std::sort(edges.begin(), edges.end());
    result.edges.reserve(n - 1);
    __int128 weight = 0;
    for (const auto& e : edges) {
        if (!forest.merge(e.u, e.v)) continue;
        result.edges.push_back(e);
        weight += e.weight;
        if (static_cast<int>(result.edges.size()) == n - 1) {
            if (weight < std::numeric_limits<long long>::lowest() ||
                weight > std::numeric_limits<long long>::max()) {
                throw std::overflow_error("MST weight overflow");
            }
            result.weight = static_cast<long long>(weight);
            return result;
        }
    }
    return std::nullopt;
}

}  // namespace cp

#endif  // CP_GRAPH_KRUSKAL_HPP
