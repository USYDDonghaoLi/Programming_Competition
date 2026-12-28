#ifndef CP_GRAPH_VIRTUAL_TREE_HPP
#define CP_GRAPH_VIRTUAL_TREE_HPP

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Euler-tour RMQ for constructing virtual trees on repeated subsets.
class VirtualTree {
    std::vector<std::vector<int>> adj, table;
    std::vector<int> first, tour;
    std::vector<std::uint32_t> masks;
    bool compact_;
    int width = 1;

    // Return the shallower vertex, preserving traversal order on ties.
    int choose(int a, int b) const { return depth[a] <= depth[b] ? a : b; }

    // Query the nonempty inclusive range [l,r] in the current sparse table.
    int range_min(int l, int r) const {
        const int k = 31 - __builtin_clz(static_cast<unsigned>(r - l + 1));
        return choose(table[k][l], table[k][r - (1 << k) + 1]);
    }

    // Query [l,r] inside one block. The live mask always includes position r.
    int inside(int l, int r) const {
        return tour[l + __builtin_ctz(masks[r] >> (l % width))];
    }

    // Record first visits and the Euler tour using an explicit stack.
    void build_tour(int root) {
        const int n = static_cast<int>(adj.size());
        if (root < 0 || root >= n) throw std::out_of_range("Invalid root");
        if (n > std::numeric_limits<int>::max() / 2 + 1)
            throw std::length_error("Euler tour exceeds 32-bit indices");
        const int length = n + (n - 1);
        tour.clear();
        tour.reserve(length);
        std::vector<int> parent(n, -1), stack{root};
        parent[root] = root;
        depth[root] = 0;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            if (u < 0) {
                tour.push_back(~u);
                continue;
            }
            first[u] = static_cast<int>(tour.size());
            tour.push_back(u);
            for (int v : adj[u]) {
                if (v == parent[u]) continue;
                if (parent[v] != -1) throw std::invalid_argument("Expected a tree");
                parent[v] = u;
                depth[v] = depth[u] + 1;
                stack.push_back(~u);
                stack.push_back(v);
            }
        }
        if (static_cast<int>(tour.size()) != length) throw std::invalid_argument("Disconnected tree");
    }

    // Save one monotone-stack mask per tour endpoint and one winner per block.
    void build_blocks() {
        const int length = static_cast<int>(tour.size());
        width = 32 - __builtin_clz(static_cast<unsigned>(length));
        masks.resize(length);
        table.emplace_back();
        auto& winners = table.back();
        winners.reserve((length - 1) / width + 1);
        std::uint32_t live = 0;
        for (int i = 0; i < length; ++i) {
            const int offset = i % width, base = i - offset;
            if (!offset) live = 0;
            while (live) {
                const int top = 31 - __builtin_clz(live);
                if (depth[tour[base + top]] <= depth[tour[i]]) break;
                live ^= std::uint32_t{1} << top;
            }
            live |= std::uint32_t{1} << offset;
            masks[i] = live;
            if (offset + 1 == width || i + 1 == length)
                winners.push_back(tour[base + __builtin_ctz(live)]);
        }
    }

public:
    std::vector<int> depth, vertices;
    std::vector<std::vector<int>> children;

    // Allocate a nonempty tree on [0,n). Set compact=true for linear-space
    // block RMQ. The default uses a full sparse table for simpler queries.
    explicit VirtualTree(int n, bool compact = false)
        : adj(n), first(n), compact_(compact), depth(n), children(n) {}

    // Add one undirected edge to the original tree before build().
    void add_edge(int u, int v) {
        adj[u].push_back(v);
        adj[v].push_back(u);
    }

    // Preprocess the tree rooted at root for O(1) LCA. Time and memory are
    // O(n log n) by default, or O(n) with compact blocks of width bit_width(2*n-1).
    void build(int root = 0) {
        clear();
        table.clear();
        build_tour(root);
        if (compact_) build_blocks();
        else table.push_back(std::move(tour));
        const int length = static_cast<int>(table[0].size());
        for (int half = 1; half <= length / 2; half *= 2) {
            table.emplace_back(length - 2 * half + 1);
            const auto& prev = table[table.size() - 2];
            auto& row = table.back();
            for (int i = 0; i <= length - 2 * half; ++i) {
                row[i] = choose(prev[i], prev[i + half]);
            }
        }
    }

    // After build(), return the lowest common ancestor in the original tree in O(1).
    int lca(int u, int v) const {
        int l = first[u], r = first[v];
        if (l > r) std::swap(l, r);
        if (!compact_) return range_min(l, r);
        const int a = l / width, b = r / width;
        if (a == b) return inside(l, r);
        int best = inside(l, (a + 1) * width - 1);
        if (a + 1 < b) best = choose(best, range_min(a + 1, b - 1));
        return choose(best, inside(b * width, r));
    }

    // Drop the last virtual tree in O(number of its vertices), keeping the original tree.
    void clear() {
        for (int u : vertices) children[u].clear();
        vertices.clear();
    }

    // After build(), replace children and vertices with the k keys and required LCAs.
    // Return the virtual root or -1 if empty, in O(k log(k+1)) plus clearing the last tree.
    // A virtual edge u -> v spans depth[v] - depth[u] original edges.
    int build_virtual_tree(const std::vector<int>& keys) {
        std::vector<std::pair<int, int>> ordered;
        ordered.reserve(keys.size());
        for (int v : keys) ordered.emplace_back(first[v], v);
        clear();
        if (ordered.empty()) return -1;
        std::sort(ordered.begin(), ordered.end());
        ordered.erase(std::unique(ordered.begin(), ordered.end()), ordered.end());
        std::vector<int> stack;
        for (const auto& item : ordered) {
            int v = item.second;
            if (!stack.empty()) {
                int w = lca(stack.back(), v);
                while (stack.size() >= 2 && depth[stack[stack.size() - 2]] >= depth[w]) {
                    int child = stack.back();
                    stack.pop_back();
                    children[stack.back()].push_back(child);
                }
                if (stack.back() != w) {
                    children[w].push_back(stack.back());
                    stack.back() = w;
                    vertices.push_back(w);
                }
            }
            stack.push_back(v);
            vertices.push_back(v);
        }
        for (int i = 1; i < static_cast<int>(stack.size()); ++i) {
            children[stack[i - 1]].push_back(stack[i]);
        }
        return stack.front();
    }
};

}  // namespace cp

#endif  // CP_GRAPH_VIRTUAL_TREE_HPP
