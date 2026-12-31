"""Minimum- or maximum-cost maximum flow by successive augmenting paths."""

from collections import deque
from math import inf


class SPFA:
    # Pass (u, v, cost, edge_id) arcs and the largest valid vertex index.
    def __init__(self, start_node, edges, max_node_num):
        self.edges = list(edges)
        self.start_node = start_node
        self.max_node_num = max_node_num
        self.link = [[] for _ in range(max_node_num + 1)]
        for u, v, cost, idx in self.edges:
            self.link[u].append((v, cost, idx))

    # Given residual capacities f by arc ID, fill pre with cheapest path predecessors.
    def getMinPathLen(self, pre, f):
        return self.getInfo(pre, f, min_path=True)

    # Given residual capacities f by arc ID, fill pre with highest-cost path predecessors.
    def getMaxPathLen(self, pre, f):
        return self.getInfo(pre, f, min_path=False)

    # Write (parent, arc_id) entries to pre and raise on a reachable improving cycle.
    # Queue-based Bellman-Ford takes O(VE + V) in the worst case.
    def getInfo(self, pre, f, min_path=True):
        n = self.max_node_num + 1
        pre[:] = [(None, None)] * n
        sign = 1 if min_path else -1
        dist = [inf] * n
        dist[self.start_node] = 0
        length = [0] * n
        queue = deque([self.start_node])
        queued = bytearray(n)
        queued[self.start_node] = True
        while queue:
            u = queue.popleft()
            queued[u] = False
            for v, cost, idx in self.link[u]:
                if not f[idx]:
                    continue
                candidate = dist[u] + sign * cost
                if candidate < dist[v]:
                    dist[v] = candidate
                    pre[v] = (u, idx)
                    length[v] = length[u] + 1
                    if length[v] >= n:
                        raise ValueError("Reachable improving cost cycle")
                    if not queued[v]:
                        queued[v] = True
                        queue.append(v)


_CostSPFA = SPFA


class FordFulkerson:
    # Pass (u, v, nonnegative integer capacity, unit cost) edges, distinct terminals,
    # the largest allowed vertex index and an upper bound on the edge count.
    def __init__(self, edges, source_node, end_node, max_node_num, max_edge_num):
        if source_node == end_node:
            raise ValueError("Source and sink must differ")
        self.edges = list(edges)
        self.source_node = source_node
        self.end_node = end_node
        self.max_edge_num = max_edge_num
        self.max_node_num = max_node_num

    # Recompute (flow, cost, [(u, v, flow, capacity, cost), ...]) from scratch.
    # Use False to maximize cost. No improving cycles are allowed.
    def getCostFlow(self, min_cost=True):
        residual, arcs = [], []
        for u, v, cap, cost in self.edges:
            if cap < 0:
                raise ValueError("Capacity must be nonnegative")
            idx = len(arcs)
            arcs.append((u, v, cost, idx))
            arcs.append((v, u, -cost, idx + 1))
            residual.extend((cap, 0))

        algo = _CostSPFA(self.source_node, arcs, self.max_node_num)
        pre = []
        total_flow = total_cost = 0
        while True:
            algo.getInfo(pre, residual, min_cost)
            if pre[self.end_node][0] is None:
                break
            path = []
            amount = inf
            v = self.end_node
            while v != self.source_node:
                v, idx = pre[v]
                path.append(idx)
                amount = min(amount, residual[idx])
            total_flow += amount
            for idx in path:
                residual[idx] -= amount
                residual[idx ^ 1] += amount
                total_cost += amount * arcs[idx][2]

        details = [
            (u, v, residual[2 * i + 1], cap, cost) for i, (u, v, cap, cost) in enumerate(self.edges)
        ]
        return total_flow, total_cost, details
