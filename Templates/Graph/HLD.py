"""Heavy-light decomposition with one-based traversal indices."""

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


class HLD:
    # Allocate a tree on vertices 0..num_nodes-1. Add its edges and then call build.
    def __init__(self, num_nodes: int):
        self.num_nodes = num_nodes
        self.adj = [[] for _ in range(num_nodes)]
        self.depth = [0] * num_nodes
        self.parent = [-1] * num_nodes
        self.subtree_size = [0] * num_nodes
        self.heavy_child = [-1] * num_nodes
        self.dfs_num = [0] * num_nodes
        self._inverse = [-1] * (num_nodes + 1)
        self._inverse_dict = None
        self.chain_top = [-1] * num_nodes
        self.dfs_time = 0

    # Expose the legacy one-based dictionary for readers that need its mapping
    # methods. Only the first access allocates it. Internal jumps use the list.
    @property
    def dfs_num_to_node(self):
        if self._inverse_dict is None:
            self._inverse_dict = {i: self._inverse[i] for i in range(1, self.dfs_time + 1)}
        return self._inverse_dict

    # Insert one undirected tree edge before preprocessing.
    def add_edge(self, u: int, v: int) -> None:
        self.adj[u].append(v)
        self.adj[v].append(u)

    # With the root's parent and depth set, find each largest child in O(n).
    def _dfs_first(self, u: int) -> None:
        adj, parent, depth = self.adj, self.parent, self.depth
        size, heavy = self.subtree_size, self.heavy_child
        order = [u]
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
    def _dfs_second(self, u: int) -> None:
        adj, parent, heavy = self.adj, self.parent, self.heavy_child
        top, pos, inverse = self.chain_top, self.dfs_num, self._inverse
        counter = self.dfs_time
        pending = [u]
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
        self.dfs_time = counter
        if self._inverse_dict is not None:
            for i in range(1, counter + 1):
                self._inverse_dict[i] = inverse[i]

    # Root the completed tree in O(n). Subtree u occupies subtree_size[u] slots from dfs_num[u].
    def build(self, root: int) -> None:
        self.parent[root] = -1
        self.depth[root] = 0
        self.chain_top[root] = root
        self._dfs_first(root)
        self.dfs_time = 0
        self._dfs_second(root)

    # After build, return the lowest common ancestor of u and v in O(log n).
    def lca(self, u: int, v: int) -> int:
        while self.chain_top[u] != self.chain_top[v]:
            if self.depth[self.chain_top[u]] < self.depth[self.chain_top[v]]:
                u, v = v, u
            u = self.parent[self.chain_top[u]]
        return u if self.depth[u] <= self.depth[v] else v

    # After build, return the number of edges from u to v in O(log n).
    def distance(self, u: int, v: int) -> int:
        return self.depth[u] + self.depth[v] - 2 * self.depth[self.lca(u, v)]

    # After build, check ancestry including equality in O(1).
    def is_ancestor(self, u: int, v: int) -> bool:
        return self.dfs_num[u] <= self.dfs_num[v] < self.dfs_num[u] + self.subtree_size[u]

    # Return the ancestor k edges above u or -1 when out of range, in O(log n).
    def jump(self, u: int, k: int) -> int:
        if k < 0 or k > self.depth[u]:
            return -1
        target = self.depth[u] - k
        while self.depth[self.chain_top[u]] > target:
            u = self.parent[self.chain_top[u]]
        return self._inverse[self.dfs_num[u] - (self.depth[u] - target)]

    # Walk k edges from u toward v in O(log n). Return -1 outside the path.
    def jump_path(self, u: int, v: int, k: int) -> int:
        a = self.lca(u, v)
        first = self.depth[u] - self.depth[a]
        if k <= first:
            return self.jump(u, k)
        return self.jump(v, first + self.depth[v] - self.depth[a] - k)

    # Without rebuilding, return the parent of u under root, or -1 for root itself.
    def rooted_parent(self, root: int, u: int) -> int:
        if u == root:
            return -1
        if not self.is_ancestor(u, root):
            return self.parent[u]
        return self.jump(root, self.depth[root] - self.depth[u] - 1)

    # Return the subtree size of u under a temporary root in O(log n).
    def rooted_size(self, root: int, u: int) -> int:
        if u == root:
            return self.num_nodes
        if not self.is_ancestor(u, root):
            return self.subtree_size[u]
        return self.num_nodes - self.subtree_size[self.rooted_parent(root, u)]

    # Return the LCA of u and v under a temporary root in O(log n).
    def rooted_lca(self, root: int, u: int, v: int) -> int:
        a = self.lca(u, v)
        b = self.lca(root, u)
        c = self.lca(root, v)
        return c if a == b else b if a == c else a

    # Call visit(l, r, reversed) in u-to-v order on zero-based half-open intervals.
    # Store a vertex at dfs_num[u]-1. With edges=True, store edges at deeper endpoints.
    # Use O(log n) calls and store only pending v-side chain endpoints.
    def visit_path(self, u: int, v: int, visit, edges: bool = False) -> None:
        pos, top = self.dfs_num, self.chain_top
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

    # Return inclusive DFS index pairs in u-to-v order in O(log n).
    # Descending pairs traverse a chain upwards. Both endpoint vertices are included.
    def get_path(self, u: int, v: int):
        path = []

        # Convert a half-open callback range to the legacy one-based inclusive pair.
        def append(l, r, reversed):
            path.append((r, l + 1) if reversed else (l + 1, r))

        self.visit_path(u, v, append)
        return path
