#ifndef CP_STRING_AHO_CORASICK_HPP
#define CP_STRING_AHO_CORASICK_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace cp {

// Use ACAutomaton for signed 64-bit inputs and results, WideACAutomaton for
// signed 128-bit weights. Plain searches never aggregate failure-link weights.
template<class Weight>
class BasicACAutomaton {
    static_assert(std::is_same_v<Weight, std::int64_t> || std::is_same_v<Weight, __int128>);
    using Wide = __int128;
    struct Node {
        std::array<int, 26> next{};
        int fail = 0, output = 0, first_label = -1, depth = 0;
    };
    struct Label {
        int id, length, next;
    };

    std::vector<Node> nodes_{1};
    std::vector<Wide> weights_{0};
    std::size_t weighted_until_ = 1;
    std::vector<Label> labels_;
    std::unordered_map<int, int> terminal_;
    std::vector<int> order_;
    int limit_;
    bool built_ = false;

    // Check each accumulation before committing it, even in 128-bit mode.
    static Wide checked_add(Wide a, Wide b) {
        Wide result;
        if (__builtin_add_overflow(a, b, &result)) throw std::overflow_error("AC weight overflow");
        return result;
    }

    // Narrow just the requested result, allowing cancellation of larger terms.
    static Weight result_weight(Wide value) {
        if constexpr (sizeof(Weight) < sizeof(Wide)) {
            if (value < std::numeric_limits<Weight>::min() || value > std::numeric_limits<Weight>::max())
                throw std::overflow_error("AC result needs WideACAutomaton");
        }
        return static_cast<Weight>(value);
    }

    // Aggregate failure weights once in BFS order, leaving plain searches usable
    // even after a failed addition. The cursor advances only on success.
    void prepare_weights() {
        build();
        for (; weighted_until_ < order_.size(); ++weighted_until_) {
            const int v = order_[weighted_until_];
            weights_[v] = checked_add(weights_[v], weights_[nodes_[v].fail]);
        }
    }

    // Convert an a-z byte to a transition index, rejecting all other input.
    static int letter(char ch) {
        if (ch < 'a' || ch > 'z') throw std::invalid_argument("Expected lowercase a-z");
        return ch - 'a';
    }

public:
    // Start with only the root. Optionally cap the total number of nodes including root.
    explicit BasicACAutomaton(int max_nodes = std::numeric_limits<int>::max()) : limit_(max_nodes) {
        if (limit_ < 1) throw std::invalid_argument("The root needs one node");
    }

    // Reserve n nodes including root before bulk insertion to avoid growth reallocations.
    void reserve_nodes(int n) {
        if (n < 0 || n > limit_) throw std::length_error("Invalid node reservation");
        nodes_.reserve(n);
        weights_.reserve(n);
    }

