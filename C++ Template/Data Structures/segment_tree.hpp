#ifndef CP_DATA_STRUCTURES_SEGMENT_TREE_HPP
#define CP_DATA_STRUCTURES_SEGMENT_TREE_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <functional>
#include <type_traits>
#include <vector>

namespace cp {

// C++17 deduction: SegmentTree t(values, neutral, op) for point edits.
// For range updates append (identity_tag, mapping, composition). All ranges are [l, r).
template<class S, class Op = std::plus<S>, class F = std::nullptr_t,
         class Map = std::nullptr_t, class Compose = std::nullptr_t>
class SegmentTree {
    static constexpr bool lazy = !std::is_same_v<F, std::nullptr_t>;
    int n, base = 1, height = 0, leaves;
    S zero;
    Op op;
    Map mapping;
    Compose compose;
    std::vector<S> data;
    std::vector<F> tag;
    std::vector<unsigned char> dirty;

    // Expand logical boundary i into the complete tree's virtual bottom row.
    // Compact leaves run from base to 2*leaves, then from leaves to base.
    int boundary(int i) const {
        const int cut = 2 * leaves - base;
        return base + (i <= cut ? i : 2 * i - cut);
    }

    // Convert a physical leaf back to its original zero-based position.
    int position(int p) const { return p - base + (p < base ? leaves : 0); }

    // Collapse an expanded bottom-row offset to an actual range boundary.
    int logical(int offset) const {
        const int cut = 2 * leaves - base;
        return offset <= cut ? offset : (offset + cut) / 2;
    }

    // Recompute a non-lazy parent after updating its children.
    void pull(int p) { data[p] = op(data[2*p], data[2*p+1]); }

    // Apply f to the length-len node p. Compose the newest tag on the left.
    void cover(int p, const F& f, int len) {
        if constexpr (std::is_invocable_v<Map&, const F&, const S&, int, int>) {
            int start = p * len - base;
            data[p] = mapping(f, data[p], logical(start), logical(start + len));
        } else if constexpr (std::is_invocable_v<Map&, const F&, const S&, int>) {
            int start = p * len - base;
            data[p] = mapping(f, data[p], logical(start + len) - logical(start));
        } else {
            data[p] = mapping(f, data[p]);
        }
        if (p < leaves) {
            tag[p] = dirty[p] ? compose(f, tag[p]) : f;
            dirty[p] = 1;
        }
    }

    // Push one pending operation before descending. Plain trees compile this out.
    void push(int p, int len) {
        if constexpr (lazy) {
            if (p < leaves && dirty[p]) {
                cover(2*p, tag[p], len/2);
                cover(2*p+1, tag[p], len/2);
                dirty[p] = 0;
            }
        }
    }

    // Push ancestors of a leaf indexed in the internal array, from root down.
    void expose(int p) {
        if constexpr (lazy)
            for (int h = height; h; --h) push(p >> h, 1 << h);
    }

    // Visit only partially covered ancestors at the two boundaries of a nonempty range.
    void prepare(int l, int r) {
        if constexpr (lazy) {
            for (int h = height; h; --h) {
                const int mask = (1 << h) - 1;
                const int left = (l & mask) ? l >> h : 0;
                if (left) push(left, 1 << h);
                if ((r & mask) && (r >> h) != left) push(r >> h, 1 << h);
            }
        }
    }

    // Scan canonical blocks from both ends, then descend the closest matching block.
    template<class Predicate>
    int find(int l, int r, Predicate& match, bool last) {
        assert(0 <= l && l <= r && r <= n);
        if (l == r) return -1;
        l = boundary(l);
        r = boundary(r);
        prepare(l, r);
        int p = -1, len = 0;
        for (int width = 1; l < r; l >>= 1, r >>= 1, width <<= 1) {
            if (l & 1) {
                if (match(data[l])) {
                    p = l;
                    len = width;
                    if (!last) break;
                }
                ++l;
            }
            if (r & 1) {
                --r;
                if (match(data[r])) {
                    p = r;
                    len = width;
                    if (last) break;
                }
            }
        }
        if (p == -1) return -1;
        while (p < leaves) {
            push(p, len);
            len >>= 1;
            p = 2 * p + last;
            if (!match(data[p])) p ^= 1;
        }
        return position(p);
    }

public:
    // Build in O(n) from an associative op and identity e. Optional mapping(f,s),
    // mapping(f,s,len) or mapping(f,s,l,r) must distribute over op on [l,r).
    // compose(f,g) applies g first, then f. Compact mode uses 2n values and n lazy slots.
    explicit SegmentTree(const std::vector<S>& a, S e = S{}, Op operation = Op{},
                         F id = F{}, Map map = Map{}, Compose composition = Compose{},
                         bool compact = false)
        : n(static_cast<int>(a.size())), zero(e), op(operation), mapping(map), compose(composition) {
        while (base < n) { base <<= 1; ++height; }
        leaves = compact ? n : base;
        data.assign(2 * leaves, zero);
        if constexpr (lazy) {
            tag.assign(leaves, id);
            dirty.assign(leaves, 0);
        }
        for (int i = 0; i < n; ++i) {
            int p = boundary(i);
            if (p >= 2 * leaves) p >>= 1;
            data[p] = a[i];
        }
        for (int p = leaves - 1; p > 0; --p) pull(p);
    }

