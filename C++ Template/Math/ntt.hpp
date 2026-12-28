#ifndef CP_MATH_NTT_HPP
#define CP_MATH_NTT_HPP
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>
#include <cstddef>
#include <vector>

namespace cp {

// Odd prime Mod < 2^31. Omit Root to select a suitable root at compile time.
// A supplied primitive root also works. The default modulus supports lengths up to 2^23.
// Reuse an instance across convolutions to retain the O(max length) root table.
template<int Mod = 998244353, int Root = 0>
class NTT {
    template<int,int> friend class FPS;
    static_assert(Mod > 2 && (Mod & 1) && Root >= 0 && Root < Mod, "Invalid field parameters");
    std::vector<int> roots, scratch;
    std::optional<std::size_t> cutoff;
    bool cache_workspace;

    // Reduce any signed int into [0,Mod).
    static int norm(int x) {
        x %= Mod;
        return x < 0 ? x + Mod : x;
    }

    // Multiply two normalized field elements using a compile-time modulus.
    static constexpr int mul(int a, int b) { return static_cast<int>(1LL*a*b % Mod); }

    // Raise a field element to a nonnegative integer power in O(log exponent).
    static constexpr int power(int x, int exponent) {
        int y = 1;
        while (exponent) {
            if (exponent & 1) y = mul(y, x);
            x = mul(x, x);
            exponent >>= 1;
        }
        return y;
    }

    // Radix-2 and radix-4 stages need only the full power-of-two order.
    static constexpr int choose_root() {
        if constexpr (Root != 0) return Root;
        for (int g = 2; g < Mod; ++g)
            if (power(g, (Mod-1)/2) == Mod-1) return g;
        return 0;
    }
    static constexpr int root = choose_root();
    static_assert(power(root, (Mod-1)/2) == Mod-1, "Incompatible root for this modulus");

    // Grow the table once per stage. table[k+j] is the jth power of a primitive 2k-th root.
    static void prepare(std::vector<int>& table, std::size_t length) {
        if (!supports(length)) throw std::invalid_argument("Unsupported NTT length");
        if (table.size() >= length) return;
        const int n = static_cast<int>(length);
        table.reserve(std::max<std::size_t>(length,2));
        if (table.empty()) table.assign({0,1});
        for (int k = static_cast<int>(table.size()); k < n; k *= 2) {
            const int w = power(root, (Mod-1)/(2*k));
            table.resize(2*k);
            for (int j = k/2; j < k; ++j) {
                table[2*j] = table[j];
                table[2*j+1] = mul(table[j], w);
            }
        }
    }

    // Return the sum of two residues without signed overflow.
    static int sum(int a, int b) {
        const unsigned x = static_cast<unsigned>(a) + b;
        return static_cast<int>(x >= Mod ? x - Mod : x);
    }

    // Return the difference of two normalized residues.
    static int diff(int a, int b) { return a >= b ? a-b : (a-b)+Mod; }

    // Multiply with a short left factor. Normalize the longer factor once per
    // coefficient in bounded tiles so even asymmetric products use O(1) workspace.
    static void direct(const std::vector<int>& a, const std::vector<int>& b, std::vector<int>& out) {
        out.assign(a.size()+b.size()-1, 0);
        if (a.size() == 1) {
            const int x = norm(a[0]);
            if (x) for (std::size_t j = 0; j < b.size(); ++j) out[j] = mul(x, norm(b[j]));
            return;
        }
        constexpr std::size_t tile = 512;
        int y[tile];
        for (std::size_t begin = 0; begin < b.size(); begin += tile) {
            const std::size_t count = std::min(tile, b.size()-begin);
            for (std::size_t j = 0; j < count; ++j) y[j] = norm(b[begin+j]);
            for (std::size_t i = 0; i < a.size(); ++i) {
                const int x = norm(a[i]);
                if (!x) continue;
                int* dst = out.data()+begin+i;
                for (std::size_t j = 0; j < count; ++j) dst[j] = sum(dst[j],mul(x,y[j]));
            }
        }
    }

    // For nonempty factors with n <= m, compare n*m against padded butterfly work.
    // A square saves a transform. Cold roots and a fresh work vector add linear costs.
    bool use_direct(std::size_t n, std::size_t m, std::size_t z, int levels, bool square) const {
        if (!supports(z)) return n <= cutoff.value_or(48) || n <= (1u << 20)/m;
        if (cutoff) return n <= *cutoff;
        if (n <= 20) return true;
        // Compare tiled multiplication with two or three transforms.
        // Root initialization has a higher relative cost on small vectors.
        int work = square ? 4*levels/3 : 2*levels+2;
        if (roots.size() < z) work += z <= 64 ? 8 : z <= 256 ? 4 : 2;
        if (!square && (!cache_workspace || scratch.capacity() < z)) ++work;
        return 1ULL*n*m <= 1ULL*z*work;
    }

    // Transform after preparing every stage in table. Only the first count
    // entries need normalization when the remaining coefficients are padding.
    // Fuse two decimation-in-frequency stages to retain bit-reversed order.
    static void forward(std::vector<int>& a, const std::vector<int>& table, std::size_t count) {
        const int n = static_cast<int>(a.size());
        for (std::size_t i = 0; i < count; ++i) a[i] = norm(a[i]);
        int width = n;
        if (__builtin_ctz(static_cast<unsigned>(n)) & 1) {
            width /= 2;
            for (int j = 0; j < width; ++j) {
                const int x = a[j], y = a[j+width];
                a[j] = sum(x,y);
                a[j+width] = mul(diff(x,y),table[width+j]);
            }
        }
        for (; width >= 4; width /= 4) {
            const int k = width/4;
            for (int start = 0; start < n; start += width) {
                for (int j = 0; j < k; ++j) {
                    const int i = start+j;
                    const int x = a[i], y = a[i+k], u = a[i+2*k], v = a[i+3*k];
                    const int p = sum(x,u), q = sum(y,v);
                    const int r = mul(diff(x,u),table[2*k+j]);
                    const int s = mul(diff(y,v),table[3*k+j]);
                    a[i] = sum(p,q);
                    a[i+k] = mul(diff(p,q),table[k+j]);
                    a[i+2*k] = sum(r,s);
                    a[i+3*k] = mul(diff(r,s),table[k+j]);
                }
            }
        }
    }

