#ifndef CP_MATH_MATRIX_HPP
#define CP_MATH_MATRIX_HPP
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// Dense row-major matrices. Matrix<long double> for real arithmetic,
// Matrix<int, 998244353> for modular arithmetic. Keep ordinary integer products in range.
template<class T = long long, int Mod = 0>
class Matrix {
    static_assert(Mod == 0 || (Mod >= 2 && std::is_integral_v<T> && sizeof(T) >= 4 && sizeof(T) <= 8),
                  "Modular entries require a 32-bit or 64-bit integer type");
    std::vector<T> data;

    // Reduce an integral entry or intermediate to a nonnegative field residue.
    template<class U>
    static T norm(U x) {
        const long long r = static_cast<long long>(x % Mod);
        return static_cast<T>(r < 0 ? r+Mod : r);
    }

    // Multiply normalized 32-bit residues in safe batches. Each batch starts
    // with at most Mod-1 and adds at most batch * (Mod-1)^2 to each lane.
    void multiply_batched(const Matrix& b, Matrix& out) const {
        using Word = std::uint64_t;
        constexpr Word high = Mod - 1;
        constexpr Word batch = (std::numeric_limits<Word>::max() - high) / (high * high);
        // Products and powers already contain residues. Only copy raw inputs.
        const T* right = b.data.data();
        std::vector<T> normalized;
        if (std::any_of(b.data.begin(), b.data.end(), [](T v) {
                return static_cast<std::uint32_t>(v) >= static_cast<std::uint32_t>(Mod);
            })) {
            normalized.resize(b.data.size());
            for (std::size_t j = 0; j < b.data.size(); ++j) normalized[j] = norm(b.data[j]);
            right = normalized.data();
        }
        std::vector<Word> sums(b.cols);
        for (int i = 0; i < rows; ++i) {
            std::fill(sums.begin(), sums.end(), 0);
            for (int k = 0; k < cols;) {
                const int end = k + static_cast<int>(std::min<Word>(cols - k, batch));
                for (; k < end; ++k) {
                    // Expose two unsigned 32-bit operands for a widening multiply.
                    const Word x = static_cast<std::uint32_t>(norm((*this)[i][k]));
                    if (!x) continue;
                    const auto* src = right + static_cast<std::size_t>(k) * b.cols;
                    for (int j = 0; j < b.cols; ++j) sums[j] += x * static_cast<std::uint32_t>(src[j]);
                }
                if (k != cols) for (Word& v : sums) v %= Mod;
            }
            for (int j = 0; j < b.cols; ++j) out[i][j] = static_cast<T>(sums[j] % Mod);
        }
    }

    // For a nonzero residue modulo a prime, compute its multiplicative inverse.
    static T inverse_entry(T x) {
        long long a = x, result = 1;
        for (int e = Mod-2; e; e >>= 1) {
            if (e & 1) result = result*a % Mod;
            a = a*a % Mod;
        }
        return static_cast<T>(result);
    }

    // Swap two entire rows of the same matrix in O(cols).
    void swap_rows(int a, int b) {
        if (a != b) std::swap_ranges((*this)[a], (*this)[a]+cols, (*this)[b]);
    }

    // On a prime field augmented matrix, reduce the first rows columns to I.
    // Return the original determinant, or zero if the square left block is singular.
    T eliminate(bool full) {
        static_assert(Mod > 0, "A prime modulus is required");
        assert(rows <= cols);
        for (T& v : data) v = norm(v);
        T det = 1;
        for (int i = 0; i < rows; ++i) {
            int p = i;
            while (p < rows && !(*this)[p][i]) ++p;
            if (p == rows) return 0;
            if (p != i) { swap_rows(p,i); det = Mod - det; }
            T* pivot = (*this)[i];
            det = static_cast<T>(1LL*det*pivot[i] % Mod);
            const T inv = inverse_entry(pivot[i]);
            for (int k = i; k < cols; ++k) pivot[k] = static_cast<T>(1LL*pivot[k]*inv % Mod);
            for (int j = full ? 0 : i+1; j < rows; ++j) {
                T* row = (*this)[j];
                if (i == j || !row[i]) continue;
                const long long factor = row[i];
                for (int k = i; k < cols; ++k)
                    row[k] = norm(static_cast<long long>(row[k]) - factor*static_cast<long long>(pivot[k]));
            }
        }
        return det;
    }

public:
    int rows, cols;

