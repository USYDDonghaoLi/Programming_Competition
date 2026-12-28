#ifndef CP_DP_SOS_DP_HPP
#define CP_DP_SOS_DP_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <vector>
#include <utility>
#include <stdexcept>
#include <limits>

namespace cp {

// Mod=0 uses exact arithmetic in T. Otherwise use signed T at least 32 bits wide.
// Inputs to modular transforms may contain negative coefficients.
namespace sos_detail {
    // Combine two normalized entries. Mod is a compile-time constant for fast reduction.
    template<int Mod, class T>
    inline T combine(T a, T b, bool subtract) {
        if constexpr (!Mod) {
            return subtract ? a - b : a + b;
        } else {
            long long x = static_cast<long long>(a) + (subtract ? -static_cast<long long>(b) : b);
            if (x >= Mod) x -= Mod;
            if (x < 0) x += Mod;
            return static_cast<T>(x);
        }
    }

    // Multiply two exact or normalized entries, widening modular products.
    template<int Mod, class T>
    inline T multiply(T a, T b) {
        if constexpr (Mod) return static_cast<T>(static_cast<long long>(a)*b % Mod);
        else return a*b;
    }
}

// Transform a nonempty power-of-two array in place in O(N log N) time and O(1) space.
// Default sums over submasks. Use superset for supermasks and inverse to undo either sum.
template<int Mod = 0, class T>
void sos_transform(std::vector<T>& a, bool inverse = false, bool superset = false) {
    static_assert(Mod >= 0, "Modulus must be nonnegative");
    const std::size_t n = a.size();
    assert(n && !(n & (n-1)));
    if constexpr (Mod) {
        for (auto& value : a) {
            value %= Mod;
            if (value < 0) value += Mod;
        }
    }
    for (std::size_t w = 1; w < n; w *= 2) {
        for (std::size_t i = 0; i < n; i += 2*w) {
            T* dest = a.data() + i + (superset ? 0 : w);
            const T* src = a.data() + i + (superset ? w : 0);
            for (std::size_t j = 0; j < w; ++j)
                dest[j] = sos_detail::combine<Mod>(dest[j], src[j], inverse);
        }
    }
}

// In-place XOR Walsh-Hadamard transform in O(n log n) time. Use signed integers
// with sufficient headroom, or a field type with Mod=0 and invertible length.
// A normalized inverse over integers requires an integral preimage.
template<int Mod = 0, class T>
void fwht(std::vector<T>& a, bool inverse = false) {
    static_assert(Mod == 0 || (Mod > 0 && Mod % 2), "Use an odd modulus or exact arithmetic");
    static_assert((!Mod && !std::numeric_limits<T>::is_integer) ||
                  (std::numeric_limits<T>::is_signed && std::numeric_limits<T>::is_integer),
                  "Expected a signed integer or a field type in native mode");
    static_assert(!Mod || sizeof(T) >= 4, "Use at least 32 bits for modular transforms");
    const std::size_t n = a.size();
    if (!n || (n & (n-1))) throw std::invalid_argument("Expected a power-of-two length");
    if constexpr (Mod) {
        for (auto& x : a) {
            x %= Mod;
            if (x < 0) x += Mod;
        }
    }
    for (std::size_t w = 1; w < n; w *= 2) {
        for (std::size_t i = 0; i < n; i += 2*w) {
            for (std::size_t j = i; j < i+w; ++j) {
                const T x = a[j], y = a[j+w];
                a[j] = sos_detail::combine<Mod>(x, y, false);
                a[j+w] = sos_detail::combine<Mod>(x, y, true);
            }
        }
    }
    if (!inverse) return;
    if constexpr (Mod) {
        T scale = 1 % Mod;
        for (std::size_t k = n; k > 1; k >>= 1)
            scale = static_cast<T>((static_cast<long long>(scale) + (scale % 2 ? Mod : 0)) / 2);
        for (T& x : a) x = sos_detail::multiply<Mod>(x, scale);
    } else if constexpr (std::numeric_limits<T>::is_integer) {
        const auto size = static_cast<long long>(n);
        for (T& x : a) {
            if (x % size) throw std::domain_error("No integral inverse transform");
            x /= size;
        }
    } else {
        const T scale = T(1) / T(n);
        for (T& x : a) x *= scale;
    }
}

// Sum a[i]*b[j] grouped by i XOR j for equal nonempty power-of-two arrays.
// Reuse the forward transform when squaring. Pass an odd modulus or allow
// enough signed headroom for n times the exact convolution and partial sums.
template<int Mod = 0, class T>
std::vector<T> xor_convolution(const std::vector<T>& a, const std::vector<T>& b) {
    if (a.size() != b.size()) throw std::invalid_argument("Expected equal lengths");
    std::vector<T> left(a);
    fwht<Mod>(left);
    if (&a == &b) {
        for (T& x : left) x = sos_detail::multiply<Mod>(x, x);
    } else {
        std::vector<T> right(b);
        fwht<Mod>(right);
        for (std::size_t i = 0; i < left.size(); ++i)
            left[i] = sos_detail::multiply<Mod>(left[i], right[i]);
    }
    fwht<Mod>(left, true);
    return left;
}

namespace sos_detail {
    // Own the work arrays. An empty right vector denotes a self-product.
    template<int Mod, class T>
    std::vector<T> bitwise_product(std::vector<T> a, std::vector<T> b, bool use_and) {
        sos_transform<Mod>(a, false, use_and);
        if (!b.empty()) sos_transform<Mod>(b, false, use_and);
        const auto& right = b.empty() ? a : b;
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = multiply<Mod>(a[i], right[i]);
        sos_transform<Mod>(a, true, use_and);
        return a;
    }
}

// Group products by OR, or by AND with use_and=true. Equal lengths must be
// powers of two. Passing the same vector twice saves a copy and a transform.
template<int Mod = 0, class T>
std::vector<T> bitwise_convolution(const std::vector<T>& a, const std::vector<T>& b,
                                   bool use_and = false) {
    assert(a.size() == b.size());
    return sos_detail::bitwise_product<Mod>(a, &a == &b ? std::vector<T>{} : b, use_and);
}

// Move both vectors into the transform to reuse their storage.
template<int Mod = 0, class T>
std::vector<T> bitwise_convolution(std::vector<T>&& a, std::vector<T>&& b, bool use_and = false) {
    assert(a.size() == b.size());
    if (&a == &b) return sos_detail::bitwise_product<Mod>(std::move(a), {}, use_and);
    return sos_detail::bitwise_product<Mod>(std::move(a), std::move(b), use_and);
}

namespace sos_detail {
    // A forward mask needs ranks 0..popcount(mask). Store complementary masks
    // in one fixed-size block of bits+2 entries, without an offset table.
    template<int Mod, class T>
    std::vector<T> packed_subset(const std::vector<T>& a, const std::vector<T>& b,
                                 const std::vector<unsigned char>& rank) {
        const std::size_t n = a.size();
        const int bits = rank.back();
        const bool square = &a == &b;
        const std::size_t width = bits + 2;
        if (n/2 > std::vector<T>().max_size()/width)
            throw std::length_error("Packed rank table too large");
        const std::size_t slots = n == 1 ? 1 : n/2 * width;
        // The mask with its top bit clear comes first, its complement comes last.
        auto base = [&](std::size_t i) {
            return i <= (n-1)/2 ? i*width : (n-i)*width - rank[i] - 1;
        };
        // Populate one packed table and perform all subset zeta transforms together.
        auto ranked = [&](const std::vector<T>& input) {
            std::vector<T> layers(slots);
            for (std::size_t i = 0; i < n; ++i) {
                T x = input[i];
                if constexpr (Mod) {
                    x %= Mod;
                    if (x < 0) x += Mod;
                }
                layers[base(i)+rank[i]] = x;
            }
            for (std::size_t w = 1; w < n; w *= 2) {
                for (std::size_t start = 0; start < n; start += 2*w) {
                    for (std::size_t i = start; i < start+w; ++i) {
                        const T* src = layers.data()+base(i);
                        T* dest = layers.data()+base(i+w);
                        for (int j = 0; j <= rank[i]; ++j)
                            dest[j] = combine<Mod>(dest[j],src[j],false);
                    }
                }
            }
            return layers;
        };
        const auto left = ranked(a);
        const auto other = square ? std::vector<T>{} : ranked(b);
        const auto& right = square ? left : other;
        std::vector<T> row(n), answer(n);
        for (int k = 0; k <= bits; ++k) {
            for (std::size_t i = 0; i < n; ++i) {
                const int r = rank[i];
                // In exact mode retain even unused large masks so the inverse
                // transform has the same intermediate values as the dense path.
                if ((Mod && r > k) || 2*r < k) { row[i] = T{}; continue; }
                const std::size_t off = base(i);
                T value{};
                const int last = Mod && square ? k/2 : std::min(k,r);
                for (int j = std::max(0,k-r); j <= last; ++j) {
                    T term = multiply<Mod>(left[off+j],right[off+k-j]);
                    if constexpr (Mod) {
                        if (square && j != k-j) term = combine<Mod>(term,term,false);
                    }
                    value = combine<Mod>(value,term,false);
                }
                row[i] = value;
            }
            sos_transform<Mod>(row,true);
            for (std::size_t i = 0; i < n; ++i) if (rank[i] == k) answer[i] = row[i];
        }
        return answer;
    }
}

// For equal arrays of length N=2^b, sum a[i]*b[j] over disjoint i,j grouped by i|j.
// O(b^2*N) time and O(b*N) storage. Reuse one output layer for all combined ranks.
// Pass the same vector twice to share its transform. Only modular arithmetic
// pairs symmetric terms, preserving the original summation order in exact mode.
// low_memory=true stores N + b*N/2 coefficients per distinct forward table
// instead of (b+1)*N, with one full work row and the output vector in either mode.
template<int Mod = 0, class T>
std::vector<T> subset_convolution(const std::vector<T>& a, const std::vector<T>& b,
                                  bool low_memory = false) {
    const std::size_t n = a.size();
    assert(n && !(n & (n-1)) && n == b.size());
    std::vector<unsigned char> rank(n);
    for (std::size_t i = 1; i < n; ++i) rank[i] = rank[i >> 1] + (i & 1);
    if (low_memory) return sos_detail::packed_subset<Mod>(a,b,rank);
    const int bits = rank.back();
    const bool square = &a == &b;
    std::vector<std::vector<T>> left(bits+1), other(square ? 0 : bits+1);
    const auto& right = square ? left : other;
    for (int k = 0; k <= bits; ++k) {
        left[k].resize(n);
        if (!square) other[k].resize(n);
    }
    for (std::size_t i = 0; i < n; ++i) {
        left[rank[i]][i] = a[i];
        if (!square) other[rank[i]][i] = b[i];
    }
    for (int k = 0; k <= bits; ++k) {
        sos_transform<Mod>(left[k]);
        if (!square) sos_transform<Mod>(other[k]);
    }
    std::vector<T> row(n), answer(n);
    for (int k = 0; k <= bits; ++k) {
        std::fill(row.begin(), row.end(), T{});
        const int last = Mod && square ? k/2 : k;
        for (int j = 0; j <= last; ++j) {
            const auto& x = left[j];
            const auto& y = right[k-j];
            for (std::size_t i = 0; i < n; ++i) {
                T product = sos_detail::multiply<Mod>(x[i], y[i]);
                if constexpr (Mod) {
                    if (square && j != k-j)
                        product = sos_detail::combine<Mod>(product, product, false);
                }
                row[i] = sos_detail::combine<Mod>(row[i], product, false);
            }
        }
        sos_transform<Mod>(row, true);
        for (std::size_t i = 0; i < n; ++i) if (rank[i] == k) answer[i] = row[i];
    }
    return answer;
}
} // namespace cp

#endif  // CP_DP_SOS_DP_HPP
