#ifndef CP_MATH_LINEAR_RECURRENCE_HPP
#define CP_MATH_LINEAR_RECURRENCE_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {
namespace recurrence_detail {
using Poly = std::vector<int>;
struct Direct {};

// Adapt a bit-reversed cp::NTT or cp::FPS instance without taking ownership.
template<class Engine>
struct Shared {
    Engine& engine;

    // Use the ordinary product when the paired transform would not pay off.
    Poly operator()(const Poly& a, const Poly& b) const { return engine.convolution(a,b); }
};

// Recognize only engines explicitly passed through shared_ntt().
template<class T> struct IsShared : std::false_type {};
template<class Engine> struct IsShared<Shared<Engine>> : std::true_type {};

// Compute both parity slices with two forward transforms. Consecutive entries
// evaluate at x and -x, so Q(X)Q(-X) needs only one value per pair.
template<int Mod, class Engine>
bool paired_step(Poly& p, Poly& q, std::uint64_t k, Engine& engine) {
    static_assert(Engine::modulus == Mod, "The NTT and recurrence moduli must agree");
    if (std::min(p.size(),q.size()) < 128 || p.size() > 2*q.size()) return false;
    // When d is a power of two, correct the one wrapped coefficient instead
    // of doubling both transforms. Here d >= 127, so a power of two is even.
    const auto d = q.size()-1;
    const bool fold = p.size() <= q.size() && !(d & (d-1));
    const auto max_len = fold ? 2*d : q.size() + std::max(p.size(),q.size()) - 1;
    std::size_t z = 1;
    while (z < max_len) z *= 2;
    if (!engine.supports(z)) return false;
    const int high_q = fold ? static_cast<int>(1LL*q.back()*q.back()%Mod) : 0;
    const bool wrap_p = fold && p.size() == q.size() && !(k & 1);
    const int high_p = wrap_p ? static_cast<int>(1LL*p.back()*q.back()%Mod) : 0;
    auto stop = std::min(z,p.size()+q.size()-1);
    if (k < stop) stop = static_cast<std::size_t>(k)+1;
    const auto keep = std::min<std::uint64_t>(q.size(), k/2+1);
    p.resize(z);
    q.resize(z);
    engine.butterfly(p);
    engine.butterfly(q);
    for (std::size_t i = 0; i < z; i += 2) {
        const int x = q[i], y = q[i+1];
        p[i] = static_cast<int>(1LL*p[i]*y % Mod);
        p[i+1] = static_cast<int>(1LL*p[i+1]*x % Mod);
        q[i/2] = static_cast<int>(1LL*x*y % Mod);
    }
    q.resize(z/2);
    engine.butterfly_inv(p,true);
    engine.butterfly_inv(q,true);
    std::size_t size = 0;
    for (std::size_t i = k & 1; i < stop; i += 2) p[size++] = p[i];
    p.resize(size);
    q.resize(static_cast<std::size_t>(keep));
    if (fold) {
        q[0] -= high_q;
        if (q[0] < 0) q[0] += Mod;
        if (k >= z) q[d] = high_q;
        if (wrap_p) {
            p[0] -= high_p;
            if (p[0] < 0) p[0] += Mod;
            if (k >= z) p.push_back(high_p);
        }
    }
    return true;
}

// Accept all nonnegative integer indices up to UINT64_MAX without narrowing.
template<class Index>
std::uint64_t index_of(Index k) {
    static_assert(std::is_integral_v<Index> && sizeof(Index) <= 8, "Use an integer index up to 64 bits");
    if constexpr (std::is_signed_v<Index>)
        if (k < 0) throw std::invalid_argument("Negative coefficient index");
    return static_cast<std::uint64_t>(k);
}

// Normalize signed inputs, including INT_MIN, into [0, Mod).
template<int Mod>
int norm(int x) {
    x %= Mod;
    return x < 0 ? x + Mod : x;
}

// Invert a unit modulo Mod, including when the modulus is composite.
template<int Mod>
int inverse(int x) {
    long long a = norm<Mod>(x), b = Mod, u = 1, v = 0;
    while (b) {
        const long long q = a / b;
        a -= q*b;
        u -= q*v;
        std::swap(a,b);
        std::swap(u,v);
    }
    if (a != 1) throw std::domain_error("Noninvertible constant denominator");
    return static_cast<int>(u < 0 ? u + Mod : u);
}

// Multiply nonempty normalized polynomials and keep degrees first, first+step,
// ... through k. The direct path skips unused pairs for step equal to 1 or 2.
template<int Mod, class Conv>
Poly product(const Poly& a, const Poly& b, Conv& conv, std::uint64_t k,
             std::size_t first, std::size_t step) {
    std::size_t stop = a.size() + b.size() - 1;
    if (k < stop) stop = static_cast<std::size_t>(k) + 1;
    Poly out((stop - first + step - 1) / step);
    if constexpr (std::is_same_v<std::decay_t<Conv>, Direct>) {
        for (std::size_t i = 0; i < std::min(a.size(),stop); ++i) {
            if (!a[i]) continue;
            const std::size_t j0 = (first ^ i) & (step - 1);
            std::size_t pos = (i+j0)/step;
            for (std::size_t j = j0; j < std::min(b.size(),stop-i); j += step, ++pos)
                out[pos] = static_cast<int>((out[pos] + 1LL*a[i]*b[j]) % Mod);
        }
    } else {
        const auto full = conv(a,b);
        if (full.size() < stop) throw std::invalid_argument("Truncated convolution");
        for (std::size_t i = 0; i < out.size(); ++i)
            out[i] = norm<Mod>(full[first+i*step]);
    }
    return out;
}
}  // namespace recurrence_detail

