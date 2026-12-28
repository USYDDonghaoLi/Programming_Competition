#ifndef CP_DATA_STRUCTURES_BIT_OPERATIONS_HPP
#define CP_DATA_STRUCTURES_BIT_OPERATIONS_HPP
#include <cstdint>
#include <vector>

namespace cp {

// Count one bits in any unsigned 64-bit word.
inline int popcount(std::uint64_t x) { return __builtin_popcountll(x); }

// Return whether x is a positive power of two.
inline bool is_power_of_two(std::uint64_t x) { return x && !(x & (x - 1)); }

// Return the number of low zero bits, using 64 for the all-zero word.
inline int count_trailing_zeros(std::uint64_t x) { return x ? __builtin_ctzll(x) : 64; }

// Return the largest power of two at most x, or zero for x == 0.
inline std::uint64_t highest_power_of_two(std::uint64_t x) {
    return x ? std::uint64_t{1} << (63 - __builtin_clzll(x)) : 0;
}

// Visit submasks in descending order with O(1) extra space, optionally including zero.
template<class Visit>
void for_each_submask(std::uint64_t mask, Visit visit, bool include_empty = false) {
    for (auto s = mask; s; s = (s - 1) & mask) visit(s);
    if (include_empty) visit(std::uint64_t{0});
}

// Materialize descending submasks when 2^popcount(mask) entries fit in memory.
inline std::vector<std::uint64_t> enumerate_subsets(std::uint64_t mask, bool include_empty = false) {
    std::vector<std::uint64_t> result;
    for (auto s = mask; s; s = (s - 1) & mask) result.push_back(s);
    if (include_empty) result.push_back(0);
    return result;
}

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_BIT_OPERATIONS_HPP
