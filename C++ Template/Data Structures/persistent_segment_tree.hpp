#ifndef CP_DATA_STRUCTURES_PERSISTENT_SEGMENT_TREE_HPP
#define CP_DATA_STRUCTURES_PERSISTENT_SEGMENT_TREE_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace cp {

// Version 0 contains zeros. Node IDs must fit int and all subtree sums must fit Sum.
template<class Sum = long long, class Key = long long>
class PersistentSegmentTree {
    struct Node {
        Sum sum{};
        int left = 0, right = 0;
    };
    int n;
    std::vector<Node> pool;
    std::vector<int> roots{0};
    std::vector<Key> coords;

    // Append a prefix frequency version at compressed index pos. Each copied
    // node gains one occurrence, so no stack or upward recomputation is needed.
    void append_prefix(int pos) {
        int p = roots.back(), l = 0, r = n;
        const int new_root = static_cast<int>(pool.size());
        for (;;) {
            Node next = pool[p];
            next.sum = next.sum + Sum(1);
            if (r - l == 1) {
                pool.push_back(next);
                break;
            }
            const int mid = l + (r - l) / 2;
            int& child = pos < mid ? next.left : next.right;
            p = child;
            child = static_cast<int>(pool.size() + 1);
            pool.push_back(next);
            if (pos < mid) r = mid;
            else l = mid;
        }
        roots.push_back(new_root);
    }

    // Clone a path to pos in [l, r), returning the new root without touching older nodes.
    int write(int p, int l, int r, int pos, Sum value, bool assign) {
        Node next = pool[p];
        if (r - l == 1) {
            next.sum = assign ? value : next.sum + value;
        } else {
            int mid = l + (r - l) / 2;
            if (pos < mid) next.left = write(next.left, l, mid, pos, value, assign);
            else next.right = write(next.right, mid, r, pos, value, assign);
            next.sum = pool[next.left].sum + pool[next.right].sum;
        }
        pool.push_back(next);
        return static_cast<int>(pool.size()) - 1;
    }

    // Return the total over [0, end) at an existing root in O(log n).
    Sum prefix(int p, int end) const {
        Sum ans{};
        int l = 0, r = n;
        while (p && l < end && end < r) {
            int mid = l + (r - l) / 2;
            if (end <= mid) {
                p = pool[p].left;
                r = mid;
            } else {
                ans += pool[pool[p].left].sum;
                p = pool[p].right;
                l = mid;
            }
        }
        if (end == r) ans += pool[p].sum;
        return ans;
    }

    // Branch from an existing version, changing one valid position and returning its new version ID.
    int edit(int version, int pos, Sum value, bool assign) {
        assert(0 <= version && version < versions() && 0 <= pos && pos < n);
        roots.push_back(write(roots[version], 0, n, pos, value, assign));
        return versions() - 1;
    }

public:
    // Create n >= 0 positions. Pass an optional expected edit count to preallocate O(edits log n) space.
    explicit PersistentSegmentTree(int size, std::size_t edits = 0) : n(size) {
        assert(n >= 0);
        int depth = 1;
        for (int i = n - 1; i > 0; i >>= 1) ++depth;
        pool.reserve(1 + edits * depth);
        roots.reserve(1 + edits);
        pool.emplace_back();
    }

    // Compress m keys and reserve all prefix paths up front. Build version i
    // for values[0, i) in O(m log(m+1)) total, or O(m log(d+1)) for sorted
    // input with d distinct keys.
    static PersistentSegmentTree from_prefixes(const std::vector<Key>& values) {
        auto keys = values;
        const bool sorted = std::is_sorted(keys.begin(), keys.end());
        if (!sorted) std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        PersistentSegmentTree result(static_cast<int>(keys.size()), values.size());
        result.coords.swap(keys);
        const auto& unique = result.coords;
        int pos = 0;
        for (const auto& x : values) {
            if (sorted) {
                if (unique[pos] < x) ++pos;
            } else {
                // The key exists. Both outcomes retain ceil(len/2) candidates
                // so each key takes the same number of comparisons.
                pos = 0;
                for (int len = result.n; len > 1; len -= len / 2) {
                    const int mid = pos + len / 2;
                    if (unique[mid-1] < x) pos = mid;
                }
            }
            result.append_prefix(pos);
        }
        return result;
    }

    // Return the number of accessible versions, including version zero.
    int versions() const { return static_cast<int>(roots.size()); }

    // Add delta at pos in version and return a new version ID in amortized O(log n).
    int add(int version, int pos, Sum delta = 1) { return edit(version, pos, delta, false); }

    // Assign value at pos in version and return a new version ID in amortized O(log n).
    int set(int version, int pos, Sum value) { return edit(version, pos, value, true); }

