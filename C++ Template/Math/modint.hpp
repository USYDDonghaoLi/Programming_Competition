#ifndef CP_MATH_MODINT_HPP
#define CP_MATH_MODINT_HPP
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace cp {

// One machine word per residue. Mod may be composite, but divisors must be units.
template<int Mod = 998244353>
class ModInt {
    static_assert(Mod >= 2, "Expected Mod >= 2");
    unsigned v = 0;

public:
    // Construct zero without a reduction.
    constexpr ModInt() = default;

    // Normalize a signed or unsigned integer, including GCC/Clang 128-bit types.
    template<class T, std::enable_if_t<std::numeric_limits<T>::is_integer, int> = 0>
    constexpr ModInt(T x) {
        if constexpr (std::numeric_limits<T>::is_signed) {
            const int r = static_cast<int>(x % Mod);
            v = r < 0 ? r + Mod : r;
        } else v = static_cast<unsigned>(x % Mod);
    }

    // Get the compile-time modulus.
    static constexpr int mod() { return Mod; }
    // Get the representative in [0, Mod).
    constexpr int val() const { return static_cast<int>(v); }
    // Explicit conversion avoids ambiguity in mixed integer arithmetic.
    explicit constexpr operator int() const { return val(); }
    // Test nonzero residues in conditions, including generic matrix multiplication.
    explicit constexpr operator bool() const { return v != 0; }

    // Add a residue with at most one subtraction.
    constexpr ModInt& operator+=(ModInt b) {
        v += b.v;
        if (v >= Mod) v -= Mod;
        return *this;
    }
    // Subtract a residue, correcting unsigned wraparound.
    constexpr ModInt& operator-=(ModInt b) {
        if (v < b.v) v += Mod;
        v -= b.v;
        return *this;
    }
    // Multiply two residues with a widened product.
    constexpr ModInt& operator*=(ModInt b) {
        v = static_cast<unsigned>(std::uint64_t(v) * b.v % Mod);
        return *this;
    }
    // Divide by a unit, throwing domain_error for a noninvertible divisor.
    ModInt& operator/=(ModInt b) { return *this *= b.inv(); }
    // Return the additive inverse.
    constexpr ModInt operator-() const { return ModInt{} - *this; }
    // Sum residues and allow integer operands on either side.
    friend constexpr ModInt operator+(ModInt a, ModInt b) { return a += b; }
    // Compute the modular difference.
    friend constexpr ModInt operator-(ModInt a, ModInt b) { return a -= b; }
    // Compute the modular product.
    friend constexpr ModInt operator*(ModInt a, ModInt b) { return a *= b; }
    // Divide by an invertible operand.
    friend ModInt operator/(ModInt a, ModInt b) { return a /= b; }
    // Compare normalized residues.
    friend constexpr bool operator==(ModInt a, ModInt b) { return a.v == b.v; }
    // Check whether normalized residues differ.
    friend constexpr bool operator!=(ModInt a, ModInt b) { return a.v != b.v; }

    // Return the inverse in O(log Mod), including for composite moduli.
    ModInt inv() const {
        long long a = v, b = Mod, x = 1, y = 0;
        while (b) {
            const long long q = a / b;
            const long long r = a - q*b, z = x - q*y;
            a = b; b = r; x = y; y = z;
        }
        if (a != 1) throw std::domain_error("Noninvertible modular divisor");
        return x;
    }

    // Raise to a signed exponent in O(log(|e|+1)). Negative exponents require a unit.
    constexpr ModInt pow(long long e) const {
        ModInt a = e < 0 ? inv() : *this, result = 1;
        std::uint64_t k = e < 0 ? 0 - std::uint64_t(e) : std::uint64_t(e);
        for (; k; k >>= 1, a *= a) if (k & 1) result *= a;
        return result;
    }

    // Read one signed 64-bit integer and normalize it.
    friend std::istream& operator>>(std::istream& in, ModInt& x) {
        long long value;
        if (in >> value) x = value;
        return in;
    }
    // Write the normalized nonnegative representative.
    friend std::ostream& operator<<(std::ostream& out, ModInt x) { return out << x.v; }
};
} // namespace cp

#endif  // CP_MATH_MODINT_HPP
