"""Articulation points in an undirected multigraph."""


class TarjanCut:
    # Allocate a graph on vertices 0..num_vertices-1 before adding edges.
    def __init__(self, num_vertices: int):
        self.num_vertices = num_vertices
        self.adj = [[] for _ in range(num_vertices)]
        self._reset()

    # Reset DFS state and preserve the adjacency lists.
    def _reset(self):
        n = self.num_vertices
        self.ids = [-1] * n
        self.low = [0] * n
        self.visited = bytearray(n)
        self.is_articulation = [False] * n
        self.timer = 0

    # Add one undirected edge between u and v, including repeat edges.
    def add_edge(self, u: int, v: int) -> None:
        self.adj[u].append(v)
        self.adj[v].append(u)

    # Return all cut vertices in increasing order in O(V+E), even after new edges.
    def find_articulation_points(self):
        if self.timer:
            self._reset()
        for vertex in range(self.num_vertices):
            if not self.visited[vertex]:
                self._dfs_iterative(vertex)
        return [i for i, is_cut in enumerate(self.is_articulation) if is_cut]

    # Traverse one undiscovered component and mark its articulation points.
    def _dfs_iterative(self, root: int) -> None:
        self.visited[root] = True
        self.ids[root] = self.low[root] = self.timer
        self.timer += 1
        root_children = 0
        stack = [[-1, root, iter(self.adj[root]), False]]
        while stack:
            parent, u, neighbors, skipped = stack[-1]
            for v in neighbors:
                if v == parent and not skipped:
                    stack[-1][3] = skipped = True
                    continue
                if not self.visited[v]:
                    self.visited[v] = True
                    self.ids[v] = self.low[v] = self.timer
                    self.timer += 1
                    if u == root:
                        root_children += 1
                    stack.append([u, v, iter(self.adj[v]), False])
                    break
                self.low[u] = min(self.low[u], self.ids[v])
            else:
                stack.pop()
                if u != root:
                    self.low[parent] = min(self.low[parent], self.low[u])
                    if parent != root and self.ids[parent] <= self.low[u]:
                        self.is_articulation[parent] = True
        self.is_articulation[root] = root_children > 1


# Keep the standalone alias when the combined Tarjan class is absent.
if "Tarjan" not in globals():
    Tarjan = TarjanCut
