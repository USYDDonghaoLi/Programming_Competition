#ifndef CP_DP_DIGIT_DP_HPP
#define CP_DP_DIGIT_DP_HPP
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace cp {

// Decimal digit DP for compact automata. Use DigitDP<1000000007> for modular counts,
// or DigitDP<> for exact counts when every intermediate fits Count.
template<int Mod = 0, class Count = long long>
class DigitDP {
    static_assert(Mod >= 0, "Use zero for exact counting or a positive modulus");
    int empty;
    std::vector<std::array<int, 10>> go;
    std::vector<unsigned char> ok;
    std::vector<Count> suffix;
    std::vector<std::array<Count,10>> smaller;

    // Check the extra cached sums even for states unreachable from the initial state.
    static void add_cached(Count& total, Count value) {
        if constexpr (!Mod && std::numeric_limits<Count>::is_integer &&
                      std::numeric_limits<Count>::is_bounded) {
            if (total > std::numeric_limits<Count>::max() - value)
                throw std::overflow_error("Digit suffix count overflow");
        }
        add(total, value);
    }

    // Add nonnegative counts. A modular Count only needs to hold Mod-1.
    // The sum of two residues fits unsigned int even for Mod = INT_MAX.
    static void add(Count& a, Count b) {
        if constexpr (Mod > 0 && std::numeric_limits<Count>::is_integer &&
                      std::numeric_limits<Count>::is_bounded && sizeof(Count) <= sizeof(unsigned)) {
            static_assert(static_cast<unsigned>(std::numeric_limits<Count>::max()) >=
                          static_cast<unsigned>(Mod - 1), "Count cannot hold a residue");
            const unsigned sum = static_cast<unsigned>(a) + static_cast<unsigned>(b);
            a = static_cast<Count>(sum >= unsigned(Mod) ? sum - unsigned(Mod) : sum);
        } else {
            a += b;
            if constexpr (Mod > 0) if (a >= Mod) a -= Mod;
        }
    }

    // Validate a decimal string and drop padding without copying the digits.
    static std::string_view normalize(std::string_view s) {
        assert(!s.empty() && s.find_first_not_of("0123456789") == std::string_view::npos);
        while (s.size() > 1 && s.front() == '0') s.remove_prefix(1);
        return s;
    }

    // Follow the tight path and add all completions at the first differing digit.
    Count cached_prefix(std::string_view digits, bool inclusive) const {
        Count total{};
        int state = empty;
        std::size_t remaining = digits.size();
        for (char c : digits) {
            const Count* row = suffix.data() + (--remaining) * go.size();
            const auto& edges = go[state];
            const int limit = c - '0';
            if (!smaller.empty()) {
                add(total, smaller[remaining*go.size()+state][limit]);
            } else {
                for (int d = 0; d < limit; ++d)
                    if (edges[d] >= 0) add(total, row[edges[d]]);
            }
            state = edges[limit];
            if (state < 0) return total;
        }
        if (inclusive) add(total, suffix[state]);
        return total;
    }

    // Use cached completions if available, otherwise keep only two rolling rows.
    Count prefix(std::string_view digits, bool inclusive) const {
        if (!suffix.empty() && digits.size() <= suffix.size() / go.size())
            return cached_prefix(digits, inclusive);
        std::vector<Count> dp(empty + 1), next(empty + 1);
        int tight = empty;
        constexpr int one = Mod == 1 ? 0 : 1;
        for (char c : digits) {
            std::fill(next.begin(), next.end(), Count{});
            for (int state = 0; state <= empty; ++state) {
                const Count ways = dp[state];
                if (ways == 0) continue;
                for (int to : go[state]) if (to >= 0) add(next[to], ways);
            }
            if (tight >= 0) {
                const int limit = c - '0';
                for (int d = 0; d < limit; ++d) {
                    const int to = go[tight][d];
                    if (to >= 0) add(next[to], Count(one));
                }
                tight = go[tight][limit];
            }
            dp.swap(next);
        }
        Count total{};
        for (int i = 0; i <= empty; ++i) if (ok[i]) add(total, dp[i]);
        if (inclusive && tight >= 0 && ok[tight]) add(total, Count(one));
        return total;
    }

public:
    // Supply states [0,S), initial state, step(state,digit) returning a state or -1
    // to reject, and accept(state). Cache transitions in O(10*S). Padding is ignored.
    // The number zero consumes one real zero digit.
    template<class Step, class Accept>
    DigitDP(int states, int initial, Step step, Accept accept)
        : empty(states), go(states+1), ok(states+1) {
        assert(0 <= initial && initial < states);
        for (int i = 0; i < states; ++i) {
            ok[i] = static_cast<bool>(accept(i));
            for (int d = 0; d < 10; ++d) {
                const int to = step(i, d);
                assert(-1 <= to && to < states);
                go[i][d] = to;
            }
        }
        go[empty] = go[initial];
        go[empty][0] = empty;
        const int zero = go[initial][0];
        ok[empty] = zero >= 0 && ok[zero];
    }

    // Optional for many queries. Cache 0..max_digits-1 remaining digits in
    // O(10*S*max_digits) time and O(S*max_digits) space. Pass 0 to free the table.
    // Exact counts must fit Count for every state, including unreachable ones.
    // Pass prefix_sums=true for one addition per queried digit at the cost of
    // ten extra counts per cell. False releases those extra counts.
    void prepare_suffix(std::size_t max_digits, bool prefix_sums = false) {
        if (!max_digits) {
            std::vector<Count>().swap(suffix);
            decltype(smaller)().swap(smaller);
            return;
        }
        const auto width = go.size();
        if (max_digits > suffix.max_size() / width) throw std::length_error("Digit table too large");
        if (max_digits > suffix.size() / width) {
            std::vector<Count> table(max_digits * width);
            for (int s = 0; s <= empty; ++s) table[s] = Count(Mod == 1 ? 0 : ok[s]);
            for (std::size_t len = 1; len < max_digits; ++len) {
                Count* row = table.data() + len * width;
                const Count* prev = row - width;
                for (int s = 0; s <= empty; ++s)
                    for (int to : go[s]) if (to >= 0) add_cached(row[s], prev[to]);
            }
            suffix.swap(table);
            decltype(smaller)().swap(smaller);
        }
        if (!prefix_sums) {
            decltype(smaller)().swap(smaller);
            return;
        }
        if (!smaller.empty()) return;
        decltype(smaller) sums(suffix.size());
        for (std::size_t i = 0; i < suffix.size(); i += width) {
            for (int s = 0; s <= empty; ++s) {
                auto& row = sums[i+s];
                for (int d = 1; d < 10; ++d) {
                    row[d] = row[d-1];
                    int to = go[s][d-1];
                    if (to >= 0) add_cached(row[d], suffix[i+to]);
                }
            }
        }
        smaller.swap(sums);
    }

    // Count in [0, high] for a nonempty decimal string. O(10*D) for cached
    // lengths D, O(10*S*D) for longer inputs or when the cache is disabled.
    Count count_up_to(std::string_view high) const { return prefix(normalize(high), true); }

    // Count accepted integers in inclusive [low,high]. Use decimal strings of arbitrary length.
    Count count_range(std::string_view low, std::string_view high) const {
        low = normalize(low); high = normalize(high);
        if (low.size() > high.size() || (low.size() == high.size() && low > high)) return Count{};
        Count a = prefix(high, true), b = prefix(low, false);
        if constexpr (Mod > 0) if (a < b) return static_cast<Count>(Mod - (b - a));
        return static_cast<Count>(a - b);
    }
};
} // namespace cp

#endif  // CP_DP_DIGIT_DP_HPP