    // Invert a normalized bit-reversed spectrum with a prepared table.
    // Keep the first length <= n coefficients, scaling only those requested.
    static void inverse_prefix(std::vector<int>& a, const std::vector<int>& table,
                               std::size_t length, bool normalize) {
        const int n = static_cast<int>(a.size());
        int k = 1;
        for (; k <= n/4; k *= 4) {
            for (int start = 0; start < n; start += 4*k) {
                for (int j = 0; j < k; ++j) {
                    const int i = start+j;
                    const int x = a[i], y = mul(a[i+k],table[k+j]);
                    const int u = a[i+2*k], v = mul(a[i+3*k],table[k+j]);
                    const int p = sum(x,y), q = diff(x,y);
                    const int r = mul(sum(u,v),table[2*k+j]);
                    const int s = mul(diff(u,v),table[3*k+j]);
                    a[i] = sum(p,r);
                    a[i+k] = sum(q,s);
                    a[i+2*k] = diff(p,r);
                    a[i+3*k] = diff(q,s);
                }
            }
        }
        if (k < n) {
            for (int j = 0; j < k; ++j) {
                const int x = a[j], y = mul(a[j+k],table[j+k]);
                a[j] = sum(x,y);
                a[j+k] = diff(x,y);
            }
        }
        std::reverse(a.begin()+1, a.end());
        a.resize(length);
        if (normalize) {
            // n divides Mod-1, so this is 1/n in the field.
            const int scale = Mod - (Mod-1)/n;
            for (int& x : a) x = mul(x,scale);
        }
    }

    // Recover the r coefficients folded onto the first r cyclic coefficients.
    // Both input lengths are <= z. The last r outputs need r*(r+1)/2 products.
    static void unfold(const std::vector<int>& a, const std::vector<int>& b,
                       std::vector<int>& out, std::size_t r) {
        const std::size_t z = out.size();
        out.resize(z+r);
        for (std::size_t i = 0; i < r; ++i) {
            int high = 0;
            for (std::size_t j = 0; j < r-i; ++j)
                high = sum(high,mul(norm(a[a.size()-1-j]),norm(b[b.size()-r+i+j])));
            out[i] = diff(out[i],high);
            out[z+i] = high;
        }
    }

    // Convert between natural and bit-reversed order for a power-of-two vector.
    static void permute(std::vector<int>& a) {
        const int n = static_cast<int>(a.size());
        for (int i = 1, j = 0; i < n; ++i) {
            int bit = n >> 1;
            while (j & bit) { j ^= bit; bit >>= 1; }
            j ^= bit;
            if (i < j) std::swap(a[i], a[j]);
        }
    }

public:
    // Expose the field for compile-time compatibility checks in polynomial algorithms.
    static constexpr int modulus = Mod;

    // Choose the product method automatically. Use NTT<>(std::nullopt, true)
    // to retain a padded work vector across calls in addition to the root cache.
    NTT(std::nullopt_t = std::nullopt, bool reuse = false) : cache_workspace(reuse) {}

    // Override the automatic rule by the shorter length. Zero forces legal NTTs.
    NTT(std::size_t direct_cutoff, bool reuse = false)
        : cutoff(direct_cutoff), cache_workspace(reuse) {}

    // Check an actual transform length, including in builds with assertions disabled.
    static constexpr bool supports(std::size_t n) {
        return n && !(n & (n-1)) && (Mod-1) % n == 0;
    }

    // Release the optional work vector but retain precomputed roots.
    void release_workspace() { std::vector<int>().swap(scratch); }

    // Release the cached roots. The next transform rebuilds the needed stages.
    void release_roots() { std::vector<int>().swap(roots); }

    // Transform coefficients in place to bit-reversed frequency order in O(n log n).
    // Require a nonzero power-of-two length dividing Mod-1.
    void butterfly(std::vector<int>& a) {
        prepare(roots,a.size());
        forward(a,roots,a.size());
    }

    // Invert a normalized, bit-reversed spectrum. By default multiply output by n
    // as in the ACL butterfly API. Pass normalize=true for original coefficients.
    void butterfly_inv(std::vector<int>& a, bool normalize = false) {
        prepare(roots,a.size());
        inverse_prefix(a,roots,a.size(),normalize);
    }

    // Transform in natural order, using inverse=true for the normalized inverse.
    void ntt(std::vector<int>& a, bool inverse = false) {
        if (!supports(a.size())) throw std::invalid_argument("Unsupported NTT length");
        if (inverse) {
            for (int& x : a) x = norm(x);
            permute(a);
            butterfly_inv(a, true);
        } else {
            butterfly(a);
            permute(a);
        }
    }

