#ifndef CP_DATA_STRUCTURES_SEGMENT_TREE_BEATS_HPP
#define CP_DATA_STRUCTURES_SEGMENT_TREE_BEATS_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <vector>

namespace cp {

// Integer segment tree beats. Store 2*n-1 nodes, using logarithmic recursion.
// Total time O((n+q) log^2(n+2)) for q operations. Sums, pending additions
// and extrema, including during propagation, must fit signed long long.
class SegmentTreeBeats {
    using Value = long long;
    struct Node {
        Value sum, lo, hi, lo2, hi2, lazy;
        int nlo, nhi;
    };
    int n;
    std::vector<Node> tree;
    enum Op { Cap, Floor, Add, Sum, Min, Max };

    // Merge two children. Uniform nodes repeat their sole extremum, avoiding sentinels.
    void pull(int p, int right) {
        Node& v = tree[p];
        const Node& a = tree[p+1];
        const Node& b = tree[right];
        v.sum = a.sum+b.sum;
        const Node& low = a.lo <= b.lo ? a : b;
        const Node& high = a.hi >= b.hi ? a : b;
        v.lo = low.lo;
        v.hi = high.hi;
        if (a.lo == b.lo) {
            v.nlo = a.nlo+b.nlo;
            v.lo2 = a.lo == a.hi ? b.lo2 : b.lo == b.hi ? a.lo2 : std::min(a.lo2,b.lo2);
        } else {
            v.nlo = low.nlo;
            const auto other = std::max(a.lo,b.lo);
            v.lo2 = low.lo == low.hi ? other : std::min(low.lo2,other);
        }
        if (a.hi == b.hi) {
            v.nhi = a.nhi+b.nhi;
            v.hi2 = a.lo == a.hi ? b.hi2 : b.lo == b.hi ? a.hi2 : std::max(a.hi2,b.hi2);
        } else {
            v.nhi = high.nhi;
            const auto other = std::min(a.hi,b.hi);
            v.hi2 = high.lo == high.hi ? other : std::max(high.hi2,other);
        }
    }

    // Build in preorder. A subtree with m leaves occupies 2*m-1 nodes.
    template<class T>
    void build(int p, int a, int b, const std::vector<T>& values) {
        if (b-a == 1) {
            const Value x = static_cast<Value>(values[a]);
            tree[p] = {x,x,x,x,x,0,1,1};
            return;
        }
        const int m = a+(b-a)/2, right = p+2*(m-a);
        build(p+1,a,m,values);
        build(right,m,b,values);
        pull(p,right);
    }

    // Defer addition at a nonempty node, maintaining both extrema.
    static void add(Node& v, Value x, int size) {
        v.sum = static_cast<Value>(v.sum + static_cast<__int128>(x)*size);
        v.lo += x; v.hi += x; v.lo2 += x; v.hi2 += x;
        if (size > 1) v.lazy += x;
    }

    // Lower just the maximal group, without merging distinct groups.
    static void cap(Node& v, Value x) {
        v.sum = static_cast<Value>(v.sum+(static_cast<__int128>(x)-v.hi)*v.nhi);
        if (v.lo == v.hi) v.lo = v.lo2 = v.hi2 = x;
        else if (v.lo2 == v.hi) v.lo2 = x;
        v.hi = x;
    }

    // Raise just the minimal group, without merging distinct groups.
    static void floor_node(Node& v, Value x) {
        v.sum = static_cast<Value>(v.sum+(static_cast<__int128>(x)-v.lo)*v.nlo);
        if (v.lo == v.hi) v.hi = v.lo2 = v.hi2 = x;
        else if (v.hi2 == v.lo) v.hi2 = x;
        v.lo = x;
    }

    // Apply pending additions before inherited upper and lower bounds.
    void push(int p, int right, int left_size, int right_size) {
        Node& v = tree[p];
        if (v.lazy) {
            add(tree[p+1],v.lazy,left_size);
            add(tree[right],v.lazy,right_size);
            v.lazy = 0;
        }
        for (int i : {p+1,right}) {
            if (tree[i].hi > v.hi) cap(tree[i],v.hi);
            if (tree[i].lo < v.lo) floor_node(tree[i],v.lo);
        }
    }

    // Visit a nonempty intersection. Descend if clamping affects multiple groups.
    template<Op op>
    Value visit(int p, int a, int b, int l, int r, Value x) {
        Node& v = tree[p];
        if constexpr (op == Cap) { if (v.hi <= x) return 0; }
        if constexpr (op == Floor) { if (v.lo >= x) return 0; }
        if (l <= a && b <= r) {
            if constexpr (op == Cap) {
                if (v.lo == v.hi || v.hi2 < x) { cap(v,x); return 0; }
            } else if constexpr (op == Floor) {
                if (v.lo == v.hi || v.lo2 > x) { floor_node(v,x); return 0; }
            } else if constexpr (op == Add) { add(v,x,b-a); return 0; }
            else if constexpr (op == Sum) return v.sum;
            else if constexpr (op == Min) return v.lo;
            else return v.hi;
        }
        if constexpr (op == Sum || op == Min || op == Max) {
            if (v.lo == v.hi) {
                if constexpr (op == Sum) return v.lo * (std::min(b,r)-std::max(a,l));
                return v.lo;
            }
        }
        const int m = a+(b-a)/2, right = p+2*(m-a);
        push(p,right,m-a,b-m);
        Value result = 0;
        if (l < m) result = visit<op>(p+1,a,m,l,r,x);
        if (r > m) {
            const Value t = visit<op>(right,m,b,l,r,x);
            if constexpr (op == Sum) result += t;
            if constexpr (op == Min) result = l < m ? std::min(result,t) : t;
            if constexpr (op == Max) result = l < m ? std::max(result,t) : t;
        }
        if constexpr (op == Cap || op == Floor || op == Add) pull(p,right);
        return result;
    }

    // Check the public half-open range. Empty extrema queries are invalid.
    template<Op op>
    Value range(int l, int r, Value x = 0) {
        assert(0 <= l && l <= r && r <= n);
        assert((op != Min && op != Max) || l < r);
        return l < r ? visit<op>(0,0,n,l,r,x) : 0;
    }

public:
    // Build from integer elements in O(n). Node indices must fit int.
    template<class T = long long>
    explicit SegmentTreeBeats(const std::vector<T>& a)
        : n(static_cast<int>(a.size())), tree(a.empty() ? 0 : 2*a.size()-1) {
        if (n) build(0,0,n,a);
    }

    // Replace each a[i] in [l,r) by min(a[i],x).
    void range_chmin(int l, int r, Value x) { range<Cap>(l,r,x); }

    // Replace each a[i] in [l,r) by max(a[i],x).
    void range_chmax(int l, int r, Value x) { range<Floor>(l,r,x); }

    // Add x to each element of [l,r).
    void range_add(int l, int r, Value x) { range<Add>(l,r,x); }

    // Return the sum of [l,r), or zero for an empty range.
    Value range_sum(int l, int r) { return range<Sum>(l,r); }

    // Return the minimum of a nonempty [l,r).
    Value range_min(int l, int r) { return range<Min>(l,r); }

    // Return the maximum of a nonempty [l,r).
    Value range_max(int l, int r) { return range<Max>(l,r); }
};
}  // namespace cp

#endif  // CP_DATA_STRUCTURES_SEGMENT_TREE_BEATS_HPP
