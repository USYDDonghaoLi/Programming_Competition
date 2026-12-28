#ifndef CP_DATA_STRUCTURES_BINARY_TRIE_HPP
#define CP_DATA_STRUCTURES_BINARY_TRIE_HPP
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace cp {

// Groups independent multisets share a single prefix tree and one lazy XOR mask.
// Keys fit Bits bits, IDs and total multiplicity fit int. Group indices start at 0.
template<int Bits = 32, int Groups = 1>
class BinaryTrie {
    static_assert(Bits >= 1 && Bits <= 64, "Use a width from 1 to 64");
    static_assert(Groups >= 1, "At least one group is needed");
    using U = std::uint64_t;
    static constexpr U mask = std::numeric_limits<U>::max() >> (64 - Bits);
    static constexpr int total = Groups == 1 ? 0 : Groups;
    struct Node {
        int child[2]{};
        int count[total + 1]{};
    };
    std::vector<Node> nodes;
    int free_head = 0;
    U tag = 0;

    // Allocate a fresh node in O(Groups) or recycle a fully emptied one in O(1).
    int allocate() {
        if (!free_head) {
            nodes.emplace_back();
            return static_cast<int>(nodes.size() - 1);
        }
        const int id = free_head;
        free_head = nodes[id].child[0];
        nodes[id].child[0] = 0;
        return id;
    }

    // Adjust the selected group and the all-groups count at one live node.
    void change(int node, int group, int delta) {
        nodes[node].count[group] += delta;
        if constexpr (Groups > 1) nodes[node].count[total] += delta;
    }

public:
    // Start empty. Optionally reserve nodes to avoid vector growth during bulk inserts.
    explicit BinaryTrie(std::size_t reserve_nodes = 0) {
        nodes.reserve(reserve_nodes);
        nodes.emplace_back();
    }

    // Bound the number of live nodes, including the root, for at most keys
    // distinct keys across all groups. Each depth d has at most min(keys, 2^d)
    // prefixes. Throw if the bound cannot fit size_t.
    static constexpr std::size_t node_bound(std::size_t keys) {
        std::size_t bound = 1, level = 1;
        for (int d = 0; d < Bits; ++d) {
            level = level > keys / 2 ? keys : level * 2;
            if (level > std::numeric_limits<std::size_t>::max() - bound)
                throw std::length_error("Trie node bound exceeds size_t");
            bound += level;
        }
        return bound;
    }

    // Optionally reserve for a peak number of distinct live keys, ignoring copies.
    // The bound must fit the int node IDs. Existing keys and the XOR tag are kept.
    void reserve_keys(std::size_t keys) {
        const std::size_t bound = node_bound(keys);
        if (bound - 1 > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("Trie node bound exceeds the node ID range");
        nodes.reserve(bound);
    }

    // Return the number of copies in one group in O(1).
    int size(int group = 0) const {
        assert(0 <= group && group < Groups);
        return nodes[0].count[group];
    }

    // Return the number of copies across all groups in O(1).
    int total_size() const { return nodes[0].count[total]; }

    // Apply a Bits-wide mask to every current key in every group in O(1).
    void xor_all(U value) {
        assert((value & ~mask) == 0);
        tag ^= value;
    }

    // Add one current key to group in amortized O(Bits) for fixed Groups.
    void insert(U x, int group = 0) {
        assert((x & ~mask) == 0 && 0 <= group && group < Groups);
        x ^= tag;
        int p = 0;
        change(p, group, 1);
        for (int i = Bits - 1; i >= 0; --i) {
            const int b = (x >> i) & 1;
            if (!nodes[p].child[b]) {
                const int id = allocate();
                nodes[p].child[b] = id;
            }
            p = nodes[p].child[b];
            change(p, group, 1);
        }
    }

    // Return multiplicity of current key x in group in O(Bits).
    int count(U x, int group = 0) const {
        assert(0 <= group && group < Groups);
        if (x & ~mask) return 0;
        x ^= tag;
        int p = 0;
        for (int i = Bits - 1; i >= 0; --i) {
            p = nodes[p].child[(x >> i) & 1];
            if (!p) return 0;
        }
        return nodes[p].count[group];
    }

    // Remove one current copy in group, returning false if absent, in O(Bits).
    bool erase(U x, int group = 0) {
        assert(0 <= group && group < Groups);
        if (x & ~mask) return false;
        x ^= tag;
        std::array<int, Bits + 1> path{};
        for (int d = 0; d < Bits; ++d) {
            const int b = (x >> (Bits - 1 - d)) & 1;
            path[d + 1] = nodes[path[d]].child[b];
            if (!path[d + 1]) return false;
        }
        if (!nodes[path[Bits]].count[group]) return false;
        for (int d = Bits; d > 0; --d) {
            const int p = path[d];
            change(p, group, -1);
            if (!nodes[p].count[total]) {
                nodes[path[d - 1]].child[(x >> (Bits - d)) & 1] = 0;
                nodes[p].child[0] = free_head;
                free_head = p;
            }
        }
        change(0, group, -1);
        return true;
    }

    // Return the zero-based kth smallest (x XOR key) in group in O(Bits).
    // Require 0 <= k < size(group). Repeated keys occupy separate ranks.
    U kth_xor(U x, int k, int group = 0) const {
        assert(0 <= k && k < size(group));
        U result = x & ~mask;
        x ^= tag;
        int p = 0;
        for (int i = Bits - 1; i >= 0; --i) {
            const int b = (x >> i) & 1;
            const int same = nodes[p].child[b];
            const int smaller = same ? nodes[same].count[group] : 0;
            if (k < smaller) {
                p = same;
            } else {
                k -= smaller;
                p = nodes[p].child[b ^ 1];
                result |= U(1) << i;
            }
        }
        return result;
    }

    // Return the current stored key producing kth_xor(x, k, group) in O(Bits).
    U kth_key(U x, int k, int group = 0) const { return x ^ kth_xor(x, k, group); }

    // Return the minimum XOR value in a nonempty group in O(Bits).
    U min_xor(U x, int group = 0) const { return kth_xor(x, 0, group); }

    // Return the maximum XOR value in a nonempty group in O(Bits).
    U max_xor(U x, int group = 0) const { return kth_xor(x, size(group) - 1, group); }

    // Return the key minimizing XOR with x in a nonempty group in O(Bits).
    U min_key(U x, int group = 0) const { return x ^ min_xor(x, group); }

    // Return the key maximizing XOR with x in a nonempty group in O(Bits).
    U max_key(U x, int group = 0) const { return x ^ max_xor(x, group); }

    // Count group copies with (x XOR key) < limit in O(Bits), including wider query words.
    int count_xor_less(U x, U limit, int group = 0) const {
        assert(0 <= group && group < Groups);
        if ((x & ~mask) != (limit & ~mask)) return x < limit ? size(group) : 0;
        x ^= tag;
        int p = 0, ans = 0;
        for (int i = Bits - 1; i >= 0; --i) {
            int b = (x >> i) & 1;
            if ((limit >> i) & 1) {
                const int same = nodes[p].child[b];
                if (same) ans += nodes[same].count[group];
                b ^= 1;
            }
            p = nodes[p].child[b];
            if (!p) break;
        }
        return ans;
    }

    // Count group copies with (x XOR key) <= limit in O(Bits).
    int count_xor_leq(U x, U limit, int group = 0) const {
        return limit == std::numeric_limits<U>::max() ? size(group) : count_xor_less(x, limit + 1, group);
    }

    // Count group copies with (x XOR key) > limit in O(Bits).
    int count_xor_greater(U x, U limit, int group = 0) const {
        return size(group) - count_xor_leq(x, limit, group);
    }

    // Count group copies with (x XOR key) >= limit in O(Bits).
    int count_xor_geq(U x, U limit, int group = 0) const {
        return size(group) - count_xor_less(x, limit, group);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_BINARY_TRIE_HPP
