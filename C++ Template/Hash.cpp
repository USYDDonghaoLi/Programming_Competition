#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>

#ifndef COMPETITION_ROLLING_HASH
#define COMPETITION_ROLLING_HASH
#include <cassert>
#include <random>
#include <string_view>
#include <vector>

using u64 = std::uint64_t;
using p64 = std::pair<u64, u64>;

struct Hash {
    std::vector<u64> h1, pw1, h2, pw2;
    u64 b1, b2;

    // Build two rolling hashes from integer symbols in O(n) time and space.
    // Share the random bases across instances so equal slices can be compared.
    Hash(const std::vector<int>& arr) { build(arr); }

    // Hash text as unsigned bytes, using the same bases as integer sequences.
    explicit Hash(std::string_view text) { build(text); }

private:
    // Return integer symbols modulo 2^64, including negative values.
    static u64 symbol(int x) { return static_cast<u64>(x); }

    // Interpret a character as one unsigned byte, even when char is signed.
    static u64 symbol(char x) { return static_cast<unsigned char>(x); }

    // Pick one pair for the whole process, independent of the input sequence type.
    static p64 bases() {
        static const p64 value = [] {
            std::mt19937_64 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            const u64 first = rng() | 1ULL;
            u64 second;
            do { second = rng() | 1ULL; } while (first == second);
            return p64{first, second};
        }();
        return value;
    }

    // Precompute powers and prefixes in one sequential pass over an indexed input.
    template<class Sequence>
    void build(const Sequence& arr) {
        const auto base = bases();
        b1 = base.first;
        b2 = base.second;
        const auto n = arr.size();
        pw1.assign(n + 1, 1);
        pw2.assign(n + 1, 1);
        h1.assign(n + 1, 0);
        h2.assign(n + 1, 0);
        for (std::size_t i = 0; i < n; ++i) {
            pw1[i + 1] = pw1[i] * b1;
            pw2[i + 1] = pw2[i] * b2;
            h1[i + 1] = h1[i] * b1 + symbol(arr[i]);
            h2[i + 1] = h2[i] * b2 + symbol(arr[i]);
        }
    }

public:
    // Return the double hash of [l, r) for 0 <= l <= r <= n in O(1).
    // Compare equal-length slices only. Hash collisions are possible.
    p64 GetHash(int l, int r) const {
        assert(0 <= l && l <= r && static_cast<std::size_t>(r) < h1.size());
        return {h1[r] - h1[l] * pw1[r - l], h2[r] - h2[l] * pw2[r - l]};
    }

    // Compare lengths and double hashes for two half-open slices in O(1).
    bool Check(int a, int b, int c, int d) const {
        return b - a == d - c && GetHash(a, b) == GetHash(c, d);
    }

    // Match Python CheckEqual: compare complete blocks of width k in inclusive [a,b]
    // to the length-k prefix in O(1), ignoring any incomplete trailing block.
    bool CheckEqual(int a, int b, int k) const {
        assert(0 < k && static_cast<std::size_t>(k) < h1.size());
        assert(0 <= a && a <= b && static_cast<std::size_t>(b) + 1 < h1.size());
        const int end = a + ((b - a + 1) / k) * k;
        return end == a || (Check(0, k, a, a+k) && Check(a, end-k, a+k, end));
    }

    // Hash a null-terminated string without including the trailing null byte.
    p64 calc(const char* text) const { return calc(std::string_view(text)); }

    // Return a compatible whole-sequence hash in O(n) time with O(1) extra space.
    template<class Sequence>
    p64 calc(const Sequence& arr) const {
        u64 x = 0, y = 0;
        for (auto v : arr) { x = x * b1 + symbol(v); y = y * b2 + symbol(v); }
        return {x, y};
    }
};
#endif
