#ifndef CP_DATA_STRUCTURES_DISJOINT_SPARSE_TABLE_HPP
#define CP_DATA_STRUCTURES_DISJOINT_SPARSE_TABLE_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>
#include <vector>

namespace cp {

// Static ordered products. C++17: DisjointSparseTable t(values, op, identity).
// Use t.prod(l,r) on zero-based [l,r). Neither commutativity nor idempotence
// is required. For example, use matrix multiplication and the identity matrix.
template<class T, class Op>
class DisjointSparseTable {
    Op op;
    T identity;
    std::vector<std::vector<T>> rows;

public:
    // Build in O(n log n) operations and stored values. Pass a pure associative
    // operation and its two-sided identity. T must be copyable. The operation
    // must be callable on a const object, e.g. a lambda or operator() const.
    DisjointSparseTable(std::vector<T> values, Op operation,
                        typename std::vector<T>::value_type neutral)
        : op(std::move(operation)), identity(std::move(neutral)) {
        const std::size_t n = values.size();
        // Adjacent pairs split at bit zero already have singleton halves.
        rows.push_back(std::move(values));
        for (std::size_t half = 2; half < n; half *= 2) {
            const std::size_t width = 2 * half, tail = n % width;
            // Drop the final block if it has no right half at this level.
            const std::size_t end = tail <= half ? n - tail : n;
            const auto& base = rows.front();
            std::vector<T> row(base.begin(), base.begin() + static_cast<std::ptrdiff_t>(end));
            for (std::size_t mid = half; mid < end; mid += width) {
                for (std::size_t i = mid - 1; i > mid - half; --i)
                    row[i-1] = op(base[i-1], row[i]);
                for (std::size_t i = mid + 1; i < std::min(mid + half, end); ++i)
                    row[i] = op(row[i-1], base[i]);
            }
            rows.push_back(std::move(row));
        }
    }

    // Fold [l,r) in order with at most one call to op. Return the identity
    // for an empty range. Require 0 <= l <= r <= values.size().
    T prod(std::size_t l, std::size_t r) const {
        assert(l <= r && r <= rows.front().size());
        if (l == r) return identity;
        const std::size_t last = r - 1;
        if (l == last) return rows.front()[l];
        // The highest differing bit separates a left suffix and a right prefix.
        const auto level = static_cast<std::size_t>(63 - __builtin_clzll(l ^ last));
        const auto& row = rows[level];
        return op(row[l], row[last]);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_DISJOINT_SPARSE_TABLE_HPP
