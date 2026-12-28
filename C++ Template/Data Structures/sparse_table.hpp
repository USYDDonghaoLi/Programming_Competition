#ifndef CP_DATA_STRUCTURES_SPARSE_TABLE_HPP
#define CP_DATA_STRUCTURES_SPARSE_TABLE_HPP
#include <cassert>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace cp {

template<class T, class Op>
class SparseTable {
    Op op;
    std::vector<std::vector<T>> table;

public:
    // Build for an associative idempotent binary operation in O(n log n) time and space.
    SparseTable(const std::vector<T>& values, Op operation) : op(operation), table{values} {
        int n = static_cast<int>(values.size());
        for (int half = 1; half <= n / 2; half *= 2) {
            const auto& prev = table.back();
            std::vector<T> row;
            row.reserve(n - 2 * half + 1);
            for (int i = 0; i <= n - 2 * half; ++i)
                row.push_back(op(prev[i], prev[i + half]));
            table.emplace_back();
            table.back().swap(row);
        }
    }

    // Combine a nonempty range [l, r) in O(1) with two overlapping blocks.
    T query(int l, int r) const {
        assert(0 <= l && l < r && r <= static_cast<int>(table[0].size()));
        int k = 31 - __builtin_clz(static_cast<unsigned>(r - l));
        return op(table[k][l], table[k][r - (1 << k)]);
    }
};

// Static range extrema with one monotone-stack mask per endpoint and a sparse
// table only over block winners. B = bit_width(n), so preprocessing is O(n).
template<class T, class Compare = std::less<T>>
class BlockRMQ {
    std::vector<T> values_;
    Compare better_;
    int width_ = 1;
    std::vector<std::uint32_t> masks_;
    std::vector<std::vector<int>> table_;

    // Compare candidates in left-to-right order and keep the earlier index on ties.
    int choose(int a, int b) const { return better_(values_[b], values_[a]) ? b : a; }

    // Query a nonempty [l,r) within one block by isolating its earliest candidate.
    int inside(int l, int r) const {
        const int offset = l % width_;
        const auto live = masks_[r - 1] >> offset;
        return l + __builtin_ctz(live);
    }

public:
    // Build in O(n) time and space. Use strict std::less<T> for min or std::greater<T>
    // for max. The number of values must fit int. Empty input allows no queries.
    explicit BlockRMQ(std::vector<T> values, Compare better = Compare{})
        : values_(std::move(values)), better_(better), masks_(values_.size()) {
        const int n = static_cast<int>(values_.size());
        if (!n) return;
        width_ = 32 - __builtin_clz(static_cast<unsigned>(n));
        std::vector<int> winners;
        winners.reserve((n - 1) / width_ + 1);
        std::uint32_t mask = 0;
        for (int i = 0; i < n; ++i) {
            const int offset = i % width_, base = i - offset;
            if (!offset) mask = 0;
            while (mask) {
                const int top = 31 - __builtin_clz(mask);
                if (!better_(values_[i], values_[base + top])) break;
                mask ^= std::uint32_t{1} << top;
            }
            masks_[i] = mask |= std::uint32_t{1} << offset;
            if (offset + 1 == width_ || i + 1 == n) winners.push_back(base + __builtin_ctz(mask));
        }
        const int blocks = static_cast<int>(winners.size());
        table_.push_back(std::move(winners));
        for (int half = 1; half <= blocks / 2; half *= 2) {
            const auto& prev = table_.back();
            std::vector<int> row(blocks - 2 * half + 1);
            for (int i = 0; i <= blocks - 2 * half; ++i)
                row[i] = choose(prev[i], prev[i + half]);
            table_.push_back(std::move(row));
        }
    }

    // Return the leftmost best index in nonempty [l,r) in O(1).
    int arg_query(int l, int r) const {
        assert(0 <= l && l < r && r <= static_cast<int>(values_.size()));
        const int first = l / width_, last = (r - 1) / width_;
        if (first == last) return inside(l, r);
        int best = inside(l, (first + 1) * width_);
        const int middle = last - first - 1;
        if (middle) {
            const int k = 31 - __builtin_clz(static_cast<unsigned>(middle));
            const auto& row = table_[k];
            best = choose(best, choose(row[first + 1], row[last - (1 << k)]));
        }
        return choose(best, inside(last * width_, r));
    }

    // Return the winning value in nonempty [l,r) in O(1) plus copying T.
    T query(int l, int r) const { return values_[arg_query(l, r)]; }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_SPARSE_TABLE_HPP