    // Multiply coefficients in ascending degree into out. It may alias either input.
    // Direct products cost O(n*m). Use NTT in O(z log z) for long inputs. On an
    // unsupported length, allow the short cutoff (default 48) or up to 2^20 pairs.
    void convolution_into(const std::vector<int>& a, const std::vector<int>& b,
                          std::vector<int>& out) {
        if (a.empty() || b.empty()) { out.clear(); return; }
        if (&out == &a || &out == &b) {
            std::vector<int> temp;
            convolution_into(a, b, temp);
            out.swap(temp);
            return;
        }
        if (a.size() > b.size()) { convolution_into(b, a, out); return; }
        const std::size_t length = a.size() + b.size() - 1;
        std::size_t z = 1;
        int levels = 0;
        while (z < length) { z *= 2; ++levels; }
        // If the result just exceeds a power of two, use a shorter cyclic
        // product. Preserve the fallback policy for unsupported padded lengths.
        const std::size_t half = z/2, tail = length-half;
        const bool fold = half >= 256 && b.size() <= half && tail <= 128 &&
                          tail*tail <= half*levels && supports(z);
        if (fold) { z = half; --levels; }
        if (use_direct(a.size(), b.size(), z, levels, &a == &b)) {
            direct(a,b,out);
            return;
        }
        if (!supports(z)) throw std::length_error("Padded NTT length must divide Mod-1");
        prepare(roots,z);
        out.reserve(std::max(length,z));
        out.assign(a.begin(), a.end());
        out.resize(z);
        forward(out,roots,a.size());
        if (&a == &b) {
            for (int& x : out) x = mul(x, x);
        } else {
            std::vector<int> local;
            auto& right = cache_workspace ? scratch : local;
            right.reserve(z);
            right.assign(b.begin(), b.end());
            right.resize(z);
            forward(right,roots,b.size());
            for (std::size_t i = 0; i < z; ++i) out[i] = mul(out[i], right[i]);
        }
        inverse_prefix(out,roots,std::min(length,z),true);
        if (fold) unfold(a,b,out,tail);
    }

    // Return the product of low-degree-first vectors. Use convolution_into to reuse output.
    std::vector<int> convolution(const std::vector<int>& a, const std::vector<int>& b) {
        std::vector<int> out;
        convolution_into(a, b, out);
        return out;
    }

    // Own a snapshot of a fixed factor's spectrum and its independent root table.
    // The parent and input vectors may be changed or destroyed after preparation.
    class Kernel {
        std::vector<int> table, spectrum;
        std::size_t size, limit;
    public:
        // Precompute for variable factors of at most max_length coefficients.
        // With z = bit_ceil(a.size()+max_length-1), use O(z log z) time and O(z) space.
        Kernel(const std::vector<int>& a, std::size_t max_length)
            : size(a.size()), limit(max_length) {
            if (!size || !limit) return;
            if (size > Mod-1 || limit > Mod-size)
                throw std::length_error("Fixed kernel length exceeds field capacity");
            std::size_t z = 1;
            while (z < size+limit-1) z *= 2;
            if (!supports(z)) throw std::length_error("Padded NTT length must divide Mod-1");
            prepare(table,z);
            spectrum.assign(z,0);
            std::copy(a.begin(),a.end(),spectrum.begin());
            forward(spectrum,table,size);
            // Scale once so all later products use an unscaled inverse.
            const int scale = Mod - (Mod-1)/static_cast<int>(z);
            for (int& x : spectrum) x = mul(x,scale);
        }

        // Compute a*b using two transforms of the prepared size. Reuse out as
        // the work vector. It may be the same vector as b.
        void convolve_into(const std::vector<int>& b, std::vector<int>& out) const {
            if (b.size() > limit) throw std::length_error("Fixed kernel input too long");
            if (spectrum.empty() || b.empty()) { out.clear(); return; }
            const std::size_t count = b.size(), length = size+count-1;
            out.reserve(spectrum.size());
            if (&out != &b) out.assign(b.begin(),b.end());
            out.resize(spectrum.size());
            forward(out,table,count);
            for (std::size_t i = 0; i < out.size(); ++i) out[i] = mul(out[i],spectrum[i]);
            inverse_prefix(out,table,length,false);
        }

        // Return a*b for b.size() <= max_length, retaining all zero coefficients.
        std::vector<int> convolve(const std::vector<int>& b) const {
            std::vector<int> out;
            convolve_into(b,out);
            // A short factor may use only a fraction of the prepared size.
            if (out.capacity() > 1024 && out.size() < out.capacity()/4)
                return std::vector<int>(out.begin(),out.end());
            return out;
        }
    };

    // For many products with one fixed factor, pass the largest planned b.size().
    // The padded transform for that bound must be supported, even for short factors.
    Kernel prepare_kernel(const std::vector<int>& a, std::size_t max_length) const {
        return Kernel(a,max_length);
    }
};

// Formal series over the same odd prime as NTT. Coefficients are low degree first.
// Precision n means exactly n output coefficients, with missing terms treated as zero.
// Reuse an instance across calls. The largest internal NTT must fit the field.
template<int Mod = 998244353, int Root = 0>
class FPS : public NTT<Mod,Root> {
    using Base = NTT<Mod,Root>;
    using Poly = std::vector<int>;
    using Base::norm;
    using Base::mul;
    using Base::sum;
    using Base::diff;
    std::vector<int> reciprocals{0,1};

    // Return coefficient i, including implicit zero terms, as a field element.
    static int coeff(const Poly& a, int i) {
        return i < static_cast<int>(a.size()) ? norm(a[i]) : 0;
    }

    // Restrict precision to indices representable by the integration table.
    static void check(int n) {
        if (n < 0 || n > Mod) throw std::out_of_range("Expected precision in [0, Mod]");
    }

    // Return a scalar inverse for a nonzero normalized field element.
    static int reciprocal(int x) {
        if (!x) throw std::domain_error("Zero has no inverse");
        return Base::power(x, Mod-2);
    }

