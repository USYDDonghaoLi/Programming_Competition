#ifndef CP_DATA_STRUCTURES_UNION_FIND_HPP
#define CP_DATA_STRUCTURES_UNION_FIND_HPP
#include <algorithm>
#include <cassert>
#include <vector>

namespace cp {

class UnionFind {
    std::vector<int> parent;
    int components;

public:
    // Allocate n singleton sets indexed from zero. Roots store negative sizes.
    explicit UnionFind(int n) : parent(n, -1), components(n) {}

    // Find x's leader with iterative path halving in amortized O(alpha(n)).
    int find(int x) {
        assert(0 <= x && x < static_cast<int>(parent.size()));
        while (parent[x] >= 0) {
            if (parent[parent[x]] >= 0) parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    }

    // Merge by size. Return true exactly when two components become one.
    bool unite(int a, int b) {
        a = find(a); b = find(b);
        if (a == b) return false;
        if (parent[a] > parent[b]) std::swap(a, b);
        parent[a] += parent[b];
        parent[b] = a;
        --components;
        return true;
    }

    // Return whether a and b are connected.
    bool same(int a, int b) { return find(a) == find(b); }

    // Return the number of vertices in x's component.
    int size(int x) { return -parent[find(x)]; }

    // Return the current number of components in O(1).
    int count() const { return components; }

    // List all components, each in increasing vertex order, in O(n alpha(n)).
    std::vector<std::vector<int>> groups() {
        const int n = static_cast<int>(parent.size());
        std::vector<int> id(n, -1);
        std::vector<std::vector<int>> result(components);
        int next = 0;
        for (int i = 0; i < n; ++i) {
            if (parent[i] < 0) {
                id[i] = next;
                result[next++].reserve(-parent[i]);
            }
        }
        for (int i = 0; i < n; ++i) result[id[find(i)]].push_back(i);
        return result;
    }
};
} // namespace cp

#endif  // CP_DATA_STRUCTURES_UNION_FIND_HPP
