#ifndef CP_DATA_STRUCTURES_PREFIX_SUM_2D_HPP
#define CP_DATA_STRUCTURES_PREFIX_SUM_2D_HPP
#include <cassert>
#include <cstddef>
#include <vector>

namespace cp {

template<class T = long long>
class PrefixSum2D {
    std::size_t rows, cols;
    std::vector<T> pref;

public:
    // Build in O(rows * cols) from a rectangular grid. T must hold partial sums.
    template<class U>
    explicit PrefixSum2D(const std::vector<std::vector<U>>& grid)
        : rows(grid.size()), cols(rows ? grid.front().size() : 0),
          pref((rows + 1) * (cols + 1)) {
        for (std::size_t i = 0; i < rows; ++i) {
            assert(grid[i].size() == cols);
            T current{};
            for (std::size_t j = 0; j < cols; ++j) {
                current += grid[i][j];
                pref[(i + 1) * (cols + 1) + j + 1] = pref[i * (cols + 1) + j + 1] + current;
            }
        }
    }

    // Return the sum of rows [r1, r2) and columns [c1, c2) in O(1).
    T sum(std::size_t r1, std::size_t c1, std::size_t r2, std::size_t c2) const {
        assert(r1 <= r2 && r2 <= rows && c1 <= c2 && c2 <= cols);
        auto a = r1 * (cols + 1), b = r2 * (cols + 1);
        return (pref[b + c2] - pref[b + c1]) - (pref[a + c2] - pref[a + c1]);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_PREFIX_SUM_2D_HPP
