#ifndef CP_DATA_STRUCTURES_WAVELET_MATRIX_HPP
#define CP_DATA_STRUCTURES_WAVELET_MATRIX_HPP
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <numeric>
#include <optional>
#include <type_traits>
#include <vector>

namespace cp {

class BitVector {
    int n;
    std::vector<std::uint64_t> data;
    std::vector<int> pref;

public:
    // Allocate n >= 0 zero bits. Set positions before calling build().
    explicit BitVector(int size) : n(size), data((std::size_t(n) + 63) / 64) {}

    // Set bit i in O(1). Call build() again before rank or select.
    void set(int i) {
        assert(0 <= i && i < n);
        data[i >> 6] |= std::uint64_t{1} << (i & 63);
        pref.clear();
    }

    // Read the bit at 0 <= i < n in O(1).
    bool access(int i) const {
        assert(0 <= i && i < n);
        return (data[i >> 6] >> (i & 63)) & 1;
    }

    // Construct prefix counts in O(ceil(n/64)).
    void build() {
        pref.resize(data.size() + 1);
        pref[0] = 0;
        for (std::size_t i = 0; i < data.size(); ++i)
            pref[i + 1] = pref[i] + __builtin_popcountll(data[i]);
    }

    // Count ones in [0, end) after build() in O(1).
    int rank(int end) const {
        assert(!pref.empty() && 0 <= end && end <= n);
        int w = end >> 6, tail = end & 63;
        return pref[w] + (tail ? __builtin_popcountll(data[w] & ((std::uint64_t{1} << tail) - 1)) : 0);
    }

    // Return the position of the zero-based kth one, or -1 if unavailable, in O(log n).
    int select(int k) const {
        assert(!pref.empty());
        if (k < 0 || k >= pref.back()) return -1;
        int w = static_cast<int>(std::upper_bound(pref.begin(), pref.end(), k) - pref.begin()) - 1;
        auto word = data[w];
        for (k -= pref[w]; k; --k) word &= word - 1;
        return 64 * w + __builtin_ctzll(word);
    }
};

// Stable compressed wavelet matrix. Query ranges are [l, r), ranks are zero-based.
// For d distinct keys, queries take O(log(d+1)) unless specified otherwise.
template<class Key = long long, class Sum = long long>
class WaveletMatrix {
    std::vector<Key> keys;
    std::vector<int> ids, zeros;
    std::vector<BitVector> bits;
    std::vector<std::vector<Sum>> sums;

    // Convert a key boundary to its lower-bound rank.
    int code(const Key& x) const {
        return static_cast<int>(std::lower_bound(keys.begin(), keys.end(), x) - keys.begin());
    }

    // Build stable partitions and optional per-level weight prefixes in O(n log(n+1)).
    void build(const std::vector<Key>& values, const std::vector<Sum>* weights) {
        keys = values;
        std::sort(keys.begin(), keys.end());
        keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        int n = static_cast<int>(values.size()), levels = 0;
        for (int i = static_cast<int>(keys.size()) - 1; i > 0; i >>= 1) ++levels;
        ids.reserve(n);
        for (const auto& x : values) ids.push_back(code(x));
        std::vector<int> order(n), next(n);
        if (weights) std::iota(order.begin(), order.end(), 0);
        else order = ids;
        bits.reserve(levels);
        zeros.resize(levels);
        if (weights) {
            assert(weights->size() == values.size());
            sums.resize(levels + 1);
            sums[0].resize(values.size() + 1);
            for (int i = 0; i < n; ++i) sums[0][i + 1] = sums[0][i] + (*weights)[i];
        }
        for (int d = 0; d < levels; ++d) {
            bits.emplace_back(n);
            auto& bv = bits.back();
            int split = 0;
            for (int i = 0; i < n; ++i) {
                const int id = weights ? ids[order[i]] : order[i];
                if ((id >> (levels - 1 - d)) & 1) bv.set(i);
                else ++split;
            }
            bv.build();
            zeros[d] = split;
            if (!weights && d + 1 == levels) break;
            int a = 0, b = split;
            for (int i = 0; i < n; ++i) next[bv.access(i) ? b++ : a++] = order[i];
            order.swap(next);
            if (weights) {
                // Intermediate queries access only the zero partition. The last
                // row also answers partial sums within the final equal-key run.
                const int end = d + 1 == levels ? n : split;
                auto& s = sums[d + 1];
                s.resize(static_cast<std::size_t>(end) + 1);
                for (int i = 0; i < end; ++i) s[i + 1] = s[i] + (*weights)[order[i]];
            }
        }
    }

