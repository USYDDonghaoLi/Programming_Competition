#ifndef CP_DATA_STRUCTURES_XOR_BASIS_HPP
#define CP_DATA_STRUCTURES_XOR_BASIS_HPP
#include <algorithm>
#include <array>
#include <cassert>
#include <type_traits>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace cp {

// A basis of unsigned 64-bit subset XORs. Witnesses require only one word per pivot.
class XorBasis {
    using U = std::uint64_t;
    std::array<U, 64> vectors{}, masks{};
    std::array<int, 64> source{};
    int dimension = 0;
    long long next_index = 0;

public:
    // Insert x at a fresh input index (automatic if negative). Return true if independent.
    bool add(U x, int index = -1) {
        if (index < 0) {
            if (next_index > std::numeric_limits<int>::max())
                throw std::overflow_error("No further automatic indices fit in int");
            index = static_cast<int>(next_index);
        }
        next_index = std::max(next_index, index + 1LL);
        U mask = 0;
        while (x) {
            int i = 63 - __builtin_clzll(x);
            if (!vectors[i]) {
                vectors[i] = x;
                masks[i] = mask | (U{1} << dimension);
                source[dimension++] = index;
                return true;
            }
            x ^= vectors[i];
            mask ^= masks[i];
        }
        return false;
    }

    // Return the number of independent inputs. There are 2^rank distinct subset XORs.
    int rank() const { return dimension; }

    // Return the smallest x XOR subset value in O(64).
    U reduce(U x) const {
        for (int i = 63; i >= 0; --i) x = std::min(x, x ^ vectors[i]);
        return x;
    }

    // Return whether some subset, possibly empty, has XOR x in O(64).
    bool can_make(U x) const { return reduce(x) == 0; }

    // Return sorted input indices producing XOR x, or nullopt if unreachable.
    std::optional<std::vector<int>> indices(U x) const {
        U mask = 0;
        while (x) {
            int i = 63 - __builtin_clzll(x);
            if (!vectors[i]) return std::nullopt;
            x ^= vectors[i];
            mask ^= masks[i];
        }
        std::vector<int> result;
        for (; mask; mask &= mask - 1) result.push_back(source[__builtin_ctzll(mask)]);
        std::sort(result.begin(), result.end());
        return result;
    }

    // Return the zero-based kth smallest distinct subset XOR (zero included), or nullopt.
    std::optional<U> kth_smallest(U k) const {
        if (dimension < 64 && k >= (U{1} << dimension)) return std::nullopt;
        U x = 0;
        int remaining = dimension;
        for (int i = 63; i >= 0; --i) {
            if (!vectors[i]) continue;
            if (((x >> i) ^ (k >> --remaining)) & 1) x ^= vectors[i];
        }
        return x;
    }

    // Return the zero-based kth largest distinct subset XOR in O(64), or nullopt.
    std::optional<U> kth_largest(U k) const {
        U last = dimension == 64 ? ~U{0} : (U{1} << dimension) - 1;
        if (k > last) return std::nullopt;
        return kth_smallest(last - k);
    }
};

// Insert a prefix ending before r, then use min_position=l for the range [l,r).
// For a tree, copy the parent's basis and add the vertex value at its depth.
// Smaller widths reduce the memory required for many snapshots.
template<int Bits = 64>
class PositionXorBasis {
    static_assert(Bits >= 1 && Bits <= 64, "Use a width from 1 to 64");
    using U = std::conditional_t<(Bits <= 32), std::uint32_t, std::uint64_t>;
    std::array<U, Bits> rows{};
    std::array<int, Bits> positions{};

public:
    // Insert a Bits-wide value at a nonnegative index or depth in O(Bits).
    // Return whether total rank increased. Dependent inputs may still improve suffix spans.
    bool add(std::uint64_t value, int position) {
        assert(position >= 0 && value <= (~std::uint64_t{0} >> (64 - Bits)));
        U x = static_cast<U>(value);
        while (x) {
            int i = 63 - __builtin_clzll(x);
            if (!rows[i]) {
                rows[i] = x;
                positions[i] = position;
                return true;
            }
            if (position > positions[i]) {
                std::swap(x, rows[i]);
                std::swap(position, positions[i]);
            }
            x ^= rows[i];
        }
        return false;
    }

