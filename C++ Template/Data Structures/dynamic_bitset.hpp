#ifndef CP_DATA_STRUCTURES_DYNAMIC_BITSET_HPP
#define CP_DATA_STRUCTURES_DYNAMIC_BITSET_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

// Packed bits with O(1) indexed access and O(ceil(n/64)) whole-set operations.
class DynamicBitset {
    using U = std::uint64_t;
    std::size_t n;
    std::vector<U> data;

    // Clear padding above the last logical bit after a bulk update.
    void trim() {
        if (n % 64) data.back() &= (U{1} << (n % 64)) - 1;
    }

    // Fuse the binary operation and the population count in one scan.
    template<bool UseXor>
    std::size_t combined_count(const DynamicBitset& rhs) const {
        const auto common = std::min(data.size(), rhs.data.size());
        std::size_t total = 0;
        for (std::size_t i = 0; i < common; ++i) {
            const U word = UseXor ? (data[i] ^ rhs.data[i]) : (data[i] | rhs.data[i]);
            total += __builtin_popcountll(word);
        }
        const auto& longer = data.size() > rhs.data.size() ? data : rhs.data;
        for (std::size_t i = common; i < longer.size(); ++i)
            total += __builtin_popcountll(longer[i]);
        return total;
    }

    enum class ShiftOp { Assign, Union, Intersect };

    // Store a shifted word or combine it with the original destination word.
    template<ShiftOp Op>
    static void store(U& dest, U shifted) {
        if constexpr (Op == ShiftOp::Union) dest |= shifted;
        else if constexpr (Op == ShiftOp::Intersect) dest &= shifted;
        else dest = shifted;
    }

    // Read source words before overwriting them. Handle whole-word shifts
    // separately to avoid shifts by 64 and branches in the inner loop.
    template<ShiftOp Op, bool Right>
    DynamicBitset& shift_in_place(std::size_t shift) {
        if (!shift) return *this;
        if (shift >= n) {
            if constexpr (Op != ShiftOp::Union) reset();
            return *this;
        }
        const auto words = shift / 64, bits = shift % 64;
        const auto limit = data.size() - words;
        if constexpr (Right) {
            if (bits) {
                for (std::size_t i = 0; i + 1 < limit; ++i) {
                    const auto j = i + words;
                    store<Op>(data[i], (data[j] >> bits) | (data[j + 1] << (64 - bits)));
                }
                store<Op>(data[limit - 1], data.back() >> bits);
            } else {
                for (std::size_t i = 0; i < limit; ++i) store<Op>(data[i], data[i + words]);
            }
            if constexpr (Op != ShiftOp::Union) std::fill(data.begin() + limit, data.end(), U{0});
        } else {
            if (bits) {
                for (std::size_t i = data.size(); i-- > words + 1;) {
                    const auto j = i - words;
                    store<Op>(data[i], (data[j] << bits) | (data[j - 1] >> (64 - bits)));
                }
                store<Op>(data[words], data[0] << bits);
            } else {
                for (std::size_t i = data.size(); i-- > words;) store<Op>(data[i], data[i - words]);
            }
            if constexpr (Op != ShiftOp::Union) std::fill(data.begin(), data.begin() + words, U{0});
            trim();
        }
        return *this;
    }

public:
    // Allocate size zero bits. Position zero is the least significant bit.
    explicit DynamicBitset(std::size_t size = 0) : n(size), data(n / 64 + (n % 64 != 0)) {}

    // Return the number of logical positions, including zero bits.
    std::size_t size() const { return n; }

    // Read the bit at 0 <= i < size().
    bool operator[](std::size_t i) const {
        assert(i < n);
        return (data[i / 64] >> (i % 64)) & 1;
    }

    // Assign a bit at i < size(), defaulting to one.
    void set(std::size_t i, bool value = true) {
        assert(i < n);
        U mask = U{1} << (i % 64);
        if (value) data[i / 64] |= mask;
        else data[i / 64] &= ~mask;
    }

    // Toggle the bit at i < size().
    void flip(std::size_t i) {
        assert(i < n);
        data[i / 64] ^= U{1} << (i % 64);
    }

    // Reset all bits to zero without changing the width.
    void reset() { std::fill(data.begin(), data.end(), U{0}); }

    // Set every logical position to one.
    void set_all() {
        std::fill(data.begin(), data.end(), ~U{0});
        trim();
    }

    // Keep the low bits and fill newly added high bits with zeros.
    void resize(std::size_t size) {
        data.resize(size / 64 + (size % 64 != 0));
        n = size;
        trim();
    }

    // Count all set bits.
    std::size_t count() const {
        std::size_t result = 0;
        for (U v : data) result += __builtin_popcountll(v);
        return result;
    }

    // Return whether at least one logical bit is set.
    bool any() const {
        for (U v : data) if (v) return true;
        return false;
    }

