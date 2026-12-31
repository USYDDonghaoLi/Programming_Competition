"""Strongly connected components of a one-based directed graph."""

from types import GeneratorType


# Decorate a recursive generator that yields subcalls and ends by yielding its result.
def bootstrap(func, stack=None):
    if stack is None:
        stack = []

    # Run the outer call on an explicit stack and pass nested generators to it.
    def wrappedfunc(*args, **kwargs):
        if stack:
            return func(*args, **kwargs)
        value = func(*args, **kwargs)
        try:
            while isinstance(value, GeneratorType) or stack:
                if isinstance(value, GeneratorType):
                    stack.append(value)
                    value = next(value)
                else:
                    stack.pop()
                    if stack:
                        value = stack[-1].send(value)
            return value
        finally:
            stack.clear()

    return wrappedfunc


class TarjanSCC:
    # Allocate a graph on 1..num_vertices. Component IDs also start at 1.
    def __init__(self, num_vertices: int):
        self.num_vertices = num_vertices
        self.adj = [[] for _ in range(num_vertices + 1)]
        self._reset()

    # Clear the traversal state without dropping the directed edges.
    def _reset(self):
        size = self.num_vertices + 1
        self.dfn = [0] * size
        self.low = [0] * size
        self.dfn_count = 0
        self.stack = []
        self.in_stack = bytearray(size)
        self.scc_id = [0] * size
        self.scc_count = 0
        self.scc_size = [0] * size
        self.sccs = []

    # Add a directed arc u -> v. Call find_scc again after changing the graph.
    def add_edge(self, u: int, v: int) -> None:
        self.adj[u].append(v)

    # Start at an undiscovered vertex and pop each finished SCC into sccs.
    # Reuse one next-edge cursor per vertex for all DFS roots in a traversal.
    def _dfs(self, node: int, cursor=None):
        if cursor is None:
            cursor = [0] * (self.num_vertices + 1)
        dfn, low, adj = self.dfn, self.low, self.adj
        active, in_stack = self.stack, self.in_stack
        path = [node]
        while path:
            u = path[-1]
            if not dfn[u]:
                self.dfn_count += 1
                low[u] = dfn[u] = self.dfn_count
                active.append(u)
                in_stack[u] = True
            if cursor[u] < len(adj[u]):
                v = adj[u][cursor[u]]
                cursor[u] += 1
                if not dfn[v]:
                    path.append(v)
                elif in_stack[v] and dfn[v] < low[u]:
                    low[u] = dfn[v]
                continue

            path.pop()
            if dfn[u] == low[u]:
                component = set()
                self.scc_count += 1
                while True:
                    v = active.pop()
                    self.scc_id[v] = self.scc_count
                    component.add(v)
                    in_stack[v] = False
                    if v == u:
                        break
                self.scc_size[self.scc_count] = len(component)
                self.sccs.append(component)
            if path and low[u] < low[path[-1]]:
                low[path[-1]] = low[u]

    # Return (count, sets in sink-first order, vertex-to-ID array) in O(V+E).
    # Read component i at sccs[i-1] and its size at scc_size[i].
    def find_scc(self):
        if self.dfn_count:
            self._reset()
        cursor = [0] * (self.num_vertices + 1)
        for node in range(1, self.num_vertices + 1):
            if not self.dfn[node]:
                self._dfs(node, cursor)
        return self.scc_count, self.sccs, self.scc_id
