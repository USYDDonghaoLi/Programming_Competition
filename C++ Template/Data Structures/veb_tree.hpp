#ifndef CP_DATA_STRUCTURES_VEB_TREE_HPP
#define CP_DATA_STRUCTURES_VEB_TREE_HPP
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cp {

// Sparse van Emde Boas set for unsigned keys. Expected O(log log U) operations
// with hash lookups, where U = 2^bits. Node IDs must fit a signed 32-bit int.
class VEBTree {
    using U = std::uint64_t;
    struct Node {
        U lo = std::numeric_limits<U>::max(), hi = 0;
        int summary = 0;
    };
    int width, free_head = 0;
    std::vector<Node> pool{Node{}, Node{}};
    std::unordered_map<U, int> clusters;

    // Return whether p is empty. The sentinel has lo > hi, allowing all 64-bit keys.
    bool empty(int p) const { return pool[p].lo > pool[p].hi; }

    // Pack a node ID and the high at most 32 bits of a key into a unique edge ID.
    static U edge(int p, U high) { return (U(p) << 32) | high; }

    // Return the child cluster of p for high, or zero for an absent edge.
    int child(int p, U high) const {
        auto it = clusters.find(edge(p, high));
        return it == clusters.end() ? 0 : it->second;
    }

    // Allocate an empty child or summary, reusing a released node when possible.
    int allocate() {
        if (!free_head) {
            pool.emplace_back();
            return static_cast<int>(pool.size()) - 1;
        }
        int p = free_head;
        free_head = pool[p].summary;
        pool[p] = Node{};
        return p;
    }

    // Recycle an empty, detached node.
    void release(int p) {
        pool[p].summary = free_head;
        free_head = p;
    }

    // Insert x into a b-bit subtree and report whether a new key was added.
    bool add(int p, int b, U x) {
        if (empty(p)) {
            pool[p].lo = pool[p].hi = x;
            return true;
        }
        if (x == pool[p].lo || x == pool[p].hi) return false;
        if (x < pool[p].lo) std::swap(pool[p].lo, x);
        if (b > 1) {
            int shift = b / 2;
            U high = x >> shift, low = x & ((U{1} << shift) - 1);
            int q = child(p, high);
            if (!q) {
                q = allocate();
                clusters.emplace(edge(p, high), q);
                if (!pool[p].summary) {
                    int s = allocate();
                    pool[p].summary = s;
                }
                add(pool[p].summary, b - shift, high);
            }
            if (!add(q, shift, low)) return false;
        }
        pool[p].hi = std::max(pool[p].hi, x);
        return true;
    }

    // Delete one existing key or leave the b-bit subtree unchanged if absent.
    bool remove(int p, int b, U x) {
        auto& v = pool[p];
        if (x < v.lo || x > v.hi) return false;
        if (v.lo == v.hi) {
            v = Node{};
            return true;
        }
        if (b == 1) {
            v.lo = v.hi = 1 - x;
            return true;
        }
        int shift = b / 2;
        if (x == v.lo) {
            U h = pool[v.summary].lo;
            v.lo = x = (h << shift) | pool[child(p, h)].lo;
        }
        U high = x >> shift;
        int q = child(p, high);
        if (!q || !remove(q, shift, x & ((U{1} << shift) - 1))) return false;
        if (empty(q)) {
            clusters.erase(edge(p, high));
            release(q);
            remove(v.summary, b - shift, high);
            if (empty(v.summary)) {
                release(v.summary);
                v.summary = 0;
                v.hi = v.lo;
                return true;
            }
        }
        if (x == v.hi) {
            U h = pool[v.summary].hi;
            v.hi = (h << shift) | pool[child(p, h)].hi;
        }
        return true;
    }

    // Return the strict successor (up=true) or predecessor of x in a b-bit subtree.
    std::optional<U> neighbor(int p, int b, U x, bool up) const {
        const auto& v = pool[p];
        if (empty(p) || (up ? x >= v.hi : x <= v.lo)) return std::nullopt;
        if (up ? x < v.lo : x > v.hi) return up ? v.lo : v.hi;
        if (b == 1) return up ? v.hi : v.lo;
        int shift = b / 2;
        U high = x >> shift, low = x & ((U{1} << shift) - 1);
        int q = child(p, high);
        if (q && (up ? low < pool[q].hi : low > pool[q].lo))
            return (high << shift) | *neighbor(q, shift, low, up);
        auto next = neighbor(v.summary, b - shift, high, up);
        if (!next) return v.lo;
        const auto& dest = pool[child(p, *next)];
        return (*next << shift) | (up ? dest.lo : dest.hi);
    }

public:
    // Start an empty set for 1 <= bits <= 64, allocating clusters only as needed.
    explicit VEBTree(int bits = 32) : width(bits) { assert(1 <= bits && bits <= 64); }

    // Insert an unsigned key fitting the universe, returning false for duplicates.
    bool insert(U x) {
        assert(width == 64 || !(x >> width));
        return add(1, width, x);
    }

    // Remove x and report whether it was present.
    bool erase(U x) { return remove(1, width, x); }

    // Return whether the set contains x.
    bool contains(U x) const {
        int p = 1, b = width;
        while (p && pool[p].lo <= x && x <= pool[p].hi) {
            if (x == pool[p].lo || x == pool[p].hi) return true;
            b /= 2;
            p = child(p, x >> b);
            x &= (U{1} << b) - 1;
        }
        return false;
    }

    // Return the smallest key in O(1), or nullopt for an empty set.
    std::optional<U> minimum() const {
        if (empty(1)) return std::nullopt;
        return pool[1].lo;
    }

    // Return the greatest key in O(1), or nullopt for an empty set.
    std::optional<U> maximum() const {
        if (empty(1)) return std::nullopt;
        return pool[1].hi;
    }

    // Return the smallest key strictly above x, or nullopt if absent.
    std::optional<U> successor(U x) const { return neighbor(1, width, x, true); }

    // Return the greatest key strictly below x, or nullopt if absent.
    std::optional<U> predecessor(U x) const { return neighbor(1, width, x, false); }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_VEB_TREE_HPP
