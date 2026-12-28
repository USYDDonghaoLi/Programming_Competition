#ifndef CP_STRING_SUFFIX_AUTOMATON_HPP
#define CP_STRING_SUFFIX_AUTOMATON_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cp {

// For alternating appends and counts of known lowercase patterns, the optional
// ACOccurrenceCounter in aho_corasick.hpp avoids full count rebuilds.

// Use SuffixAutomaton for byte strings or BasicSuffixAutomaton<std::vector<int>>
// for integer symbols. State indices and the text length must fit in int.
template <class Sequence>
class BasicSuffixAutomaton {
    using Symbol = typename Sequence::value_type;
    static constexpr bool small = sizeof(Symbol) == 1;
    using Edges = std::conditional_t<small, std::vector<std::pair<Symbol, int>>,
                                     std::unordered_map<Symbol, int>>;
    struct State {
        Edges next;
        int length = 0, link = -1, seed = 0;
    };
    std::vector<State> states_{1};
    std::vector<int> counts_;
    int last_ = 0;
    std::int64_t distinct_ = 0;

    // Look up a transition from v, returning -1 if absent. Byte alphabets use sparse rows.
    int step(int v, const Symbol& symbol) const {
        const auto& row = states_[v].next;
        if constexpr (small) {
            for (const auto& edge : row) if (edge.first == symbol) return edge.second;
            return -1;
        } else {
            auto it = row.find(symbol);
            return it == row.end() ? -1 : it->second;
        }
    }

    // Insert or redirect the outgoing edge labeled symbol from state v to target.
    void connect(int v, const Symbol& symbol, int target) {
        auto& row = states_[v].next;
        if constexpr (small) {
            for (auto& edge : row) {
                if (edge.first == symbol) {
                    edge.second = target;
                    return;
                }
            }
            row.emplace_back(symbol, target);
        } else {
            row[symbol] = target;
        }
    }

    // Follow a pattern from the root in expected O(m), or return -1 on the first mismatch.
    int walk(const Sequence& pattern) const {
        int v = 0;
        for (const auto& symbol : pattern) {
            v = step(v, symbol);
            if (v == -1) break;
        }
        return v;
    }

    // After edits, propagate fresh prefix counts from leaves up suffix links in O(n).
    void rebuild_counts() {
        const int size = static_cast<int>(states_.size());
        counts_.assign(size, 0);
        std::vector<int> children(size), leaves;
        for (int v = 1; v < size; ++v) {
            ++children[states_[v].link];
            counts_[v] = states_[v].seed;
        }
        for (int v = 1; v < size; ++v) if (!children[v]) leaves.push_back(v);
        for (std::size_t i = 0; i < leaves.size(); ++i) {
            const int v = leaves[i], parent = states_[v].link;
            counts_[parent] += counts_[v];
            if (--children[parent] == 0 && parent) leaves.push_back(parent);
        }
    }

public:
    // Build from optional text with hashable symbols. Expected O(n) time and space.
    explicit BasicSuffixAutomaton(const Sequence& text = {}) {
        states_.reserve(std::max<std::size_t>(1, 2 * text.size()));
        for (const auto& symbol : text) extend(symbol);
    }

    // Append one symbol and invalidate occurrence counts in expected amortized O(1).
    void extend(const Symbol& symbol) {
        counts_.clear();
        const int cur = static_cast<int>(states_.size());
        states_.emplace_back();
        states_[cur].length = states_[last_].length + 1;
        states_[cur].seed = 1;
        int p = last_;
        while (p != -1 && step(p, symbol) == -1) {
            connect(p, symbol, cur);
            p = states_[p].link;
        }
        if (p == -1) {
            states_[cur].link = 0;
        } else {
            const int q = step(p, symbol);
            if (states_[p].length + 1 == states_[q].length) {
                states_[cur].link = q;
            } else {
                const int clone = static_cast<int>(states_.size());
                states_.push_back(states_[q]);
                states_[clone].length = states_[p].length + 1;
                states_[clone].seed = 0;
                while (p != -1 && step(p, symbol) == q) {
                    connect(p, symbol, clone);
                    p = states_[p].link;
                }
                states_[q].link = states_[cur].link = clone;
            }
        }
        last_ = cur;
        distinct_ += states_[cur].length - states_[states_[cur].link].length;
    }

    // Return the number of distinct nonempty substrings of the current text in O(1).
    std::int64_t count_distinct_substrings() const { return distinct_; }

    // Check a pattern of length m in expected O(m). Empty is always present.
    bool contains(const Sequence& pattern) const { return walk(pattern) != -1; }

    // Count overlapping matches in expected O(m), plus O(n) for the first nonempty
    // match after edits. Empty occurs n+1 times. Batch queries between updates.
    std::int64_t occurrences(const Sequence& pattern) {
        const int state = walk(pattern);
        if (state < 0) return 0;
        if (!state) return std::int64_t(states_[last_].length) + 1;
        if (counts_.empty()) rebuild_counts();
        return counts_[state];
    }

    // Return the earliest longest common slice of other as [l, r) in expected O(m).
    std::pair<int, int> longest_common_substring(const Sequence& other) const {
        int state = 0, matched = 0, best = 0, end = 0;
        for (int i = 0; i < static_cast<int>(other.size()); ++i) {
            int next = step(state, other[i]);
            while (state && next == -1) {
                state = states_[state].link;
                matched = states_[state].length;
                next = step(state, other[i]);
            }
            if (next != -1) {
                state = next;
                if (++matched > best) {
                    best = matched;
                    end = i + 1;
                }
            }
        }
        return {end - best, end};
    }
};

using SuffixAutomaton = BasicSuffixAutomaton<std::string_view>;

}  // namespace cp

#endif  // CP_STRING_SUFFIX_AUTOMATON_HPP
