"""Zero-based graph algorithms. Add edges before running a query."""

from array import array as _graph_array
from collections import defaultdict, deque
from heapq import heappop, heappush
from math import inf
from types import GeneratorType


# Decorate a recursive generator that yields subcalls and ends by yielding its result.
def bootstrap(f, stack=None):
    if stack is None:
        stack = []

    # Run the outer call on an explicit stack and pass nested generators to it.
    def wrappedfunc(*args, **kwargs):
        if stack:
            return f(*args, **kwargs)
        value = f(*args, **kwargs)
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


class SPFA:
    # Allocate a weighted graph on vertices 0..n-1 for queue-based Bellman-Ford.
    def __init__(self, n) -> None:
        self.n = n
        self.graph = defaultdict(list)
        self.prev = [-1] * n
        self.distance = [inf] * n

    # Add an undirected edge by default. Use directed=True for a single arc.
    def add_edge(self, u, v, weight=1, directed=False):
        self.graph[u].append((v, weight))
        if not directed:
            self.graph[v].append((u, weight))

    # Fill distance and prev from start in O(V + VE) worst case.
    # Raise ValueError if a negative cycle is reachable from start.
    def shortest_path(self, start):
        n, graph = self.n, self.graph
        dist, prev = [inf] * n, [-1] * n
        dist[start] = 0
        queue = deque([start])
        queued = bytearray(n)
        queued[start] = 1
        length = [0] * n
        while queue:
            u = queue.popleft()
            queued[u] = 0
            for v, weight in graph.get(u, ()):
                candidate = dist[u] + weight
                if candidate < dist[v]:
                    dist[v], prev[v] = candidate, u
                    length[v] = length[u] + 1
                    if length[v] >= n:
                        raise ValueError("Reachable negative cycle")
                    if not queued[v]:
                        queue.append(v)
                        queued[v] = 1
        self.distance, self.prev = dist, prev

    # Run from start and return (distance, path). Omit the path unless requested.
    def query(self, start, end, need_path=False):
        self.shortest_path(start)
        return self.distance[end], self.get_path(end) if need_path else []

    # After shortest_path, return the route to end or [] if unreachable.
    def get_path(self, end):
        if self.distance[end] == inf:
            return []
        route = []
        while end != -1:
            route.append(end)
            end = self.prev[end]
        return route[::-1]


class Dijkstra:
    # Allocate vertices 0..n-1. Set packed=True for nonnegative integer weights.
    # This packs only heap entries. Large distances can make packed keys slower.
    def __init__(self, n, *, packed=False) -> None:
        if packed and (not isinstance(n, int) or n < 0):
            raise ValueError("Packed Dijkstra requires a nonnegative integer vertex count")
        self.n = n
        self.graph = defaultdict(list)
        self.packed = packed
        self._csr = None

    # Bind static CSR or CSR.weighted adjacency without copying edges. Keep it
    # unchanged for the lifetime of this instance. Unweighted arcs cost one.
    @classmethod
    def from_csr(cls, graph, *, packed=False):
        if graph.weights is not None and any(w < 0 for w in graph.weights):
            raise ValueError("Dijkstra requires nonnegative weights")
        result = cls(len(graph), packed=packed)
        result._csr = graph
        return result

    # Reject out-of-range or noninteger vertex IDs before packing or indexing.
    def _check_vertex(self, u):
        if not isinstance(u, int) or not 0 <= u < self.n:
            raise ValueError("Packed Dijkstra requires vertex IDs in [0, n)")

    # Add u -> v. In packed mode use this method to validate every arc.
    # Add the reverse separately for an undirected edge.
    def add_edge(self, u, v, weight=1):
        if self._csr is not None:
            raise ValueError("Cannot modify static CSR adjacency")
        if self.packed:
            if not isinstance(weight, int):
                raise TypeError("Packed Dijkstra requires integer weights")
            self._check_vertex(u)
            self._check_vertex(v)
        if weight < 0:
            raise ValueError("Dijkstra requires nonnegative weights")
        self.graph[u].append((v, weight))

    # Run the heap to exhaustion or to one settled target. Keep the unreachable
    # marker integral during relaxations, even when distances exceed 32 bits.
    def _run(self, src, target, save_path):
        if self.packed:
            self._check_vertex(src)
        packed, graph, csr = self.packed, self.graph, self._csr
        dist = [-1] * self.n
        prev = [-1] * self.n if save_path else None
        dist[src] = 0
        bits = (self.n - 1).bit_length()
        mask = (1 << bits) - 1
        if csr is not None:
            offset, to, weights = csr.offset, csr.to, csr.weights
        heap = [src] if packed else [(0, src)]
        while heap:
            if packed:
                key = heappop(heap)
                cost, u = key >> bits, key & mask
            else:
                cost, u = heappop(heap)
            if cost != dist[u]:
                continue
            if u == target:
                break
            edges = graph.get(u, ()) if csr is None else range(offset[u], offset[u + 1])
            for edge in edges:
                if csr is None:
                    v, weight = edge
                else:
                    v = to[edge]
                    weight = 1 if weights is None else weights[edge]
                candidate = cost + weight
                old = dist[v]
                if (old < 0 and (packed or candidate < inf)) or candidate < old:
                    dist[v] = candidate
                    if save_path:
                        prev[v] = u
                    if packed:
                        heappush(heap, (candidate << bits) | v)
                    else:
                        heappush(heap, (candidate, v))
        return dist, prev

    # Fill distance and prev from src in O(V + E log(E+1)). Unreachable = inf.
    def shortest_path(self, src):
        dist, self.prev = self._run(src, None, True)
        for v, value in enumerate(dist):
            if value < 0:
                dist[v] = inf
        self.distance = dist

    # Return (distance, path) with [] unless requested. target_only=True stops
    # when end is settled and leaves any earlier distance/prev tables intact.
    def query(self, start, end, need_path=False, *, target_only=False):
        if self.packed:
            self._check_vertex(end)
        if not target_only:
            self.shortest_path(start)
            return self.distance[end], self.get_path(end) if need_path else []
        dist, prev = self._run(start, end, need_path)
        if dist[end] < 0:
            return inf, []
        path = []
        if need_path:
            v = end
            while v != -1:
                path.append(v)
                v = prev[v]
            path.reverse()
        return dist[end], path

    # After shortest_path, return the route to end or [] if unreachable.
    def get_path(self, end):
        if self.packed:
            self._check_vertex(end)
        if self.distance[end] == inf:
            return []
        route = []
        while end != -1:
            route.append(end)
            end = self.prev[end]
        return route[::-1]


