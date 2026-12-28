#ifndef CP_DATA_STRUCTURES_ORDERED_MULTISET_HPP
#define CP_DATA_STRUCTURES_ORDERED_MULTISET_HPP
#include <array>
#include <cassert>
#include <vector>

namespace cp {

// Scapegoat tree with one node per distinct key. Default Period=0 disables sums.
// For fixed Period, rank queries take O(log n), edits amortized O(log n).
// Use Period=5 and insert_unique() for sums by zero-based rank modulo five.
template<class T = long long, int Period = 0, class Sum = long long>
class OrderedMultiset {
    static_assert(Period >= 0, "Period must be nonnegative");
    struct Node {
        T key{};
        int left = 0, right = 0, copies = 0, size = 0, nodes = 0;
        std::array<Sum, Period> sums{};
    };
    std::vector<Node> pool{Node{}};
    int root = 0, free_head = 0;

    // Refresh multiplicity, structural size and optional residue sums after a change.
    void pull(int p) {
        auto& v = pool[p];
        const auto& a = pool[v.left];
        const auto& b = pool[v.right];
        v.nodes = a.nodes + 1 + b.nodes;
        v.size = a.size + v.copies + b.size;
        if constexpr (Period > 0) {
            v.sums = a.sums;
            for (int i = 0; i < Period; ++i) {
                int count = v.copies / Period + (i < v.copies % Period);
                v.sums[(a.size + i) % Period] += Sum(v.key) * count;
                v.sums[(a.size + v.copies + i) % Period] += b.sums[i];
            }
        }
    }

    // Allocate or recycle one node containing a single key.
    int make(const T& key) {
        int p = free_head;
        if (p) free_head = pool[p].left;
        else {
            p = static_cast<int>(pool.size());
            pool.emplace_back();
        }
        pool[p] = Node{};
        pool[p].key = key;
        pool[p].copies = 1;
        pull(p);
        return p;
    }

    // Collect distinct nodes in key order for a local rebuild or export.
    void collect(int p, std::vector<int>& order) const {
        if (!p) return;
        collect(pool[p].left, order);
        order.push_back(p);
        collect(pool[p].right, order);
    }

    // Balance order[l,r) in linear time. A null order uses consecutive IDs from 1.
    int rebuild(const int* order, int l, int r) {
        if (l == r) return 0;
        const int mid = l + (r - l) / 2, p = order ? order[mid] : mid + 1;
        pool[p].left = rebuild(order, l, mid);
        pool[p].right = rebuild(order, mid + 1, r);
        pull(p);
        return p;
    }

    // Refresh p and rebuild when either child contains over three quarters of the nodes.
    int balance(int p) {
        pull(p);
        const auto& v = pool[p];
        if (4LL * pool[v.left].nodes <= 3LL * v.nodes &&
            4LL * pool[v.right].nodes <= 3LL * v.nodes) return p;
        std::vector<int> order;
        order.reserve(v.nodes);
        collect(p, order);
        return rebuild(order.data(), 0, v.nodes);
    }

    // If unique, leave a duplicate untouched all the way back to the root.
    int add(int p, const T& x, bool unique, bool& changed) {
        if (!p) { changed = true; return make(x); }
        if (x < pool[p].key) pool[p].left = add(pool[p].left, x, unique, changed);
        else if (pool[p].key < x) pool[p].right = add(pool[p].right, x, unique, changed);
        else if (!unique) { ++pool[p].copies; changed = true; }
        return changed ? balance(p) : p;
    }

    // Detach a complete successor node from a nonempty subtree in one descent.
    int take_min(int p, int& successor) {
        auto& v = pool[p];
        if (!v.left) { successor = p; return v.right; }
        v.left = take_min(v.left, successor);
        return balance(p);
    }

    // Remove a copy from this root, transferring all successor copies together.
    int drop(int p) {
        auto& v = pool[p];
        if (--v.copies) { pull(p); return p; }
        int child = v.left ? v.left : v.right;
        if (v.left && v.right) {
            int next = take_min(v.right, child);
            pool[child].left = v.left;
            pool[child].right = next;
            child = balance(child);
        }
        v.left = free_head;
        free_head = p;
        return child;
    }

