#ifndef CP_DATA_STRUCTURES_SPARSE_FENWICK_2D_HPP
#define CP_DATA_STRUCTURES_SPARSE_FENWICK_2D_HPP
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

template<class Coord = long long, class Sum = long long>
class SparseFenwick2D {
    std::vector<Coord> xs;
    std::vector<std::vector<Coord>> ys;
    std::vector<std::vector<Sum>> bits;
    std::vector<std::size_t> starts, columns;
    std::vector<std::size_t> first_row;

    // Count keys strictly smaller than x in one sorted row.
    static std::size_t rank(const std::vector<Coord>& row, Coord x) {
        return static_cast<std::size_t>(std::lower_bound(row.begin(),row.end(),x)-row.begin());
    }
public:
    // Register every possible update point, allowing duplicates. Visit in
    // increasing y order to build all Fenwick rows in O(n log n) time and space.
    explicit SparseFenwick2D(std::vector<std::pair<Coord,Coord>> points) {
        xs.reserve(points.size());
        for (const auto& p : points) xs.push_back(p.first);
        std::sort(xs.begin(),xs.end());
        xs.erase(std::unique(xs.begin(),xs.end()),xs.end());
        ys.resize(xs.size()+1);
        bits.resize(ys.size());
        // Sort once to avoid separately sorting the y coordinates in each row.
        std::sort(points.begin(),points.end(),[](const auto& p, const auto& q) {
            return p.second < q.second;
        });
        for (auto [x,y] : points) {
            for (auto i = rank(xs,x)+1; i < ys.size(); i += i & -i) {
                if (ys[i].empty() || ys[i].back() != y) ys[i].push_back(y);
            }
        }
        for (std::size_t i = 1; i < ys.size(); ++i) bits[i].resize(ys[i].size()+1);
    }

    // Add delta at a registered point in O(log^2 n). Sums must fit Sum.
    void add(Coord x, Coord y, Sum delta) {
        auto i = rank(xs,x);
        assert(i < xs.size() && xs[i] == x);
        for (++i; i < ys.size(); i += i & -i) {
            auto j = rank(ys[i],y);
            assert(j < ys[i].size() && ys[i][j] == y);
            for (++j; j < bits[i].size(); j += j & -j) bits[i][j] += delta;
        }
    }

    // Cache paths for k registered points in the supplied order. Repeated
    // coordinates get distinct IDs. O(k log^2 n) time and O(k log n) space.
    void prepare_updates(const std::vector<std::pair<Coord,Coord>>& points) {
        std::vector<std::size_t> offsets{0}, rows, cols;
        offsets.reserve(points.size()+1);
        rows.reserve(points.size());
        for (auto [x,y] : points) {
            auto i = rank(xs,x);
            if (i == xs.size() || xs[i] != x) throw std::out_of_range("Unknown update row");
            rows.push_back(++i);
            for (; i < ys.size(); i += i & -i) {
                const auto j = rank(ys[i],y);
                if (j == ys[i].size() || ys[i][j] != y)
                    throw std::out_of_range("Unknown update column");
                cols.push_back(j+1);
            }
            offsets.push_back(cols.size());
        }
        starts.swap(offsets);
        first_row.swap(rows);
        columns.swap(cols);
    }

    // Add at the zero-based ID from prepare_updates. Skip all binary searches.
    void add_by_id(std::size_t id, Sum delta) {
        if (id >= first_row.size()) throw std::out_of_range("Unknown update ID");
        auto i = first_row[id];
        for (auto k = starts[id]; k < starts[id+1]; ++k, i += i & -i) {
            auto& row = bits[i];
            for (auto j = columns[k]; j < row.size(); j += j & -j) row[j] += delta;
        }
    }

    // Release optional update paths while retaining the tree and all sums.
    void release_updates() {
        decltype(starts)().swap(starts);
        decltype(first_row)().swap(first_row);
        decltype(columns)().swap(columns);
    }

    // Return the sum over coordinates strictly below x and y in O(log^2 n).
    Sum prefix(Coord x, Coord y) const {
        Sum total{};
        // Keep every intermediate sum rectangular, even for mixed signs.
        for (auto i = rank(xs,x); i; i &= i-1) {
            Sum row{};
            for (auto j = rank(ys[i],y); j; j &= j-1) row += bits[i][j];
            total += row;
        }
        return total;
    }

    // Sum [x1,x2) times [y1,y2), returning zero for an empty rectangle.
    Sum rect(Coord x1, Coord y1, Coord x2, Coord y2) const {
        if (!(x1 < x2 && y1 < y2)) return Sum{};
        return (prefix(x2,y2) - prefix(x1,y2)) - (prefix(x2,y1) - prefix(x1,y1));
    }
};
}  // namespace cp

#endif  // CP_DATA_STRUCTURES_SPARSE_FENWICK_2D_HPP