    // Return the sum on [l, r) for an existing version in O(log n).
    Sum range_sum(int version, int l, int r) const {
        assert(0 <= version && version < versions() && 0 <= l && l <= r && r <= n);
        return prefix(roots[version], r) - prefix(roots[version], l);
    }

    // Find zero-based rank k in version b minus a. Differences must be nonnegative integer counts.
    int kth(int a, int b, Sum k) const {
        assert(0 <= a && a < versions() && 0 <= b && b < versions());
        int u = roots[a], v = roots[b], l = 0, r = n;
        assert(k >= 0 && k < pool[v].sum - pool[u].sum);
        while (r - l > 1) {
            int mid = l + (r - l) / 2;
            int x = pool[u].left, y = pool[v].left;
            Sum count = pool[y].sum - pool[x].sum;
            if (k < count) {
                u = x;
                v = y;
                r = mid;
            } else {
                k -= count;
                u = pool[u].right;
                v = pool[v].right;
                l = mid;
            }
        }
        return l;
    }

    // After from_prefixes(), return the original key of rank 0 <= k < r-l in [l, r).
    Key kth_value(int l, int r, Sum k) const {
        assert(!coords.empty());
        return coords[kth(l, r, k)];
    }
};

// Optional immutable prefix frequencies. Each level stores two ints per
// occurrence. The changed child is always the next node, and the other child
// is encoded by its signed link. Leaves and the version root table are implicit.
template<class Key = long long>
class PersistentFrequencyTree {
    struct Node { int link, count_left; };
    std::vector<Node> pool{{0,0}};
    std::vector<Key> keys;
    int depth = 0, n = 0;

    // Locate a prefix root. Index zero represents every missing subtree.
    int root(int v) const { return v && depth ? 1 + (v-1)*depth : 0; }

    // Select the child for a bit. A negative link encodes an unchanged left child.
    int child(int p, bool right) const {
        if (!p) return 0;
        const int x = pool[p].link;
        return right ? (x < 0 ? p+1 : x) : (x < 0 ? ~x : p+1);
    }

    // Count values whose compressed index is below end in the first v entries.
    int prefix(int v, int end) const {
        if (end == static_cast<int>(keys.size())) return v;
        int p = root(v), result = 0;
        for (int b = depth-1; b >= 0 && p; --b) {
            const bool right = (end >> b) & 1;
            if (right) result += pool[p].count_left;
            p = child(p,right);
        }
        return result;
    }

public:
    // Compress all keys and build immutable prefix versions in O(n log(n+1)).
    explicit PersistentFrequencyTree(const std::vector<Key>& values) : keys(values) {
        if (values.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("Too many versions");
        n = static_cast<int>(values.size());
        std::sort(keys.begin(),keys.end());
        keys.erase(std::unique(keys.begin(),keys.end()),keys.end());
        for (int x = static_cast<int>(keys.size())-1; x > 0; x >>= 1) ++depth;
        if (!depth) return;
        if (n > (std::numeric_limits<int>::max()-1)/depth)
            throw std::length_error("Too many frequency nodes");
        pool.reserve(1 + values.size()*depth);
        for (int i = 0; i < n; ++i) {
            const int pos = static_cast<int>(std::lower_bound(keys.begin(),keys.end(),values[i])-keys.begin());
            int p = root(i);
            for (int b = depth-1; b >= 0; --b) {
                const bool right = (pos >> b) & 1;
                const int other = child(p,!right);
                pool.push_back({right ? ~other : other, pool[p].count_left + !right});
                p = child(p,right);
            }
        }
    }

    // Build using the same factory as PersistentSegmentTree.
    static PersistentFrequencyTree from_prefixes(const std::vector<Key>& values) {
        return PersistentFrequencyTree(values);
    }

    // Return the number of prefixes including the empty prefix.
    int versions() const { return n+1; }

    // Count indices in [l,r) of the sorted distinct key array among the first v entries.
    int range_sum(int v, int l, int r) const {
        assert(0 <= v && v <= n && 0 <= l && l <= r && r <= static_cast<int>(keys.size()));
        return prefix(v,r) - prefix(v,l);
    }

    // Return the compressed index of the zero-based kth smallest in [l,r).
    int kth(int l, int r, int k) const {
        assert(0 <= l && l <= r && r <= n && 0 <= k && k < r-l);
        int a = root(l), b = root(r), result = 0;
        for (int i = depth-1; i >= 0; --i) {
            const int count = pool[b].count_left - pool[a].count_left;
            const bool right = k >= count;
            if (right) { result |= 1 << i; k -= count; }
            a = child(a,right);
            b = child(b,right);
        }
        return result;
    }

    // Return the original key at that rank in O(log(distinct+1)).
    Key kth_value(int l, int r, int k) const { return keys[kth(l,r,k)]; }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_PERSISTENT_SEGMENT_TREE_HPP
