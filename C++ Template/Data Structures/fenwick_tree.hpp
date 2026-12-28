#ifndef CP_DATA_STRUCTURES_FENWICK_TREE_HPP
#define CP_DATA_STRUCTURES_FENWICK_TREE_HPP
#include <cassert>
#include <vector>

namespace cp {

// Point additions and half-open range sums. T must hold all intermediate sums.
template<class T = long long>
class FenwickTree {
    int n;
    std::vector<T> tree;

    // Binary-lift on nonnegative entries to locate the first prefix reaching a threshold.
    int locate(T target, bool strict) const {
        if (!n) return 0;
        int pos = 0, step = 1 << (31 - __builtin_clz(static_cast<unsigned>(n)));
        T total{};
        for (; step; step >>= 1) {
            if (step > n - pos) continue;
            T next = total + tree[pos + step - 1];
            if (strict ? !(target < next) : next < target) {
                total = next;
                pos += step;
            }
        }
        return pos;
    }

public:
    // Allocate size >= 0 zero entries in O(n).
    explicit FenwickTree(int size = 0) : n(size), tree(size) {}

    // Build from values in O(n).
    explicit FenwickTree(const std::vector<T>& values) { build(values); }

    // Replace all entries and propagate each partial sum once in O(n).
    void build(const std::vector<T>& values) {
        tree = values;
        n = static_cast<int>(tree.size());
        for (int i = 0; i < n; ++i) {
            int p = i | (i + 1);
            if (p < n) tree[p] += tree[i];
        }
    }

    // Add delta to 0 <= i < n in O(log n).
    void add(int i, T delta) {
        assert(0 <= i && i < n);
        for (; i < n; i |= i + 1) tree[i] += delta;
    }

    // Return the sum of [0, r) in O(log n).
    T prefix_sum(int r) const {
        assert(0 <= r && r <= n);
        T ans{};
        for (; r; r &= r - 1) ans += tree[r - 1];
        return ans;
    }

    // Sum [l, r) for 0 <= l <= r <= n in O(log n).
    T sum(int l, int r) const {
        assert(l <= r);
        return prefix_sum(r) - prefix_sum(l);
    }

    // For nonnegative entries, return the first i with prefix_sum(i+1) >= x, or n.
    int lower_bound(T x) const { return locate(x, false); }

    // For nonnegative entries, return the first i with prefix_sum(i+1) > x, or n.
    int upper_bound(T x) const { return locate(x, true); }
};

// Range additions and sums over zero-based half-open intervals. T must hold
// all differences, index products and partial sums. Use __int128 if needed.
template<class T = long long>
class RangeFenwickTree {
    struct Node {
        T diff{}, weighted{};
    };
    int n;
    std::vector<Node> tree;

    // Update both moments along one Fenwick path for a boundary i in [0,n).
    template<bool Subtract>
    void change(int i, T delta) {
        const T moment = delta * i;
        for (; i < n; i |= i + 1) {
            if constexpr (Subtract) {
                tree[i].diff -= delta;
                tree[i].weighted -= moment;
            } else {
                tree[i].diff += delta;
                tree[i].weighted += moment;
            }
        }
    }

public:
    // Allocate size >= 0 zero entries in O(n).
    explicit RangeFenwickTree(int size = 0) : n(size), tree(size) {}

    // Initialize from a vector of values in O(n).
    explicit RangeFenwickTree(const std::vector<T>& values) { build(values); }

    // Return a new range tree from a vector in O(n), matching the Python factory.
    static RangeFenwickTree from_values(const std::vector<T>& values) {
        return RangeFenwickTree(values);
    }

    // Replace all entries and propagate d[i] and i*d[i] to their parents in O(n).
    void build(const std::vector<T>& values) {
        n = static_cast<int>(values.size());
        tree.assign(n, Node{});
        T prev{};
        for (int i = 0; i < n; ++i) {
            const T delta = values[i] - prev;
            prev = values[i];
            tree[i].diff += delta;
            tree[i].weighted += delta * i;
            const int p = i | (i + 1);
            if (p < n) {
                tree[p].diff += tree[i].diff;
                tree[p].weighted += tree[i].weighted;
            }
        }
    }

    // Add delta to every value in [l,r) in O(log n). Empty ranges do nothing.
    void range_add(int l, int r, T delta) {
        assert(0 <= l && l <= r && r <= n);
        if (l == r) return;
        change<false>(l, delta);
        if (r < n) change<true>(r, delta);
    }

    // Sum [0,r) using the weight r-i of every difference d[i] for i < r.
    T prefix_sum(int r) const {
        assert(0 <= r && r <= n);
        T diff{}, weighted{};
        for (int i = r; i; i &= i - 1) {
            diff += tree[i - 1].diff;
            weighted += tree[i - 1].weighted;
        }
        return diff * r - weighted;
    }

    // Return the sum over [l,r) in O(log n), or zero for an empty range.
    T range_sum(int l, int r) const {
        assert(0 <= l && l <= r && r <= n);
        return l == r ? T{} : prefix_sum(r) - prefix_sum(l);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_FENWICK_TREE_HPP