    // Remove by key and report failure without a separate lookup.
    int remove(int p, const T& x, bool& changed) {
        if (!p) return 0;
        auto& v = pool[p];
        if (x < v.key) v.left = remove(v.left, x, changed);
        else if (v.key < x) v.right = remove(v.right, x, changed);
        else { changed = true; return drop(p); }
        return changed ? balance(p) : p;
    }

    // Remove a known rank while passing its value back to the caller.
    int remove_rank(int p, int k, T& x) {
        auto& v = pool[p];
        const int left = pool[v.left].size;
        if (k < left) v.left = remove_rank(v.left, k, x);
        else if (k >= left + v.copies) v.right = remove_rank(v.right, k-left-v.copies, x);
        else { x = v.key; return drop(p); }
        return balance(p);
    }

public:
    // Build an ordered multiset from comparable values in O(n log n) amortized time.
    explicit OrderedMultiset(const std::vector<T>& values = {}) {
        for (const auto& x : values) insert(x);
    }

    // Build in O(n) from nondecreasing input. Store one node per distinct key,
    // including multiplicities and optional rank sums. All counts must fit int.
    static OrderedMultiset from_sorted(const std::vector<T>& values) {
        OrderedMultiset result;
        for (const auto& key : values) {
            assert(result.pool.size() == 1 || !(key < result.pool.back().key));
            if (result.pool.size() == 1 || result.pool.back().key < key) {
                result.pool.emplace_back();
                result.pool.back().key = key;
            }
            ++result.pool.back().copies;
        }
        const int distinct = static_cast<int>(result.pool.size() - 1);
        result.root = result.rebuild(nullptr, 0, distinct);
        return result;
    }

    // Return the number of entries including duplicates in O(1).
    int size() const { return pool[root].size; }

    // Return the multiplicity of x in O(log n).
    int count(const T& x) const {
        int p = root;
        while (p) {
            const auto& v = pool[p];
            if (x < v.key) p = v.left;
            else if (v.key < x) p = v.right;
            else return v.copies;
        }
        return 0;
    }

    // Insert one value, retaining duplicate copies.
    void insert(T x) { bool changed = false; root = add(root, x, false, changed); }

    // Insert x only when absent and return whether the set changed.
    bool insert_unique(T x) {
        bool changed = false;
        root = add(root, x, true, changed);
        return changed;
    }

    // Erase one copy of x and return false if absent.
    bool erase(T x) {
        bool changed = false;
        root = remove(root, x, changed);
        return changed;
    }

    // Return the number of entries strictly below x.
    int bisect_left(const T& x) const {
        int p = root, ans = 0;
        while (p) {
            const auto& v = pool[p];
            if (v.key < x) {
                ans += pool[v.left].size + v.copies;
                p = v.right;
            } else p = v.left;
        }
        return ans;
    }

    // Return the number of entries less than or equal to x.
    int bisect_right(const T& x) const { return bisect_right_fast(x); }

    // Count entries <= x in one descent, using only the strict comparison.
    int bisect_right_fast(const T& x) const {
        int p = root, ans = 0;
        while (p) {
            const auto& v = pool[p];
            if (x < v.key) p = v.left;
            else {
                ans += pool[v.left].size + v.copies;
                p = v.right;
            }
        }
        return ans;
    }

    // Return the kth smallest entry for 0 <= k < size().
    T kth(int k) const {
        assert(0 <= k && k < size());
        int p = root;
        for (;;) {
            const auto& v = pool[p];
            int l = pool[v.left].size;
            if (k < l) p = v.left;
            else if (k < l + v.copies) return v.key;
            else {
                k -= l + v.copies;
                p = v.right;
            }
        }
    }

    // Remove and return the entry of zero-based rank k.
    T pop(int k) {
        assert(0 <= k && k < size());
        T x{};
        root = remove_rank(root, k, x);
        return x;
    }

    // With Period > 0, sum keys at sorted ranks i, i+Period, ... in O(1).
    Sum rank_sum(int i) const {
        static_assert(Period > 0, "Enable rank sums using a positive Period");
        assert(0 <= i && i < Period);
        return pool[root].sums[i];
    }

    // Materialize all copies in ascending order in O(n).
    std::vector<T> values() const {
        std::vector<int> order;
        collect(root, order);
        std::vector<T> result;
        result.reserve(size());
        for (int p : order) result.insert(result.end(), pool[p].copies, pool[p].key);
        return result;
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_ORDERED_MULTISET_HPP
