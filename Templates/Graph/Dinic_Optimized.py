"""Dinic with optional capacity scaling for integer capacities."""

from collections import deque


class _ScalingEdge:
    __slots__ = ("to", "cap", "rev")

    # Store a residual arc with reverse index rev in graph[to].
    def __init__(self, to: int, cap: int, rev: int):
        self.to = to
        self.cap = cap
        self.rev = rev


Edge = _ScalingEdge


class DinicScaling:
    # Allocate an empty directed network with vertices 0..n-1.
    # Set shared=True to combine long common path prefixes during augmentation.
    def __init__(self, n: int, shared: bool = False):
        self._shared = shared
        self.n = n
        self.graph = [[] for _ in range(n)]
        self.edges = []
        self.max_cap = 0

    # Insert u -> v with nonnegative integer capacity and return its zero-based ID.
    def add_edge(self, u: int, v: int, cap: int) -> int:
        if cap < 0:
            raise ValueError("Capacity must be nonnegative")
        i = len(self.graph[u])
        j = len(self.graph[v]) + (u == v)
        self.edges.append((u, i))
        self.graph[u].append(_ScalingEdge(v, cap, j))
        self.graph[v].append(_ScalingEdge(u, 0, i))
        self.max_cap = max(self.max_cap, cap)
        return len(self.edges) - 1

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
    def _shared_block(self, s, t, limit, level, cursor, threshold=1):
        graph = self.graph
        if limit == float("inf"):
            limit = sum(edge.cap for edge in graph[s])
        remaining = limit
        path = []
        u = s
        while True:
            if u == t:
                remaining = 0
            elif remaining >= threshold:
                row = graph[u]
                i = cursor[u]
                while i < len(row):
                    edge = row[i]
                    if edge.cap >= threshold and level[edge.to] == level[u] + 1:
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

    # For distinct s and t, push all possible flow at this positive threshold.
    def _augment(self, s, t, threshold):
        total = 0
        while self._bfs(s, t, threshold):
            self.iter = [0] * self.n
            if self._shared:
                total += self._shared_block(s, t, float("inf"), self.level, self.iter, threshold)
                continue
            while True:
                pushed = self._dfs(s, t, float("inf"), threshold)
                if not pushed:
                    break
                total += pushed
        return total

    # For distinct terminals, return additional flow and update residuals.
    # With maximum integer capacity C, scaling takes O(V E log(C+1)) for E > 0.
    def max_flow_scaling(self, s: int, t: int) -> int:
        if s == t:
            raise ValueError("Source and sink must differ")
        total = 0
        for bit in range(self.max_cap.bit_length() - 1, -1, -1):
            total += self._augment(s, t, 1 << bit)
        return total

    # For distinct terminals, return additional flow without scaling in O(V^2 E).
    def max_flow(self, s: int, t: int) -> int:
        if s == t:
            raise ValueError("Source and sink must differ")
        return self._augment(s, t, 1)

    # After exhausting flow from s, return (cut capacity, original arc pairs) in O(V+E).
    def min_cut(self, s: int) -> tuple:
        self._bfs(s)
        value = 0
        cut = []
        for u, i in self.edges:
            edge = self.graph[u][i]
            if self.level[u] >= 0 and self.level[edge.to] < 0:
                cut.append((u, edge.to))
                value += edge.cap + self.graph[edge.to][edge.rev].cap
        return value, cut
