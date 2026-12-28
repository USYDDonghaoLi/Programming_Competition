"""Dinic with flow limits and mutable edge capacities."""

from collections import deque


class _MaxFlowEdge:
    __slots__ = ("to", "cap", "rev")

    # Store a residual arc with reverse index rev in graph[to].
    def __init__(self, to: int, rev: int, cap: int):
        self.to = to
        self.cap = cap
        self.rev = rev


Edge = _MaxFlowEdge


class MaxFlow:
    # Allocate an empty directed network with vertices 0..n-1.
    # Set shared=True to combine long common path prefixes during augmentation.
    def __init__(self, n: int, shared: bool = False):
        self._shared = shared
        self.n = n
        self.graph = [[] for _ in range(n)]
        self.edges = []

    # Insert a nonnegative integer capacity arc and return its zero-based edge ID.
    def add_edge(self, from_: int, to: int, cap: int) -> int:
        if cap < 0:
            raise ValueError("Capacity must be nonnegative")
        i = len(self.graph[from_])
        j = len(self.graph[to]) + (from_ == to)
        self.edges.append((from_, i))
        self.graph[from_].append(_MaxFlowEdge(to, j, cap))
        self.graph[to].append(_MaxFlowEdge(from_, i, 0))
        return len(self.edges) - 1

    # Pass an ID returned by add_edge to read endpoints, capacity and flow in O(1).
    def get_edge(self, edge_id: int) -> dict:
        u, i = self.edges[edge_id]
        edge = self.graph[u][i]
        flow = self.graph[edge.to][edge.rev].cap
        return {"from": u, "to": edge.to, "cap": edge.cap + flow, "flow": flow}

    # Replace capacity and flow in O(1). Preserve flow conservation across edits.
    def change_edge(self, edge_id: int, new_cap: int, new_flow: int) -> None:
        if not 0 <= new_flow <= new_cap:
            raise ValueError("Require 0 <= flow <= capacity")
        u, i = self.edges[edge_id]
        edge = self.graph[u][i]
        edge.cap = new_cap - new_flow
        self.graph[edge.to][edge.rev].cap = new_flow

    # Return snapshots of all original arcs in insertion order in O(E).
    def all_edges(self) -> list:
        return [self.get_edge(i) for i in range(len(self.edges))]

    # Reset all flows to zero in O(E) while keeping the current capacities.
    def reset_flow(self) -> None:
        for u, i in self.edges:
            edge = self.graph[u][i]
            reverse = self.graph[edge.to][edge.rev]
            edge.cap += reverse.cap
            reverse.cap = 0

    # Layer vertices reachable from s via eligible arcs. Omit t to scan the full cut.
    def _bfs(self, s, t=None, threshold=1):
        level = self.level = [-1] * self.n
        level[s] = 0
        queue = deque([s])
        while queue:
            u = queue.popleft()
            for edge in self.graph[u]:
                v = edge.to
                if edge.cap >= threshold and level[v] == -1:
                    level[v] = level[u] + 1
                    if v == t:
                        return True
                    queue.append(v)
        return False

    # Send one blocking flow iteratively, merging updates along common prefixes.
    # Store the outstanding request at each parent until its child returns.
    def _shared_block(self, s, t, limit, level, cursor):
        graph = self.graph
        if limit == float("inf"):
            limit = sum(edge.cap for edge in graph[s])
        remaining = limit
        path = []
        u = s
        while True:
            if u == t:
                remaining = 0
            elif remaining > 0:
                row = graph[u]
                i = cursor[u]
                while i < len(row):
                    edge = row[i]
                    if edge.cap >= 1 and level[edge.to] == level[u] + 1:
                        break
                    i += 1
                cursor[u] = i
                if i < len(row):
                    path.append((u, edge, remaining))
                    remaining = min(remaining, edge.cap)
                    u = edge.to
                    continue
                level[u] = -1
            if not path:
                return limit - remaining
            # No deeper vertex can use this incoming arc in the level graph.
            u, edge, parent = path.pop()
            sent = min(parent, edge.cap) - remaining
            remaining = parent - sent
            edge.cap -= sent
            graph[edge.to][edge.rev].cap += sent

    # With levels and current-arc indices set, push up to limit on one layered path.
    # Keep an explicit path stack so long chains do not depend on the recursion limit.
    def _dfs(self, s, t, limit, threshold=1):
        path = []
        u = s
        while u != t:
            row = self.graph[u]
            while self.iter[u] < len(row):
                edge = row[self.iter[u]]
                if edge.cap >= threshold and self.level[edge.to] == self.level[u] + 1:
                    path.append((u, edge, limit))
                    limit = min(limit, edge.cap)
                    u = edge.to
                    break
                self.iter[u] += 1
            else:
                self.level[u] = -1
                if not path:
                    return 0
                u, _, limit = path.pop()
                self.iter[u] += 1
        for _, edge, _ in path:
            edge.cap -= limit
            self.graph[edge.to][edge.rev].cap += limit
        return limit

    # For distinct s and t, send up to flow_limit more units and return the increment.
    # Mutates the residual network in O(V^2 E). Reuse the same terminals to continue.
    def max_flow(self, s: int, t: int, flow_limit: int = float("inf")) -> int:
        if s == t or flow_limit < 0:
            raise ValueError("Use distinct terminals and a nonnegative limit")
        total = 0
        while total < flow_limit and self._bfs(s, t):
            self.iter = [0] * self.n
            if self._shared:
                remaining = flow_limit if flow_limit == float("inf") else flow_limit - total
                total += self._shared_block(s, t, remaining, self.level, self.iter)
                continue
            while total < flow_limit:
                remaining = flow_limit if flow_limit == float("inf") else flow_limit - total
                pushed = self._dfs(s, t, remaining)
                if not pushed:
                    break
                total += pushed
        return total

    # After exhausting flow from s, list original arcs leaving the reachable side in O(V+E).
    def min_cut(self, s: int) -> list:
        self._bfs(s)
        cut = []
        for u, i in self.edges:
            edge = self.graph[u][i]
            if self.level[u] >= 0 and self.level[edge.to] < 0:
                cut.append((u, edge.to))
        return cut


