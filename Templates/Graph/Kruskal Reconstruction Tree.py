"""Kruskal reconstruction forest for bottleneck and threshold connectivity queries."""


class KruskalReconstructionTree:
    # Pass n vertices and undirected (u,v,weight) triples. Merge in nondecreasing
    # order for minimum bottlenecks, or descending=True for widest paths.
    # Original vertices are leaves 0..n-1. Each merge creates an internal node.
    # O(m log(m+1) + n log(n+1)) time. All queries take O(log(n+1)).
    def __init__(self, n, edges, descending=False):
        if n < 0:
            raise ValueError("Negative vertex count")
        self.n = n
        self.descending = descending
        parent = list(range(n))
        leader = list(range(n))
        uf = [-1] * n
        self.children = children = [None] * n
        self.weight = weight = [None] * n
        self.size = size = [1] * n

        # Find a representative with path halving.
        def find(u):
            while uf[u] >= 0:
                p = uf[u]
                if uf[p] >= 0:
                    uf[u] = uf[p]
                u = p
            return u

        for u, v, w in sorted(edges, key=lambda e: e[2], reverse=descending):
            if not 0 <= u < n or not 0 <= v < n:
                raise IndexError("Invalid vertex")
            a, b = find(u), find(v)
            if a == b:
                continue
            if uf[a] > uf[b]:
                a, b = b, a
            uf[a] += uf[b]
            uf[b] = a
            x, y = leader[a], leader[b]
            node = len(parent)
            leader[a] = parent[x] = parent[y] = node
            parent.append(node)
            weight.append(w)
            size.append(-uf[a])
            children.append((x, y))

        del leader, uf, find
        count = len(parent)
        self.depth = depth = [0] * count
        self.root = root = parent.copy()
        self.tin = tin = [0] * count
        self.leaves = leaves = []
        # Children are always numbered below their parent. Assign contiguous
        # leaf intervals without recursion, including disconnected components.
        pos = 0
        for v in range(count-1, -1, -1):
            p = parent[v]
            if p == v:
                tin[v] = pos
                pos += size[v]
            else:
                depth[v] = depth[p] + 1
                root[v] = root[p]
            if v >= n:
                x, y = children[v]
                tin[x] = tin[v]
                tin[y] = tin[v] + size[x]
        leaves.extend([0] * n)
        for v in range(n):
            leaves[tin[v]] = v
        # A leaf only needs one link. Higher ancestors are internal nodes.
        self._first = parent[:n]
        prev = parent[n:]
        del parent
        self._up = [prev]
        for _ in range(1, max(depth, default=0).bit_length()):
            prev = [prev[v-n] for v in prev]
            self._up.append(prev)

    # Return the first common component node, u itself for u == v, or -1
    # when disconnected. The descendants of p occupy leaves[tin[p]:tin[p]+size[p]].
    def merge_node(self, u, v):
        if self.root[u] != self.root[v]:
            return -1
        if u == v:
            return u
        n = self.n
        if u < n:
            u = self._first[u]
        if v < n:
            v = self._first[v]
        if self.depth[u] < self.depth[v]:
            u, v = v, u
        delta = self.depth[u] - self.depth[v]
        while delta:
            i = delta.bit_length()-1
            u = self._up[i][u-n]
            delta ^= 1 << i
        if u == v:
            return u
        for row in reversed(self._up):
            if row[u-n] != row[v-n]:
                u, v = row[u-n], row[v-n]
        return self._up[0][u-n]

    # Return the minimum possible maximum edge (widest bottleneck if descending).
    # Equal endpoints and disconnected pairs have no bottleneck and return None.
    def bottleneck(self, u, v):
        p = self.merge_node(u, v)
        return self.weight[p] if p >= self.n else None

    # Return u's component node using weights <= limit (>= limit if descending).
    def component(self, u, limit):
        n = self.n
        if u < n:
            p = self._first[u]
            if p == u or (self.weight[p] < limit if self.descending else self.weight[p] > limit):
                return u
            u = p
        for row in reversed(self._up):
            p = row[u-n]
            if p != u and (self.weight[p] >= limit if self.descending else self.weight[p] <= limit):
                u = p
        return u

    # Return the number of vertices in u's threshold component.
    def component_size(self, u, limit):
        return self.size[self.component(u, limit)]
