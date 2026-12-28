#ifndef CP_OFFLINE_CDQ_HPP
#define CP_OFFLINE_CDQ_HPP

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>
#include <vector>

namespace cp {

// For each input triple i count j with x[j] <= x[i], y[j] <= y[i], z[j] <= z[i].
// Equal triples at other indices count. Set include_self to count i too.
// Requires ordered coordinates and n fitting int. O(n log^2 n) time, O(n) space.
template <class T>
std::vector<int> dominance_counts_3d(const std::vector<std::array<T, 3>>& points,
                                     bool include_self = false) {
    const int n = static_cast<int>(points.size());
    if (!n) return {};

    std::vector<int> order(n), group(n);
    std::iota(order.begin(), order.end(), 0);
    // Lexicographic order ensures all distinct possible contributors occur earlier.
    std::sort(order.begin(), order.end(), [&](int i, int j) { return points[i] < points[j]; });

    struct Row {
        T y;
        int z, weight, id;
    };
    std::vector<Row> rows;
    rows.reserve(n);
    for (int i = 0; i < n; ++i) {
        const int id = order[i];
        if (!i || points[id] != points[order[i - 1]])
            rows.push_back({points[id][1], 0, 0, static_cast<int>(rows.size())});
        ++rows.back().weight;
        group[id] = rows.back().id;
    }

    // Compress z to positive Fenwick indices without hashing coordinates.
    std::sort(order.begin(), order.end(), [&](int i, int j) { return points[i][2] < points[j][2]; });
    int size = 0;
    for (int i = 0; i < n; ++i) {
        if (!i || points[order[i - 1]][2] != points[order[i]][2]) ++size;
        rows[group[order[i]]].z = size;
    }

    std::vector<int> tree(static_cast<std::size_t>(size) + 1), touched, answer(rows.size());
    std::vector<Row> work(rows.size());
    for (const Row& row : rows) answer[row.id] = row.weight - !include_self;

    // Count contributions in [lo, hi), leaving the rows sorted by y and the tree empty.
    const auto divide = [&](auto&& self, int lo, int hi) -> void {
        if (hi - lo < 2) return;
        const int mid = lo + (hi - lo) / 2;
        self(self, lo, mid);
        self(self, mid, hi);
        int left = lo, out = lo;
        for (int right = mid; right < hi; ++right) {
            const Row& target = rows[right];
            while (left < mid && rows[left].y <= target.y) {
                const Row& source = rows[left++];
                for (std::size_t k = source.z; k < tree.size(); k += k & -k) {
                    if (!tree[k]) touched.push_back(static_cast<int>(k));
                    tree[k] += source.weight;
                }
                work[out++] = source;
            }
            if (left != lo) {
                for (int k = target.z; k; k &= k - 1) answer[target.id] += tree[k];
            }
            work[out++] = target;
        }
        std::copy(rows.begin() + left, rows.begin() + mid, work.begin() + out);
        std::copy(work.begin() + lo, work.begin() + hi, rows.begin() + lo);
        for (int k : touched) tree[k] = 0;
        touched.clear();
    };
    divide(divide, 0, static_cast<int>(rows.size()));
    for (int i = 0; i < n; ++i) order[i] = answer[group[i]];
    return order;
}

}  // namespace cp

#endif  // CP_OFFLINE_CDQ_HPP