class UnionFind:
    # Allocate n singleton sets with indices 0..n-1.
    # Set narrow=True to store only component indices and sizes in 32 bits.
    def __init__(self, n: int, *, narrow=False):
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many elements for compact indices")
        self.parent = _graph_array("i", range(n)) if narrow else list(range(n))
        self.size = (_graph_array("i", [1]) if narrow else [1]) * n
        self.n = n
        self.component_count = n

    # Return x's representative and shorten the path, amortized O(alpha(n)).
    def find(self, x: int) -> int:
        parent = self.parent
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    # Merge by size and return whether x and y previously belonged to distinct sets.
    def union(self, x: int, y: int) -> bool:
        x, y = self.find(x), self.find(y)
        if x == y:
            return False
        if self.size[x] > self.size[y]:
            x, y = y, x
        self.parent[x] = y
        self.size[y] += self.size[x]
        self.component_count -= 1
        return True

    # Return whether indices x and y belong to the same component.
    def is_connected(self, x: int, y: int) -> bool:
        return self.find(x) == self.find(y)

    # Return the current number of components in O(1).
    def count(self):
        return self.component_count


class LCA:
    # Allocate a zero-based tree. Use narrow=True for 32-bit lifting rows.
    def __init__(self, n, *, narrow=False) -> None:
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many vertices for compact indices")
        self._narrow = narrow
        self.n = n
        self.m = n.bit_length()
        self.depth = [inf] * n
        self._up = [[-1] * n]
        self._rows = None
        self.graph = defaultdict(list)
        self.child = defaultdict(list)
        self._csr = None

    # Bind a fixed undirected CSR tree without expanding its adjacency into lists.
    # Use build(root) afterwards. Both LCA and LCA2 support this constructor.
    @classmethod
    def from_csr(cls, graph, *, narrow=False):
        obj = cls(len(graph), narrow=narrow)
        obj._csr = graph
        return obj

    # Expose the old fa[v][k] table for readers. Materialize only on demand,
    # keeping all n.bit_length() entries per row for existing callers.
    @property
    def fa(self):
        if self._rows is None:
            rows = [list(row) for row in zip(*self._up)]
            missing = self.m - len(self._up)
            if missing > 0:
                last = self._up[-1]
                for row in rows:
                    top = row[-1]
                    row.extend([last[top] if top >= 0 else -1] * missing)
            self._rows = rows
        return self._rows

    # Double the jump distance in contiguous arrays in O(n log(height+2)).
    def _lift(self, parent, height):
        self._rows = None
        if self._narrow:
            self._up = [_graph_array("i", parent)]
            for _ in range(1, height.bit_length()):
                prev = self._up[-1]
                row = _graph_array("i", [0]) * self.n
                for i, v in enumerate(prev):
                    row[i] = prev[v] if v >= 0 else -1
                self._up.append(row)
            return
        self._up = [parent]
        for _ in range(1, height.bit_length()):
            parent = [parent[v] if v >= 0 else -1 for v in parent]
            self._up.append(parent)

    # Add one undirected tree edge before building the tables.
    def add_edge(self, a, b):
        if self._csr is not None:
            raise TypeError("Cannot modify static CSR adjacency")
        self.graph[a].append(b)
        self.graph[b].append(a)

    # Root the tree at root and rebuild depth, child and fa in O(n log n).
    def build(self, root):
        self.depth = [inf] * self.n
        self.child.clear()
        self.depth[root] = 0
        parent = [-1] * self.n
        parent[root] = root
        height = 0
        queue = deque([root])
        g = self._csr
        while queue:
            u = queue.popleft()
            row = self.graph.get(u, ()) if g is None else range(g.offset[u], g.offset[u + 1])
            for item in row:
                v = item if g is None else g.to[item]
                if self.depth[v] == inf:
                    self.child[u].append(v)
                    self.depth[v] = self.depth[u] + 1
                    queue.append(v)
                    parent[v] = u
                    height = self.depth[v]
        self._lift(parent, height)

    # After build, return the lowest common ancestor of a and b in O(log n).
    def query(self, a, b):
        if self.depth[a] == inf or self.depth[b] == inf:
            raise ValueError("Build the tree from a root that reaches both vertices")
        if self.depth[a] < self.depth[b]:
            a, b = b, a
        delta = self.depth[a] - self.depth[b]
        while delta:
            bit = delta & -delta
            a = self._up[bit.bit_length() - 1][a]
            delta -= bit
        if a == b:
            return a
        for level in reversed(self._up):
            if level[a] != level[b]:
                a, b = level[a], level[b]
        return self._up[0][a]

    # After build, list vertices from a through b in O(log n + path length).
    def get_path(self, a, b):
        ancestor = self.query(a, b)
        left, right = [], []
        while a != ancestor:
            left.append(a)
            a = self._up[0][a]
        while b != ancestor:
            right.append(b)
            b = self._up[0][b]
        left.append(ancestor)
        left.extend(reversed(right))
        return left


