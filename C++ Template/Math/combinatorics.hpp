#ifndef CP_MATH_COMBINATORICS_HPP
#define CP_MATH_COMBINATORICS_HPP
#include <algorithm>
#include <cassert>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Compile-time prime modulus. Allocate only the requested factorial range.
template<int Mod = 1000000007>
class Factorials {
    static_assert(Mod >= 2, "A prime modulus is required");
    mutable std::vector<int> fact{1}, ifact{1};

public:
    // Precompute through n < prime Mod. Reuse this object across cases.
    explicit Factorials(int n = 0) { ensure(n); }

    // Current inclusive table limit. Queries may extend the cache even on a const object.
    int limit() const { return static_cast<int>(fact.size()) - 1; }

    // Grow both tables geometrically up to Mod-1 in O(new slots + log Mod).
    void ensure(int n) const {
        if (n < 0 || n >= Mod) throw std::out_of_range("Expected 0 <= n < Mod");
        const int old = limit();
        if (n <= old) return;
        const int end = std::max(n, old > (Mod-1)/2 ? Mod-1 : 2*old);
        fact.resize(end+1);
        ifact.resize(end+1);
        for (int i = old+1; i <= end; ++i) fact[i] = static_cast<int>(1LL*fact[i-1]*i % Mod);
        long long x = fact[end], inv = 1;
        for (int e = Mod-2; e; e >>= 1) {
            if (e & 1) inv = inv*x % Mod;
            x = x*x % Mod;
        }
        ifact[end] = static_cast<int>(inv);
        for (int i = end; i > old; --i) ifact[i-1] = static_cast<int>(1LL*ifact[i]*i % Mod);
    }

    // Return n! for 0 <= n < Mod, growing the cache if needed.
    int factorial(int n) const { ensure(n); return fact[n]; }

    // Return 1/n! for 0 <= n < Mod, growing the cache if needed.
    int inverse_factorial(int n) const { ensure(n); return ifact[n]; }

    // Return 1/n for 0 < n < Mod. Cached lookups take O(1).
    int inverse(int n) const {
        if (!n) throw std::domain_error("Zero has no inverse");
        ensure(n);
        return static_cast<int>(1LL*fact[n-1]*ifact[n] % Mod);
    }

    // Return C(n,k) for n < Mod in O(1) after growth, or zero for invalid k.
    int combination(int n, int k) const {
        if (k < 0 || k > n) return 0;
        ensure(n);
        return static_cast<int>(1LL*fact[n]*ifact[k] % Mod * ifact[n-k] % Mod);
    }

    // Return n!/(n-k)! for n < Mod, or zero for invalid k.
    int permutation(int n, int k) const {
        if (k < 0 || k > n) return 0;
        ensure(n);
        return static_cast<int>(1LL*fact[n]*ifact[n-k] % Mod);
    }

    // Return Catalan(n) for 0 <= 2*n < Mod.
    int catalan(int n) const {
        if (n < 0 || 2LL*n >= Mod) throw std::out_of_range("Expected 0 <= 2*n < Mod");
        int x = combination(2*n,n) - combination(2*n,n-1);
        return x < 0 ? x + Mod : x;
    }

    // Lucas for a small prime. Cache grows to the largest digit needed, up to Mod-1.
    int lucas(long long n, long long k) const {
        if (k < 0 || k > n) return 0;
        long long answer = 1;
        while (k && answer) {
            answer = answer * combination(static_cast<int>(n % Mod), static_cast<int>(k % Mod)) % Mod;
            k /= Mod; n /= Mod;
        }
        return static_cast<int>(answer);
    }
};

// Extended Lucas for small positive integer moduli. Storage is proportional to
// the sum of the prime powers dividing the modulus, so prefer Factorials for large primes.
class CompositeBinomial {
    struct Part {
        int prime, power, exponent;
        long long coefficient;
        std::vector<int> prefix;

        // Return (unit part of n! modulo power, exponent of prime in n!) for n>=0.
        std::pair<int,long long> stripped(long long n) const {
            long long unit = 1, val = 0;
            while (n) {
                if ((n/power) & 1) unit = unit * prefix.back() % power;
                unit = unit * prefix[n%power] % power;
                n /= prime;
                val += n;
            }
            return {static_cast<int>(unit),val};
        }

        // Evaluate C(n,k) for 0<=k<=n modulo this prime power.
        int choose(long long n, long long k) const {
            const auto [a, va] = stripped(n);
            const auto [b, vb] = stripped(k);
            const auto [c, vc] = stripped(n-k);
            long long e = va - vb - vc;
            if (e >= exponent) return 0;
            long long result = a * inverse(1LL*b*c % power, power) % power;
            while (e-- > 0) result = result * prime % power;
            return static_cast<int>(result);
        }
    };

    int mod;
    std::vector<Part> parts;

    // For coprime positive inputs return the inverse of a modulo m.
    static long long inverse(long long a, long long m) {
        const long long original = m;
        long long x = 1, y = 0;
        while (m) {
            const long long q = a/m;
            a -= q*m; std::swap(a,m);
            x -= q*y; std::swap(x,y);
        }
        return x < 0 ? x + original : x;
    }

    // Cache prefix products of units and the CRT coefficient for one prime power.
    void prepare(int p, int pk, int e) {
        const long long q = mod / pk;
        Part part{p,pk,e,q*inverse(q % pk,pk) % mod,std::vector<int>(pk,1)};
        for (int i = 1; i < pk; ++i)
            part.prefix[i] = i % p ? static_cast<int>(1LL*part.prefix[i-1]*i % pk) : part.prefix[i-1];
        parts.push_back(std::move(part));
    }

public:
    // Supply a small modulus m>=1. Build once in O(sqrt(m) + sum of prime powers).
    explicit CompositeBinomial(int m) : mod(m) {
        assert(m > 0);
        for (int p = 2; 1LL*p*p <= m; ++p) if (m % p == 0) {
            int pk = 1, e = 0;
            do { m /= p; pk *= p; ++e; } while (m % p == 0);
            prepare(p,pk,e);
        }
        if (m > 1) prepare(m,m,1);
    }

    // Return C(n,k) modulo m. Each part costs O(log(n+1) + log m) after preprocessing.
    int combination(long long n, long long k) const {
        if (k < 0 || k > n) return 0;
        long long total = 0;
        for (const Part& p : parts) total = (total + p.coefficient * p.choose(n,k)) % mod;
        return static_cast<int>(total);
    }
};
} // namespace cp

#endif  // CP_MATH_COMBINATORICS_HPP
