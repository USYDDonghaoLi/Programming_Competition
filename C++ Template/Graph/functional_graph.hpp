#ifndef CP_GRAPH_FUNCTIONAL_GRAPH_HPP
#define CP_GRAPH_FUNCTIONAL_GRAPH_HPP
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// One outgoing edge per vertex. Allow self-loops. D is maximum distance to a cycle.
class FunctionalGraph {
    std::vector<std::vector<int>> up;
    std::vector<int> tin, tout;

public:
    std::vector<std::vector<int>> cycles;
    std::vector<int> component, entry, position, depth;

    // Pass successors in [0,n). entry[u] is the first cycle vertex reached,
    // at index position[u] in cycles[component[u]], after depth[u] steps.
    // Iterative preprocessing takes O(n log(D+2)) time and storage.
    explicit FunctionalGraph(std::vector<int> next) {
        const int n = static_cast<int>(next.size());
        std::vector<int> indegree(n), order;
        for (int v : next) {
            if (v < 0 || v >= n) throw std::out_of_range("Invalid successor");
            ++indegree[v];
        }
        for (int u = 0; u < n; ++u) if (!indegree[u]) order.push_back(u);
        for (int i = 0; i < static_cast<int>(order.size()); ++i) {
            int v = next[order[i]];
            if (!--indegree[v]) order.push_back(v);
        }
        component.assign(n,-1);
        entry.resize(n);
        position.resize(n);
        depth.resize(n);
        for (int start = 0; start < n; ++start) {
            if (!indegree[start] || component[start] >= 0) continue;
            int id = static_cast<int>(cycles.size());
            cycles.emplace_back();
            auto& cycle = cycles.back();
            for (int u = start; component[u] < 0; u = next[u]) {
                component[u] = id;
                entry[u] = u;
                position[u] = static_cast<int>(cycle.size());
                cycle.push_back(u);
            }
        }
        int height = 0;
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            int u = *it, v = next[u];
            component[u] = component[v];
            entry[u] = entry[v];
            position[u] = position[v];
            depth[u] = depth[v]+1;
            height = std::max(height, depth[u]);
        }
        up.push_back(std::move(next));
        for (int k = 1; (1LL << k) <= height; ++k) {
            up.emplace_back(n);
            const auto& prev = up[k-1];
            for (int v = 0; v < n; ++v) up[k][v] = prev[prev[v]];
        }
    }

    // Follow k nonnegative steps in O(log(D+2)), or O(1) if the walk reaches a cycle.
    int jump(int u, std::uint64_t k) const {
        const auto d = static_cast<std::uint64_t>(depth[u]);
        if (k >= d) {
            const auto& cycle = cycles[component[u]];
            const auto j = position[u] + (k-d)%cycle.size();
            return cycle[j >= cycle.size() ? j-cycle.size() : j];
        }
        for (; k; k &= k-1) u = up[__builtin_ctzll(k)][u];
        return u;
    }

    // Optional O(n) reverse-forest intervals for O(1) distance queries.
    // Pass false to free this index while keeping the jump table.
    void prepare_distances(bool enabled = true) {
        if (!enabled) {
            std::vector<int>().swap(tin);
            std::vector<int>().swap(tout);
            return;
        }
        if (!tin.empty()) return;
        const int n = static_cast<int>(depth.size());
        std::vector<int> head(n,-1), link(n), stack;
        stack.reserve(n);
        for (int v = 0; v < n; ++v) {
            if (!depth[v]) stack.push_back(v);
            else {
                const int p = up[0][v];
                link[v] = head[p];
                head[p] = v;
            }
        }
        tin.resize(n);
        tout.resize(n);
        int time = 0;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            if (u < 0) {
                tout[~u] = time;
                continue;
            }
            tin[u] = time++;
            stack.push_back(~u);
            for (int v = head[u]; v >= 0; v = link[v]) stack.push_back(v);
        }
    }

    // Return minimum steps or -1. O(1) with intervals, O(log(D+2)) otherwise.
    int distance(int u, int v) const {
        if (component[u] != component[v]) return -1;
        if (!depth[v]) {
            int delta = position[v]-position[u];
            if (delta < 0) delta += static_cast<int>(cycles[component[u]].size());
            return depth[u]+delta;
        }
        int steps = depth[u]-depth[v];
        if (!tin.empty()) return tin[v] <= tin[u] && tin[u] < tout[v] ? steps : -1;
        return steps >= 0 && jump(u,steps) == v ? steps : -1;
    }

    // First simultaneous meeting time (including zero), or -1 if never. O(log(D+2)).
    int meeting_time(int u, int v) const {
        if (u == v) return 0;
        if (component[u] != component[v]) return -1;
        if (depth[u] != depth[v]) {
            int t = std::max(depth[u],depth[v]);
            return jump(u,t) == jump(v,t) ? t : -1;
        }
        if (entry[u] != entry[v]) return -1;
        int t = 0;
        for (int i = static_cast<int>(up.size())-1; i >= 0; --i) {
            if (up[i][u] != up[i][v]) {
                u = up[i][u];
                v = up[i][v];
                t += 1 << i;
            }
        }
        return t+1;
    }
};

}  // namespace cp

#endif  // CP_GRAPH_FUNCTIONAL_GRAPH_HPP
