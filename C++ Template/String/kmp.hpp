#ifndef CP_STRING_KMP_HPP
#define CP_STRING_KMP_HPP

#include <numeric>
#include <string>
#include <string_view>
#include <vector>

namespace cp {

class KMP {
    std::string pattern_;
    std::vector<int> border_;

    // For a nonempty pattern consume one byte after k matched bytes, allowing overlaps.
    int advance(int k, char ch) const {
        if (k == static_cast<int>(pattern_.size())) k = border_[k - 1];
        while (k && pattern_[k] != ch) k = border_[k - 1];
        return k + (pattern_[k] == ch);
    }

public:
    // Copy a byte pattern of length m and build its prefix function in O(m).
    explicit KMP(std::string_view pattern) : pattern_(pattern), border_(pattern.size()) {
        for (int i = 1; i < static_cast<int>(pattern_.size()); ++i)
            border_[i] = advance(border_[i - 1], pattern_[i]);
    }

    // Return overlapping zero-based starts in O(n + hits). Empty matches all n+1 gaps.
    std::vector<int> search(std::string_view text) const {
        std::vector<int> starts;
        const int n = static_cast<int>(text.size()), m = static_cast<int>(pattern_.size());
        if (m > n) return starts;
        if (m == 0) {
            starts.resize(text.size() + 1);
            std::iota(starts.begin(), starts.end(), 0u);
            return starts;
        }
        for (int i = 0, k = 0; i < n; ++i) {
            k = advance(k, text[i]);
            if (k == m) starts.push_back(i + 1 - m);
        }
        return starts;
    }

    // Read the longest proper border length of each prefix of lengths 1..m in O(1) per entry.
    const std::vector<int>& get_failure_function() const { return border_; }

    // For each text byte, return the longest pattern prefix ending there in O(n) total.
    std::vector<int> get_matched_lengths(std::string_view text) const {
        std::vector<int> lengths(text.size());
        if (!pattern_.empty()) {
            int k = 0;
            for (int i = 0; i < static_cast<int>(text.size()); ++i)
                lengths[i] = k = advance(k, text[i]);
        }
        return lengths;
    }
};

}  // namespace cp

#endif  // CP_STRING_KMP_HPP
