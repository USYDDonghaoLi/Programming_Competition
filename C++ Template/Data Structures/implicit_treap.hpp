#ifndef CP_DATA_STRUCTURES_IMPLICIT_TREAP_HPP
#define CP_DATA_STRUCTURES_IMPLICIT_TREAP_HPP
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <random>
#include <utility>
#include <vector>

namespace cp {

// Dynamic sequence with expected O(log n) edits and stack, O(n) worst case.
// Numeric defaults use sums and addition. For arbitrary associative folds use
// make_implicit_treap below. T represents both singleton values and aggregates.
template<class T = long long, class Op = std::nullptr_t, class F = T,
         class Map = std::nullptr_t, class Compose = std::nullptr_t>
class ImplicitTreap {
    static constexpr bool numeric = std::is_same_v<Op, std::nullptr_t>;
    static constexpr bool mapped = !std::is_same_v<Map, std::nullptr_t>;
    struct NoReverse {};
    struct Node {
        T value{}, total{};
        F lazy{};
        std::uint64_t priority = 0;
        int left = 0, right = 0, size = 0;
        bool reversed = false, pending = false;
        std::conditional_t<numeric, NoReverse, T> backward{};
    };
    std::vector<Node> pool{Node{}};
    int root = 0, free_head = 0;
    std::mt19937_64 rng;
    T identity;
    Op op;
    Map mapping;
    Compose compose;

    // Allocate a one-element subtree, reusing released nodes before growing the pool.
    int make(T value) {
        int p = free_head;
        if (p) free_head = pool[p].left;
        else {
            p = static_cast<int>(pool.size());
            pool.emplace_back();
        }
        auto& v = pool[p];
        v = Node{};
        v.value = v.total = value;
        v.priority = rng();
        v.size = 1;
        if constexpr (!numeric) v.backward = value;
        return p;
    }

    // Recycle a detached subtree of k elements in O(k).
    void release(int p) {
        if (!p) return;
        release(pool[p].left);
        release(pool[p].right);
        pool[p].left = free_head;
        free_head = p;
    }

    // Restore subtree size and sum after reconnecting children.
    void pull(int p) {
        auto& v = pool[p];
        v.size = 1 + pool[v.left].size + pool[v.right].size;
        if constexpr (numeric) {
            v.total = v.value + pool[v.left].total + pool[v.right].total;
        } else {
            v.total = op(op(pool[v.left].total, v.value), pool[v.right].total);
            v.backward = op(op(pool[v.right].backward, v.value), pool[v.left].backward);
        }
    }

    // Update the singleton and both folds for a uniform tag that commutes with reversal.
    void cover(int p, const F& f) {
        if (!p) return;
        auto& v = pool[p];
        if constexpr (numeric) {
            v.lazy += f;
            v.value += f;
            v.total += f * v.size;
        } else if constexpr (mapped) {
            v.value = mapping(f, v.value, 1);
            v.total = mapping(f, v.total, v.size);
            v.backward = mapping(f, v.backward, v.size);
            v.lazy = v.pending ? compose(f, v.lazy) : f;
        }
        v.pending = true;
    }

    // Reverse a subtree in O(1), deferring its children's reversals.
    void apply_reverse(int p) {
        if (!p) return;
        auto& v = pool[p];
        std::swap(v.left, v.right);
        if constexpr (!numeric) std::swap(v.total, v.backward);
        v.reversed = !v.reversed;
    }

    // Propagate pending tags before descending or changing children.
    void push(int p) {
        auto& v = pool[p];
        if (v.reversed) {
            apply_reverse(v.left);
            apply_reverse(v.right);
            v.reversed = false;
        }
        if (v.pending) {
            cover(v.left, v.lazy);
            cover(v.right, v.lazy);
            v.pending = false;
            if constexpr (numeric) v.lazy = F{};
        }
    }