class GomoryHu:
    # Allocate an undirected capacitated graph with n >= 1 vertices on [0,n).
    # Pass shared=True to combine path prefixes in each Dinic run.
    def __init__(self, n: int, shared: bool = False):
        if n <= 0:
            raise ValueError("A cut tree needs at least one vertex")
        self.n = n
        self._network = MaxFlow(n, shared=shared)
        self._built = False

    # Add each undirected edge once with nonnegative integer capacity. Parallel edges
    # are allowed. Call build again after adding edges. Self-loops have no effect.
    def add_edge(self, u: int, v: int, cap: int) -> None:
        if cap < 0:
            raise ValueError("Capacity must be nonnegative")
        if u == v or not cap:
            return
        self._network.add_edge(u, v, cap)
        self._network.add_edge(v, u, cap)
        self._built = False

    # Compute a cut-equivalent tree using n-1 Dinic runs on one reusable network.
    # Extra work is O(n*(n+m)) and total storage is O(m + n log n).
    def build(self) -> None:
        if self._built:
            return
        n = self.n
        parent = [0] * n
        weight = [float("inf")] * n
        graph = self._network
        for s in range(1, n):
            t = parent[s]
            graph.reset_flow()
            cut = graph.max_flow(s, t)
            # The final failed BFS marks exactly the source side of this minimum cut.
            side = graph.level
            for v in range(1, n):
                if v != s and parent[v] == t and side[v] >= 0:
                    parent[v] = s
            if t and side[parent[t]] >= 0:
                parent[s], parent[t] = parent[t], s
                weight[s], weight[t] = weight[t], cut
            else:
                weight[s] = cut

        children = [[] for _ in range(n)]
        for v in range(1, n):
            children[parent[v]].append(v)
        depth = self._depth = [0] * n
        order = [0]
        for u in order:
            for v in children[u]:
                depth[v] = depth[u] + 1
                order.append(v)
        self._up = [parent]
        self._minimum = [weight]
        for _ in range(1, max(depth).bit_length()):
            up = self._up[-1]
            low = self._minimum[-1]
            self._up.append([up[v] for v in up])
            self._minimum.append([min(low[u], low[up[u]]) for u in range(n)])
        self._built = True

    # After build, list (u, parent, minimum cut) edges rooted at 0 in O(n).
    def edges(self) -> list:
        if not self._built:
            raise ValueError("Call build() after inserting edges")
        return [(u, self._up[0][u], self._minimum[0][u]) for u in range(1, self.n)]

    # After build, return the minimum cut between distinct vertices in O(log n).
    # Disconnected pairs have cut value zero.
    def query(self, u: int, v: int) -> int:
        if not self._built or u == v:
            raise ValueError("Build the cut tree and use distinct vertices")
        if self._depth[u] < self._depth[v]:
            u, v = v, u
        result = float("inf")
        delta = self._depth[u] - self._depth[v]
        for k in range(delta.bit_length()):
            if delta >> k & 1:
                result = min(result, self._minimum[k][u])
                u = self._up[k][u]
        if u == v:
            return result
        for k in range(len(self._up) - 1, -1, -1):
            up = self._up[k]
            if up[u] != up[v]:
                result = min(result, self._minimum[k][u], self._minimum[k][v])
                u, v = up[u], up[v]
        return min(result, self._minimum[0][u], self._minimum[0][v])
