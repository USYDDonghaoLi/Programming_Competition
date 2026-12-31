#ifndef CP_GRAPH_EDGE_POOL_HPP
#define CP_GRAPH_EDGE_POOL_HPP
#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace cp {
// Forward star for online insertion. Outgoing arcs appear newest first.
// Vertex IDs and weights may be narrowed independently. Link IDs remain int.
template<class Weight = long long, class Vertex = int>
class EdgePool {
    static_assert(std::is_integral_v<Weight> && !std::is_same_v<Weight,bool> &&
                  sizeof(Weight) <= 8 && std::is_signed_v<Weight>);
    static_assert(std::is_integral_v<Vertex> && !std::is_same_v<Vertex,bool>);
public:
    std::vector<int> head, next;
    std::vector<Vertex> to;
    std::vector<Weight> weights;

    // Allocate [0,n). Optionally reserve a total count of directed arcs.
    explicit EdgePool(int n, std::size_t arcs = 0) {
        if (n < 0 || (n && static_cast<std::uint64_t>(n - 1) > std::numeric_limits<Vertex>::max()))
            throw std::length_error("Vertex count exceeds selected width");
        head.assign(n, -1);
        reserve(arcs);
    }

    // Return the number of vertices.
    int size() const { return static_cast<int>(head.size()); }

    // Reuse existing capacity when sufficient.
    void reserve(std::size_t arcs) {
        if (arcs > std::numeric_limits<int>::max()) throw std::length_error("Too many arcs");
        next.reserve(arcs);
        to.reserve(arcs);
        weights.reserve(arcs);
    }

    // Add u -> v in amortized O(1). Return its ID. Call twice for undirected edges.
    int add_edge(int u, int v, long long w = 1) {
        if (u < 0 || u >= size() || v < 0 || v >= size()) throw std::out_of_range("Invalid vertex");
        if (w < std::numeric_limits<Weight>::min() || w > std::numeric_limits<Weight>::max())
            throw std::overflow_error("Weight exceeds selected width");
        if (next.size() >= std::numeric_limits<int>::max()) throw std::length_error("Too many arcs");
        int id = static_cast<int>(next.size());
        next.push_back(head[u]);
        to.push_back(static_cast<Vertex>(v));
        weights.push_back(static_cast<Weight>(w));
        head[u] = id;
        return id;
    }

    // Visit (neighbor, weight) pairs in O(outdegree). Do not mutate during a visit.
    template<class Visit>
    void for_each(int u, Visit visit) const {
        for (int e = head[u]; e != -1; e = next[e]) visit(static_cast<int>(to[e]), weights[e]);
    }

    // Remove all arcs but retain capacity for the next test case.
    void clear() {
        std::fill(head.begin(), head.end(), -1);
        next.clear();
        to.clear();
        weights.clear();
    }
};
}  // namespace cp
#endif  // CP_GRAPH_EDGE_POOL_HPP
