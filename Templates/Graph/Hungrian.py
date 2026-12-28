"""Hopcroft-Karp for cardinality and Hungarian for rectangular weighted assignment."""

from collections import deque
from typing import List, Tuple


class BipartiteMatching:
    # Allocate left vertices 1..m and right vertices 1..n. Zero means unmatched.
    def __init__(self, m: int, n: int):
        self.m = m
        self.n = n
        self.graph = [[] for _ in range(m + 1)]
        self.match = [0] * (n + 1)
        self.left = [0] * (m + 1)
        self._size = 0
        self._dirty = False

    # Join left u to right v. Call max_matching after adding more edges.
    def add_edge(self, u: int, v: int) -> None:
        self.graph[u].append(v)
        self._dirty = True

    # Layer alternating paths from all free left vertices. dist[0] marks a free right.
    def _bfs(self) -> bool:
        dist = self._dist = [-1] * (self.m + 1)
        queue = deque()
        for u in range(1, self.m + 1):
            if not self.left[u]:
                queue.append(u)
                dist[u] = 0
        while queue:
            u = queue.popleft()
            if dist[0] != -1 and dist[u] >= dist[0]:
                break
            for v in self.graph[u]:
                other = self.match[v]
                if dist[other] == -1:
                    dist[other] = dist[u] + 1
                    if other:
                        queue.append(other)
        return dist[0] != -1

    # From free left u, augment along a shortest layered path if one remains.
    def _dfs(self, u: int) -> bool:
        stack = [u]
        while stack:
            u = stack[-1]
            for v in self._neighbors[u]:
                other = self.match[v]
                if self._dist[other] != self._dist[u] + 1:
                    continue
                if not other:
                    for node in reversed(stack):
                        self.match[v] = node
                        self.left[node], v = v, self.left[node]
                    return True
                stack.append(other)
                break
            else:
                self._dist[u] = -1
                stack.pop()
        return False

    # Return the maximum number of pairs, reusing earlier matches after edge additions.
    # O((V+E) sqrt(V)) from scratch, O(1) if no edges changed.
    def max_matching(self) -> int:
        if self._dirty:
            while self._bfs():
                self._neighbors = [iter(row) for row in self.graph]
                for u in range(1, self.m + 1):
                    if not self.left[u] and self._dfs(u):
                        self._size += 1
            self._dirty = False
        return self._size

    # After max_matching, list matched (left, right) pairs in right-ID order.
    def get_matching(self) -> List[Tuple[int, int]]:
        return [(u, v) for v, u in enumerate(self.match) if u]

    # Return the minimum vertex cover size via Konig's theorem.
    def min_vertex_cover(self) -> int:
        return self.max_matching()


# Assign min(rows, cols) pairs in a complete rectangular integer matrix.
# Return (optimal sum, zero-based column per row), using -1 for unmatched rows.
# Set maximize=True for maximum weight. O(min(rows, cols)^2 * max(rows, cols))
# time and O(rows + cols) extra space. Negative weights are allowed.
def hungarian(cost, maximize=False):
    rows = len(cost)
    cols = len(cost[0]) if rows else 0
    if any(len(row) != cols for row in cost):
        raise ValueError("Expected a rectangular cost matrix")
    assignment = [-1] * rows
    if rows == 0 or cols == 0:
        return 0, assignment

    # Match every vertex on the smaller side without copying the transposed matrix.
    transpose = rows > cols
    n, m = (cols, rows) if transpose else (rows, cols)
    sign = -1 if maximize else 1
    u, v = [0] * (n + 1), [0] * (m + 1)
    match, prev = [0] * (m + 1), [0] * (m + 1)
    # Absolute integer labels let us defer dual updates until the path is known.
    slack = [0] * (m + 1)
    for i in range(1, n + 1):
        match[0] = i
        j = 0
        used = bytearray(m + 1)
        settled = []
        while match[j]:
            used[j] = 1
            settled.append(j)
            a = match[j]
            shift = slack[j] - u[a]
            delta = 0
            next_col = 0
            for b in range(1, m + 1):
                if used[b]:
                    continue
                weight = cost[b - 1][a - 1] if transpose else cost[a - 1][b - 1]
                reduced = sign * weight + shift - v[b]
                if not j or reduced < slack[b]:
                    slack[b] = reduced
                    prev[b] = j
                if not next_col or slack[b] < delta:
                    delta = slack[b]
                    next_col = b
            j = next_col
        # Each settled column needs only the potential change after it was reached.
        price = slack[j]
        for b in settled:
            delta = price - slack[b]
            if delta:
                u[match[b]] += delta
                v[b] -= delta
        while j:
            parent = prev[j]
            match[j] = match[parent]
            j = parent

    for j in range(1, m + 1):
        if match[j]:
            if transpose:
                assignment[j - 1] = match[j] - 1
            else:
                assignment[match[j] - 1] = j - 1
    return -sign * v[0], assignment
