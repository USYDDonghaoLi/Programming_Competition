#ifndef CP_STRING_STRING_HASH_HPP
#define CP_STRING_STRING_HASH_HPP

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace cp {

class StringHash {
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    Word mod_;
    std::vector<Word> powers_, prefix_;

public:
    // Hash bytes as unsigned values minus 96 with positive modulus in O(n).
    // Use the same base and modulus for cross-string comparisons.
    explicit StringHash(std::string_view s, Word base = 131, Word mod = 1000000007)
        : mod_(mod), powers_(s.size() + 1), prefix_(s.size() + 1) {
        if (!mod) throw std::invalid_argument("Modulus must be positive");
        powers_[0] = 1 % mod;
        base %= mod;
        const Word offset = mod - 96 % mod;
        for (std::size_t i = 0; i < s.size(); ++i) {
            powers_[i + 1] = static_cast<Word>(Wide(powers_[i]) * base % mod);
            prefix_[i + 1] = static_cast<Word>(
                (Wide(prefix_[i]) * base + offset + static_cast<unsigned char>(s[i])) % mod);
        }
    }

    // Return the normalized hash of [l, r) in O(1) for 0 <= l <= r <= n.
    Word get_hash(std::size_t l, std::size_t r) const {
        assert(l <= r && r < prefix_.size());
        const Word removed = static_cast<Word>(Wide(prefix_[l]) * powers_[r - l] % mod_);
        return prefix_[r] >= removed ? prefix_[r] - removed : mod_ - (removed - prefix_[r]);
    }

    // Compare two valid half-open slices in O(1). Hash collisions are possible.
    bool is_substring_equal(std::size_t l1, std::size_t r1, std::size_t l2, std::size_t r2) const {
        return r1 - l1 == r2 - l2 && get_hash(l1, r1) == get_hash(l2, r2);
    }
};

}  // namespace cp

#endif  // CP_STRING_STRING_HASH_HPP