class LCA2(LCA):
    # Use LCA's zero-based tree API and allocate entry and exit timestamps.
    def __init__(self, n, *, narrow=False) -> None:
        super().__init__(n, narrow=narrow)
        self.tin = [-1] * n
        self.tout = [-1] * n
        self.T = 0

    # After adding the tree edges, call dfs(root) to rebuild all data in O(n log n).
    # For a subtree only, pass fa as its excluded parent.
    def dfs(self, node, fa=-1):
        self.T = 0
        self.depth = [inf] * self.n
        self.child.clear()
        self.tin = [-1] * self.n
        self.tout = [-1] * self.n
        self.depth[node] = 0
        parent = [-1] * self.n
        parent[node] = node
        height = 0
        stack = [node]
        g = self._csr
        while stack:
            u = stack.pop()
            if u < 0:
                self.tout[~u] = self.T
                self.T += 1
                continue
            self.tin[u] = self.T
            self.T += 1
            stack.append(~u)
            row = self.graph.get(u, ()) if g is None else range(g.offset[u], g.offset[u + 1])
            for item in row:
                v = item if g is None else g.to[item]
                if self.depth[v] == inf and v != fa:
                    self.child[u].append(v)
                    self.depth[v] = self.depth[u] + 1
                    parent[v] = u
                    height = max(height, self.depth[v])
            stack.extend(reversed(self.child.get(u, ())))
        self._lift(parent, height)

    # Choose root after adding the tree edges. This also fills tin and tout.
    def build(self, root):
        self.dfs(root)

    # After dfs, report in O(1) whether u is an ancestor of v, including equality.
    def is_ancestor(self, u, v):
        return 0 <= self.tin[u] <= self.tin[v] and self.tout[u] >= self.tout[v]

    # After dfs, return the lowest common ancestor of x and y in O(log n).
    def LCA(self, x, y):
        return self.query(x, y)


class Topsort_Directed:
    # Allocate a directed graph on vertices 0..n-1 for topological sorting.
    def __init__(self, n) -> None:
        self.n = n
        self.graph = defaultdict(set)
        self.rgraph = defaultdict(set)
        self.degree = [0] * n

    # Register a -> b once, so a must precede b in the default order.
    def add_edge(self, a, b):
        if b not in self.graph[a]:
            self.graph[a].add(b)
            self.rgraph[b].add(a)
            self.degree[b] += 1

    # Return an O(V+E) topological order or [] on cycles. Use reverse=True for sinks first.
    def sort(self, reverse=False):
        self.d = self.degree[:]
        order = [u for u in range(self.n) if self.d[u] == 0]
        for u in order:
            for v in self.graph[u]:
                self.d[v] -= 1
                if self.d[v] == 0:
                    order.append(v)
        if len(order) != self.n:
            return []
        if reverse:
            order.reverse()
        return order


