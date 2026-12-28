#ifndef CP_MATH_SIEVE_HPP
#define CP_MATH_SIEVE_HPP
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

namespace cp {

// Return just the primes <= n in O(n log log(n+2)) time, without arithmetic tables.
// Bit i represents 2*i+1. Scratch storage is about n/16 bytes, excluding the result.
inline std::vector<int> prime_list(int n) {
    if (n < 2) return {};
    using Word = std::uint64_t;
    const int count = n/2 + (n & 1);
    std::vector<Word> composite((count + 63) / 64);
    composite[0] = 1;
    for (int p = 3; 1LL*p*p <= n; p += 2) {
        if (composite[p >> 7] & (Word{1} << ((p >> 1) & 63))) continue;
        for (int i = p*p/2; i < count; i += p)
            composite[i >> 6] |= Word{1} << (i & 63);
    }
    if (count & 63) composite.back() |= ~Word{0} << (count & 63);
    int size = 1;
    for (Word word : composite) size += __builtin_popcountll(~word);
    std::vector<int> primes;
    primes.reserve(size);
    primes.push_back(2);
    for (int i = 0; i < static_cast<int>(composite.size()); ++i)
        for (Word w = ~composite[i]; w; w &= w - 1)
            primes.push_back(128*i + 2*__builtin_ctzll(w) + 1);
    return primes;
}

// Small-integer arithmetic tables over the fixed domain [1,n].
struct Sieve {
    std::vector<int> primes, least, phi;
    std::vector<std::int8_t> mu;

    // Compute least divisors, totients and Mobius values in O(n) time and space.
    // Set arithmetic=false if only primes and least divisors are needed.
    explicit Sieve(int n, bool arithmetic = true) : least(n+1) {
        assert(n >= 0);
        if (arithmetic) {
            phi.resize(n+1); mu.resize(n+1);
            if (n) phi[1] = mu[1] = 1;
        }
        for (int i = 2; i <= n; ++i) {
            if (!least[i]) {
                least[i] = i;
                primes.push_back(i);
                if (arithmetic) { phi[i] = i-1; mu[i] = -1; }
            }
            for (int p : primes) {
                if (1LL*i*p > n) break;
                const int j = i*p;
                least[j] = p;
                if (p == least[i]) {
                    if (arithmetic) phi[j] = phi[i]*p;
                    break;
                }
                if (arithmetic) { phi[j] = phi[i]*(p-1); mu[j] = -mu[i]; }
            }
        }
    }

    // Query a nonnegative table index in O(1).
    bool is_prime(int i) const { return i >= 2 && i < static_cast<int>(least.size()) && least[i] == i; }

    // For 1<=i<=n return the table entry as (prime, exponent) pairs in increasing order.
    std::vector<std::pair<int,int>> factors(int i) const {
        assert(0 < i && i < static_cast<int>(least.size()));
        std::vector<std::pair<int,int>> result;
        while (i > 1) {
            const int p = least[i];
            int e = 0;
            do { i /= p; ++e; } while (i > 1 && least[i] == p);
            result.emplace_back(p,e);
        }
        return result;
    }

    // Enumerate positive divisors of a covered index i in unspecified order.
    std::vector<int> divisors(int i) const {
        std::vector<int> result{1};
        for (auto [p,e] : factors(i)) {
            const int count = static_cast<int>(result.size());
            int scale = 1;
            while (e--) {
                scale *= p;
                for (int j = 0; j < count; ++j) result.push_back(result[j]*scale);
            }
        }
        return result;
    }

    // For a covered prime p return its smallest primitive root, including 1 for p=2.
    int primitive_root(int p) const {
        assert(is_prime(p));
        const auto divisors_of_order = factors(p-1);
        for (int g = 1; g < p; ++g) {
            bool ok = true;
            for (const auto& factor : divisors_of_order) {
                long long x = g, value = 1;
                for (int e = (p-1)/factor.first; e; e >>= 1) {
                    if (e & 1) value = value*x % p;
                    x = x*x % p;
                }
                if (value == 1) { ok = false; break; }
            }
            if (ok) return g;
        }
        return -1;
    }

    // With arithmetic tables enabled, count coprime pairs 1<=i<=j<=n in O(n).
    long long coprime_pairs() const {
        assert(!phi.empty());
        long long result = 0;
        for (int x : phi) result += x;
        return result;
    }

    // In place on indices 1..m<=n, replace each entry by its divisor sum, or undo
    // with inverse=true. Index 0 is ignored. O(m log log(m+2)) operations.
    template<class T>
    void divisor_transform(std::vector<T>& a, bool inverse = false) const {
        assert(!a.empty() && a.size() <= least.size());
        const int m = static_cast<int>(a.size())-1;
        for (int p : primes) {
            if (p > m) break;
            if (inverse) {
                for (int i = m/p; i; --i) a[i*p] -= a[i];
            } else {
                const int last = m/p;
                for (int i = 1; i <= last; ++i) a[i*p] += a[i];
            }
        }
    }
};
} // namespace cp

#endif  // CP_MATH_SIEVE_HPP
