#ifndef CP_DATA_STRUCTURES_WEIGHTED_UNION_FIND_HPP
#define CP_DATA_STRUCTURES_WEIGHTED_UNION_FIND_HPP
#include <algorithm>
#include <cassert>
#include <optional>
#include <vector>

namespace cp {

class WeightedUnionFind {
    using Wide = __int128;
    std::vector<int> parent;
    std::vector<long long> offset;
    long long mod;
    int components;

    // Normalize a difference modulo mod, or narrow an exact difference that fits long long.
    long long reduce(Wide value) const {
        if (mod) {
            value %= mod;
            if (value < 0) value += mod;
        }
        return static_cast<long long>(value);
    }

public:
    // Supply n vertices and an optional positive modulus. In exact mode all stored
    // differences and answers must fit signed 64 bits. Vertex IDs are in [0,n).
    explicit WeightedUnionFind(int n, long long modulus = 0)
        : parent(n, -1), offset(n), mod(modulus), components(n) { assert(mod >= 0); }

    // Return x's root and compress the path while preserving potential differences.
    int find(int x) {
        assert(0 <= x && x < static_cast<int>(parent.size()));
        if (parent[x] < 0) return x;
        int root = parent[x];
        if (parent[root] < 0) return root;
        Wide dist = offset[x];
        while (parent[root] >= 0) { dist += offset[root]; root = parent[root]; }
        // The final edge already stores its normalized difference to the root.
        while (parent[x] != root) {
            const int next = parent[x];
            const long long w = offset[x];
            parent[x] = root;
            offset[x] = reduce(dist);
            dist -= w;
            x = next;
        }
        return root;
    }

    // Require potential[y] - potential[x] == weight. Return false only on contradiction.
    // Consistent repeats succeed without merging. Amortized O(alpha(n)).
    bool unite(int x, int y, long long weight) {
        int a = find(x), b = find(y);
        Wide gap = Wide(weight) + offset[x] - offset[y];
        if (a == b) return mod ? gap % mod == 0 : gap == 0;
        if (parent[a] > parent[b]) { std::swap(a, b); gap = -gap; }
        parent[a] += parent[b];
        parent[b] = a;
        offset[b] = reduce(gap);
        --components;
        return true;
    }

    // Return potential[y] - potential[x], normalized if modular, or nullopt if unrelated.
    std::optional<long long> difference(int x, int y) {
        if (!same(x, y)) return std::nullopt;
        if (!mod) return reduce(Wide(offset[y]) - offset[x]);
        // Both offsets are in [0,mod), so the difference fits even for LLONG_MAX.
        const long long diff = offset[y] - offset[x];
        return diff < 0 ? diff + mod : diff;
    }

    // Return whether x and y have a known difference.
    bool same(int x, int y) { return find(x) == find(y); }

    // Return the number of vertices connected to x, including x.
    int size(int x) { return -parent[find(x)]; }

    // Return the number of components in O(1).
    int count() const { return components; }
};
} // namespace cp

#endif  // CP_DATA_STRUCTURES_WEIGHTED_UNION_FIND_HPP