    // Return whether all logical bits are set, including true at width zero.
    bool all() const { return count() == n; }

    // Return the least set position, or size() if no bit is set.
    std::size_t find_first() const {
        for (std::size_t i = 0; i < data.size(); ++i)
            if (data[i]) return 64 * i + __builtin_ctzll(data[i]);
        return n;
    }

    // Return the greatest set position, or size() if no bit is set.
    std::size_t find_last() const {
        for (std::size_t i = data.size(); i-- > 0;)
            if (data[i]) return 64 * i + 63 - __builtin_clzll(data[i]);
        return n;
    }

    // Return the width-preserving binary representation with the highest bit first.
    std::string to_string() const {
        std::string result(n, '0');
        for (std::size_t i = 0; i < n; ++i) if ((*this)[i]) result[n - i - 1] = '1';
        return result;
    }

    // Intersect in place, retaining the current width and clearing unmatched positions.
    DynamicBitset& operator&=(const DynamicBitset& rhs) {
        auto common = std::min(data.size(), rhs.data.size());
        for (std::size_t i = 0; i < common; ++i) data[i] &= rhs.data[i];
        std::fill(data.begin() + common, data.end(), U{0});
        return *this;
    }

    // Union in place, extending to the larger width if necessary.
    DynamicBitset& operator|=(const DynamicBitset& rhs) {
        if (rhs.n > n) resize(rhs.n);
        for (std::size_t i = 0; i < rhs.data.size(); ++i) data[i] |= rhs.data[i];
        return *this;
    }

    // XOR in place, extending to the larger width if necessary.
    DynamicBitset& operator^=(const DynamicBitset& rhs) {
        if (rhs.n > n) resize(rhs.n);
        for (std::size_t i = 0; i < rhs.data.size(); ++i) data[i] ^= rhs.data[i];
        return *this;
    }

    // Return the intersection at the shorter width.
    DynamicBitset operator&(const DynamicBitset& rhs) const {
        DynamicBitset result(std::min(n, rhs.n));
        for (std::size_t i = 0; i < result.data.size(); ++i) result.data[i] = data[i] & rhs.data[i];
        return result;
    }

    // Return the union at the longer width.
    DynamicBitset operator|(const DynamicBitset& rhs) const {
        DynamicBitset result(*this);
        result |= rhs;
        return result;
    }

    // Return the symmetric difference at the longer width.
    DynamicBitset operator^(const DynamicBitset& rhs) const {
        DynamicBitset result(*this);
        result ^= rhs;
        return result;
    }

    // Return the complement within the current width.
    DynamicBitset operator~() const {
        DynamicBitset result(*this);
        for (U& v : result.data) v = ~v;
        result.trim();
        return result;
    }

    // Count shared ones without allocating a result bitset.
    std::size_t and_count(const DynamicBitset& rhs) const {
        std::size_t total = 0, common = std::min(data.size(), rhs.data.size());
        for (std::size_t i = 0; i < common; ++i)
            total += __builtin_popcountll(data[i] & rhs.data[i]);
        return total;
    }

    // Count ones in the union with implicit high zeros for the shorter input.
    std::size_t or_count(const DynamicBitset& rhs) const {
        return combined_count<false>(rhs);
    }

    // Count differing positions with implicit high zeros for the shorter input.
    std::size_t xor_count(const DynamicBitset& rhs) const {
        return combined_count<true>(rhs);
    }

    // Shift left in place, dropping all bits that reach position n or higher.
    DynamicBitset& operator<<=(std::size_t shift) {
        return shift_in_place<ShiftOp::Assign, false>(shift);
    }

    // Shift right in place, discarding low bits and filling with high zeros.
    DynamicBitset& operator>>=(std::size_t shift) {
        return shift_in_place<ShiftOp::Assign, true>(shift);
    }

    // Apply b |= b << shift for subset-sum DP in one pass with O(1) extra space.
    DynamicBitset& shift_or(std::size_t shift) {
        return shift_in_place<ShiftOp::Union, false>(shift);
    }

    // Apply b |= b >> shift in one pass, preserving the original width.
    DynamicBitset& shift_or_right(std::size_t shift) {
        return shift_in_place<ShiftOp::Union, true>(shift);
    }

    // Apply b &= b << shift in one pass, retaining pairs of set bits shift apart.
    DynamicBitset& shift_and(std::size_t shift) {
        return shift_in_place<ShiftOp::Intersect, false>(shift);
    }

    // Return a left-shifted copy of the same width.
    DynamicBitset operator<<(std::size_t shift) const {
        DynamicBitset result(*this);
        result <<= shift;
        return result;
    }

    // Return a right-shifted copy of the same width.
    DynamicBitset operator>>(std::size_t shift) const {
        DynamicBitset result(*this);
        result >>= shift;
        return result;
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_DYNAMIC_BITSET_HPP
