"""Edmonds-Karp maximum flow using BFS over sparse residual adjacency lists."""

from collections import deque


class EdmondsKarp:
    # Allocate a directed network on vertices 0..n-1.
    def __init__(self, n):
        self.n = n
        self.graph = [[] for _ in range(n)]
        self.residual = []
        self.to = []

    # Add u -> v with nonnegative capacity and return its zero-based edge ID.
    def add_edge(self, u, v, capacity):
        if capacity < 0:
            raise ValueError("Capacity must be nonnegative")
        i = len(self.to)
        self.graph[u].append(i)
        self.graph[v].append(i + 1)
        self.to.extend((v, u))
        self.residual.extend((capacity, 0))
        return i // 2

    # After maxflow, pass an edge ID to read the flow on that original arc.
    def get_flow(self, edge_id):
        return self.residual[2 * edge_id + 1]

    # Restore zero flow on all arcs and preserve edge IDs and capacities in O(E).
    def reset_flow(self):
        for i in range(0, len(self.residual), 2):
            self.residual[i] += self.residual[i + 1]
            self.residual[i + 1] = 0

    # For distinct terminals, store predecessor arcs and return a bottleneck or -1.
    def BFS(self, source, sink):
        if source == sink:
            raise ValueError("Source and sink must differ")
        self.pre = [-1] * self.n
        self.pre[source] = -2
        queue = deque([source])
        while queue:
            u = queue.popleft()
            for i in self.graph[u]:
                v = self.to[i]
                if self.residual[i] > 0 and self.pre[v] == -1:
                    self.pre[v] = i
                    if v == sink:
                        amount = self.residual[i]
                        while v != source:
                            j = self.pre[v]
                            amount = min(amount, self.residual[j])
                            v = self.to[j ^ 1]
                        return amount
                    queue.append(v)
        return -1

    # For distinct terminals, return additional flow and update residuals in O(V E^2).
    def maxflow(self, source, sink):
        total = 0
        while True:
            amount = self.BFS(source, sink)
            if amount == -1:
                return total
            v = sink
            while v != source:
                i = self.pre[v]
                self.residual[i] -= amount
                self.residual[i ^ 1] += amount
                v = self.to[i ^ 1]
            total += amount

    max_flow = maxflow


# Pass a square nonnegative capacity matrix. Return maximum flow without modifying it.
def maxflow(source, sink, residual):
    graph = EdmondsKarp(len(residual))
    for u, row in enumerate(residual):
        for v, cap in enumerate(row):
            if cap:
                graph.add_edge(u, v, cap)
    return graph.maxflow(source, sink)