// Pass shared_ntt(f) as the convolution argument for large recurrences.
// The referenced cp::NTT or cp::FPS must outlive the returned adapter.
template<class Engine>
auto shared_ntt(Engine& engine) { return recurrence_detail::Shared<Engine>{engine}; }

// Return [X^k] P/Q. Use ascending degree, nonnegative k and invertible Q[0].
// An empty numerator is zero. P may have higher degree than Q.
// For d=max(P.size(),Q.size()), use O(d) space and O(d^2 log(k+2)) time.
// An optional conv(a,b) returning the full product modulo Mod replaces d^2
// by the cost of multiplying two length-d polynomials.
template<int Mod = 998244353, class Index, class Conv = recurrence_detail::Direct>
int bostan_mori(std::vector<int> P, std::vector<int> Q, Index index, Conv&& conv = {}) {
    static_assert(Mod >= 2, "Modulus must be at least two");
    auto k = recurrence_detail::index_of(index);
    if (Q.empty()) throw std::invalid_argument("Empty denominator");
    const int scale = recurrence_detail::inverse<Mod>(Q[0]);
    for (auto* poly : {&P,&Q}) {
        if (k < poly->size()) poly->resize(static_cast<std::size_t>(k)+1);
        for (int& x : *poly)
            x = static_cast<int>(1LL*recurrence_detail::norm<Mod>(x)*scale % Mod);
    }
    for (;;) {
        while (!P.empty() && !P.back()) P.pop_back();
        while (Q.size() > 1 && !Q.back()) Q.pop_back();
        if (Q[0] != 1) throw std::invalid_argument("Incompatible convolution");
        if (P.empty() || !k || Q.size() == 1)
            return k < P.size() ? P[static_cast<std::size_t>(k)] : 0;
        if constexpr (recurrence_detail::IsShared<std::decay_t<Conv>>::value) {
            if (recurrence_detail::paired_step<Mod>(P,Q,k,conv.engine)) {
                k >>= 1;
                continue;
            }
        }
        // Q(X)Q(-X) is even with constant term one. Keep the requested
        // parity of P(X)Q(-X), then halve the target degree.
        auto opposite = Q;
        for (std::size_t i = 1; i < Q.size(); i += 2)
            if (Q[i]) opposite[i] = Mod-Q[i];
        P = recurrence_detail::product<Mod>(P,opposite,conv,k,k&1,2);
        if (k == 1) return P.empty() ? 0 : P[0];
        Q = recurrence_detail::product<Mod>(Q,opposite,conv,k,0,2);
        k >>= 1;
    }
}

// Return a[k] for d initial terms, with a[i] = sum_j coeff[j]*a[i-1-j]
// from i=d onward. Require equal nonzero lengths. Indexing starts at zero.
// Example: linear_recurrence({0,1},{1,1},k) returns the kth Fibonacci number.
// For large d pass a same-modulus convolution as the fourth argument, e.g.
// [&](const auto& a, const auto& b) { return ntt.convolution(a,b); }.
template<int Mod = 998244353, class Index, class Conv = recurrence_detail::Direct>
int linear_recurrence(std::vector<int> initial, const std::vector<int>& coeff,
                      Index index, Conv&& conv = {}) {
    static_assert(Mod >= 2, "Modulus must be at least two");
    const auto k = recurrence_detail::index_of(index);
    const std::size_t d = coeff.size();
    if (!d || initial.size() != d) throw std::invalid_argument("Expected equal positive lengths");
    if (k < d) return recurrence_detail::norm<Mod>(initial[static_cast<std::size_t>(k)]);
    std::vector<int> q(d+1);
    q[0] = 1;
    for (std::size_t i = 0; i < d; ++i) {
        initial[i] = recurrence_detail::norm<Mod>(initial[i]);
        const int c = recurrence_detail::norm<Mod>(coeff[i]);
        q[i+1] = c ? Mod-c : 0;
    }
    // Keep order d even if trailing zero coefficients lower the degree of Q.
    while (!q.back()) q.pop_back();
    if (q.size() == 1) return 0;
    auto p = recurrence_detail::product<Mod>(initial,q,conv,d-1,0,1);
    return bostan_mori<Mod>(std::move(p),std::move(q),k,conv);
}

}  // namespace cp

#endif