    // Allocate an r by c zero matrix with nonnegative dimensions in O(r*c).
    Matrix(int r, int c) : data(static_cast<std::size_t>(r)*c), rows(r), cols(c) {}

    // Copy a rectangular nested vector into contiguous storage.
    explicit Matrix(const std::vector<std::vector<T>>& a)
        : Matrix(static_cast<int>(a.size()), a.empty() ? 0 : static_cast<int>(a[0].size())) {
        for (int i = 0; i < rows; ++i) {
            assert(static_cast<int>(a[i].size()) == cols);
            if (cols) std::copy(a[i].begin(), a[i].end(), (*this)[i]);
        }
    }

    // Access a writable row using matrix[row][col], with both indices zero-based.
    T* operator[](int row) { return data.data() + static_cast<std::size_t>(row)*cols; }

    // Access a read-only row with zero-based indices.
    const T* operator[](int row) const { return data.data() + static_cast<std::size_t>(row)*cols; }

    // Construct the n by n identity in O(n^2).
    static Matrix identity(int n) {
        Matrix result(n,n);
        for (int i = 0; i < n; ++i) result[i][i] = 1;
        return result;
    }

    // Return a transposed copy in O(rows*cols).
    Matrix transpose() const {
        Matrix result(cols,rows);
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < cols; ++j) result[j][i] = (*this)[i][j];
        return result;
    }

    // Add matrices of identical shape, reducing modular entries.
    Matrix operator+(const Matrix& b) const {
        assert(rows == b.rows && cols == b.cols);
        Matrix out(rows,cols);
        for (std::size_t i = 0; i < data.size(); ++i) {
            if constexpr (Mod) out.data[i] = norm(1LL*norm(data[i])+norm(b.data[i]));
            else out.data[i] = data[i]+b.data[i];
        }
        return out;
    }

    // Subtract a matrix of identical shape.
    Matrix operator-(const Matrix& b) const {
        assert(rows == b.rows && cols == b.cols);
        Matrix out(rows,cols);
        for (std::size_t i = 0; i < data.size(); ++i) {
            if constexpr (Mod) out.data[i] = norm(static_cast<long long>(norm(data[i]))
                                                 - static_cast<long long>(norm(b.data[i])));
            else out.data[i] = data[i]-b.data[i];
        }
        return out;
    }

    // Multiply compatible matrices in O(rows*cols*b.cols). Traverse rows contiguously,
    // skip zero factors and delay reductions. Batch 32-bit modular entries when
    // several rows share the normalized copy of b. Skinny products use one wide row.
    Matrix operator*(const Matrix& b) const {
        assert(cols == b.rows);
        Matrix out(rows,b.cols);
        if (!rows || !cols || !b.cols) return out;
        if constexpr (Mod) {
            if constexpr (sizeof(T) == 4) {
                if (rows >= 4) {
                    multiply_batched(b, out);
                    return out;
                }
            }
            std::vector<__int128> sums(b.cols);
            for (int i = 0; i < rows; ++i) {
                std::fill(sums.begin(), sums.end(), 0);
                for (int k = 0; k < cols; ++k) {
                    const auto x = static_cast<__int128>(norm((*this)[i][k]));
                    if (!x) continue;
                    const T* src = b[k];
                    for (int j = 0; j < b.cols; ++j) sums[j] += x*src[j];
                }
                for (int j = 0; j < b.cols; ++j) out[i][j] = norm(sums[j]);
            }
        } else {
            for (int i = 0; i < rows; ++i) {
                T* dest = out[i];
                for (int k = 0; k < cols; ++k) {
                    const T x = (*this)[i][k];
                    if (!x) continue;
                    const T* src = b[k];
                    for (int j = 0; j < b.cols; ++j) dest[j] += x*src[j];
                }
            }
        }
        return out;
    }

    // Optional dense tiled product. Keep k in increasing order for each cell.
    // Modular products normalize inputs once and use safe batches of 64-bit sums.
    Matrix multiply_blocked(const Matrix& b, int tile = 32) const {
        if (cols != b.rows || tile <= 0) throw std::invalid_argument("Invalid tiled product");
        Matrix out(rows,b.cols);
        if (!rows || !cols || !b.cols) return out;
        if constexpr (Mod) {
            using Word = std::uint64_t;
            constexpr Word high = Mod - 1;
            constexpr Word safe = (std::numeric_limits<Word>::max() - high) / high / high;
            const int step = static_cast<int>(std::min<Word>(safe, static_cast<Word>(tile)));
            std::vector<std::uint32_t> right(b.data.size());
            for (std::size_t i = 0; i < right.size(); ++i)
                right[i] = static_cast<std::uint32_t>(norm(b.data[i]));
            std::vector<Word> sums(static_cast<std::size_t>(std::min(tile,b.cols)));
            for (int k0 = 0; k0 < cols; ) {
                const int end = k0 + std::min(step,cols-k0);
                for (int j0 = 0; j0 < b.cols; ) {
                    const int width = std::min(tile,b.cols-j0);
                    for (int i = 0; i < rows; ++i) {
                        T* dest = out[i]+j0;
                        for (int j = 0; j < width; ++j) sums[j] = static_cast<Word>(dest[j]);
                        for (int k = k0; k < end; ++k) {
                            const Word x = static_cast<Word>(norm((*this)[i][k]));
                            const auto* src = right.data()+static_cast<std::size_t>(k)*b.cols+j0;
                            for (int j = 0; j < width; ++j) sums[j] += x*src[j];
                        }
                        for (int j = 0; j < width; ++j) dest[j] = static_cast<T>(sums[j]%Mod);
                    }
                    j0 += width;
                }
                k0 = end;
            }
        } else {
            for (int k0 = 0; k0 < cols; ) {
                const int end = k0 + std::min(tile,cols-k0);
                for (int j0 = 0; j0 < b.cols; ) {
                    const int limit = j0 + std::min(tile,b.cols-j0);
                    for (int i = 0; i < rows; ++i)
                        for (int k = k0; k < end; ++k) {
                            const T x = (*this)[i][k];
                            if (x) for (int j = j0; j < limit; ++j) out[i][j] += x*b[k][j];
                        }
                    j0 = limit;
                }
                k0 = end;
            }
        }
        return out;
    }

    // Raise a square matrix to e with the optional tiled product.
    Matrix power_blocked(unsigned long long e, int tile = 32) const {
        if (rows != cols || tile <= 0) throw std::invalid_argument("Invalid tiled power");
        Matrix result = identity(rows), a = *this;
        while (e) {
            if (e & 1) result = result.multiply_blocked(a,tile);
            e >>= 1;
            if (e) a = a.multiply_blocked(a,tile);
        }
        return result;
    }

    // For a square matrix and unsigned exponent, return A^e in O(n^3 log(e+1)).
    Matrix power(unsigned long long e) const {
        assert(rows == cols);
        if (!e) return identity(rows);
        Matrix a = *this;
        if constexpr (Mod) for (auto& v : a.data) v = norm(v);
        while (!(e & 1)) { a = a*a; e >>= 1; }
        Matrix result = a;
        while ((e >>= 1)) {
            a = a*a;
            if (e & 1) result = result*a;
        }
        return result;
    }

    // For prime Mod, reduce [A|B] in place to [I|inv(A)B]. False means A is singular.
    bool gauss_jordan_mod() { return eliminate(true) != 0; }

    // Return the inverse of a square matrix over a prime field or nullopt in O(n^3).
    std::optional<Matrix> inverse_mod() const {
        assert(rows == cols);
        Matrix aug(rows,2*cols);
        for (int i = 0; i < rows; ++i) {
            std::copy_n((*this)[i], cols, aug[i]);
            aug[i][i+cols] = 1;
        }
        if (!aug.gauss_jordan_mod()) return std::nullopt;
        Matrix out(rows,cols);
        for (int i = 0; i < rows; ++i) std::copy_n(aug[i]+cols,cols,out[i]);
        return out;
    }

    // Return the determinant for a square matrix over a prime field in O(n^3).
    T determinant_mod() const {
        assert(rows == cols);
        return Matrix(*this).eliminate(false);
    }

    // For any Mod >= 2, use Euclidean elimination without inverses in O(n^3 log Mod).
    T determinant_general_mod() const {
        static_assert(Mod >= 2, "Supply a positive modulus");
        assert(rows == cols);
        Matrix a = *this;
        for (T& v : a.data) v = norm(v);
        long long det = 1;
        for (int i = 0; i < rows; ++i) {
            for (int j = i+1; j < rows; ++j) {
                while (a[j][i]) {
                    const long long q = a[i][i] / a[j][i];
                    for (int k = i; k < cols; ++k)
                        a[i][k] = norm(static_cast<long long>(a[i][k]) - q*static_cast<long long>(a[j][k]));
                    a.swap_rows(i,j);
                    det = -det;
                }
            }
            if (!a[i][i]) return 0;
            det = det*static_cast<long long>(a[i][i]) % Mod;
        }
        return norm(det);
    }

    // Return the signed determinant in O(n^3). Scale the default threshold
    // by the original column magnitude. A nonnegative eps is an absolute cutoff.
    long double determinant_float(long double eps = -1) const {
        assert(rows == cols);
        std::vector<long double> a(data.begin(),data.end());
        std::vector<long double> tol(cols, eps);
        if (eps < 0) {
            const long double rel = rows * std::numeric_limits<long double>::epsilon();
            for (int j = 0; j < cols; ++j) {
                long double scale = 0;
                for (int i = 0; i < rows; ++i)
                    scale = std::max(scale, std::abs(a[std::size_t(i)*cols+j]));
                tol[j] = rel * scale;
            }
        }
        long double det = 1;
        for (int i = 0; i < rows; ++i) {
            auto* pivot = a.data() + std::size_t(i) * cols;
            auto* best = pivot;
            for (int j = i+1; j < rows; ++j) {
                auto* row = a.data() + std::size_t(j) * cols;
                if (std::abs(row[i]) > std::abs(best[i])) best = row;
            }
            if (std::abs(best[i]) <= tol[i]) return 0;
            if (best != pivot) {
                std::swap_ranges(best+i, best+cols, pivot+i);
                det = -det;
            }
            det *= pivot[i];
            for (int j = i+1; j < rows; ++j) {
                auto* row = a.data() + std::size_t(j) * cols;
                const long double q = row[i]/pivot[i];
                for (int k = i+1; k < cols; ++k) row[k] -= q*pivot[k];
            }
        }
        return det;
    }

    // On an augmented floating matrix, return 0 for no solution, 1 for a unique
    // solution or 2 for infinitely many. Fill one solution with free variables zero.
    // Use scale-aware thresholds by default, or pass eps >= 0 for absolute tolerance.
    int gauss_float(std::vector<T>& solution, T eps = T(-1)) const {
        static_assert(std::is_floating_point_v<T>, "Use a floating-point matrix");
        assert(cols > 0);
        Matrix a = *this;
        const T rel = std::max(rows, cols-1) * std::numeric_limits<T>::epsilon();
        std::vector<T> tol(cols-1, eps), rhs(rows);
        if (eps < 0) {
            std::fill(tol.begin(), tol.end(), T{});
            for (int i = 0; i < rows; ++i) {
                for (int j = 0; j+1 < cols; ++j)
                    tol[j] = std::max(tol[j], std::abs(a[i][j]));
                // Scale before accumulation so two large finite RHS values
                // do not overflow just while estimating the error bound.
                rhs[i] = rel * std::abs(a[i][cols-1]);
            }
            for (T& v : tol) v *= rel;
        }
        int rank = 0;
        std::vector<int> pivots;
        for (int j = 0; j+1 < cols && rank < rows; ++j) {
            int p = rank;
            for (int i = rank+1; i < rows; ++i)
                if (std::abs(a[i][j]) > std::abs(a[p][j])) p = i;
            if (std::abs(a[p][j]) <= tol[j]) continue;
            a.swap_rows(p,rank);
            std::swap(rhs[p], rhs[rank]);
            const T value = a[rank][j];
            if (eps < 0) rhs[rank] /= std::abs(value);
            for (int k = j; k < cols; ++k) a[rank][k] /= value;
            for (int i = rank + 1; i < rows; ++i) {
                const T factor = a[i][j];
                if (!factor) continue;
                if (eps < 0) rhs[i] += std::abs(factor) * rhs[rank];
                for (int k = j; k < cols; ++k) a[i][k] -= factor*a[rank][k];
            }
            pivots.push_back(j);
            ++rank;
        }
        solution.clear();
        for (int i = rank; i < rows; ++i)
            if (std::abs(a[i][cols-1]) > (eps < 0 ? rhs[i] : eps)) return 0;
        solution.assign(cols-1,T{});
        for (int i = rank-1; i >= 0; --i) {
            T value = a[i][cols-1];
            for (int j = i+1; j < rank; ++j) value -= a[i][pivots[j]] * solution[pivots[j]];
            solution[pivots[i]] = value;
        }
        return rank == cols-1 ? 1 : 2;
    }
};
} // namespace cp

#endif  // CP_MATH_MATRIX_HPP
