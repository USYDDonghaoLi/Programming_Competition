"""Heavy-light decomposition with one-based traversal indices."""

from types import GeneratorType
from array import array as _tree_array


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


class TreeDecompose:
    # Allocate a tree on vertices 1..n. Add n-1 edges before calling build.
    # Use peel=True for one build without adjacency. It defaults to narrow
    # signed indices and may change DFS numbering among sibling subtrees.
    def __init__(self, n: int, *, peel=False, narrow=None):
        if n <= 0:
            raise ValueError("Expected a nonempty tree")
        if narrow is None:
            narrow = peel
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many vertices for compact indices")
        self.n = n
        self._dfs_counter = self._edges = 0
        self._peel = peel
        self._released = self._needs_reset = False
        self.adj = None if peel else [[] for _ in range(n + 1)]
        zero = _tree_array("i", [0]) if narrow else [0]
        initial = _tree_array("i", [1]) if narrow else [1]
        self.parent = zero * (n + 1)
        self.depth = zero * (n + 1)
        self.size = (initial if peel else zero) * (n + 1)
        self.size[0] = 0
        self.heavy_child = (_tree_array("i", [-1]) if narrow else [-1]) * (n + 1)
        self.chain_top = zero * (n + 1)
        self.dfs_id = zero * (n + 1)
        self.id_to_node = zero * (n + 1)

    # Insert an undirected tree edge between one-based vertices.
    def add_edge(self, u: int, v: int) -> None:
        if not (1 <= u <= self.n and 1 <= v <= self.n):
            raise IndexError("Invalid edge endpoint")
        if self._peel:
            if self._released:
                raise RuntimeError("Leaf peeling has already consumed the edges")
            if u == v or self._edges >= self.n - 1:
                raise ValueError("Expected a tree")
            self.parent[u] ^= v
            self.parent[v] ^= u
            self.depth[u] += 1
            self.depth[v] += 1
            self._edges += 1
            return
        self.adj[u].append(v)
        self.adj[v].append(u)

    # With the root's parent and depth set, find each largest child in O(n).
    def _dfs1(self, node: int) -> None:
        adj, parent, depth = self.adj, self.parent, self.depth
        size, heavy = self.size, self.heavy_child
        # Borrow the inverse map for the queue and reset parent on rebuild.
        n, order = self.n, self.id_to_node
        if self._needs_reset:
            for v in range(1, n + 1):
                parent[v] = 0
        self._needs_reset = True
        order[1] = node
        tail = 1
        for i in range(1, n + 1):
            if i > tail:
                raise ValueError("Disconnected tree")
            u = order[i]
            size[u], heavy[u] = 1, -1
            for v in adj[u]:
                if v == parent[u]:
                    continue
                if v == node or parent[v]:
                    raise ValueError("Expected a tree")
                parent[v] = u
                depth[v] = depth[u] + 1
                tail += 1
                order[tail] = v
        # The first inserted child wins equal sizes in reverse traversal.
        for i in range(n, 1, -1):
            v = order[i]
            p = parent[v]
            size[p] += size[v]
            best = heavy[p]
            if best == -1 or size[v] >= size[best]:
                heavy[p] = v

    # After finding heavy children, number each chain before its light subtrees in O(n).
    def _dfs2(self, node: int, chain_head: int) -> None:
        adj, parent, heavy = self.adj, self.parent, self.heavy_child
        top, pos, inverse = self.chain_top, self.dfs_id, self.id_to_node
        counter = self._dfs_counter
        pending = [node]
        top[node] = chain_head
        while pending:
            u = pending.pop()
            head = top[u]
            while u != -1:
                top[u] = head
                counter += 1
                pos[u], inverse[counter] = counter, u
                # LIFO restores the original order among light subtrees.
                for v in reversed(adj[u]):
                    if v != parent[u] and v != heavy[u]:
                        top[v] = v
                        pending.append(v)
                u = heavy[u]
        self._dfs_counter = counter

    # Consume XOR neighbors once. Reuse depth for degrees and right boundaries,
    # and the inverse map for the leaf queue. Equal sizes favor the first peel.
    def _build_peeled(self, root):
        n = self.n
        if self._edges != n - 1:
            raise ValueError("Expected n-1 edges")
        self._released = True
        parent, degree, order = self.parent, self.depth, self.id_to_node
        size, heavy = self.size, self.heavy_child
        tail = 0
        for u in range(1, n + 1):
            if degree[u] == 1 and u != root:
                tail += 1
                order[tail] = u
        for k in range(1, n):
            if k > tail:
                raise ValueError("Expected a connected tree")
            u = order[k]
            if degree[u] != 1:
                raise ValueError("Disconnected tree")
            p = parent[u]
            size[p] += size[u]
            best = heavy[p]
            if best == -1 or size[u] > size[best]:
                heavy[p] = u
            parent[p] ^= u
            degree[p] -= 1
            if degree[p] == 1 and p != root:
                tail += 1
                order[tail] = p
        parent[root] = 0

        # The heavy child follows its parent. Light subtrees occupy the right end.
        pos, top, end = self.dfs_id, self.chain_top, degree
        pos[root], top[root], end[root] = 1, root, n
        for k in range(n - 1, 0, -1):
            u = order[k]
            p = parent[u]
            if heavy[p] == u:
                pos[u] = pos[p] + 1
                top[u] = top[p]
            else:
                end[p] -= size[u]
                pos[u] = end[p] + 1
                top[u] = u
            end[u] = pos[u] + size[u] - 1

        # Restore the two query tables after both work buffers are finished.
        for u in range(1, n + 1):
            order[pos[u]] = u
        depth = self.depth
        depth[root] = 0
        for i in range(2, n + 1):
            u = order[i]
            depth[u] = depth[parent[u]] + 1
        self._dfs_counter = n

    # Root the tree in O(n). Subtree u occupies size[u] slots from dfs_id[u].
    def build(self, root: int = 1) -> None:
        if not 1 <= root <= self.n:
            raise IndexError("Invalid root")
        if self._peel:
            if self._released:
                raise RuntimeError("Leaf peeling has already consumed the edges")
            self._build_peeled(root)
            return
        self._dfs_counter = 0
        self.parent[root] = 0
        self.depth[root] = 0
        self._dfs1(root)
        self._dfs2(root, root)

    # After build, return the lowest common ancestor of u and v in O(log n).
    def lca(self, u: int, v: int) -> int:
        while self.chain_top[u] != self.chain_top[v]:
            if self.depth[self.chain_top[u]] > self.depth[self.chain_top[v]]:
                u = self.parent[self.chain_top[u]]
            else:
                v = self.parent[self.chain_top[v]]
        return u if self.depth[u] <= self.depth[v] else v

    # After build, return the number of edges on the path in O(log n).
    def distance(self, u: int, v: int) -> int:
        return self.depth[u] + self.depth[v] - 2 * self.depth[self.lca(u, v)]

    # After build, check ancestry including equality in O(1).
    def is_ancestor(self, u: int, v: int) -> bool:
        return self.dfs_id[u] <= self.dfs_id[v] < self.dfs_id[u] + self.size[u]

    # Return the ancestor k edges above u or -1 when out of range, in O(log n).
    def jump(self, u: int, k: int) -> int:
        if k < 0 or k > self.depth[u]:
            return -1
        target = self.depth[u] - k
        while self.depth[self.chain_top[u]] > target:
            u = self.parent[self.chain_top[u]]
        return self.id_to_node[self.dfs_id[u] - (self.depth[u] - target)]

    # Walk k edges from u toward v in O(log n). Return -1 outside the path.
    def jump_path(self, u: int, v: int, k: int) -> int:
        a = self.lca(u, v)
        first = self.depth[u] - self.depth[a]
        if k <= first:
            return self.jump(u, k)
        return self.jump(v, first + self.depth[v] - self.depth[a] - k)

    # Without rebuilding, return the parent of u under root, or 0 for root itself.
    def rooted_parent(self, root: int, u: int) -> int:
        if u == root:
            return 0
        if not self.is_ancestor(u, root):
            return self.parent[u]
        return self.jump(root, self.depth[root] - self.depth[u] - 1)

    # Return the subtree size of u under a temporary root in O(log n).
    def rooted_size(self, root: int, u: int) -> int:
        if u == root:
            return self.n
        if not self.is_ancestor(u, root):
            return self.size[u]
        return self.n - self.size[self.rooted_parent(root, u)]

    # Return the LCA of u and v under a temporary root in O(log n).
    def rooted_lca(self, root: int, u: int, v: int) -> int:
        a = self.lca(u, v)
        b = self.lca(root, u)
        c = self.lca(root, v)
        return c if a == b else b if a == c else a

    # Call visit(l, r, reversed) in u-to-v order on zero-based half-open intervals.
    # Store a vertex at dfs_id[u]-1. With edges=True, store edges at deeper endpoints.
    # Use O(log n) calls and store only pending v-side chain endpoints.
    def visit_path(self, u: int, v: int, visit, edges: bool = False) -> None:
        pos, top = self.dfs_id, self.chain_top
        pending = []
        while top[u] != top[v]:
            if self.depth[top[u]] > self.depth[top[v]]:
                visit(pos[top[u]] - 1, pos[u], True)
                u = self.parent[top[u]]
            else:
                pending.append(v)
                v = self.parent[top[v]]
        l = min(pos[u], pos[v]) - 1 + edges
        r = max(pos[u], pos[v])
        if l < r:
            visit(l, r, pos[u] > pos[v])
        for v in reversed(pending):
            visit(pos[top[v]] - 1, pos[v], False)

    kth_on_path = jump_path
    apply_path = visit_path

    # After build, cover the u-v path with O(log n) inclusive increasing DFS ranges.
    # Use these unordered ranges for commutative operations on vertex values.
    def decompose_path(self, u: int, v: int) -> list:
        chains = []
        while self.chain_top[u] != self.chain_top[v]:
            if self.depth[self.chain_top[u]] < self.depth[self.chain_top[v]]:
                u, v = v, u
            top = self.chain_top[u]
            chains.append((self.dfs_id[top], self.dfs_id[u]))
            u = self.parent[top]
        a, b = self.dfs_id[u], self.dfs_id[v]
        chains.append((min(a, b), max(a, b)))
        return chains
