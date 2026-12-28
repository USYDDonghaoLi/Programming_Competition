#ifndef CP_GRAPH_DSU_ON_TREE_HPP
#define CP_GRAPH_DSU_ON_TREE_HPP
#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace cp {

// Pass tree adjacency (undirected or children only), with zero-based vertex IDs.
// Start with an empty bag. add(v) and remove(v) update v's contribution.
// answer(u) snapshots the subtree aggregate as a default-constructible value.
// The bag ends empty. O(n log n) updates, n queries and O(n) extra space.
// Supply clear() after root to discard a whole bag without per-vertex removal.
template<class Adjacency, class Add, class Remove, class Answer, class Clear = std::nullptr_t>
auto dsu_on_tree(const Adjacency& adj, Add add, Remove remove, Answer answer, int root = 0,
                 Clear clear = nullptr) {
    using Value = std::decay_t<std::invoke_result_t<Answer&, int>>;
    const int n = static_cast<int>(adj.size());
    if (root < 0 || root >= n) throw std::invalid_argument("Invalid root");
    std::vector<int> parent(n,-1), order, stack{root}, tin(n), size(n,1), heavy(n,-1);
    parent[root] = root;
    order.reserve(n);
    while (!stack.empty()) {
        int u = stack.back();
        stack.pop_back();
        tin[u] = static_cast<int>(order.size());
        order.push_back(u);
        for (int v : adj[u]) {
            if (v == parent[u] && u != root) continue;
            if (v < 0 || v >= n || parent[v] >= 0) throw std::invalid_argument("Expected a tree");
            parent[v] = u;
            stack.push_back(v);
        }
    }
    if (static_cast<int>(order.size()) != n) throw std::invalid_argument("Disconnected tree");
    for (int j = n-1; j; --j) {
        int v = order[j], p = parent[v];
        size[p] += size[v];
        if (heavy[p] == -1 || size[v] > size[heavy[p]]) heavy[p] = v;
    }
    std::vector<Value> result(n);
    stack.push_back(root);
    while (!stack.empty()) {
        int u = stack.back();
        stack.pop_back();
        if (u >= 0) {
            // Keep the heavy child's bag until the parent has read it.
            stack.push_back(~u);
            if (heavy[u] >= 0) stack.push_back(heavy[u]);
            for (int v : adj[u])
                if (v != parent[u] && v != heavy[u]) stack.push_back(v);
            continue;
        }
        u = ~u;
        for (int v : adj[u])
            if (v != parent[u] && v != heavy[u])
                for (int j = tin[v]; j < tin[v]+size[v]; ++j) add(order[j]);
        add(u);
        result[u] = answer(u);
        if (u == root || heavy[parent[u]] != u) {
            if constexpr (std::is_same_v<Clear,std::nullptr_t>) {
                for (int j = tin[u]; j < tin[u]+size[u]; ++j) remove(order[j]);
            } else clear();
        }
    }
    return result;
}

}  // namespace cp

#endif  // CP_GRAPH_DSU_ON_TREE_HPP