    // Count or sum keys below x in [l, r). Weighted mode requires stored weights.
    template<bool Weighted>
    auto below(int l, int r, const Key& x) const {
        assert(0 <= l && l <= r && r <= static_cast<int>(ids.size()));
        using Result = typename std::conditional<Weighted, Sum, int>::type;
        Result ans{};
        int limit = code(x);
        if (!limit || l == r) return ans;
        if (limit == static_cast<int>(keys.size())) {
            if constexpr (Weighted) return Result(sums[0][r] - sums[0][l]);
            else return r - l;
        }
        for (int d = 0; d < static_cast<int>(bits.size()); ++d) {
            int a = bits[d].rank(l), b = bits[d].rank(r);
            if ((limit >> (bits.size() - 1 - d)) & 1) {
                if constexpr (Weighted) ans += sums[d + 1][r - b] - sums[d + 1][l - a];
                else ans += (r - b) - (l - a);
                l = zeros[d] + a;
                r = zeros[d] + b;
            } else {
                l -= a;
                r -= b;
            }
        }
        return ans;
    }

public:
    // Build from comparable keys without allocating weight prefixes.
    explicit WaveletMatrix(const std::vector<Key>& values) { build(values, nullptr); }

    // Build with one additive weight per input key. Pass the keys as weights for value sums.
    // Sum must hold all prefix totals, differences and partial query results.
    WaveletMatrix(const std::vector<Key>& values, const std::vector<Sum>& weights) {
        build(values, &weights);
    }

    // Return the original key at index i in O(1).
    Key access(int i) const { return keys[ids[i]]; }

    // Count copies of x at positions [l, r).
    int rank(int l, int r, const Key& x) const {
        int id = code(x);
        if (id == static_cast<int>(keys.size()) || keys[id] != x) return 0;
        for (int d = 0; d < static_cast<int>(bits.size()); ++d) {
            int a = bits[d].rank(l), b = bits[d].rank(r);
            if ((id >> (bits.size() - 1 - d)) & 1) {
                l = zeros[d] + a;
                r = zeros[d] + b;
            } else {
                l -= a;
                r -= b;
            }
        }
        return r - l;
    }

    // Return the kth smallest key in [l, r), requiring 0 <= k < r-l.
    Key quantile(int l, int r, int k) const {
        assert(0 <= k && k < r - l);
        int id = 0;
        for (int d = 0; d < static_cast<int>(bits.size()); ++d) {
            int a = bits[d].rank(l), b = bits[d].rank(r), count = (r - b) - (l - a);
            id *= 2;
            if (k >= count) {
                ++id;
                k -= count;
                l = zeros[d] + a;
                r = zeros[d] + b;
            } else {
                l -= a;
                r -= b;
            }
        }
        return keys[id];
    }

    // Return the kth largest key in [l, r), requiring 0 <= k < r-l.
    Key rquantile(int l, int r, int k) const { return quantile(l, r, r - l - 1 - k); }

    // Count entries in positions [l, r) with keys in [low, high).
    int range_freq(int l, int r, const Key& low, const Key& high) const {
        return low < high ? below<false>(l, r, high) - below<false>(l, r, low) : 0;
    }

    // Return the largest key strictly below x in [l, r), or nullopt.
    std::optional<Key> prev_value(int l, int r, const Key& x) const {
        int count = below<false>(l, r, x);
        if (!count) return std::nullopt;
        return quantile(l, r, count - 1);
    }

    // Return the smallest key at least x in [l, r), or nullopt.
    std::optional<Key> next_value(int l, int r, const Key& x) const {
        int count = below<false>(l, r, x);
        if (count == r - l) return std::nullopt;
        return quantile(l, r, count);
    }

    // Sum weights at positions [l, r) with keys in [low, high). Requires weighted construction.
    Sum range_sum(int l, int r, const Key& low, const Key& high) const {
        assert(!sums.empty());
        return low < high ? below<true>(l, r, high) - below<true>(l, r, low) : Sum{};
    }

    // Sum weights of the first k entries in stable sorted order, 0 <= k <= r-l.
    Sum range_least_sum(int l, int r, int k) const {
        assert(!sums.empty() && 0 <= k && k <= r - l);
        Sum ans{};
        if (!k) return ans;
        for (int d = 0; d < static_cast<int>(bits.size()); ++d) {
            int a = bits[d].rank(l), b = bits[d].rank(r), count = (r - b) - (l - a);
            if (k >= count) {
                ans += sums[d + 1][r - b] - sums[d + 1][l - a];
                k -= count;
                if (!k) return ans;
                l = zeros[d] + a;
                r = zeros[d] + b;
            } else {
                l -= a;
                r -= b;
            }
        }
        return ans + (sums.back()[l + k] - sums.back()[l]);
    }
};

}  // namespace cp

#endif  // CP_DATA_STRUCTURES_WAVELET_MATRIX_HPP