    // Choose the smaller square root of a nonzero leading coefficient.
    static int scalar_sqrt(int a) {
        if (a == 1) return 1;
        if (Base::power(a, (Mod-1)/2) != 1) throw std::domain_error("No square root");
        int odd = Mod-1, k = 0;
        while (!(odd & 1)) { odd >>= 1; ++k; }
        int x = Base::power(a, (odd+1)/2), v = Base::power(a, odd);
        int w = Base::power(Base::root, odd);
        while (v != 1) {
            int h = 0, y = v;
            while (y != 1) { y = mul(y,y); ++h; }
            int z = w;
            for (int i = h+1; i < k; ++i) z = mul(z,z);
            x = mul(x,z);
            w = mul(z,z);
            v = mul(v,w);
            k = h;
        }
        return std::min(x, Mod-x);
    }

    // Normalize and remove trailing zeros. The zero polynomial is an empty vector.
    static void trim(Poly& a) {
        for (int& x : a) x = norm(x);
        while (!a.empty() && !a.back()) a.pop_back();
    }

    // Count the effective input terms modulo X^n, ignoring high multiples of Mod.
    static int terms(const Poly& a, int n) {
        int end = std::min(static_cast<int>(a.size()),n);
        while (end && !norm(a[end-1])) --end;
        return end;
    }

    // Cache 1/i through last < Mod, sharing the table between integrals and exp.
    void prepare_reciprocals(int last) {
        for (int i = static_cast<int>(reciprocals.size()); i <= last; ++i)
            reciprocals.push_back(Mod - mul(Mod/i,reciprocals[Mod%i]));
    }

    static constexpr int short_limit = 32;

    // Add the last min(i,len-1) outputs times reversed, normalized weights.
    // Each batch leaves room for one incoming residue even for 31-bit primes.
    static int short_dot(int initial, const int* weights, const Poly& out, int i, int len) {
        constexpr auto safe = (~0ULL - (Mod-1)) / (Mod-1) / (Mod-1);
        int count = std::min(i,len-1);
        const int* w = weights + (len-1-count);
        const int* x = out.data() + (i-count);
        unsigned long long acc = initial;
        if constexpr (safe < short_limit-1) {
            constexpr int width = static_cast<int>(safe);
            while (count > width) {
                for (int j = 0; j < width; ++j) acc += 1ULL*w[j]*x[j];
                acc %= Mod;
                w += width;
                x += width;
                count -= width;
            }
        }
        for (int j = 0; j < count; ++j) acc += 1ULL*w[j]*x[j];
        return static_cast<int>(acc % Mod);
    }

    // Compute f/a modulo X^n in O(n*len) for a short denominator with len
    // effective terms and a nonzero constant. Feed the result back in place.
    static Poly short_quotient(Poly f, const Poly& a, int len, int n) {
        const int scale = reciprocal(norm(a[0]));
        for (int& x : f) x = mul(x,scale);
        f.resize(n);
        if (len == 1) return f;
        int weights[short_limit-1];
        for (int j = 1; j < len; ++j)
            weights[len-1-j] = diff(0,mul(norm(a[j]),scale));
        for (int i = 1; i < n; ++i) f[i] = short_dot(f[i],weights,f,i,len);
        return f;
    }

    // Copy a normalized polynomial of at most 2*z terms modulo X^z-1.
    static void fold(const Poly& a, std::size_t z, Poly& out) {
        out.reserve(z);
        out.assign(a.begin(),a.begin()+std::min(z,a.size()));
        out.resize(z);
        for (std::size_t i = z; i < a.size(); ++i) out[i-z] = sum(out[i-z],a[i]);
    }

    // Recover only the low d = deg(b) terms of a-q*b. With d <= z < |a| <= 2z
    // and z a transform length, the wrapped terms of q*b are exactly a[z:].
    void subtract_product(Poly& a, const Poly& q, const Poly& b) {
        const std::size_t d = b.size()-1;
        std::size_t z = 1;
        int levels = 0;
        while (z < d) { z *= 2; ++levels; }
        if (z < a.size() && a.size() <= 2*z && Base::supports(z)
            && !this->use_direct(std::min(q.size(),b.size()),std::max(q.size(),b.size()),
                                 2*z,levels+1,false)) {
            Poly left, local;
            auto& right = this->cache_workspace ? this->scratch : local;
            fold(q,z,left);
            fold(b,z,right);
            this->butterfly(left);
            this->butterfly(right);
            for (std::size_t i = 0; i < z; ++i) left[i] = mul(left[i],right[i]);
            this->butterfly_inv(left);
            const int scale = Mod - (Mod-1)/static_cast<int>(z);
            for (std::size_t i = 0; i < d; ++i) {
                if (i+z < a.size()) a[i] = sum(a[i],a[i+z]);
                a[i] = diff(a[i],mul(left[i],scale));
            }
            return;
        }
        // A very long quotient contributes only its first d terms.
        Poly product;
        if (q.size() > d)
            product = this->convolution(Poly(q.begin(),q.begin()+d),Poly(b.begin(),b.end()-1));
        else
            product = this->convolution(q,b);
        for (std::size_t i = 0; i < d; ++i) a[i] = diff(a[i],product[i]);
    }

