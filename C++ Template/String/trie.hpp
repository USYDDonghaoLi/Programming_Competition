#ifndef CP_STRING_TRIE_HPP
#define CP_STRING_TRIE_HPP

#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace cp {

class Trie {
    struct Node {
        std::array<int, 26> next{};
        bool terminal = false;
    };
    std::vector<Node> nodes_{1};
    int limit_;

    // Follow a lowercase word in O(length). Return -1 if a transition is missing.
    int walk(std::string_view word) const {
        int node = 0;
        for (char ch : word) {
            if (ch < 'a' || ch > 'z') throw std::invalid_argument("Expected lowercase a-z");
            node = nodes_[node].next[ch - 'a'];
            if (!node) return -1;
        }
        return node;
    }

public:
    // Create an empty lowercase trie with an optional positive node limit including root.
    explicit Trie(int max_nodes = std::numeric_limits<int>::max()) : limit_(max_nodes) {
        if (limit_ < 1) throw std::invalid_argument("The root needs one node");
    }

    // Reserve space for up to n total nodes including root before a large batch of inserts.
    void reserve_nodes(int n) {
        if (n < 0 || n > limit_) throw std::length_error("Invalid node reservation");
        nodes_.reserve(n);
    }

    // Insert a-z bytes, including an empty word. Return its terminal ID in amortized O(length).
    // Validate and allocate a missing suffix in one batch before linking it to the trie.
    int insert(std::string_view word) {
        int node = 0;
        for (std::size_t i = 0; i < word.size(); ++i) {
            const int c = word[i] - 'a';
            if (c < 0 || c >= 26) throw std::invalid_argument("Expected lowercase a-z");
            const int next = nodes_[node].next[c];
            if (next) {
                node = next;
                continue;
            }
            for (std::size_t j = i + 1; j < word.size(); ++j)
                if (word[j] < 'a' || word[j] > 'z')
                    throw std::invalid_argument("Expected lowercase a-z");
            const auto first = nodes_.size(), count = word.size() - i;
            if (count > static_cast<std::size_t>(limit_) - first)
                throw std::length_error("Trie node limit exceeded");
            nodes_.resize(first + count);
            for (std::size_t j = 0; j < count; ++j) {
                const int child = static_cast<int>(first + j);
                nodes_[node].next[word[i + j] - 'a'] = child;
                node = child;
            }
            break;
        }
        nodes_[node].terminal = true;
        return node;
    }

    // Return whether this exact lowercase word was inserted in O(length).
    bool search(std::string_view word) const {
        const int node = walk(word);
        return node != -1 && nodes_[node].terminal;
    }

    // Return whether the lowercase prefix has a path in O(length). Empty always succeeds.
    bool starts_with(std::string_view prefix) const { return walk(prefix) != -1; }
};

}  // namespace cp

#endif  // CP_STRING_TRIE_HPP
