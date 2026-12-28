#include <chrono>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>

#ifndef COMPETITION_CUSTOM_HASH
#define COMPETITION_CUSTOM_HASH
using ll = long long;
using u64 = std::uint64_t;
using p64 = std::pair<u64, u64>;

struct custom_hash {
    // Mix one unsigned word with wraparound arithmetic in constant time.
    static u64 splitmix64(u64 x) {
        x += 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }

    // Use custom_hash as the third template argument of std::unordered_map<u64, T, custom_hash>.
    std::size_t operator()(u64 x) const {
        static const u64 seed = std::chrono::steady_clock::now().time_since_epoch().count();
        return splitmix64(x + seed);
    }

    // Hash ordered pairs for std::unordered_map<p64, T, custom_hash> in constant time.
    std::size_t operator()(const p64& p) const {
        return splitmix64((*this)(p.first) + p.second);
    }
};
#endif
