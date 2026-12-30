"""Heavy-light decomposition with one-based traversal indices."""

from types import GeneratorType
from array import array as _hld_array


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
    # Add undirected edges on [0,n), then build(root). compact stages flat
    # endpoints for CSR. narrow stores signed 32-bit indices instead of lists.
    # peel=True skips adjacency, implies narrow by default, and allows one build.
    # It can change heavy-child ties and sibling order. All queries still work.
    def __init__(self, num_nodes: int, *, compact=False, narrow=None, peel=False):
        if narrow is None:
            narrow = peel
        if peel and compact:
            raise ValueError("Choose either CSR or leaf peeling")
        if num_nodes <= 0:
            raise ValueError("Expected a nonempty tree")
        if (peel or compact or narrow) and num_nodes > 0x7fffffff:
            raise OverflowError("Too many vertices for compact indices")
        self.num_nodes = num_nodes
        self._peel = peel
        self._edges = 0
        self.adj = None if compact or peel else [[] for _ in range(num_nodes)]
        self._pending = _hld_array("I") if compact else None
        self._offset = self._to = None
        self._released = False
        self._narrow = narrow
        self._needs_reset = False
        self.depth = self._indices(0)
        self.parent = self._indices(0 if peel else -1)
        self.subtree_size = self._indices(1 if peel else 0)
        self.heavy_child = self._indices(-1)
        self.dfs_num = self._indices(0)
        self._inverse = self._indices(-1, 1)
        self._inverse_dict = None
        self.chain_top = self._indices(-1)
        self.dfs_time = 0

    # Allocate one index buffer, optionally with one extra sentinel.
    def _indices(self, value, extra=0):
        unit = _hld_array("i", [value]) if self._narrow else [value]
        return unit * (self.num_nodes + extra)

    # Flatten a staged edge list once. Rebuilding at another root reuses it.
    def _freeze(self):
        n, pairs = self.num_nodes, self._pending
        if len(pairs) != 2 * (n - 1):
            raise ValueError("Expected n-1 edges")
        offset = _hld_array("I", [0]) * (n + 1)
        for v in pairs:
            offset[v] += 1
        for u in range(1, n + 1):
            offset[u] += offset[u - 1]
        to = _hld_array("I", [0]) * len(pairs)
        # A backward fill turns the cumulative row ends into starts in place.
        for i in range(len(pairs) - 1, -1, -1):
            u = pairs[i]
            offset[u] -= 1
            to[offset[u]] = pairs[i ^ 1]
        self._offset, self._to, self._pending = offset, to, None

    # After build, discard only the graph. All queries remain valid, no rerooting builds.
    def release_adjacency(self):
        if self.dfs_time != self.num_nodes:
            raise RuntimeError("Build the tree first")
        self.adj = self._offset = self._to = None
        self._released = True

    # Expose the legacy one-based dictionary for readers that need its mapping
    # methods. Only the first access allocates it. Internal jumps use the list.
    @property
    def dfs_num_to_node(self):
        if self._inverse_dict is None:
            self._inverse_dict = {i: self._inverse[i] for i in range(1, self.dfs_time + 1)}
        return self._inverse_dict

    # Insert one undirected tree edge before preprocessing.
    def add_edge(self, u: int, v: int) -> None:
        if not (0 <= u < self.num_nodes and 0 <= v < self.num_nodes):
            raise IndexError("Invalid edge endpoint")
        if self._peel:
            if self._released:
                raise RuntimeError("Leaf peeling has already consumed the edges")
            if u == v or self._edges >= self.num_nodes - 1:
                raise ValueError("Expected a tree")
            self.parent[u] ^= v
            self.parent[v] ^= u
            self.depth[u] += 1
            self.depth[v] += 1
            self._edges += 1
            return
        if self._pending is not None:
            self._pending.append(u)
            self._pending.append(v)
            return
        if self.adj is None:
            raise RuntimeError("Adjacency is frozen or released")
        self.adj[u].append(v)
        self.adj[v].append(u)

    # Root a connected tree and accumulate child sizes in reverse BFS order.
    def _dfs_first(self, u: int) -> None:
        adj, parent, depth = self.adj, self.parent, self.depth
        size, heavy = self.subtree_size, self.heavy_child
        n = self.num_nodes
        offset, to = self._offset, self._to
        # The first build can use the freshly allocated parent array.
        if self._needs_reset:
            parent[:] = self._indices(-1)
        self._needs_reset = True
        depth[u] = 0
        root = u
        parent[root] = root
        order = [u]
        # Keep the list traversal free of mode checks in the inner loop.
        if offset is None:
            for u in order:
                p = parent[u]
                for v in adj[u]:
                    if v == p and u != root:
                        continue
                    if not 0 <= v < n or parent[v] != -1:
                        raise ValueError("Expected a tree")
                    parent[v] = u
                    depth[v] = depth[u] + 1
                    order.append(v)
        else:
            for u in order:
                p = parent[u]
                for i in range(offset[u], offset[u + 1]):
                    v = to[i]
                    if v == p and u != root:
                        continue
                    if parent[v] != -1:
                        raise ValueError("Expected a tree")
                    parent[v] = u
                    depth[v] = depth[u] + 1
                    order.append(v)
        if len(order) != n:
            raise ValueError("Disconnected tree")
        parent[root] = -1
        size[:] = self._indices(1)
        heavy[:] = self._indices(-1)
        # Equal sizes favor the first inserted child, seen last here.
        for i in range(n - 1, 0, -1):
            v = order[i]
            p = parent[v]
            size[p] += size[v]
            best = heavy[p]
            if best == -1 or size[v] >= size[best]:
                heavy[p] = v

    # After finding heavy children, number each chain before its light subtrees in O(n).
    def _dfs_second(self, u: int) -> None:
        adj, parent, heavy = self.adj, self.parent, self.heavy_child
        top, pos, inverse = self.chain_top, self.dfs_num, self._inverse
        counter = self.dfs_time
        offset, to = self._offset, self._to
        pending = [u]
        while pending:
            u = pending.pop()
            head = u
            while u != -1:
                top[u] = head
                counter += 1
                pos[u], inverse[counter] = counter, u
                # LIFO restores the original order among light subtrees.
                child = heavy[u]
                if offset is None:
                    if len(adj[u]) > 2 or parent[u] == -1:
                        for v in reversed(adj[u]):
                            if v != parent[u] and v != child:
                                pending.append(v)
                elif offset[u + 1] - offset[u] > 2 or parent[u] == -1:
                    for i in range(offset[u + 1] - 1, offset[u] - 1, -1):
                        v = to[i]
                        if v != parent[u] and v != child:
                            pending.append(v)
                u = child
        self.dfs_time = counter

    # Consume XOR neighbors once. Reuse depth for degrees and right boundaries,
    # and the inverse map for the leaf queue. Equal sizes favor the first peel.
    def _build_peeled(self, root):
        n = self.num_nodes
        if self._edges != n - 1:
            raise ValueError("Expected n-1 edges")
        self._released = True
        parent, degree, order = self.parent, self.depth, self._inverse
        size, heavy = self.subtree_size, self.heavy_child
        tail = 0
        for u in range(n):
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
        parent[root] = -1

        # The heavy child follows its parent. Light subtrees occupy the right end.
        pos, top, end = self.dfs_num, self.chain_top, degree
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
        for u in range(n):
            order[pos[u]] = u
        depth = self.depth
        depth[root] = 0
        for i in range(2, n + 1):
            u = order[i]
            depth[u] = depth[parent[u]] + 1
        self.dfs_time = n

    # Root the completed tree in O(n). Subtree u occupies subtree_size[u] slots from dfs_num[u].
    def build(self, root: int) -> None:
        if not 0 <= root < self.num_nodes:
            raise IndexError("Invalid root")
        if self._released:
            raise RuntimeError("Adjacency was released")
        if self._peel:
            self._build_peeled(root)
        else:
            if self._pending is not None:
                self._freeze()
            self._dfs_first(root)
            self.dfs_time = 0
            self._dfs_second(root)
        if self._inverse_dict is not None:
            for i in range(1, self.dfs_time + 1):
                self._inverse_dict[i] = self._inverse[i]

    # After build, return the lowest common ancestor of u and v in O(log n).
    def lca(self, u: int, v: int) -> int:
        top, pos, parent = self.chain_top, self.dfs_num, self.parent
        # The later chain in heavy-first order cannot contain the LCA.
        while top[u] != top[v]:
            if pos[u] > pos[v]:
                u = parent[top[u]]
            else:
                v = parent[top[v]]
        return u if pos[u] <= pos[v] else v

    # Return a zero-based half-open subtree range. With edges=True omit u.
    def subtree(self, u: int, edges: bool = False):
        left = self.dfs_num[u] - 1
        return left + edges, left + self.subtree_size[u]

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
        depth, top, parent = self.depth, self.chain_top, self.parent
        target = depth[u] - k
        while depth[top[u]] > target:
            u = parent[top[u]]
        return self._inverse[self.dfs_num[u] - (depth[u] - target)]

    # Walk k edges from u toward v in O(log n). Return -1 outside the path.
    def jump_path(self, u: int, v: int, k: int) -> int:
        if self.chain_top[u] == self.chain_top[v]:
            start, end = self.dfs_num[u], self.dfs_num[v]
            if k < 0 or k > abs(end - start):
                return -1
            return self._inverse[start + k if start <= end else start - k]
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
        child = self.jump(root, self.depth[root] - self.depth[u] - 1)
        return self.num_nodes - self.subtree_size[child]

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
        pos, top, parent = self.dfs_num, self.chain_top, self.parent
        pending = []
        while top[u] != top[v]:
            if pos[u] > pos[v]:
                visit(pos[top[u]] - 1, pos[u], True)
                u = parent[top[u]]
            else:
                pending.append(v)
                v = parent[top[v]]
        if pos[u] > pos[v]:
            visit(pos[v] - 1 + edges, pos[u], True)
        elif u != v or not edges:
            visit(pos[u] - 1 + edges, pos[v], False)
        for v in reversed(pending):
            visit(pos[top[v]] - 1, pos[v], False)

    kth_on_path = jump_path
    apply_path = visit_path

    # For commutative operations call visit(l, r) in arbitrary segment order.
    # Ranges are zero-based and half-open. With edges=True omit the LCA.
    def visit_path_unordered(self, u: int, v: int, visit, edges: bool = False) -> None:
        pos, top, parent = self.dfs_num, self.chain_top, self.parent
        while top[u] != top[v]:
            if pos[u] < pos[v]:
                u, v = v, u
            h = top[u]
            visit(pos[h] - 1, pos[u])
            u = parent[h]
        if pos[u] > pos[v]:
            u, v = v, u
        if u != v or not edges:
            visit(pos[u] - 1 + edges, pos[v])

    # Return inclusive DFS index pairs in u-to-v order in O(log n).
    # Descending pairs traverse a chain upwards. Both endpoint vertices are included.
    def get_path(self, u: int, v: int):
        path = []

        # Convert a half-open callback range to the legacy one-based inclusive pair.
        def append(l, r, reversed):
            path.append((r, l + 1) if reversed else (l + 1, r))

        self.visit_path(u, v, append)
        return path