    // Split p after k elements, with 0 <= k <= subtree size.
    std::pair<int, int> split(int p, int k) {
        if (!p) return {0, 0};
        push(p);
        auto& v = pool[p];
        int left_size = pool[v.left].size;
        if (k <= left_size) {
            auto [a, b] = split(v.left, k);
            v.left = b;
            pull(p);
            return {a, p};
        }
        auto [a, b] = split(v.right, k - left_size - 1);
        v.right = a;
        pull(p);
        return {p, b};
    }

    // Concatenate disjoint sequences a followed by b and return their new root.
    int merge(int a, int b) {
        if (!a || !b) return a ? a : b;
        if (pool[a].priority >= pool[b].priority) {
            push(a);
            pool[a].right = merge(pool[a].right, b);
            pull(a);
            return a;
        }
        push(b);
        pool[b].left = merge(a, pool[b].left);
        pull(b);
        return b;
    }

    // Sum the first k entries for 0 <= k <= size().
    T prefix(int k) {
        T ans{};
        int p = root;
        while (k) {
            auto& v = pool[p];
            if (k == v.size) return ans + v.total;
            push(p);
            int left_size = pool[v.left].size;
            if (k <= left_size) p = v.left;
            else {
                ans += pool[v.left].total + v.value;
                k -= left_size + 1;
                p = v.right;
            }
        }
        return ans;
    }

    // Fold a nonempty subtree interval. Push tags only on partial coverage,
    // reading each fully covered subtree in the requested order in O(1).
    template<bool Backward>
    T fold(int p, int l, int r) {
        auto& v = pool[p];
        if (l == 0 && r == v.size) {
            if constexpr (Backward) return v.backward;
            else return v.total;
        }
        push(p);
        const int mid = pool[v.left].size;
        if (r <= mid) return fold<Backward>(v.left, l, r);
        if (l > mid) return fold<Backward>(v.right, l - mid - 1, r - mid - 1);
        T result = v.value;
        if (l < mid) {
            T left = fold<Backward>(v.left, l, mid);
            if constexpr (Backward) result = op(result, left);
            else result = op(left, result);
        }
        if (r > mid + 1) {
            T right = fold<Backward>(v.right, 0, r - mid - 1);
            if constexpr (Backward) result = op(right, result);
            else result = op(result, right);
        }
        return result;
    }

public:
    // Build in O(n) from default-constructible value/tag types and optional custom operations.
    // Numeric T must hold intermediate sums. A seed makes priorities reproducible.
    explicit ImplicitTreap(const std::vector<T>& values = {},
                           std::uint64_t seed = std::random_device{}(),
                           T e = T{}, Op operation = Op{}, Map map = Map{}, Compose composition = Compose{})
        : rng(seed), identity(e), op(operation), mapping(map), compose(composition) {
        if constexpr (!numeric) pool[0].total = pool[0].backward = identity;
        pool.reserve(values.size() + 1);
        std::vector<int> stack;
        for (T x : values) {
            int p = make(x);
            while (!stack.empty() && pool[stack.back()].priority < pool[p].priority) {
                pool[p].left = stack.back();
                pull(stack.back());
                stack.pop_back();
            }
            if (!stack.empty()) pool[stack.back()].right = p;
            stack.push_back(p);
        }
        for (auto it = stack.rbegin(); it != stack.rend(); ++it) pull(*it);
        if (!stack.empty()) root = stack.front();
    }

    // Return the sequence length in O(1).
    int size() const { return pool[root].size; }

    // Read the value at 0 <= i < size().
    T at(int i) {
        assert(0 <= i && i < size());
        int p = root;
        for (;;) {
            push(p);
            const auto& v = pool[p];
            int left_size = pool[v.left].size;
            if (i == left_size) return v.value;
            if (i < left_size) p = v.left;
            else {
                i -= left_size + 1;
                p = v.right;
            }
        }
    }

    // Insert x before 0 <= i <= size(). Use size() to append.
    void insert(int i, T x) {
        assert(0 <= i && i <= size());
        int p = make(x);
        auto [a, b] = split(root, i);
        root = merge(merge(a, p), b);
    }

    // Delete [l, r) and recycle its nodes in expected O(log n + r-l).
    void erase(int l, int r) {
        assert(0 <= l && l <= r && r <= size());
        auto [a, tail] = split(root, l);
        auto [mid, b] = split(tail, r - l);
        release(mid);
        root = merge(a, b);
    }

