#ifndef CP_DATA_STRUCTURES_LI_CHAO_TREE_HPP
#define CP_DATA_STRUCTURES_LI_CHAO_TREE_HPP
#include <algorithm>
#include <cassert>
#include <optional>
#include <utility>
#include <vector>

namespace cp {

// Insert arbitrary lines over a fixed discrete domain. Signed 128-bit evaluation avoids overflow.
class LiChaoTree {
    using I = __int128;
    struct Line {
        long long m, b;

        // Evaluate m*x+b at a signed 64-bit coordinate using a widened product.
        I eval(long long x) const { return I(m) * x + b; }
    };
    std::vector<long long> xs;
    std::vector<Line> lines;
    std::vector<int> tree;
    bool maximum;

    // Compare two values according to the chosen minimum or maximum mode.
    bool better(I a, I b) const { return maximum ? a > b : a < b; }

public:
    // Register a nonempty list of possible query coordinates in O(n log n). Pass true for max.
    explicit LiChaoTree(std::vector<long long> coordinates, bool maximize = false)
        : xs(std::move(coordinates)), maximum(maximize) {
        assert(!xs.empty());
        std::sort(xs.begin(), xs.end());
        xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
        tree.assign(4 * xs.size(), -1);
    }

    // Insert m*x+b in arbitrary order in amortized O(log n).
    void add_line(long long m, long long b) {
        Line next{m, b};
        int p = 1, l = 0, r = static_cast<int>(xs.size());
        while (tree[p] != -1) {
            int mid = l + (r - l) / 2;
            Line& old = lines[tree[p]];
            if (better(next.eval(xs[mid]), old.eval(xs[mid]))) std::swap(next, old);
            if (better(next.eval(xs[l]), old.eval(xs[l]))) {
                p *= 2;
                r = mid;
            } else if (better(next.eval(xs[r - 1]), old.eval(xs[r - 1]))) {
                p = 2 * p + 1;
                l = mid;
            } else return;
        }
        tree[p] = static_cast<int>(lines.size());
        lines.push_back(next);
    }

    // For a registered x, return the optimum in O(log n) or nullopt if no line exists.
    std::optional<I> query(long long x) const {
        int pos = static_cast<int>(std::lower_bound(xs.begin(), xs.end(), x) - xs.begin());
        int p = 1, l = 0, r = static_cast<int>(xs.size());
        assert(pos < r && xs[pos] == x);
        std::optional<I> best;
        while (tree[p] != -1) {
            I value = lines[tree[p]].eval(x);
            if (!best || better(value, *best)) best = value;
            if (r - l == 1) break;
            int mid = l + (r - l) / 2;
            if (pos < mid) {
                p *= 2;
                r = mid;
            } else {
                p = 2 * p + 1;
                l = mid;
            }
        }
        return best;
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_LI_CHAO_TREE_HPP
