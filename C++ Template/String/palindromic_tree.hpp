#ifndef CP_STRING_PALINDROMIC_TREE_HPP
#define CP_STRING_PALINDROMIC_TREE_HPP

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cp {

// Eertree for byte strings. Nodes 0 and 1 are the imaginary and empty roots.
class PalindromicTree {
    struct Node {
        int length, link, end, depth, seeds;
    };
    std::vector<Node> nodes{{-1,0,0,0,0}, {0,0,0,0,0}};
    std::unordered_map<std::uint64_t, int> edges;
    std::string data;
    int last = 1, best = 1;
    long long total = 0;

    // Pack a parent and an unsigned byte into one transition key.
    static std::uint64_t key(int v, char c) {
        return (static_cast<std::uint64_t>(v) << 8) | static_cast<unsigned char>(c);
    }

    // With c appended at i, find a palindrome that can be wrapped by c.
    int base(int v, int i, char c) const {
        for (;;) {
            const int j = i - nodes[v].length - 1;
            if (j >= 0 && data[j] == c) return v;
            v = nodes[v].link;
        }
    }

public:
    // Build in expected O(n) time and space. Real palindrome IDs start at 2.
    // Optionally reserve a known bound on the number of distinct palindromes.
    explicit PalindromicTree(std::string_view text = {}, std::size_t expected = 0) {
        if (expected) reserve(expected);
        data.reserve(text.size());
        for (char c : text) extend(c);
    }

    // Reserve space for expected distinct nonempty palindromes, not text length.
    void reserve(std::size_t expected) {
        if (expected > static_cast<std::size_t>(std::numeric_limits<int>::max()-2))
            throw std::length_error("Too many palindromes");
        nodes.reserve(expected+2);
        edges.reserve(expected);
    }

    // Append a byte and return the longest palindromic suffix node.
    // At most one new node, expected amortized O(1) time per append.
    int extend(char c) {
        if (data.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max() - 2))
            throw std::length_error("Text too long");
        const int i = static_cast<int>(data.size());
        data.push_back(c);
        const int v = base(last, i, c);
        const auto k = key(v, c);
        const auto [it, inserted] = edges.try_emplace(k, static_cast<int>(nodes.size()));
        if (inserted) {
            const int len = nodes[v].length + 2;
            const int suffix = len == 1 ? 1 : edges.at(key(base(nodes[v].link, i, c), c));
            last = static_cast<int>(nodes.size());
            nodes.push_back({len, suffix, i + 1, nodes[suffix].depth + 1, 0});
            if (len > nodes[best].length) best = last;
        } else last = it->second;
        ++nodes[last].seeds;
        total += nodes[last].depth;
        return last;
    }

    // Count distinct nonempty palindromes in O(1).
    int distinct_count() const { return static_cast<int>(nodes.size()) - 2; }

    // Count nonempty palindromic substrings with multiplicity in O(1).
    long long total_occurrences() const { return total; }

    // Return longest palindromic suffix length, zero for empty input.
    int longest_suffix() const { return nodes[last].length; }

    // Return the longest proper palindromic suffix node of a real palindrome.
    int link(int id) const {
        if (id < 2) throw std::out_of_range("Expected a palindrome node");
        return nodes.at(id).link;
    }

    // Return the first occurrence as a zero-based half-open interval [l,r).
    std::pair<int, int> span(int id) const {
        if (id < 2) throw std::out_of_range("Expected a palindrome node");
        const auto& p = nodes.at(id);
        return {p.end - p.length, p.end};
    }

    // Return earliest longest palindrome interval, or (0,0) for empty input.
    std::pair<int, int> longest() const {
        return best == 1 ? std::pair<int,int>{0,0} : span(best);
    }

    // Count occurrences per node in O(nodes), roots zero. Links point to older nodes.
    std::vector<int> frequencies() const {
        std::vector<int> counts(nodes.size());
        for (int v = static_cast<int>(nodes.size()) - 1; v >= 2; --v) {
            counts[v] += nodes[v].seeds;
            counts[nodes[v].link] += counts[v];
        }
        counts[1] = 0;
        return counts;
    }
};

} // namespace cp

#endif // CP_STRING_PALINDROMIC_TREE_HPP
