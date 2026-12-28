#ifndef CP_STRING_SUFFIX_ARRAY_HPP
#define CP_STRING_SUFFIX_ARRAY_HPP

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {
namespace suffix_array_detail {

// Induce all suffix positions from LMS positions and precomputed bucket boundaries.
inline void induce(const std::vector<int>& s, const std::vector<unsigned char>& is_s,
                   const std::vector<int>& start_l, const std::vector<int>& start_s,
                   const std::vector<int>& positions, std::vector<int>& sa) {
    const int n = static_cast<int>(s.size());
    std::fill(sa.begin(), sa.end(), -1);
    auto cursor = start_s;
    for (int i : positions) sa[cursor[s[i]]++] = i;
    cursor = start_l;
    sa[cursor[s.back()]++] = n - 1;
    for (int i = 0; i < n; ++i) {
        const int v = sa[i];
        if (v > 0 && !is_s[v - 1]) sa[cursor[s[v - 1]]++] = v - 1;
    }
    cursor = start_l;
    for (int i = n - 1; i >= 0; --i) {
        const int v = sa[i];
        if (v > 0 && is_s[v - 1]) sa[--cursor[s[v - 1] + 1]] = v - 1;
    }
}

// Sort suffixes of symbols in [0, upper] using recursive SA-IS in O(n + upper).
inline std::vector<int> sa_is(const std::vector<int>& s, int upper) {
    const int n = static_cast<int>(s.size());
    if (!n) return {};
    if (n == 1) return {0};
    std::vector<unsigned char> is_s(n);
    for (int i = n - 2; i >= 0; --i)
        is_s[i] = s[i] == s[i + 1] ? is_s[i + 1] : s[i] < s[i + 1];

    const std::size_t alphabet = static_cast<std::size_t>(upper) + 1;
    std::vector<int> start_l(alphabet), start_s(alphabet);
    for (int i = 0; i < n; ++i) {
        if (is_s[i]) ++start_l[s[i] + 1];
        else ++start_s[s[i]];
    }
    for (std::size_t c = 0; c < alphabet; ++c) {
        start_s[c] += start_l[c];
        if (c + 1 < alphabet) start_l[c + 1] += start_s[c];
    }

    std::vector<int> sa(n), index(n, -1), lms;
    for (int i = 1; i < n; ++i) {
        if (!is_s[i - 1] && is_s[i]) {
            index[i] = static_cast<int>(lms.size());
            lms.push_back(i);
        }
    }
    induce(s, is_s, start_l, start_s, lms, sa);
    const int m = static_cast<int>(lms.size());
    if (m <= 1) return sa;

    std::vector<int> sorted, reduced(m);
    sorted.reserve(m);
    for (int v : sa) if (index[v] != -1) sorted.push_back(v);
    int rank = 0;
    for (int i = 1; i < m; ++i) {
        int a = sorted[i - 1], b = sorted[i];
        const int x = index[a], y = index[b];
        const int end_a = x + 1 == m ? n : lms[x + 1];
        const int end_b = y + 1 == m ? n : lms[y + 1];
        // An LMS substring includes its next LMS symbol or the unique end marker.
        if (end_a == n || end_b == n || end_a - a != end_b - b) {
            ++rank;
        } else {
            while (a <= end_a && s[a] == s[b]) {
                ++a;
                ++b;
            }
            if (a <= end_a) ++rank;
        }
        reduced[y] = rank;
    }
    if (rank + 1 < m) {
        const auto order = sa_is(reduced, rank);
        for (int i = 0; i < m; ++i) sorted[i] = lms[order[i]];
    }
    induce(s, is_s, start_l, start_s, sorted, sa);
    return sa;
}

// Apply Kasai's algorithm to a valid suffix permutation of s in O(n).
template <class Sequence>
std::vector<int> kasai(const Sequence& s, const std::vector<int>& sa,
                       std::vector<int>* keep_ranks = nullptr) {
    if (sa.size() != s.size()) throw std::invalid_argument("Suffix array length mismatch");
    const int n = static_cast<int>(sa.size());
    std::vector<int> temp;
    auto& rank = keep_ranks ? *keep_ranks : temp;
    rank.resize(sa.size() + 1);
    rank.back() = -1;
    if (!n) return {};
    std::vector<int> lcp(n - 1);
    for (int i = 0; i < n; ++i) rank[sa[i]] = i;
    for (int i = 0, common = 0; i < n; ++i) {
        if (!rank[i]) {
            common = 0;
            continue;
        }
        const int j = sa[rank[i] - 1];
        while (i + common < n && j + common < n && s[i + common] == s[j + common]) ++common;
        lcp[rank[i] - 1] = common;
        if (common) --common;
    }
    return lcp;
}

}  // namespace suffix_array_detail

// For integers in [0, upper], return suffix starts in lexicographic order.
// SA-IS uses O(n + upper) time and space. Use compression for sparse alphabets.
inline std::vector<int> suffix_array_upper(const std::vector<int>& s, int upper) {
    if (upper < 0) throw std::invalid_argument("Negative alphabet bound");
    for (int x : s)
        if (x < 0 || x > upper) throw std::invalid_argument("Symbol outside alphabet");
    return suffix_array_detail::sa_is(s, upper);
}

// Return suffix starts in unsigned byte order in O(n) time and space.
inline std::vector<int> suffix_array(std::string_view s) {
    std::vector<int> codes;
    codes.reserve(s.size());
    for (unsigned char c : s) codes.push_back(c);
    return suffix_array_detail::sa_is(codes, 255);
}

// Use linear SA-IS for a dense integer alphabet, including negative minima.
// Fall back to O(n log n) comparison-based compression for other symbols.
template <class T>
std::vector<int> suffix_array(const std::vector<T>& s) {
    if (s.empty()) return {};
    if constexpr (std::is_integral_v<T> && sizeof(T) <= 8) {
        const auto bounds = std::minmax_element(s.begin(), s.end());
        const __int128 lo = *bounds.first;
        const __int128 span = static_cast<__int128>(*bounds.second) - lo;
        if (span <= std::max<std::size_t>(s.size(), 255)) {
            std::vector<int> dense(s.size());
            for (std::size_t i = 0; i < s.size(); ++i)
                dense[i] = static_cast<int>(static_cast<__int128>(s[i]) - lo);
            return suffix_array_detail::sa_is(dense, static_cast<int>(span));
        }
    }
    std::vector<int> order(s.size()), codes(s.size());
    std::iota(order.begin(), order.end(), 0);
    // Order indices by their symbol for coordinate compression.
    std::sort(order.begin(), order.end(), [&](int i, int j) { return s[i] < s[j]; });
    int rank = 0;
    for (int i = 0; i < static_cast<int>(order.size()); ++i) {
        if (i && s[order[i - 1]] < s[order[i]]) ++rank;
        codes[order[i]] = rank;
    }
    return suffix_array_detail::sa_is(codes, rank);
}

// Given the suffix array of s, return adjacent common prefix lengths in O(n).
inline std::vector<int> lcp_array(std::string_view s, const std::vector<int>& sa) {
    return suffix_array_detail::kasai(s, sa);
}

// Build a byte suffix array and return adjacent common prefix lengths in O(n).
inline std::vector<int> lcp_array(std::string_view s) {
    return lcp_array(s, suffix_array(s));
}

// Supply the suffix array of an equality-comparable sequence for O(n) adjacent LCPs.
template <class T>
std::vector<int> lcp_array(const std::vector<T>& s, const std::vector<int>& sa) {
    return suffix_array_detail::kasai(s, sa);
}

// Compute adjacent LCPs, including suffix sorting of arbitrary symbols in O(n log n).
template <class T>
std::vector<int> lcp_array(const std::vector<T>& s) {
    return lcp_array(s, suffix_array(s));
}

// Optional suffix index. Bare suffix_array and lcp_array never build query tables.
class SuffixIndex {
    static constexpr int block = 32;
    std::vector<int> sa_, rank_, adjacent_;
    mutable std::vector<std::vector<int>> minima_;
    mutable std::vector<std::uint32_t> masks_;
    std::int64_t distinct_ = 0;
    std::pair<int, int> repeat_{0, 0};

    // After sorting suffixes, cache inverse ranks, distinct count and longest repeat in O(n).
    void summarize() {
        const int n = static_cast<int>(sa_.size());
        distinct_ = std::int64_t(n) * (std::int64_t(n) + 1) / 2;
        for (int i = 1; i < n; ++i) {
            const int length = adjacent_[i - 1], start = std::min(sa_[i - 1], sa_[i]);
            distinct_ -= length;
            const int best = repeat_.second - repeat_.first;
            if (length > best || (length == best && start < repeat_.first))
                repeat_ = {start, start + length};
        }
    }

    // Query a nonempty part of one block. The rightmost element is always live.
    int inside(int lo, int hi) const {
        const auto live = masks_[hi - 1] >> (lo % block);
        return adjacent_[lo + __builtin_ctz(live)];
    }

    // Query adjacent LCPs on [lo,hi). Optional masks replace both fringe scans.
    int range_min(int lo, int hi) const {
        int best = static_cast<int>(sa_.size());
        if (!masks_.empty()) {
            if (lo / block == (hi - 1) / block) return inside(lo, hi);
            if (lo % block) {
                const int end = lo - lo % block + block;
                best = inside(lo, end);
                lo = end;
            }
            if (hi % block) {
                const int start = hi - hi % block;
                best = std::min(best, inside(start, hi));
                hi = start;
            }
        } else {
            while (lo < hi && lo % block) best = std::min(best, adjacent_[lo++]);
            while (lo < hi && hi % block) best = std::min(best, adjacent_[--hi]);
        }
        if (lo < hi) {
            if (minima_.empty()) prepare_rmq();
            const int a = lo / block, b = hi / block;
            const int k = 31 - __builtin_clz(static_cast<unsigned>(b - a));
            best = std::min({best, minima_[k][a], minima_[k][b - (1 << k)]});
        }
        return best;
    }

public:
    // Index a byte string in O(n) using unsigned byte order. No text lifetime requirement.
    explicit SuffixIndex(std::string_view s)
        : sa_(suffix_array(s)), adjacent_(suffix_array_detail::kasai(s, sa_, &rank_)) {
        summarize();
    }

    // Index an ordered symbol vector in O(n log n) including coordinate compression.
    template<class T>
    explicit SuffixIndex(const std::vector<T>& s)
        : sa_(suffix_array(s)), adjacent_(suffix_array_detail::kasai(s, sa_, &rank_)) {
        summarize();
    }

    // Return sorted suffix starts without the empty suffix, in O(1) by reference.
    const std::vector<int>& sa() const { return sa_; }

    // Return neighboring suffix LCP lengths in suffix order, in O(1) by reference.
    const std::vector<int>& adjacent_lcp() const { return adjacent_; }

    // Return the zero-based rank of s[i:] in O(1). The empty suffix at n has rank -1.
    int rank(int i) const {
        assert(0 <= i && i <= static_cast<int>(sa_.size()));
        return rank_[i];
    }

    // Optionally warm the lazy sparse table over m = floor((n-1)/32) full blocks.
    // O(n + m log(m+1)) time and O(m log(m+1)) extra space. For many queries,
    // pass true once to add a monotone-stack mask per adjacent LCP (4 bytes).
    void prepare_rmq(bool use_masks = false) const {
        if (use_masks && masks_.empty()) {
            masks_.resize(adjacent_.size());
            std::uint32_t live = 0;
            for (int i = 0; i < static_cast<int>(adjacent_.size()); ++i) {
                const int offset = i % block;
                if (!offset) live = 0;
                while (live) {
                    const int top = 31 - __builtin_clz(live);
                    if (adjacent_[i - offset + top] <= adjacent_[i]) break;
                    live ^= std::uint32_t{1} << top;
                }
                live |= std::uint32_t{1} << offset;
                masks_[i] = live;
            }
        }
        const int m = static_cast<int>(adjacent_.size()) / block;
        if (!minima_.empty() || !m) return;
        minima_.emplace_back(m);
        for (int i = 0; i < m; ++i) {
            const auto begin = adjacent_.begin() + i * block;
            minima_[0][i] = *std::min_element(begin, begin + block);
        }
        for (int half = 1; half <= m / 2; half *= 2) {
            const auto& prev = minima_.back();
            std::vector<int> row(m - 2 * half + 1);
            for (int i = 0; i <= m - 2 * half; ++i)
                row[i] = std::min(prev[i], prev[i + half]);
            minima_.push_back(std::move(row));
        }
    }

    // Return LCP(s[i:], s[j:]) for 0 <= i,j <= n in O(1) after lazy RMQ setup.
    int lcp(int i, int j) const {
        int a = rank(i), b = rank(j);
        if (i == j) return static_cast<int>(sa_.size()) - i;
        if (a > b) std::swap(a, b);
        return a < 0 ? 0 : range_min(a, b);
    }

    // Compare two valid half-open substrings lexicographically in O(1) after RMQ setup.
    // Return -1, 0 or 1 for smaller, equal or greater, including empty slices.
    int compare_substring(int l1, int r1, int l2, int r2) const {
        assert(0 <= l1 && l1 <= r1 && r1 <= static_cast<int>(sa_.size()));
        assert(0 <= l2 && l2 <= r2 && r2 <= static_cast<int>(sa_.size()));
        const int a = r1 - l1, b = r2 - l2;
        if (!a || !b || lcp(l1, l2) >= std::min(a, b)) return (a > b) - (a < b);
        return rank(l1) < rank(l2) ? -1 : 1;
    }

    // Compare valid half-open slices exactly in O(1) after lazy RMQ setup.
    bool equal_substring(int l1, int r1, int l2, int r2) const {
        return r1 - l1 == r2 - l2 && compare_substring(l1, r1, l2, r2) == 0;
    }

    // Return the count of distinct nonempty substrings in O(1).
    std::int64_t count_distinct_substrings() const { return distinct_; }

    // Return the leftmost longest repeat [l,r), allowing overlaps, or [0,0) in O(1).
    std::pair<int, int> longest_repeated_substring() const { return repeat_; }
};

}  // namespace cp

#endif  // CP_STRING_SUFFIX_ARRAY_HPP
