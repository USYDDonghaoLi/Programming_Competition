"""Dinic with optional lower bounds and per-edge flow queries."""

from collections import deque


class MaxFlowEdge:
    __slots__ = ("to", "cap", "rev", "is_original")

    # Store a residual arc with reverse index rev in graph[to].
    def __init__(self, to: int, cap: int, rev: int, is_original: bool = True):
        self.to = to
        self.cap = cap
        self.rev = rev
        self.is_original = is_original


class Dinic:
    # Allocate an empty directed network with vertices 0..n-1.
    # Set shared=True to combine long common path prefixes during augmentation.
    def __init__(self, n: int, shared: bool = False):
        self._shared = shared
        self.n = n
        self.graph = [[] for _ in range(n)]
        self.edges = []
        self._balance = [0] * n
        self._bounded = False
        self._started = False

    # Insert an arc of nonnegative integer capacity. Return its zero-based edge ID.
    def add_edge(self, from_: int, to: int, capacity: int) -> int:
        return self.add_edge_with_bound(from_, to, 0, capacity)

    # Before computing flow, insert an arc with 0 <= lower <= flow <= upper.
    # Return its zero-based edge ID. All capacities must be integers.
    def add_edge_with_bound(self, from_: int, to: int, lower: int, upper: int) -> int:
        if not 0 <= lower <= upper:
            raise ValueError("Require 0 <= lower <= upper")
        if lower and self._started:
            raise ValueError("Add all lower bounds before computing flow")
        i = len(self.graph[from_])
        j = len(self.graph[to]) + (from_ == to)
        self.edges.append((from_, i, lower))
        self.graph[from_].append(MaxFlowEdge(to, upper - lower, j))
        self.graph[to].append(MaxFlowEdge(from_, 0, i, False))
        if lower:
            self._bounded = True
            self._balance[from_] -= lower
            self._balance[to] += lower
        return len(self.edges) - 1

    # On a fresh bounded network, satisfy imbalances or raise ValueError.
    # Transfer a feasible flow back only on success and return its s-to-t value.
    def _initial_flow(self, s, t):
        source, sink = self.n, self.n + 1
        aux = Dinic(self.n + 2, shared=self._shared)
        for u, i, _ in self.edges:
            edge = self.graph[u][i]
            aux.add_edge(u, edge.to, edge.cap)
        demand = 0
        for v, balance in enumerate(self._balance):
            if balance > 0:
                aux.add_edge(source, v, balance)
                demand += balance
            elif balance < 0:
                aux.add_edge(v, sink, -balance)
        back = aux.add_edge(t, s, demand)
        if aux.max_flow(source, sink) != demand:
            raise ValueError("No feasible nonnegative flow satisfies the lower bounds")
        for edge_id, (u, i, _) in enumerate(self.edges):
            edge = self.graph[u][i]
            flow = aux.get_flow(edge_id)
            edge.cap -= flow
            self.graph[edge.to][edge.rev].cap += flow
        return aux.get_flow(back)

    # After max_flow, return the actual flow including the lower bound in O(1).
    def get_flow(self, edge_idx: int) -> int:
        u, i, lower = self.edges[edge_idx]
        edge = self.graph[u][i]
        return lower + self.graph[edge.to][edge.rev].cap

    # Reset all flows to their lower bounds in O(E) while keeping the current capacities.
    def reset_flow(self) -> None:
        for u, i, _ in self.edges:
            edge = self.graph[u][i]
            reverse = self.graph[edge.to][edge.rev]
            edge.cap += reverse.cap
            reverse.cap = 0
        self._started = False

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

    # For distinct s and t, return additional flow and update residuals in O(V^2 E).
    # The first call includes lower bounds and raises ValueError if infeasible.
    def max_flow(self, s: int, t: int) -> int:
        if s == t:
            raise ValueError("Source and sink must differ")
        total = self._initial_flow(s, t) if self._bounded and not self._started else 0
        self._started = True
        while self._bfs(s, t):
            self.iter = [0] * self.n
            if self._shared:
                total += self._shared_block(s, t, float("inf"), self.level, self.iter)
                continue
            while True:
                pushed = self._dfs(s, t, float("inf"))
                if not pushed:
                    break
                total += pushed
        return total

    # After exhausting flow from s, list original arcs leaving the reachable side in O(V+E).
    # For bounded flow, subtract opposite lower bounds when computing the cut value.
    def min_cut(self, s: int) -> list:
        self._bfs(s)
        cut = []
        for u, i, _ in self.edges:
            edge = self.graph[u][i]
            if self.level[u] >= 0 and self.level[edge.to] < 0:
                cut.append((u, edge.to))
        return cut
