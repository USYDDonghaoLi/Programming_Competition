#ifndef CP_MATH_QUADRATIC_RESIDUE_HPP
#define CP_MATH_QUADRATIC_RESIDUE_HPP
#include <algorithm>
#include <cassert>
#include <optional>
#include <random>
#include <utility>

namespace cp {

// Return a^e mod p for p>=2 and e>=0, using normalized 32-bit residues.
inline int residue_power(long long a, int e, int p) {
    a %= p;
    if (a < 0) a += p;
    long long result = 1;
    for (; e; e >>= 1) {
        if (e & 1) result = result*a % p;
        a = a*a % p;
    }
    return static_cast<int>(result);
}

// For an odd prime p return the Legendre symbol encoded as 0, 1 or p-1.
inline int legendre_symbol(long long a, int p) { return residue_power(a, (p-1)/2, p); }

// Given prime 2<=p<2^31, return the sorted pair of roots modulo p, or nullopt.
// Repeated roots are returned twice. Expected O(log p) field operations.
inline std::optional<std::pair<int,int>> cipolla(long long a, int p) {
    assert(p >= 2);
    a %= p;
    if (a < 0) a += p;
    if (!a || p == 2) return std::pair<int,int>{a,a};
    if (legendre_symbol(a,p) != 1) return std::nullopt;
    int root;
    if (p % 4 == 3) {
        root = residue_power(a,p/4 + 1,p);
    } else {
        static thread_local std::mt19937 rng(314159265u);
        std::uniform_int_distribution<int> sample(0,p-1);
        long long r, w;
        do {
            r = sample(rng);
            w = (r*r + p - a) % p;
        } while (legendre_symbol(w,p) != p-1);
        struct Element { long long x, y; };
        // Multiply two extension elements using the relation i*i=w.
        auto mul = [w,p](Element u, Element v) -> Element {
            return {(u.x*v.x + u.y*v.y % p*w) % p, (u.x*v.y + u.y*v.x) % p};
        };
        Element result{1,0}, x{r,1};
        for (int e = p/2+1; e; e >>= 1) {
            if (e & 1) result = mul(result,x);
            x = mul(x,x);
        }
        root = static_cast<int>(result.x);
    }
    return std::pair<int,int>{std::min(root,p-root),std::max(root,p-root)};
}
} // namespace cp

#endif  // CP_MATH_QUADRATIC_RESIDUE_HPP