    // Before build, register a nonempty a-z pattern in expected amortized O(length).
    // Return its node. Each ID (default node) labels one pattern. Every insertion
    // contributes its signed weight, even when registering the same ID again.
    int insert_string(std::string_view pattern, std::optional<int> id = std::nullopt,
                      Weight weight = 1) {
        if (built_) throw std::logic_error("Insert all patterns before building");
        if (pattern.empty()) throw std::invalid_argument("Empty pattern");
        for (char ch : pattern) letter(ch);
        int node = 0;
        bool growing = false;
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            const int c = pattern[i] - 'a';
            if (!nodes_[node].next[c]) {
                if (!growing) {
                    if (pattern.size() - i > static_cast<std::size_t>(limit_) - nodes_.size())
                        throw std::length_error("Automaton node limit exceeded");
                    const int end = static_cast<int>(nodes_.size() + pattern.size() - i - 1);
                    if (terminal_.count(id.value_or(end)))
                        throw std::invalid_argument("Different patterns must have different IDs");
                    growing = true;
                }
                const int child = static_cast<int>(nodes_.size());
                nodes_.emplace_back();
                nodes_[node].next[c] = child;
                nodes_[child].depth = nodes_[node].depth + 1;
            }
            node = nodes_[node].next[c];
        }
        const int key = id.value_or(node);
        weights_.resize(nodes_.size());
        const Wide combined = checked_add(weights_[node], weight);
        auto inserted = terminal_.emplace(key, node);
        if (inserted.second) {
            labels_.push_back({key, static_cast<int>(pattern.size()), nodes_[node].first_label});
            nodes_[node].first_label = static_cast<int>(labels_.size()) - 1;
        } else if (inserted.first->second != node) {
            throw std::invalid_argument("Different patterns must have different IDs");
        }
        weights_[node] = combined;
        return node;
    }

    // Finalize failure and terminal links in O(26 * nodes). Searches build automatically.
    void build() {
        if (built_) return;
        order_.reserve(nodes_.size());
        order_.push_back(0);
        for (int child : nodes_[0].next) if (child) order_.push_back(child);
        for (std::size_t i = 1; i < order_.size(); ++i) {
            Node& node = nodes_[order_[i]];
            const Node& suffix = nodes_[node.fail];
            node.output = suffix.first_label != -1 ? node.fail : suffix.output;
            for (int c = 0; c < 26; ++c) {
                const int child = node.next[c];
                if (child) {
                    nodes_[child].fail = suffix.next[c];
                    order_.push_back(child);
                } else {
                    node.next[c] = suffix.next[c];
                }
            }
        }
        built_ = true;
    }

    // Return the current state count, including root 0, without finalizing insertion.
    int size() const { return static_cast<int>(nodes_.size()); }

    // Return the trie prefix length represented by a valid state in O(1).
    int length(int state) const { return nodes_.at(state).depth; }

    // Finish insertion first. Follow a lowercase letter from state in O(1) after build.
    int next(int state, char ch) {
        build();
        return nodes_.at(state).next[letter(ch)];
    }

    // Follow an encoded symbol in [0, 26) from state in O(1) after build.
    int next(int state, int symbol) {
        build();
        return nodes_.at(state).next.at(symbol);
    }

    // Return the failure parent of state in O(1) after build. Root links to itself.
    int link(int state) {
        build();
        return nodes_.at(state).fail;
    }

    // Read BFS order beginning with root 0. Failure parents precede their children.
    const std::vector<int>& bfs_order() {
        build();
        return order_;
    }

    // Materialize the failure tree as parent-to-children lists in O(states).
    std::vector<std::vector<int>> fail_tree() {
        build();
        std::vector<std::vector<int>> tree(nodes_.size());
        for (int v = 1; v < size(); ++v) tree[nodes_[v].fail].push_back(v);
        return tree;
    }

    // Check whether any pattern ends here, including suffix matches with zero weight.
    bool is_terminal(int state) {
        build();
        const auto& node = nodes_.at(state);
        return node.first_label != -1 || node.output != 0;
    }

    // Sum all matches ending at state. First weighted call costs O(nodes) after
    // build, later state queries take O(1). Throw on an unrepresentable result.
    Weight state_weight(int state) {
        prepare_weights();
        return result_weight(weights_.at(state));
    }

    // Sum overlapping matches in O(text) after weight preparation. All
    // intermediate sums must fit signed 128 bits. The result must fit Weight.
    Weight weighted_sum(std::string_view text) {
        prepare_weights();
        int state = 0;
        Wide sum = 0;
        for (char ch : text) {
            state = nodes_[state].next[letter(ch)];
            sum = checked_add(sum, weights_[state]);
        }
        return result_weight(sum);
    }

    // Return the total weight across all matching substrings, including overlaps.
    Weight match_weight(std::string_view text) { return weighted_sum(text); }

    // For lowercase text, count overlapping matches by trie node in O(text + nodes).
    std::vector<int> search(std::string_view text) {
        build();
        std::vector<int> counts(nodes_.size());
        int node = 0;
        for (char ch : text) {
            node = nodes_[node].next[letter(ch)];
            ++counts[node];
        }
        for (std::size_t i = order_.size() - 1; i > 0; --i)
            counts[nodes_[order_[i]].fail] += counts[order_[i]];
        return counts;
    }

    // Call visit(pattern_id, zero-based start) for every match, in end-position
    // order. Use O(text + hits) time and O(1) extra memory after build.
    template<class Visit>
    void for_each_occurrence(std::string_view text, Visit&& visit) {
        build();
        int state = 0;
        for (int i = 0; i < static_cast<int>(text.size()); ++i) {
            state = nodes_[state].next[letter(text[i])];
            for (int v = state; v; v = nodes_[v].output) {
                for (int j = nodes_[v].first_label; j != -1; j = labels_[j].next)
                    visit(labels_[j].id, i + 1 - labels_[j].length);
            }
        }
    }

    // For a-z text return matched IDs mapped to zero-based starts, including overlaps.
    // After build, expected O(text + hits) time and O(hits) output space.
    std::unordered_map<int, std::vector<int>> find_all_occurrences(std::string_view text) {
        std::unordered_map<int, std::vector<int>> starts;
        for_each_occurrence(text, [&](int id, int pos) { starts[id].push_back(pos); });
        return starts;
    }
};

using ACAutomaton = BasicACAutomaton<std::int64_t>;
using WideACAutomaton = BasicACAutomaton<__int128>;

// Optional online counting when all patterns are known but text arrives over time.
class ACOccurrenceCounter {
    ACAutomaton ac;
    std::vector<int> nodes, start, size;
    std::vector<long long> tree;
    int state = 0;

public:
    // Pass a range of nonempty a-z strings in ID order, including duplicates.
    // Build in O(total length + 26*S) for S states. The text is never stored.
    template<class Patterns>
    explicit ACOccurrenceCounter(const Patterns& patterns) {
        for (const auto& p : patterns)
            nodes.push_back(ac.insert_string(p, static_cast<int>(nodes.size()), 0));
        const auto& order = ac.bfs_order();
        const int n = ac.size();
        size.assign(n, 1);
        for (int i = n - 1; i > 0; --i) size[ac.link(order[i])] += size[order[i]];
        // Consecutive failure subtrees give one Fenwick range per pattern.
        start.resize(n);
        std::vector<int> cursor(n, 1);
        for (int i = 1; i < n; ++i) {
            const int v = order[i], p = ac.link(v);
            start[v] = cursor[p];
            cursor[v] = start[v] + 1;
            cursor[p] += size[v];
        }
        reset();
    }

    // Forget the scanned text in O(S), retaining all patterns.
    void reset() {
        state = 0;
        tree.assign(start.size() + 1, 0);
    }

    // Append a lowercase letter in O(log S). Counts must fit long long.
    void extend(char ch) {
        state = ac.next(state, ch);
        for (std::size_t i = static_cast<std::size_t>(start[state]) + 1;
             i < tree.size(); i += i & -i) ++tree[i];
    }

    // Count overlapping matches for a zero-based pattern ID in O(log S).
    long long occurrences(int pattern_id) const {
        const int v = nodes.at(pattern_id);
        long long count = 0;
        for (int i = start[v] + size[v]; i; i &= i - 1) count += tree[i];
        for (int i = start[v]; i; i &= i - 1) count -= tree[i];
        return count;
    }
};

}  // namespace cp

#endif  // CP_STRING_AHO_CORASICK_HPP