    // Divide trimmed field polynomials by nonzero b. Request a quotient only
    // for public divmod so a remainder-tree descent never holds a retired one.
    Poly remainder(Poly a, const Poly& b, Poly* quotient = nullptr) {
        if (a.size() < b.size()) {
            if (a.capacity() > 1024 && a.size() < a.capacity()/4) return Poly(a);
            return a;
        }
        const int len = static_cast<int>(a.size()-b.size()+1);
        if (len <= 24 || b.size() <= 24) {
            const int inv_lead = reciprocal(b.back());
            if (quotient) quotient->resize(len);
            for (int i = len-1; i >= 0; --i) {
                const int c = mul(a[i+b.size()-1],inv_lead);
                if (quotient) (*quotient)[i] = c;
                for (std::size_t j = 0; j+1 < b.size(); ++j)
                    a[i+j] = diff(a[i+j],mul(c,b[j]));
            }
        } else {
            Poly q;
            {
                Poly top(a.rbegin(),a.rbegin()+len);
                Poly rev(b.rbegin(),b.rbegin()+std::min(b.size(),top.size()));
                q = this->convolution(top,inv(rev,len));
            }
            q.resize(len);
            std::reverse(q.begin(),q.end());
            subtract_product(a,q,b);
            if (quotient) *quotient = std::move(q);
        }
        a.resize(b.size()-1);
        while (!a.empty() && !a.back()) a.pop_back();
        if (a.capacity() > 3*a.size()) Poly(a).swap(a);
        return a;
    }

    // Extend b=exp(a) from k to m<=2*k. The first k-1 coefficients of
    // a'*b-b' vanish. A length-2k cyclic product preserves the next m-k.
    void extend_exp(const Poly& a, Poly& b, int m) {
        const int k = static_cast<int>(b.size()), z = 2*k, h = m-k;
        Poly right(b), high(z);
        right.resize(z);
        for (int i = 1; i < m; ++i) high[i-1] = mul(i,coeff(a,i));
        this->butterfly(high);
        this->butterfly(right);
        for (int i = 0; i < z; ++i) high[i] = mul(high[i],right[i]);
        this->butterfly_inv(high);
        std::copy(high.begin()+k-1,high.begin()+m-1,high.begin());
        high.resize(h);
        // Integrate (a'*b-b')/b to recover the high part of a-log(b).
        Poly fix = this->convolution(high,inv(b,h));
        Poly().swap(high);
        prepare_reciprocals(m-1);
        fix.resize(h);
        for (int i = 0; i < h; ++i) fix[i] = mul(fix[i],reciprocals[k+i]);
        const int iz = Mod - (Mod-1)/z;
        if (2*h <= k) {
            // Only h low coefficients enter the last, partial correction.
            Poly extra = this->convolution(Poly(b.begin(),b.begin()+h),fix);
            for (int i = 0; i < h; ++i) b.push_back(mul(extra[i],iz));
        } else {
            // Reuse the transform of b and normalize both inverse passes once.
            fix.resize(z);
            this->butterfly(fix);
            for (int i = 0; i < z; ++i) fix[i] = mul(fix[i],right[i]);
            this->butterfly_inv(fix);
            const int scale = mul(iz,iz);
            for (int i = 0; i < h; ++i) b.push_back(mul(fix[i],scale));
        }
    }

    static constexpr int block = 32;

    // Build one monic product per block, avoiding per-point vectors. Keep
    // only the actual coefficients at internal nodes, not the NTT padding.
    std::vector<Poly> products(const Poly& points, bool include_root = true) {
        const int n = static_cast<int>(points.size());
        const int leaves = 1 + (n-1)/block;
        std::vector<Poly> tree(2*leaves);
        for (int i = 0; i < leaves; ++i) {
            const int first = i*block, len = std::min(block,n-first);
            Poly& p = tree[leaves+i];
            p.resize(len+1);
            p[0] = 1;
            for (int j = 0; j < len; ++j) {
                const int x = norm(points[first+j]);
                for (int k = j+1; k; --k) p[k] = diff(p[k-1],mul(p[k],x));
                p[0] = diff(0,mul(p[0],x));
            }
        }
        for (int i = leaves-1; i >= (include_root ? 1 : 2); --i) {
            auto& p = tree[i];
            this->convolution_into(tree[2*i],tree[2*i+1],p);
            if (p.capacity() > p.size()+p.size()/2) Poly(p).swap(p);
        }
        return tree;
    }

    // Propagate remainders to blocks, then evaluate each small remainder by Horner.
    // With consume=true, release each product when the descent no longer needs it.
    Poly evaluate(Poly a, std::vector<Poly>& tree, const Poly& points, bool consume = false) {
        const int n = static_cast<int>(points.size()), leaves = static_cast<int>(tree.size()/2);
        trim(a);
        if (!tree[1].empty() && a.size() >= tree[1].size())
            a = remainder(std::move(a),tree[1]);
        Poly result(n);
        // Descend with an already reduced parent polynomial. Depth is O(log n).
        auto visit = [&](auto&& self, int p, const Poly& f) -> void {
            if (consume) Poly().swap(tree[p]);
            if (p >= leaves) {
                const int first = (p-leaves)*block, last = first + std::min(block,n-first);
                for (int i = first; i < last; ++i) {
                    const int x = norm(points[i]);
                    int y = 0;
                    for (auto it = f.rbegin(); it != f.rend(); ++it) y = sum(mul(y,x),*it);
                    result[i] = y;
                }
                return;
            }
            for (int q = 2*p; q <= 2*p+1; ++q) {
                if (f.size() < tree[q].size()) self(self,q,f);
                else self(self,q,remainder(f,tree[q]));
            }
        };
        visit(visit,1,a);
        return result;
    }

public:
    using Base::Base;

    // Normalize and truncate or zero-pad a to precision n in O(n).
    static Poly trunc(const Poly& a, int n) {
        if (n < 0) throw std::out_of_range("Negative precision");
        Poly out(n);
        for (int i = 0; i < n && i < static_cast<int>(a.size()); ++i) out[i] = norm(a[i]);
        return out;
    }

    // Differentiate term by term. Empty and constant inputs give the empty vector.
    static Poly derivative(const Poly& a) {
        Poly out(a.empty() ? 0 : a.size()-1);
        for (int i = 1; i < static_cast<int>(a.size()); ++i) out[i-1] = mul(norm(a[i]),i);
        return out;
    }

