#ifndef CP_STRING_MANACHER_HPP
#define CP_STRING_MANACHER_HPP

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace cp {

// Return maximum palindrome lengths at 2n+1 centers in O(n) time and space.
// Index 2*i is the gap before byte i, 2*i+1 is byte i. Require 2n+1 to fit int.
inline std::vector<int> manacher(std::string_view s) {
    const int n = 2 * static_cast<int>(s.size()) + 1;
    std::vector<int> radii(n);
    for (int i = 0, center = 0, right = 0; i < n; ++i) {
        int r = i < right ? std::min(radii[center - (i - center)], right - i) : 0;
        while (i > r && i + r + 1 < n) {
            const int left = i - r - 1;
            if ((left & 1) && s[left / 2] != s[(i + r + 1) / 2]) break;
            ++r;
        }
        radii[i] = r;
        if (i + r > right) {
            center = i;
            right = i + r;
        }
    }
    return radii;
}

// Given radii from manacher(s) and 0 <= l <= r <= n, check s[l:r] in O(1).
inline bool is_palindrome(const std::vector<int>& radii, int l, int r) {
    return radii[l + r] >= r - l;
}

// Call emit(l, r) once per nonempty palindromic occurrence [l, r) in O(n + hits).
template <class Emit>
void palindrome_ranges(std::string_view s, Emit emit) {
    const auto radii = manacher(s);
    for (int i = 0; i < static_cast<int>(radii.size()); ++i)
        for (int len = radii[i]; len > 0; len -= 2)
            emit((i - len) / 2, (i + len) / 2);
}

// Return the leftmost longest palindrome as [l, r), or [0, 0) for empty, in O(n).
inline std::pair<int, int> longest_palindrome_substring(std::string_view s) {
    const auto radii = manacher(s);
    const int i = static_cast<int>(std::max_element(radii.begin(), radii.end()) - radii.begin());
    return {(i - radii[i]) / 2, (i + radii[i]) / 2};
}

// Count all nonempty palindrome occurrences, including overlaps, in O(n).
inline std::int64_t count_palindromic_substrings(std::string_view s) {
    std::int64_t count = 0;
    for (int r : manacher(s)) count += (r + 1) / 2;
    return count;
}

}  // namespace cp

#endif  // CP_STRING_MANACHER_HPP
