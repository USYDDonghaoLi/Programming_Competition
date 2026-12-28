#ifndef CP_DATA_STRUCTURES_ROLLBACK_UNION_FIND_HPP
#define CP_DATA_STRUCTURES_ROLLBACK_UNION_FIND_HPP
#include <algorithm>
#include <cassert>
#include <vector>

namespace cp {

class RollbackUnionFind {
    struct Edit { int child, old_size; };
    std::vector<int> parent;
    std::vector<Edit> history;

public:
    // Start with n vertices indexed from zero. Successful merges alone need undo entries.
    explicit RollbackUnionFind(int n) : parent(n, -1) { history.reserve(n); }

    // Read a representative in O(log n) without path compression or writes.
    int find(int x) const {
        assert(0 <= x && x < static_cast<int>(parent.size()));
        while (parent[x] >= 0) x = parent[x];
        return x;
    }

    // Merge distinct components by size in O(log n), returning whether the state changed.
    bool unite(int a, int b) {
        a = find(a); b = find(b);
        if (a == b) return false;
        if (parent[a] > parent[b]) std::swap(a, b);
        history.push_back({b, parent[b]});
        parent[a] += parent[b];
        parent[b] = a;
        return true;
    }

    // Save a token before a batch of unions. Tokens are valid only on the current branch.
    int snapshot() const { return static_cast<int>(history.size()); }

    // Restore a saved token in O(number of undone merges). Zero restores all singletons.
    void rollback(int token) {
        assert(0 <= token && token <= snapshot());
        while (snapshot() > token) {
            const auto [child, old_size] = history.back();
            history.pop_back();
            parent[parent[child]] -= old_size;
            parent[child] = old_size;
        }
    }

    // Return whether a and b currently have the same root.
    bool same(int a, int b) const { return find(a) == find(b); }

    // Return the current size of x's component.
    int size(int x) const { return -parent[find(x)]; }

    // Return the current component count in O(1).
    int count() const { return static_cast<int>(parent.size()) - snapshot(); }
};
} // namespace cp

#endif  // CP_DATA_STRUCTURES_ROLLBACK_UNION_FIND_HPP