    // Integrate with zero constant term, caching 1/i. Require degree + 1 < Mod.
    Poly integral(const Poly& a) {
        if (a.size() >= Mod) throw std::domain_error("Noninvertible integration index");
        prepare_reciprocals(static_cast<int>(a.size()));
        Poly out(a.size()+1);
        for (int i = 1; i < static_cast<int>(out.size()); ++i)
            out[i] = mul(norm(a[i-1]),reciprocals[i]);
        return out;
    }

    // Return 1/a modulo X^n for nonzero a[0]. Each doubling reuses the spectrum
    // of b in two length-2k cyclic products. Use a recurrence for short denominators.
    Poly inv(const Poly& a, int n) {
        if (n < 0) throw std::out_of_range("Negative precision");
        if (!n) return {};
        const int len = terms(a,n);
        if (!len) throw std::domain_error("Zero has no inverse");
        if (!this->cutoff && len <= short_limit) return short_quotient({1},a,len,n);
        Poly b{reciprocal(coeff(a,0))};
        b.reserve(n);
        Poly error, local;
        auto& spectrum = this->cache_workspace ? this->scratch : local;
        while (static_cast<int>(b.size()) < n) {
            const int k = static_cast<int>(b.size()), m = k + std::min(k,n-k);
            const bool legal = Base::supports(2ULL*k);
            if (!legal && static_cast<std::size_t>(k) > this->cutoff.value_or(48)
                       && 1LL*k*m > (1 << 20))
                throw std::length_error("Padded NTT length must divide Mod-1");
            // The coefficient recurrence also avoids a full transform for a tiny tail.
            if (!legal || static_cast<std::size_t>(k) <= this->cutoff.value_or(32)
                       || (!this->cutoff && m-k <= 8)) {
                for (int i = k; i < m; ++i) {
                    int x = 0;
                    const int end = std::min(i,len-1);
                    for (int j = 1; j <= end; ++j) x = sum(x,mul(norm(a[j]),b[i-j]));
                    b.push_back(diff(0,mul(x,b[0])));
                }
                continue;
            }
            const int z = 2*k;
            error.reserve(z);
            error.assign(a.begin(),a.begin()+std::min(m,len));
            error.resize(z);
            spectrum.reserve(z);
            spectrum.assign(b.begin(),b.end());
            spectrum.resize(z);
            this->butterfly(error);
            this->butterfly(spectrum);
            for (int i = 0; i < z; ++i) error[i] = mul(error[i],spectrum[i]);
            this->butterfly_inv(error);
            // Degrees >= 2k wrap only into [0,k), so discard the entire low half.
            std::fill_n(error.begin(),k,0);
            this->butterfly(error);
            for (int i = 0; i < z; ++i) error[i] = mul(error[i],spectrum[i]);
            this->butterfly_inv(error);
            // Both inverse transforms are unscaled. Apply -1/z^2 once.
            const int iz = Mod - (Mod-1)/z;
            const int scale = Mod - mul(iz,iz);
            b.resize(m);
            for (int i = k; i < m; ++i) b[i] = mul(error[i],scale);
        }
        return b;
    }

    // Return the formal series log(a) modulo X^n, requiring a[0] = 1.
    Poly log(const Poly& a, int n) {
        check(n);
        if (!n) return {};
        if (coeff(a,0) != 1) throw std::domain_error("Expected constant term one");
        const int len = terms(a,n);
        if (len <= 1) return Poly(n);
        Poly slope(len-1);
        for (int i = 1; i < len; ++i) slope[i-1] = mul(i,norm(a[i]));
        if (!this->cutoff && len <= short_limit)
            return integral(short_quotient(std::move(slope),a,len,n-1));
        Poly f = this->convolution(slope,inv(a,n-1));
        f.resize(n-1);
        return integral(f);
    }

    // Return the formal series exp(a) modulo X^n, requiring a[0] = 0.
    // Use b'=a'b for short inputs and the last few coefficients.
    Poly exp(const Poly& a, int n) {
        check(n);
        if (!n) return {};
        if (coeff(a,0)) throw std::domain_error("Expected constant term zero");
        const int len = terms(a,n);
        if (!len) { Poly one(n); one[0] = 1; return one; }
        if (!this->cutoff && len <= short_limit) {
            int weights[short_limit-1];
            for (int j = 1; j < len; ++j) weights[len-1-j] = mul(j,norm(a[j]));
            prepare_reciprocals(n-1);
            Poly b(n);
            b[0] = 1;
            for (int i = 1; i < n; ++i)
                b[i] = mul(short_dot(0,weights,b,i,len),reciprocals[i]);
            return b;
        }
        Poly b{1};
        b.reserve(n);
        while (static_cast<int>(b.size()) < n) {
            const int k = static_cast<int>(b.size()), m = k + std::min(k,n-k);
            if (!this->cutoff && m-k <= 8) {
                prepare_reciprocals(m-1);
                for (int i = k; i < m; ++i) {
                    const int end = std::min(i,len-1);
                    int x = 0;
                    for (int j = 1; j <= end; ++j) {
                        const int w = mul(j,norm(a[j]));
                        x = sum(x,mul(w,b[i-j]));
                    }
                    b.push_back(mul(x,reciprocals[i]));
                }
                continue;
            }
            if (k >= 256 && !this->cutoff && Base::supports(2ULL*k)) {
                extend_exp(a,b,m);
                continue;
            }
            Poly logarithm = log(b,m), high(m-k);
            for (int i = k; i < m; ++i) high[i-k] = diff(coeff(a,i),logarithm[i]);
            Poly extra = this->convolution(b,high);
            b.insert(b.end(), extra.begin(), extra.begin()+(m-k));
        }
        return b;
    }