    // Remove and return the value at a valid zero-based position.
    T pop(int i) {
        T value = at(i);
        erase(i, i + 1);
        return value;
    }

    // Reverse entries in [l, r) in expected O(log n).
    void reverse(int l, int r) {
        assert(0 <= l && l <= r && r <= size());
        auto [a, tail] = split(root, l);
        auto [mid, b] = split(tail, r - l);
        apply_reverse(mid);
        root = merge(merge(a, mid), b);
    }

    // In numeric mode add delta to every element of [l, r) in expected O(log n).
    void range_add(int l, int r, T delta) {
        static_assert(numeric, "Use apply() for a custom action");
        apply(l, r, delta);
    }

    // Apply a uniform tag to [l, r) in expected O(log n). Numeric tags add by default.
    void apply(int l, int r, const F& f) {
        static_assert(numeric || mapped, "Provide a mapping and composition to use lazy tags");
        assert(0 <= l && l <= r && r <= size());
        if (l == r) return;
        auto [a, tail] = split(root, l);
        auto [mid, b] = split(tail, r - l);
        cover(mid, f);
        root = merge(merge(a, mid), b);
    }

    // Sum [l, r) without splitting the sequence in expected O(log n).
    T range_sum(int l, int r) {
        static_assert(numeric, "Use prod() for a custom fold");
        assert(0 <= l && l <= r && r <= size());
        return prefix(r) - prefix(l);
    }

    // Fold [l, r) in expected O(log n), from the right if backward is true.
    T prod(int l, int r, bool backward = false) {
        assert(0 <= l && l <= r && r <= size());
        if constexpr (numeric) {
            return range_sum(l, r);
        } else {
            if (l == r) return identity;
            if (l == 0 && r == size()) return backward ? pool[root].backward : pool[root].total;
            auto [a, tail] = split(root, l);
            auto [mid, b] = split(tail, r - l);
            T result = backward ? pool[mid].backward : pool[mid].total;
            root = merge(merge(a, mid), b);
            return result;
        }
    }

    // Fold [l, r) from right to left without changing the sequence.
    T reverse_prod(int l, int r) { return prod(l, r, true); }

    // Fold [l,r) without splitting or merging in expected O(log n). Set
    // backward for a right-to-left fold. Numeric sums use two prefix queries.
    T prod_direct(int l, int r, bool backward = false) {
        assert(0 <= l && l <= r && r <= size());
        if constexpr (numeric) {
            return range_sum(l, r);
        } else {
            if (l == r) return identity;
            return backward ? fold<true>(root, l, r) : fold<false>(root, l, r);
        }
    }

    // Materialize entries in order in O(n), applying pending tags.
    std::vector<T> values() {
        std::vector<T> result;
        result.reserve(size());
        std::vector<int> stack;
        int p = root;
        while (p || !stack.empty()) {
            while (p) {
                push(p);
                stack.push_back(p);
                p = pool[p].left;
            }
            p = stack.back();
            stack.pop_back();
            result.push_back(pool[p].value);
            p = pool[p].right;
        }
        return result;
    }
};

// Build a reversible sequence for associative op with identity e. No lazy updates.
template<class T, class Op>
auto make_implicit_treap(const std::vector<T>& values, T e, Op op,
                         std::uint64_t seed = std::random_device{}()) {
    return ImplicitTreap<T, Op, std::nullptr_t>(values, seed, e, op);
}

// Build a reversible sequence with uniform actions. mapping(f, fold, len) must distribute
// over op and commute with reversal. compose(f,g) applies g before f. Specify tag type F.
template<class F, class T, class Op, class Map, class Compose>
auto make_implicit_treap(const std::vector<T>& values, T e, Op op, Map map, Compose compose,
                         std::uint64_t seed = std::random_device{}()) {
    return ImplicitTreap<T, Op, F, Map, Compose>(values, seed, e, op, map, compose);
}

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_IMPLICIT_TREAP_HPP
