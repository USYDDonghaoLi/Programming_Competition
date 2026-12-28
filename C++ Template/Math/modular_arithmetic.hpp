#ifndef CP_MATH_MODULAR_ARITHMETIC_HPP
#define CP_MATH_MODULAR_ARITHMETIC_HPP
#include <cassert>
#include <limits>
#include <numeric>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

namespace cp {

// Return (gcd,x,y) with a*x+b*y=gcd>=0. Wide coefficients cover signed 64-bit inputs.
inline std::tuple<__int128,__int128,__int128> extended_gcd(long long a, long long b) {
    __int128 r = a, s = b, x = 1, y = 0, u = 0, v = 1;
    while (s) {
        const __int128 q = r / s;
        r -= q*s; std::swap(r,s);
        x -= q*u; std::swap(x,u);
        y -= q*v; std::swap(y,v);
    }
    if (r < 0) return {-r,-x,-y};
    return {r,x,y};
}

// Given m > 0, return (gcd(a,m), inverse coefficient in [0,m/gcd)).
inline std::pair<long long,long long> inv_gcd(long long a, long long m) {
    assert(m > 0);
    const auto [g,x,y] = extended_gcd(a,m);
    __int128 result = x % (m/g);
    if (result < 0) result += m/g;
    return {static_cast<long long>(g), static_cast<long long>(result)};
}

// Return the inverse of a modulo m>0, or nullopt when gcd(a,m) != 1.
inline std::optional<long long> inv_mod(long long a, long long m) {
    const auto [g, x] = inv_gcd(a,m);
    if (g != 1) return std::nullopt;
    return x;
}

// Solve weights[i]*x = residues[i] modulo moduli[i]. An empty weights vector means
// all ones. Return (least residue, period), or (0,0) on inconsistency. Require
// positive moduli and final period <= LLONG_MAX. O(sum log moduli[i]) arithmetic.
inline std::pair<long long,long long> crt(const std::vector<long long>& residues,
                                         const std::vector<long long>& moduli,
                                         const std::vector<long long>& weights = {}) {
    assert(residues.size() == moduli.size() && (weights.empty() || weights.size() == moduli.size()));
    long long x = 0, period = 1;
    for (std::size_t i = 0; i < moduli.size(); ++i) {
        const long long m = moduli[i], w = weights.empty() ? 1 : weights[i];
        assert(m > 0);
        const auto [g, inv] = inv_gcd(static_cast<long long>(__int128(w)*period % m), m);
        const __int128 rhs = (residues[i] - __int128(w)*x) % m;
        if (rhs % g) return {0,0};
        const long long step = m/g;
        if (step == 1) continue;
        assert(period <= std::numeric_limits<long long>::max()/step);
        __int128 k = (rhs/g)*inv % step;
        if (k < 0) k += step;
        x += static_cast<long long>(period*k);
        period *= step;
    }
    return {x, period};
}

// ACL argument order. For n>=0, m>0 and signed a,b return sum floor((a*i+b)/m)
// over 0<=i<n in O(log m). The answer and intermediate sums must fit signed 128 bits.
inline __int128 floor_sum(long long n, long long m, long long a, long long b) {
    assert(n >= 0 && m > 0);
    __int128 answer = 0;
    while (n) {
        long long qa = a/m, qb = b/m;
        a %= m; b %= m;
        if (a < 0) { --qa; a += m; }
        if (b < 0) { --qb; b += m; }
        answer += (__int128(n)*(n-1)/2)*qa + __int128(n)*qb;
        const __int128 top = __int128(a)*n + b;
        if (top < m) break;
        n = static_cast<long long>(top/m);
        b = static_cast<long long>(top%m);
        std::swap(a,m);
    }
    return answer;
}
} // namespace cp

#endif  // CP_MATH_MODULAR_ARITHMETIC_HPP