    // Raise a to a nonnegative exponent modulo X^n. The zeroth power is one.
    // For powers 1..4 use truncation or a short multiplication chain when legal.
    Poly power(const Poly& a, long long exponent, int n) {
        check(n);
        if (exponent < 0) throw std::invalid_argument("Negative polynomial exponent");
        if (!n) return {};
        if (!exponent) { Poly one(n); one[0] = 1; return one; }
        if (exponent == 1) return trunc(a,n);
        const int len = terms(a,n);
        int first = 0;
        while (first < len && !norm(a[first])) ++first;
        if (first == len || first > (n-1)/exponent) return Poly(n);
        const int offset = static_cast<int>(first*exponent), m = n-offset;
        const int count = std::min(len-first,m);
        if (exponent <= 4) {
            // Near the field's length limit, log/exp may need a shorter transform.
            const std::size_t longest = exponent == 2 ? count : std::min(2LL*count-1,1LL*m);
            constexpr int max_ntt = (Mod-1) & -(Mod-1);
            if (2*longest-1 <= max_ntt || longest <= this->cutoff.value_or(48)
                || longest <= (1u<<20)/longest) {
                Poly f(a.begin()+first,a.begin()+first+count);
                Poly v = this->convolution(f,f);
                if (v.size() > static_cast<std::size_t>(m)) v.resize(m);
                if (exponent == 3) v = this->convolution(v,f);
                if (exponent == 4) v = this->convolution(v,v);
                v.resize(m);
                if (offset) v.insert(v.begin(),offset,0);
                return v;
            }
        }
        const int lead = coeff(a,first), inverse = reciprocal(lead);
        Poly f(count);
        for (int i = 0; i < count; ++i) f[i] = mul(norm(a[first+i]),inverse);
        f = log(f,m);
        for (int& x : f) x = mul(x,static_cast<int>(exponent % Mod));
        f = exp(f,m);
        const int scale = Base::power(lead,static_cast<int>(exponent % (Mod-1)));
        for (int& x : f) x = mul(x,scale);
        if (offset) f.insert(f.begin(),offset,0);
        return f;
    }

    // Return a square root modulo X^n or throw domain_error. Select the smaller
    // leading root, padding undetermined high terms with zeros.
    Poly sqrt(const Poly& a, int n) {
        if (n < 0) throw std::out_of_range("Negative precision");
        Poly out(n);
        int first = 0;
        while (first < n && !coeff(a,first)) ++first;
        if (first == n) return out;
        if (first & 1) throw std::domain_error("Odd leading degree");
        const int m = n-first;
        Poly b{scalar_sqrt(coeff(a,first))};
        b.reserve(m);
        const int inv_twice = reciprocal(sum(b[0],b[0]));
        while (static_cast<int>(b.size()) < m) {
            const int k = static_cast<int>(b.size()), end = k + std::min(k,m-k);
            if (!this->cutoff && end-k <= 8) {
                // In [X^i] b^2 only 2*b[0]*b[i] is unknown. Pair symmetric terms.
                for (int i = k; i < end; ++i) {
                    int x = 0;
                    for (int j = 1; j <= (i-1)/2; ++j) x = sum(x,mul(b[j],b[i-j]));
                    x = sum(x,x);
                    if (!(i&1)) x = sum(x,mul(b[i/2],b[i/2]));
                    b.push_back(mul(diff(coeff(a,first+i),x),inv_twice));
                }
                continue;
            }
            Poly sq = this->convolution(b,b);
            sq.resize(end);
            Poly high(end-k);
            for (int i = k; i < end; ++i) high[i-k] = diff(coeff(a,first+i),sq[i]);
            Poly fix = this->convolution(high,inv(b,end-k));
            for (int i = 0; i < end-k; ++i) b.push_back(mul(fix[i],Mod/2+1));
        }
        std::copy(b.begin(), b.end(), out.begin()+first/2);
        return out;
    }

    // Divide polynomials by reversing the leading terms. Return trimmed quotient and
    // remainder, with no trailing zeros. Require a nonzero divisor.
    std::pair<Poly,Poly> divmod(Poly a, Poly b) {
        trim(a); trim(b);
        if (b.empty()) throw std::domain_error("Zero polynomial divisor");
        Poly q;
        Poly r = remainder(std::move(a),b,&q);
        return {std::move(q),std::move(r)};
    }

    // Evaluate a polynomial at arbitrary points, including repeats. Use Horner for
    // small problems or a product tree in O(M(N) log N), N = total input size.
    Poly multipoint(const Poly& a, const Poly& points) {
        if (points.size() <= block || a.size() <= 24) {
            Poly result(points.size());
            for (std::size_t i = 0; i < points.size(); ++i) {
                const int x = norm(points[i]);
                for (auto it = a.rbegin(); it != a.rend(); ++it)
                    result[i] = sum(mul(result[i],x),norm(*it));
            }
            return result;
        }
        auto tree = products(points,a.size() > points.size());
        return evaluate(a,tree,points,true);
    }

