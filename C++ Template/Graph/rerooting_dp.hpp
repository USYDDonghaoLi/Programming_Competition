#ifndef CP_GRAPH_REROOTING_DP_HPP
#define CP_GRAPH_REROOTING_DP_HPP
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace cp {

// Pass n > 0 and undirected edges in the desired incident order. merge is
// associative with identity. finish(aggregate,u) produces a default-constructible
// DP value and lift(value,u,v,edge_id) converts it into a message for v.
// Return all roots in O(n) memory and O(n) calls of the pure callbacks.
template<class T, class Merge, class Lift, class Finish>
auto rerooting_dp(int n, const std::vector<std::pair<int,int>>& edges,
                  T identity, Merge merge, Lift lift, Finish finish, int root = 0) {
    using Value = std::decay_t<std::invoke_result_t<Finish&, T&, int>>;
    if (root < 0 || root >= n || edges.size() != static_cast<std::size_t>(n-1))
        throw std::invalid_argument("Expected a nonempty tree");
    // Store both directions in input order with a single allocation for arcs.
    std::vector<int> start(n+1);
    for (auto [u,v] : edges) {
        if (u < 0 || v < 0 || u >= n || v >= n) throw std::out_of_range("Invalid vertex");
        ++start[u+1];
        ++start[v+1];
    }
    for (int u = 0; u < n; ++u) start[u+1] += start[u];
    std::vector<std::pair<int,int>> arcs(2*edges.size());
    std::vector<int> cursor = start;
    for (int i = 0; i < n-1; ++i) {
        auto [u,v] = edges[i];
        arcs[cursor[u]++] = {v,i};
        arcs[cursor[v]++] = {u,i};
    }
    cursor.assign(n,-1);
    std::vector<int> parent = std::move(cursor), order{root};
    order.reserve(n);
    parent[root] = root;
    for (int j = 0; j < static_cast<int>(order.size()); ++j) {
        const int u = order[j];
        for (int pos = start[u]; pos < start[u+1]; ++pos) {
            const int v = arcs[pos].first;
            if (v == parent[u]) continue;
            if (parent[v] != -1) throw std::invalid_argument("Expected a tree");
            parent[v] = u;
            order.push_back(v);
        }
    }
    if (static_cast<int>(order.size()) != n) throw std::invalid_argument("Disconnected tree");
    std::vector<T> msg(n, identity), prefix;
    for (int j = n-1; j; --j) {
        const int u = order[j];
        T total = identity;
        int incoming = -1;
        for (int k = start[u]; k < start[u+1]; ++k) {
            auto [v,i] = arcs[k];
            if (v == parent[u]) incoming = i;
            else total = merge(total, msg[v]);
        }
        msg[u] = lift(finish(total, u), u, parent[u], incoming);
    }
    std::vector<Value> result(n);
    for (int u : order) {
        prefix.clear();
        prefix.push_back(identity);
        for (int pos = start[u]; pos < start[u+1]; ++pos) {
            const int v = arcs[pos].first;
            prefix.push_back(merge(prefix.back(), msg[v == parent[u] ? u : v]));
        }
        result[u] = finish(prefix.back(), u);
        prefix.pop_back();
        T suffix = identity;
        for (int k = start[u+1]; k > start[u]; ) {
            const auto [v,i] = arcs[--k];
            if (v == parent[u]) suffix = merge(msg[u], suffix);
            else {
                T total = merge(prefix.back(), suffix);
                suffix = merge(msg[v], suffix);
                msg[v] = lift(finish(total, u), u, v, i);
            }
            prefix.pop_back();
        }
    }
    return result;
}

}  // namespace cp

#endif  // CP_GRAPH_REROOTING_DP_HPP
