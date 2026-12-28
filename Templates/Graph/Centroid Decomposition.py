"""Iterative centroid decomposition with nearest marked vertex queries."""


class CentroidDecomposition:
    # Allocate a nonempty tree on 0..n-1 in O(n). Add n-1 edges before build().
    def __init__(self, n: int):
        if n <= 0:
            raise ValueError("The tree must have at least one vertex")
        self.n = n
        self.adj = [[] for _ in range(n)]
        self._edge_count = 0
        self.root = -1
        self.parent = [-1] * n
        self.depth = [0] * n
        self._distances = [[] for _ in range(n)]
        self._best = [None] * n
        self._touched = []

    # Before build(), insert one undirected edge of nonnegative length in O(1).
    def add_edge(self, u: int, v: int, weight: int = 1) -> None:
        if self.root != -1:
            raise ValueError("The tree is fixed after build()")
        if not (0 <= u < self.n and 0 <= v < self.n) or u == v or weight < 0:
            raise ValueError("Use distinct valid vertices and nonnegative weights")
        self.adj[u].append((v, weight))
        self.adj[v].append((u, weight))
        self._edge_count += 1

    # Check in O(n) that the edge count and connectivity define a tree.
    def _check_tree(self) -> None:
        if self._edge_count != self.n - 1:
            raise ValueError("A tree must have n-1 edges")
        seen = bytearray(self.n)
        seen[0] = 1
        order = [0]
        for u in order:
            for v, _ in self.adj[u]:
                if not seen[v]:
                    seen[v] = 1
                    order.append(v)
        if len(order) != self.n:
            raise ValueError("The tree must be connected")

    # Find a centroid in the component of start, skipping removed vertices.
    # Reuse up and size across components. Each pass takes linear time in edges scanned.
    def _centroid(self, start, removed, up, size):
        order = [start]
        up[start] = -1
        for u in order:
            size[u] = 1
            for v, _ in self.adj[u]:
                if not removed[v] and v != up[u]:
                    up[v] = u
                    order.append(v)
        # The first subtree covering at least half has no oversized child.
        half = (len(order) + 1) // 2
        for u in reversed(order):
            if size[u] >= half:
                return u
            size[up[u]] += size[u]

    # After adding all edges, build the centroid tree in O(n log n) time and space.
    # Return its root, whose parent is -1. Repeated calls preserve the marks.
    def build(self) -> int:
        if self.root != -1:
            return self.root
        self._check_tree()
        removed = bytearray(self.n)
        up, size = [0] * self.n, [0] * self.n
        tasks = [(0, -1)]
        while tasks:
            start, parent = tasks.pop()
            center = self._centroid(start, removed, up, size)
            self.parent[center] = parent
            if parent == -1:
                self.root = center
            else:
                self.depth[center] = self.depth[parent] + 1
            removed[center] = 1
            self._distances[center].append(0)
            for v, weight in self.adj[center]:
                if removed[v]:
                    continue
                tasks.append((v, center))
                stack = [(v, center, weight)]
                while stack:
                    x, prev, distance = stack.pop()
                    self._distances[x].append(distance)
                    for y, length in self.adj[x]:
                        if y != prev and not removed[y]:
                            stack.append((y, x, distance + length))
        return self.root

    # After build(), yield (centroid, tree distance) from u to the centroid root
    # in O(log n), starting with (u, 0).
    def ancestors(self, u: int):
        if self.root == -1:
            raise ValueError("Call build() before traversing the centroid tree")
        for distance in reversed(self._distances[u]):
            yield u, distance
            u = self.parent[u]

    # After build(), mark u in O(log n). Repeated marks have no extra effect.
    def mark(self, u: int) -> None:
        for center, distance in self.ancestors(u):
            candidate = (distance, u)
            if self._best[center] is None:
                self._touched.append(center)
            elif candidate >= self._best[center]:
                continue
            self._best[center] = candidate

    # After build(), return (minimum distance, smallest tied marked vertex)
    # or None if no vertex is marked. Runs in O(log n).
    def nearest(self, u: int):
        answer = None
        for center, distance in self.ancestors(u):
            best = self._best[center]
            if best is not None:
                candidate = (distance + best[0], best[1])
                if answer is None or candidate < answer:
                    answer = candidate
        return answer

    # After build(), return the distance to the nearest mark or None in O(log n).
    def query(self, u: int):
        answer = self.nearest(u)
        return None if answer is None else answer[0]

    # Remove all marks in O(touched centroids) while keeping the decomposition for another batch.
    def clear(self) -> None:
        for c in self._touched:
            self._best[c] = None
        self._touched.clear()