class TopSort_Tree:
    # Use peel=True for a one-shot tree DP with no adjacency or child lists.
    # The default keeps neighbor sets and supports sorting under multiple roots.
    def __init__(self, n, *, peel=False) -> None:
        if peel and not 0 < n <= 0x7fffffff:
            raise ValueError("Expected a nonempty tree with 32-bit indices")
        self.n = n
        self.graph = None if peel else defaultdict(set)
        self._edges = 0
        self._degree = _graph_array("i", [0]) * n if peel else None
        self.parent = _graph_array("i", [0]) * n if peel else [-1] * n

    # Insert one undirected edge. Peeling consumes all edges on sort().
    def add_edge(self, a, b):
        if self.graph is None:
            if self._degree is None:
                raise RuntimeError("Tree already consumed")
            if not (0 <= a < self.n and 0 <= b < self.n):
                raise IndexError("Invalid edge endpoint")
            if a == b or self._edges >= self.n - 1:
                raise ValueError("Expected a tree")
            self.parent[a] ^= b
            self.parent[b] ^= a
            self._degree[a] += 1
            self._degree[b] += 1
            self._edges += 1
            return
        self.graph[a].add(b)
        self.graph[b].add(a)

    # Return children before parents, root last, in O(n). The root parent is -1.
    def sort(self, root):
        n = self.n
        if not 0 <= root < n:
            raise IndexError("Invalid root")
        if self.graph is not None:
            self.parent = [-1] * n
            order = [root]
            for u in order:
                for v in self.graph[u]:
                    if v != self.parent[u]:
                        if v == root or self.parent[v] != -1:
                            raise ValueError("Expected a tree")
                        self.parent[v] = u
                        order.append(v)
            if len(order) != n:
                raise ValueError("Disconnected tree")
            order.reverse()
            return order
        degree, parent = self._degree, self.parent
        if degree is None:
            raise RuntimeError("Tree already consumed")
        if self._edges != n - 1:
            raise ValueError("Expected n-1 edges")
        self._degree = None
        order = [u for u in range(n) if degree[u] == 1 and u != root]
        for u in order:
            if degree[u] != 1:
                raise ValueError("Disconnected tree")
            p = parent[u]
            parent[p] ^= u
            degree[p] -= 1
            if degree[p] == 1 and p != root:
                order.append(p)
        if len(order) != n - 1:
            raise ValueError("Disconnected tree")
        parent[root] = -1
        order.append(root)
        return order

    # Pass the order from the last sort. Return zero-based half-open subtree
    # ranges [tin[u], tout[u]) in O(n), with no child lists or heavy edges.
    def subtree_intervals(self, order):
        n, parent = self.n, self.parent
        if len(order) != n or not n or parent[order[-1]] != -1:
            raise ValueError("Expected the complete bottom-up order")
        unit = _graph_array("i", [1]) if self.graph is None else [1]
        size = unit * n
        for i in range(n - 1):
            u = order[i]
            size[parent[u]] += size[u]
        # Use tin as a right cursor. After allocating all children it is start + 1.
        tin = unit * n
        tin[order[-1]] = n
        for i in range(n - 2, -1, -1):
            u = order[i]
            p = parent[u]
            tin[u] = tin[p]
            tin[p] -= size[u]
        for u in range(n):
            tin[u] -= 1
            size[u] += tin[u]
        return tin, size


# Pass a symmetric nonnegative weight matrix with inf for missing edges.
# Return (length, vertices starting at r) for a shortest simple cycle through r,
# omitting the repeated endpoint, or None if none exists. O(n^2) time, O(n) space.
def shortest_cycle(G, r):
    n = len(G)
    dist = [inf] * n
    parent = [-1] * n
    branch = [-1] * n
    seen = bytearray(n)
    dist[r] = 0
    branch[r] = r
    for _ in range(n):
        u = -1
        best = inf
        for i in range(n):
            if not seen[i] and dist[i] < best:
                best, u = dist[i], i
        if u == -1:
            break
        seen[u] = True
        for v, weight in enumerate(G[u]):
            if best + weight < dist[v]:
                dist[v] = best + weight
                parent[v] = u
                branch[v] = v if u == r else branch[u]

    best = inf
    for i in range(n):
        for j in range(i + 1, n):
            if parent[i] == j or parent[j] == i or branch[i] == branch[j]:
                continue
            length = dist[i] + dist[j] + G[i][j]
            if length < best:
                best, a, b = length, i, j
    if best == inf:
        return None
    route = []
    while a != r:
        route.append(a)
        a = parent[a]
    route.append(r)
    route.reverse()
    while b != r:
        route.append(b)
        b = parent[b]
    return best, route
