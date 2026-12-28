"""Bridge detection in an undirected multigraph."""


class TarjanBridge:
    # Allocate a graph on vertices 0..num_vertices-1 before adding edges.
    def __init__(self, num_vertices: int):
        self.num_vertices = num_vertices
        self.adj = [[] for _ in range(num_vertices)]
        self._reset()

    # Clear the previous traversal while preserving all graph edges.
    def _reset(self):
        self.discovery = [-1] * self.num_vertices
        self.low = [-1] * self.num_vertices
        self.parent = [-1] * self.num_vertices
        self.bridges = []
        self.timer = [0]

    # Add an undirected edge. Keep parallel edges as separate entries.
    def add_edge(self, u: int, v: int) -> None:
        self.adj[u].append(v)
        self.adj[v].append(u)

    # Return bridges as (DFS parent, child) pairs in O(V+E), even after new edges.
    def find_bridges(self):
        if self.timer[0]:
            self._reset()
        for vertex in range(self.num_vertices):
            if self.discovery[vertex] == -1:
                self._dfs_iterative(vertex)
        return self.bridges

    # Start from an undiscovered vertex and append bridges in its component.
    def _dfs_iterative(self, start: int) -> None:
        stack = [[start, iter(self.adj[start]), False]]
        self.discovery[start] = self.low[start] = self.timer[0]
        self.timer[0] += 1
        while stack:
            u, neighbors, skipped = stack[-1]
            for v in neighbors:
                if v == self.parent[u] and not skipped:
                    stack[-1][2] = skipped = True
                    continue
                if self.discovery[v] == -1:
                    self.parent[v] = u
                    self.discovery[v] = self.low[v] = self.timer[0]
                    self.timer[0] += 1
                    stack.append([v, iter(self.adj[v]), False])
                    break
                self.low[u] = min(self.low[u], self.discovery[v])
            else:
                stack.pop()
                p = self.parent[u]
                if p != -1:
                    self.low[p] = min(self.low[p], self.low[u])
                    if self.low[u] > self.discovery[p]:
                        self.bridges.append((p, u))


Graph = TarjanBridge
