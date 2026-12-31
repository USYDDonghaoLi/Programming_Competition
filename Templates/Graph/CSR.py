"""Compressed sparse row adjacency for static graphs on vertices 0..n-1."""

from array import array


class CSR:
    # Build from (u, v) pairs in O(n+m) time and space. Set undirected=True to
    # store both directions. Pass reusable edge tuples. Iterators are buffered.
    # Vertex IDs and stored arc counts must fit unsigned 32 bits.
    def __init__(self, n, edges, undirected=False, *, weighted=False):
        if n < 0:
            raise ValueError("Negative vertex count")
        if not isinstance(edges, (list, tuple)):
            edges = list(edges)
        self.n = n
        offset = self.offset = array("I", [0]) * (n + 1)
        for edge in edges:
            if len(edge) != 2 + weighted:
                raise ValueError("Use pairs for CSR or triples for CSR.weighted")
            u, v = edge[0], edge[1]
            if not (0 <= u < n and 0 <= v < n):
                raise IndexError("Vertex outside the graph")
            offset[u] += 1
            if undirected:
                offset[v] += 1
        for u in range(1, n + 1):
            offset[u] += offset[u - 1]
        to = self.to = array("I", [0]) * offset[n]
        weights = self.weights = array("q", [0]) * offset[n] if weighted else None
        # Fill from the back to reuse row ends as starts without reordering arcs.
        for edge in reversed(edges):
            u, v = edge[0], edge[1]
            offset[u] -= 1
            i = offset[u]
            to[i] = v
            if weighted:
                weights[i] = edge[2]
            if undirected:
                offset[v] -= 1
                i = offset[v]
                to[i] = u
                if weighted:
                    weights[i] = edge[2]
        self._view = memoryview(to).toreadonly()

    # Supply (u, v, signed 64-bit weight) triples. Preserve input order within each row.
    @classmethod
    def weighted(cls, n, edges, undirected=False):
        return cls(n, edges, undirected, weighted=True)

    # Return the number of vertices, including isolated ones, in O(1).
    def __len__(self):
        return self.n

    # Return a zero-copy read-only neighbor view for vertex u in O(1).
    def __getitem__(self, u):
        if not 0 <= u < self.n:
            raise IndexError("Vertex outside the graph")
        return self._view[self.offset[u]:self.offset[u + 1]]

    # Return [l,r) bounds into to and, for weighted graphs, weights in O(1).
    def edge_range(self, u):
        return self.offset[u], self.offset[u + 1]

    # Iterate over (neighbor, weight) pairs in O(degree(u)). Unweighted arcs have weight 1.
    def out_edges(self, u):
        for i in range(self.offset[u], self.offset[u + 1]):
            yield self.to[i], self.weights[i] if self.weights is not None else 1