    // Interpolate n values at distinct field points. Return n coefficients of degree < n.
    // Use one blocked product tree and O(n) live interpolation coefficients.
    Poly interpolate(const Poly& points, const Poly& values) {
        if (points.size() != values.size()) throw std::invalid_argument("Mismatched samples");
        if (points.empty()) return {};
        const int n = static_cast<int>(points.size());
        auto tree = products(points);
        const int leaves = static_cast<int>(tree.size()/2);
        Poly weights = evaluate(derivative(tree[1]),tree,points);
        // Batch-invert slopes using one reciprocal and the retired root buffer.
        Poly workspace;
        {
            auto& prefix = workspace;
            if (leaves > 1) prefix.swap(tree[1]);
            prefix.resize(n);
            int total = 1;
            for (int i = 0; i < n; ++i) {
                prefix[i] = total;
                total = mul(total,weights[i]);
            }
            if (!total) throw std::domain_error("Duplicate interpolation points");
            int inv_total = reciprocal(total);
            for (int i = n-1; i >= 0; --i) {
                const int w = mul(prefix[i],inv_total);
                inv_total = mul(inv_total,weights[i]);
                weights[i] = mul(norm(values[i]),w);
            }
        }
        // Combine one subtree at a time. Depth is logarithmic in the block count.
        auto merge = [&](auto&& self, int p) -> Poly {
            if (p >= leaves) {
                const auto& product = tree[p];
                const int first = (p-leaves)*block, len = static_cast<int>(product.size())-1;
                Poly out(len);
                for (int i = first; i < first+len; ++i) {
                    const int x = norm(points[i]);
                    int q = 0;
                    // Synthetic division by X-x yields the local Lagrange polynomial.
                    for (int j = len; j; --j) {
                        q = sum(product[j],mul(q,x));
                        out[j-1] = sum(out[j-1],mul(q,weights[i]));
                    }
                }
                return out;
            }
            Poly left = this->convolution(self(self,2*p),tree[2*p+1]);
            // Every completed right branch can reuse the batch-inversion buffer.
            this->convolution_into(self(self,2*p+1),tree[2*p],workspace);
            Poly().swap(tree[2*p]);
            Poly().swap(tree[2*p+1]);
            for (std::size_t j = 0; j < left.size(); ++j) left[j] = sum(left[j],workspace[j]);
            return left;
        };
        return merge(merge,1);
    }

    // Return f(X + shift) in ascending order with the original length.
    // Require a.size() <= Mod. One convolution of two length-n factors.
    Poly taylor_shift(const Poly& a, int shift) {
        if (a.size() > Mod) throw std::length_error("Noninvertible factorial");
        const int n = static_cast<int>(a.size());
        shift = norm(shift);
        if (n < 2 || !shift) return trunc(a,n);
        prepare_reciprocals(n-1);
        Poly left(n), right(n,1);
        int fact = 1;
        for (int i = 0; i < n; ++i) {
            if (i) {
                fact = mul(fact,i);
                right[i] = mul(mul(right[i-1],shift),reciprocals[i]);
            }
            left[n-1-i] = mul(norm(a[i]),fact);
        }
        // The reversed product contains i! times coefficient i of f(X + shift).
        Poly product = this->convolution(left,right);
        int scale = 1;
        for (int i = 0; i < n; ++i) {
            if (i) scale = mul(scale,reciprocals[i]);
            left[i] = mul(product[n-1-i],scale);
        }
        return left;
    }

    // Evaluate f(start * ratio^i) for 0 <= i < count, allowing repeated points.
    // Use Horner for short problems or a chirp transform in O(z log z) time
    // and O(z) space for z = bit_ceil(a.size() + count - 1).
    Poly geometric_eval(const Poly& a, int start, int ratio, int count) {
        if (count < 0) throw std::out_of_range("Negative sample count");
        if (!count) return {};
        start = norm(start);
        ratio = norm(ratio);
        if (!start || a.size() <= 1) return Poly(count,coeff(a,0));
        // Evaluate one field point by Horner's rule.
        auto value = [&](int x) {
            int y = 0;
            for (auto it = a.rbegin(); it != a.rend(); ++it) y = sum(mul(y,x),norm(*it));
            return y;
        };
        if (!ratio) {
            Poly out(count,coeff(a,0));
            out[0] = value(start);
            return out;
        }
        if (ratio == 1 || count == 1) return Poly(count,value(start));
        const auto samples = static_cast<std::size_t>(count);
        const std::size_t length = a.size()+samples-1;
        std::size_t z = 1;
        while (z < length) z *= 2;
        const bool small = std::min(a.size(),samples) <= this->cutoff.value_or(24);
        if (small || !Base::supports(z)) {
            if (!small && a.size() > (1u<<20)/samples)
                throw std::length_error("Unsupported geometric evaluation length");
            Poly out(count);
            for (int& y : out) {
                y = value(start);
                start = mul(start,ratio);
            }
            return out;
        }
        // For T(i) = i*(i-1)/2, i*j = T(i+j) - T(i) - T(j).
        // All wrapped terms fall below the needed middle coefficients.
        Poly left(z), local;
        auto& right = this->cache_workspace ? this->scratch : local;
        right.assign(z,0);
        const int inverse = reciprocal(ratio);
        int weight = 1, step = start;
        for (std::size_t j = 0; j < a.size(); ++j) {
            left[a.size()-1-j] = mul(norm(a[j]),weight);
            weight = mul(weight,step);
            step = mul(step,inverse);
        }
        weight = step = 1;
        for (std::size_t j = 0; j < length; ++j) {
            right[j] = weight;
            weight = mul(weight,step);
            step = mul(step,ratio);
        }
        this->butterfly(left);
        this->butterfly(right);
        for (std::size_t j = 0; j < z; ++j) left[j] = mul(left[j],right[j]);
        this->butterfly_inv(left);
        weight = Mod - (Mod-1)/static_cast<int>(z);
        step = 1;
        for (std::size_t i = 0; i < samples; ++i) {
            left[i] = mul(left[a.size()-1+i],weight);
            weight = mul(weight,step);
            step = mul(step,inverse);
        }
        // A long polynomial can be evaluated at very few points. In that case
        // release the transform storage instead of retaining it in the result.
        if (z > 1024 && samples < z/4) return Poly(left.begin(),left.begin()+count);
        left.resize(samples);
        return left;
    }
};
} // namespace cp

#endif  // CP_MATH_NTT_HPP
