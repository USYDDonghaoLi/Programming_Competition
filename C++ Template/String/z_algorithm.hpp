#ifndef CP_STRING_Z_ALGORITHM_HPP
#define CP_STRING_Z_ALGORITHM_HPP

#include <algorithm>
#include <string_view>
#include <vector>

namespace cp {
namespace z_detail {

// For a random-access sequence, compute the prefix match at each suffix in O(n).
template <class Sequence>
std::vector<int> build(const Sequence& s) {
    const int n = static_cast<int>(s.size());
    std::vector<int> z(n);
    if (n) z[0] = n;
    for (int i = 1, left = 0, right = 0; i < n; ++i) {
        if (i < right) z[i] = std::min(right - i, z[i - left]);
        while (i + z[i] < n && s[z[i]] == s[i + z[i]]) ++z[i];
        if (i + z[i] > right) {
            left = i;
            right = i + z[i];
        }
    }
    return z;
}

}  // namespace z_detail

// Return LCP(s, s[i:]) for every byte suffix, including z[0] = n, in O(n).
inline std::vector<int> z_algorithm(std::string_view s) {
    return z_detail::build(s);
}

// For equality-comparable symbols, return prefix match lengths in O(n).
template <class T>
std::vector<int> z_algorithm(const std::vector<T>& s) {
    return z_detail::build(s);
}

// Return overlapping zero-based starts, including every gap for an empty pattern.
// Extend the pattern Z-box over text in O(n + m) time with O(m) extra space.
inline std::vector<int> find_all_occurrences(std::string_view text, std::string_view pattern) {
    const int n = static_cast<int>(text.size()), m = static_cast<int>(pattern.size());
    std::vector<int> starts;
    if (m > n) return starts;
    const auto z = z_algorithm(pattern);
    for (int i = 0, left = 0, right = 0; i <= n - m; ++i) {
        int k = i < right ? std::min(right - i, z[i - left]) : 0;
        while (k < m && text[i + k] == pattern[k]) ++k;
        if (i + k > right) {
            left = i;
            right = i + k;
        }
        if (k == m) starts.push_back(i);
    }
    return starts;
}

}  // namespace cp

#endif  // CP_STRING_Z_ALGORITHM_HPP