    // Assign position i in [0,n) and rebuild its ancestors in O(log n).
    void set(int i, const S& value) {
        assert(0 <= i && i < n);
        int p = boundary(i);
        expose(p);
        if (p >= 2 * leaves) p >>= 1;
        data[p] = value;
        while ((p >>= 1)) pull(p);
    }

    // Read position i in O(1) for a plain tree or O(log n) for a lazy tree.
    S get(int i) {
        assert(0 <= i && i < n);
        int p = boundary(i);
        expose(p);
        return data[p >= 2 * leaves ? p / 2 : p];
    }

    // Fold the entire sequence in O(1), returning e for an empty sequence.
    S all_prod() const { return n ? data[1] : zero; }

    // Return the first matching index in [l,r), or -1, in O(log n).
    // On nonempty blocks, match(op(a,b)) must equal match(a) || match(b).
    template<class Predicate>
    int find_first(int l, int r, Predicate match) { return find(l, r, match, false); }

    // Return the last matching index in [l,r), or -1, with the same block predicate.
    template<class Predicate>
    int find_last(int l, int r, Predicate match) { return find(l, r, match, true); }

    // Fold [l,r) in left-to-right order in O(log n). An empty range gives e.
    S prod(int l, int r) {
        assert(0 <= l && l <= r && r <= n);
        if (l == r) return zero;
        l = boundary(l); r = boundary(r);
        prepare(l, r);
        S a = zero, b = zero;
        for (; l < r; l >>= 1, r >>= 1) {
            if (l & 1) a = op(a, data[l++]);
            if (r & 1) b = op(data[--r], b);
        }
        return op(a, b);
    }

    // For a lazy tree, apply f to [l,r) in O(log n). Pass [i,i+1) for one point.
    void apply(int l, int r, const F& f) {
        static_assert(lazy, "Supply mapping and composition to enable range updates");
        assert(0 <= l && l <= r && r <= n);
        if (l == r) return;
        if (r == l + 1) {
            int p = boundary(l);
            expose(p);
            const bool short_leaf = p >= 2 * leaves;
            if (short_leaf) p >>= 1;
            cover(p, f, short_leaf ? 2 : 1);
            while ((p >>= 1)) pull(p);
            return;
        }
        l = boundary(l); r = boundary(r);
        prepare(l, r);
        int len = 1;
        for (int a = l, b = r; a < b; a >>= 1, b >>= 1, len <<= 1) {
            if (a & 1) cover(a++, f, len);
            if (b & 1) cover(--b, f, len);
        }
        for (int h = 1; h <= height; ++h) {
            const int mask = (1 << h) - 1;
            const int left = (l & mask) ? l >> h : 0;
            if (left) pull(left);
            if ((r & mask) && (r >> h) != left) pull(r >> h);
        }
    }

    // Given a monotone predicate accepting e, find the largest r with good(prod(l,r)) in O(log n).
    template<class Predicate>
    int max_right(int l, Predicate good) {
        assert(0 <= l && l <= n && good(zero));
        if (l == n) return n;
        int p = boundary(l), len = 1;
        expose(p);
        S acc = zero;
        do {
            while (!(p & 1)) { p >>= 1; len <<= 1; }
            S next = op(acc, data[p]);
            if (!good(next)) {
                while (p < leaves) {
                    push(p, len);
                    p *= 2; len >>= 1;
                    next = op(acc, data[p]);
                    if (good(next)) { acc = next; ++p; }
                }
                return position(p);
            }
            acc = next;
            ++p;
        } while (p & (p-1));
        return n;
    }

    // Given a monotone predicate accepting e, find the smallest l with good(prod(l,r)) in O(log n).
    template<class Predicate>
    int min_left(int r, Predicate good) {
        assert(0 <= r && r <= n && good(zero));
        if (r == 0) return 0;
        int p = boundary(r), len = 1;
        expose(p-1);
        S acc = zero;
        do {
            --p;
            while (p > 1 && (p & 1)) { p >>= 1; len <<= 1; }
            S next = op(data[p], acc);
            if (!good(next)) {
                while (p < leaves) {
                    push(p, len);
                    p = 2*p + 1; len >>= 1;
                    next = op(data[p], acc);
                    if (good(next)) { acc = next; --p; }
                }
                return position(p) + 1;
            }
            acc = next;
        } while (p & (p-1));
        return 0;
    }
};

// Build an ordered compact point-update tree with 2n values, including for non-power-of-two n.
template<class S, class Op = std::plus<S>>
auto compact_segment_tree(const std::vector<S>& a, S e = S{}, Op op = Op{}) {
    return SegmentTree<S, Op>(a, e, op, nullptr, nullptr, nullptr, true);
}

// Build a compact lazy tree with n tags. Pass the same callbacks as for SegmentTree.
template<class S, class Op, class F, class Map, class Compose>
auto compact_segment_tree(const std::vector<S>& a, S e, Op op, F id, Map map, Compose compose) {
    return SegmentTree<S, Op, F, Map, Compose>(a, e, op, id, map, compose, true);
}

} // namespace cp

#endif  // CP_DATA_STRUCTURES_SEGMENT_TREE_HPP