    // Return the rank of inputs at positions >= min_position in O(Bits).
    int rank(int min_position = 0) const {
        int count = 0;
        for (int i = 0; i < Bits; ++i)
            if (rows[i] && positions[i] >= min_position) ++count;
        return count;
    }

    // Check whether x is a subset XOR using positions >= min_position in O(Bits).
    bool can_make(std::uint64_t x, int min_position = 0) const {
        while (x) {
            int i = 63 - __builtin_clzll(x);
            if (i >= Bits || !rows[i] || positions[i] < min_position) return false;
            x ^= rows[i];
        }
        return true;
    }

    // Maximize x XOR a subset of positions >= min_position in O(Bits).
    std::uint64_t max_xor(std::uint64_t x = 0, int min_position = 0) const {
        for (int i = Bits - 1; i >= 0; --i)
            if (positions[i] >= min_position) x = std::max(x, x ^ rows[i]);
        return x;
    }

    // Merge eligible rows from another basis in O(Bits^2), retaining their positions.
    void merge(const PositionXorBasis& other, int min_position = 0) {
        for (int i = 0; i < Bits; ++i)
            if (other.rows[i] && other.positions[i] >= min_position)
                add(other.rows[i], other.positions[i]);
    }

    // For root-to-vertex bases, pass the LCA depth to obtain the inclusive path span.
    // Each endpoint includes the LCA, which does not change the span. O(Bits^2).
    PositionXorBasis path(const PositionXorBasis& other, int lca_depth) const {
        PositionXorBasis result;
        result.merge(*this, lca_depth);
        result.merge(other, lca_depth);
        return result;
    }

    // Answer (l,r,x) queries on [l,r) in input order using a single running basis.
    // Values must fit Bits. O((n+q)*Bits) time, O(n+q+Bits) storage including buckets.
    template<class T>
    static std::vector<bool> range_can_make(
        const std::vector<T>& values,
        const std::vector<std::tuple<int,int,std::uint64_t>>& queries) {
        const int q = static_cast<int>(queries.size());
        std::vector<bool> result(q);
        if (!q) return result;
        int end = 0;
        for (const auto& query : queries) end = std::max(end, std::get<1>(query));
        assert(static_cast<std::size_t>(end) <= values.size());
        std::vector<int> heads(static_cast<std::size_t>(end)+1,-1), next(q);
        for (int i = 0; i < q; ++i) {
            const int r = std::get<1>(queries[i]);
            assert(0 <= std::get<0>(queries[i]) && std::get<0>(queries[i]) <= r);
            next[i] = heads[r];
            heads[r] = i;
        }
        PositionXorBasis basis;
        int rank = 0, last = 0, full = -1;
        constexpr auto mask = ~std::uint64_t{0} >> (64 - Bits);
        for (int r = 0; r <= end; ++r) {
            if (r) rank += basis.add(values[r-1], r-1);
            if (heads[r] == -1) continue;
            // All Bits pivots together span every in-range target. Their
            // positions only increase, so an older minimum remains valid.
            // Refresh at most once per Bits insertions for O(n) extra work.
            if (rank == Bits && r - last >= Bits) {
                full = *std::min_element(basis.positions.begin(), basis.positions.end());
                last = r;
            }
            for (int i = heads[r]; i != -1; i = next[i]) {
                const auto& [l, right, x] = queries[i];
                result[i] = x <= mask && (l <= full || basis.can_make(x,l));
            }
        }
        return result;
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_XOR_BASIS_HPP
