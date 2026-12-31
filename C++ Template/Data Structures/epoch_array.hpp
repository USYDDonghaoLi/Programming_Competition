#ifndef CP_DATA_STRUCTURES_EPOCH_ARRAY_HPP
#define CP_DATA_STRUCTURES_EPOCH_ARRAY_HPP
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace cp {
// Reusable zero-based counters. Choose a narrow Stamp only for frequent sparse resets.
template<class T = int, class Stamp = std::uint32_t>
class EpochArray {
    static_assert(std::is_integral_v<Stamp> && std::is_unsigned_v<Stamp> &&
                  !std::is_same_v<Stamp,bool>, "Use an unsigned integer stamp");
    std::vector<T> data;
    std::vector<Stamp> version;
    Stamp epoch = 1;
public:
    // Allocate n zero counters. Values and all intermediate sums must fit T.
    explicit EpochArray(std::size_t n) : data(n), version(n) {}

    // Read counter i in O(1), returning zero if untouched this round.
    T get(std::size_t i) const {
        assert(i < data.size());
        return version[i] == epoch ? data[i] : T{};
    }

    // Overwrite counter i in O(1), including negative or zero values.
    void set(std::size_t i, T value) {
        assert(i < data.size());
        data[i] = value;
        version[i] = epoch;
    }

    // Increment counter i and return its new value in O(1).
    T add(std::size_t i, T delta = T{1}) {
        T value = get(i) + delta;
        set(i, value);
        return value;
    }

    // Reset in O(1) except for one O(n) sweep when the stamp wraps.
    void clear() {
        if (++epoch == 0) {
            std::fill(version.begin(), version.end(), Stamp{});
            epoch = 1;
        }
    }
};
}  // namespace cp
#endif  // CP_DATA_STRUCTURES_EPOCH_ARRAY_HPP
