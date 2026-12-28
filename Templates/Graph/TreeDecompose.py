"""Heavy-light decomposition with one-based traversal indices."""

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


class TreeDecompose:
    # Allocate a tree on vertices 1..n. Add n-1 edges before calling build.
    def __init__(self, n: int):
        self.n = n
        self._dfs_counter = 0
        self.adj = [[] for _ in range(n + 1)]
        self.parent = [0] * (n + 1)
        self.depth = [0] * (n + 1)
        self.size = [0] * (n + 1)
        self.heavy_child = [-1] * (n + 1)
        self.chain_top = [0] * (n + 1)
        self.dfs_id = [0] * (n + 1)
        self.id_to_node = [0] * (n + 1)

    # Insert an undirected tree edge between one-based vertices.
    def add_edge(self, u: int, v: int) -> None:
        self.adj[u].append(v)
        self.adj[v].append(u)

    # With the root's parent and depth set, find each largest child in O(n).
    def _dfs1(self, node: int) -> None:
        adj, parent, depth = self.adj, self.parent, self.depth
        size, heavy = self.size, self.heavy_child
        order = [node]
        for u in order:
            for v in adj[u]:
                if v != parent[u]:
                    parent[v] = u
                    depth[v] = depth[u] + 1
                    order.append(v)
        # Scan siblings in insertion order to preserve the original tie break.
        for u in reversed(order):
            total, best = 1, -1
            for v in adj[u]:
                if v != parent[u]:
                    total += size[v]
                    if best == -1 or size[v] > size[best]:
                        best = v
            size[u], heavy[u] = total, best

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

    # Root the tree in O(n). Subtree u occupies size[u] slots from dfs_id[u].
    def build(self, root: int = 1) -> None:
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
