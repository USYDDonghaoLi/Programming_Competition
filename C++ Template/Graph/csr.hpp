#ifndef CP_GRAPH_CSR_HPP
#define CP_GRAPH_CSR_HPP

#include <cstddef>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace cp {

// Compressed sparse row adjacency on [0,n). Treat the flat arrays as read-only after construction.
class CSR {
    // Count degrees, prefix-sum them and fill each row in input order in O(n+m).
    template<bool Weighted, class Edge>
    void build(int n, const std::vector<Edge>& edges, bool undirected) {
        if (n < 0 || edges.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) /
                                           (undirected ? 2 : 1))
            throw std::length_error("Invalid graph size");
        offset.assign(static_cast<std::size_t>(n) + 1, 0);
        for (const auto& edge : edges) {
            int u = std::get<0>(edge), v = std::get<1>(edge);
            if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("Invalid vertex");
            ++offset[u + 1];
            if (undirected) ++offset[v + 1];
        }
        for (int i = 0; i < n; ++i) offset[i + 1] += offset[i];
        to.resize(offset[n]);
        if constexpr (Weighted) weights.resize(offset[n]);
        // Backfill from row ends to preserve insertion order without a cursor copy.
        for (auto it = edges.rbegin(); it != edges.rend(); ++it) {
            const auto& edge = *it;
            int u = std::get<0>(edge), v = std::get<1>(edge);
            int i = --offset[u+1];
            to[i] = v;
            if constexpr (Weighted) weights[i] = std::get<2>(edge);
            if (undirected) {
                i = --offset[v+1];
                to[i] = u;
                if constexpr (Weighted) weights[i] = std::get<2>(edge);
            }
        }
        for (int i = 0; i < n; ++i) offset[i] = offset[i + 1];
        offset[n] = static_cast<int>(to.size());
    }

    // Reserve an empty object for the weighted factory before its single build pass.
    CSR() = default;

public:
    std::vector<int> offset, to;
    std::vector<long long> weights;

    struct Row {
        using Iterator = std::vector<int>::const_iterator;
        Iterator first, last;

        // Return the first neighbor iterator for a range-based loop.
        Iterator begin() const { return first; }

        // Return the one-past-last neighbor iterator.
        Iterator end() const { return last; }

        // Return the outdegree in O(1).
        int size() const { return static_cast<int>(last - first); }

        // Return the zero-based i-th neighbor for a valid row index in O(1).
        int operator[](int i) const { return first[i]; }
    };

    // Build from directed pairs in O(n+m). Set undirected=true for both directions.
    CSR(int n, const std::vector<std::pair<int, int>>& edges, bool undirected = false) {
        build<false>(n, edges, undirected);
    }

    // Build from (u, v, weight) triples in O(n+m), retaining a parallel weight array.
    static CSR weighted(int n, const std::vector<std::tuple<int, int, long long>>& edges,
                        bool undirected = false) {
        CSR graph;
        graph.build<true>(n, edges, undirected);
        return graph;
    }

    // Return the number of vertices in O(1).
    int size() const { return static_cast<int>(offset.size() - 1); }

    // Return a zero-copy view of vertex u's neighbors, valid while the graph exists.
    Row operator[](int u) const { return {to.begin() + offset[u], to.begin() + offset[u + 1]}; }

    // Return [l,r) bounds into to and, for weighted graphs, weights in O(1).
    std::pair<int, int> edge_range(int u) const { return {offset[u], offset[u + 1]}; }
};

}  // namespace cp

#endif  // CP_GRAPH_CSR_HPP
