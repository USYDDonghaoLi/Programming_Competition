"""Iterative block-cut forest for single-vertex deletion queries."""


class BlockCutTree:
    # Pass n vertices and undirected (u,v) pairs, each edge once. Parallel
    # edges are supported, loops ignored. Vertices 0..n-1 form one side of
    # adj, vertex blocks n..len(adj)-1 the other. Isolates get singleton blocks.
    # Build in O(n+m) time. Keep adjacency fixed after construction.
    def __init__(self, n, edges):
        if n < 0:
            raise ValueError("Negative vertex count")
        self.n = n
        graph = [[] for _ in range(n)]
        for u, v in edges:
            if not 0 <= u < n or not 0 <= v < n:
                raise IndexError("Invalid vertex")
            if u != v:
                graph[u].append(v)
                graph[v].append(u)
        adj = self.adj = [[] for _ in range(n)]
        order, low, parent = [-1] * n, [0] * n, [-1] * n
        skip = bytearray(n)
        pending = []
        timer = 0
        for root in range(n):
            if order[root] >= 0:
                continue
            if not graph[root]:
                adj[root].append(len(adj))
                adj.append([root])
                continue
            low[root] = order[root] = timer
            timer += 1
            stack = [(root, iter(graph[root]))]
            while stack:
                u, row = stack[-1]
                for v in row:
                    if v == parent[u] and not skip[u]:
                        skip[u] = 1
                        continue
                    if order[v] < 0:
                        pending.append(v)
                        parent[v] = u
                        low[v] = order[v] = timer
                        timer += 1
                        stack.append((v, iter(graph[v])))
                        break
                    low[u] = min(low[u], order[v])
                else:
                    stack.pop()
                    if u == root:
                        continue
                    p = parent[u]
                    low[p] = min(low[p], low[u])
                    if low[u] >= order[p]:
                        block = len(adj)
                        adj[p].append(block)
                        members = [p]
                        adj.append(members)
                        while True:
                            v = pending.pop()
                            adj[v].append(block)
                            members.append(v)
                            if v == u:
                                break

        # Each original vertex's incident block nodes are in DFS entry order,
        # except that its parent must be moved to the front first.
        # Drop the original adjacency and DFS work arrays before indexing the forest.
        del graph, order, low, parent, skip, pending
        count = len(adj)
        par = self._parent = [-1] * count
        tin, tout = self._tin, self._tout = [0] * count, [0] * count
        comp = self._component = [-1] * count
        timer = 0
        for root in range(n):
            if comp[root] >= 0:
                continue
            todo = [root]
            while todo:
                u = todo.pop()
                if u < 0:
                    tout[~u] = timer
                    continue
                comp[u] = root
                tin[u] = timer
                timer += 1
                todo.append(~u)
                row = adj[u]
                if par[u] != -1 and row[0] != par[u]:
                    i = row.index(par[u])
                    row[0], row[i] = row[i], row[0]
                for v in reversed(row):
                    if v != par[u]:
                        par[v] = u
                        todo.append(v)

    # Test if removing vertex u increases the connected component count in O(1).
    def is_cut(self, u):
        return len(self.adj[u]) > 1

    # Return whether two original vertices share a block in O(1).
    def same_block(self, u, v):
        p, q = self._parent[u], self._parent[v]
        return (u == v or (p >= 0 and (p == q or self._parent[p] == v))
                or (q >= 0 and self._parent[q] == u))

    # Identify the incident branch of cut leading to u, within the same tree.
    def _branch(self, cut, u):
        tin = self._tin
        if not tin[cut] <= tin[u] < self._tout[cut]:
            return self._parent[cut]
        row = self.adj[cut]
        lo, hi = 0, len(row)
        while lo < hi:
            mid = (lo + hi) // 2
            if tin[row[mid]] <= tin[u]:
                lo = mid + 1
            else:
                hi = mid
        return row[lo-1]

    # Test connectivity of u,v after deleting vertex cut, in O(log(deg(cut)+2)).
    # A deleted endpoint is never reachable.
    def connected_without(self, u, v, cut):
        comp = self._component
        if cut == u or cut == v or comp[u] != comp[v]:
            return False
        return (comp[cut] != comp[u] or not self.is_cut(cut)
                or self._branch(cut, u) == self._branch(cut, v))
